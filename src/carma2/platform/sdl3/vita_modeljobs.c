/* SPSC model FIFO. Payload publication transfers all renderer/cache/temporary
 * ownership to the consumer. Completion publishes it back. No per-job locks,
 * semaphores, GL context calls or scheduler yields during an active scene. */
#define C2_VITA_MJ_IMPLEMENTATION
#include "vita_modeljobs.h"
#ifdef __vita__
#include "vita_glqueue.h"
#include "vita_hudjob.h"
#include <SDL3/SDL.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void C2VitaLog(const char*, ...);
extern void C2VitaLogFlush(void);
extern void C2VitaDriverStateInvalidate(void);
extern void C2VitaPerfMJMerge(void);
extern int gGLModelUboValid;
extern unsigned C2VitaPerfActiveMask(void);
extern unsigned long long C2VitaFrameNS;
extern void C2VitaABFrameStart(void);

_Static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_CHAR_LOCK_FREE == 2,
    "MJ publication and sampler atomics must be lock-free");

#define MJ_SLOTS 512u
#define MJ_BYTES 4096u
#define MJ_SPINS 65536u
typedef struct {
    void (*execute)(const void*);
    unsigned present, scopes, bytes, checksum;
    uint64_t frame_ns;
    unsigned char* data;
} mj_slot;
static mj_slot* ring;
/* The jobs' data lie one after the other from the start of the store again whenever the queue has run empty, so that
 * every frame uses the same memory. (A place of MJ_BYTES in every slot went round 2 MB, as much as the whole L2
 * cache: every job was written to memory that was not in it, and pushed something else out.) */
#define MJ_STORE (512u * 1024u)
static unsigned char* store;
static unsigned store_used;
static unsigned char* StoreTake(size_t size) {
    unsigned char* data = store + store_used;
    store_used += ((unsigned)size + 63u) & ~63u;
    return data;
}
_Alignas(64) static _Atomic unsigned head;
_Alignas(64) static _Atomic unsigned tail;
_Alignas(64) static _Atomic int stop, scene;
static _Atomic int ready, worker_owns, exited, suspend_requested;
_Alignas(64) static _Atomic int parked;
enum { MJ_BOOT, MJ_POLL, MJ_EXECUTE, MJ_SPIN, MJ_PARK, MJ_SLEEP, MJ_EXIT };
_Alignas(64) static _Atomic unsigned worker_step, worker_seq, sleep_count, wake_done;
_Alignas(64) static _Atomic unsigned wake_count;
_Alignas(64) int C2VitaMJHooks;
int C2VitaMJDeferredChecks; /* immutable after configuration; adapter hot-path gate */
static SDL_Thread* thread;
static SDL_Semaphore* work;
static int configured, check, world, active, main_owns = 1, depth;
static int scene_open, hud;
static uint64_t deferred_start;
#define MJ_PENDING_MATERIALS 128
static struct {
    void* material;
    unsigned short flags;
    void (*apply)(void*, unsigned short);
} pending_materials[MJ_PENDING_MATERIALS];
static unsigned pending_material_count;
static unsigned reserved_head, present_target;
static int reserved, present_pending;
_Alignas(64) int C2VitaMJGLWorker;
_Alignas(64) _Atomic unsigned char C2VitaMJWorkerPhase;
_Alignas(64) static unsigned worker_scopes;
static uint64_t worker_frame_ns;
unsigned C2VitaMJWorkerScopes(void) { return worker_scopes; }
unsigned long long C2VitaMJClock(void) {
    return C2VitaMJGLWorker ? worker_frame_ns : C2VitaFrameNS;
}
_Alignas(64) static _Atomic unsigned present_done;
static int main_id, saved_mask = -1, main_priority;
static int power_callback = -1;
int C2VitaDeferHUD; /* mode 4: the HUD and the present of a race frame run after the next frame's game logic */
int C2VitaModelJobsEnabled; /* 0 direct; 1 prepared+stored; 2 stored only; 3 pipelined; 4 deferred join */
static void (*transfer)(int);
static void (*finish_scene)(void);
typedef struct {
    uint64_t frames, jobs, inline_count[4], sites[C2MJ_SITE_COUNT];
    uint64_t drains, ring_full, handoffs, handoff_ns, drain_ns, join_ns;
    /* who really took GL back: sites, then inline prepared, ineligible, ring full, scene end */
    uint64_t take_n[C2MJ_SITE_COUNT + 4], take_ns[C2MJ_SITE_COUNT + 4];
    uint64_t refuse[8], emit_ns, prepared_site[C2MJ_SITE_COUNT];
    uint64_t pipe_wait_ns, hud_jobs, closure_jobs, present_jobs;
    uint64_t deferred_joins, deferred_cpu_ns, deferred_wait_ns, depth_offset_avoided;
    uint64_t material_deferred, material_applied, material_fallback;
} mj_main_stats;
static unsigned take_site = C2MJ_OTHER;
static int mj_timing;
typedef struct { uint64_t jobs, busy_ns, spin_ns, finish_ns, present_ns, stretches; char pad[16]; } mj_worker_stats;
static mj_main_stats stats, bench0;
/* Written only inside jobs, before tail release. Main snapshots after draining.
 * Avoid 64-bit atomic RMWs (libatomic locks on ARM32) on every job. */
_Alignas(64) static mj_worker_stats worker_stats;
_Alignas(64) static mj_worker_stats completed_stats, bench_worker;
static _Atomic unsigned state_mismatches;
static _Atomic unsigned mismatches;
static unsigned bench_mismatches;
static void StopWorker(void);
static void Finish(const void*);
/* Both sides exchange the park flag, so either the producer observes a parker
 * and signals, or the parker acquires the producer's publication before its
 * second queue/scene check. Semaphore counts are hints, never scene tickets. */
static void Wake(void) {
    if (atomic_exchange_explicit(&parked, 0, memory_order_acq_rel)) {
        atomic_fetch_add_explicit(&wake_count, 1, memory_order_relaxed);
        SDL_SignalSemaphore(work);
    }
}
static void Trap(void) { C2VitaLogFlush(); __builtin_trap(); }
static void WaitReport(const char* kind, unsigned target, uint64_t start, uint64_t* next_log) {
    uint64_t now = SDL_GetTicksNS();
    if (now >= *next_log) {
        unsigned t = atomic_load_explicit(&tail, memory_order_acquire);
        unsigned h = atomic_load_explicit(&head, memory_order_acquire);
        void* fn = t != h && ring ? (void*)ring[t % MJ_SLOTS].execute : NULL;
        C2VitaLog("VITA MJ WAIT kind=%s target=%u head=%u tail=%u wait_us=%llu scene=%d active=%d open=%d world=%d main_owns=%d worker_owns=%d depth=%d site=%u mode=%d phase=%u step=%u seq=%u parked=%d wakes=%u sleeps=%u woke=%u ready=%d stop=%d exited=%d reserved=%d pending=%d present=%u done=%u hooks=%d fn=%p caller=%d\n",
            kind, target, atomic_load(&head), atomic_load(&tail),
            (unsigned long long)((now - start) / 1000), atomic_load(&scene),
            active, scene_open, world, main_owns, atomic_load(&worker_owns),
            depth, take_site, C2VitaModelJobsEnabled, atomic_load(&C2VitaMJWorkerPhase),
            atomic_load(&worker_step), atomic_load(&worker_seq), atomic_load(&parked),
            atomic_load(&wake_count), atomic_load(&sleep_count), atomic_load(&wake_done),
            atomic_load(&ready), atomic_load(&stop), atomic_load(&exited), reserved,
            present_pending, present_target, atomic_load(&present_done), C2VitaMJHooks, fn, sceKernelGetThreadId());
        C2VitaLogFlush();
        if (now - start >= 6000000000ull) Trap();
        *next_log = now + 2000000000ull;
    }
}

static unsigned PayloadHash(const void* data, size_t bytes) {
    const unsigned char* p = data;
    unsigned hash = 2166136261u;
    while (bytes--) hash = (hash ^ *p++) * 16777619u;
    return hash;
}

static inline void Relax(void) {
#if defined(__arm__)
    __asm__ volatile("yield" ::: "memory");
#else
    atomic_signal_fence(memory_order_seq_cst);
#endif
}

/* Created on main; never dispatch callbacks from inside an ownership wait. */
static int PowerCallback(int id, int count, int flags, void* unused) {
    (void)id; (void)count; (void)unused;
    if (!C2VitaModelJobsEnabled || C2VitaGLQueueActive()) return 0;
    if (flags & (SCE_POWER_CB_SYSTEM_SUSPEND | SCE_POWER_CB_SYSTEM_RESUMING
        | SCE_POWER_CB_SYSTEM_RESUME | SCE_POWER_CB_APP_SUSPEND | SCE_POWER_CB_APP_RESUMING
        | SCE_POWER_CB_APP_RESUME)) {
        C2VitaMJSuspend();
        C2VitaLog("VITA MJ power=%08x joined\n", flags);
    }
    return 0;
}
void C2VitaMJPowerPoll(void) {
    if (!C2VitaModelJobsEnabled || C2VitaMJIsWorker()) return;
    if (atomic_exchange_explicit(&suspend_requested, 0, memory_order_acq_rel)) C2VitaMJSuspend();
    sceKernelCheckCallback();
}
unsigned long long C2VitaMJWorkerBusy(void) { return completed_stats.busy_ns; } /* test log */
unsigned C2VitaMJThreads[2] = { ~0u, ~0u };

/* C2_TEST_MJ_PIN=<main core>,<worker core> (0..2; main -1 = leave unpinned). */
static int pin_main_mask = SCE_KERNEL_CPU_MASK_USER_0, pin_worker_mask = SCE_KERNEL_CPU_MASK_USER_1;
/* test log (SLOW FRAME): when the drawing thread got its first job, began and ended the last one, and when the
 * main thread asked for the end */
unsigned long long C2VitaMJTimes[4];
static int Worker(void* unused) {
    unsigned spins = 0;
    uint64_t idle = 0, busy = 0;
    int id = sceKernelGetThreadId();
    int affinity = sceKernelChangeThreadCpuAffinityMask(id, pin_worker_mask);
    int priority = sceKernelChangeThreadPriority(id, main_priority);
    int mask = sceKernelGetThreadCpuAffinityMask(id);
    int actual_priority = sceKernelGetThreadCurrentPriority();
    (void)unused;
    C2VitaLog("VITA MJ worker mask=0x%x priority=%d affinity_rc=%d priority_rc=%d\n",
        mask, actual_priority, affinity, priority);
    C2VitaMJThreads[0] = C2VitaThreadRegister();
    if (C2VitaMJThreads[0] == 0 || C2VitaMJThreads[0] == C2VitaMJThreads[1] || affinity < 0 || priority < 0
        || mask != pin_worker_mask || actual_priority != main_priority) {
        atomic_store_explicit(&ready, -1, memory_order_release);
        atomic_store_explicit(&exited, 1, memory_order_release);
        return -1;
    }
    atomic_store_explicit(&ready, 1, memory_order_release);
    { extern void C2VitaWatchThread(const char*); C2VitaWatchThread("worker"); }
    for (;;) {
        atomic_store_explicit(&worker_step, MJ_POLL, memory_order_relaxed);
        unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
        unsigned h = atomic_load_explicit(&head, memory_order_acquire);
        if (t != h) {
            uint64_t start = 0, elapsed;
            int special = ring[t % MJ_SLOTS].present || ring[t % MJ_SLOTS].execute == Finish;
            void (*execute)(const void*) = ring[t % MJ_SLOTS].execute;
            if (idle) worker_stats.spin_ns += SDL_GetTicksNS() - idle;
            idle = 0; spins = 0;
            C2VitaMJAssertOwner();
            if (check && (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4)) {
                mj_slot* slot = &ring[t % MJ_SLOTS];
                unsigned actual = PayloadHash(slot->data, slot->bytes);
                if (actual != slot->checksum) C2VitaMJMismatch("closure payload", slot->checksum, actual);
            }
            worker_scopes = ring[t % MJ_SLOTS].scopes;
            worker_frame_ns = ring[t % MJ_SLOTS].frame_ns;
            /* One pair per contiguous model stretch, plus scene end/present.
             * Publish the completed interval BEFORE releasing its final tail. */
            if (special) {
                start = SDL_GetTicksNS();
                if (busy) { worker_stats.busy_ns += start - busy; busy = 0; }
                C2VitaMJPhaseSet(ring[t % MJ_SLOTS].present ? C2MJ_PHASE_PRESENT : C2MJ_PHASE_FINISH);
            } else if (!busy) { busy = SDL_GetTicksNS(); ++worker_stats.stretches; if (!C2VitaMJTimes[0]) C2VitaMJTimes[0] = busy; }
            atomic_store_explicit(&worker_seq, t, memory_order_relaxed);
            atomic_store_explicit(&worker_step, MJ_EXECUTE, memory_order_relaxed);
            execute(ring[t % MJ_SLOTS].data);
            elapsed = special ? SDL_GetTicksNS() - start : 0;
            if (ring[t % MJ_SLOTS].present) {
                worker_stats.present_ns += elapsed;
                ++worker_stats.jobs;
                /* Publish sleep permission before present completion. The next
                 * producer wake cannot be overwritten by this frame's tail. */
                atomic_store_explicit(&scene, 0, memory_order_release);
                atomic_store_explicit(&present_done, t + 1, memory_order_release);
            } else if (execute == Finish) { worker_stats.finish_ns += elapsed; C2VitaMJTimes[1] = start; C2VitaMJTimes[2] = start + elapsed; }
            else ++worker_stats.jobs;
            if (t + 1 == atomic_load_explicit(&head, memory_order_acquire)) {
                if (busy) { worker_stats.busy_ns += SDL_GetTicksNS() - busy; busy = 0; }
                C2VitaMJPhaseSet(C2MJ_PHASE_IDLE);
            }
            atomic_store_explicit(&tail, t + 1, memory_order_release);
            continue;
        }
        if (atomic_load_explicit(&stop, memory_order_acquire)) break;
        if (atomic_load_explicit(&scene, memory_order_acquire)) {
            atomic_store_explicit(&worker_step, MJ_SPIN, memory_order_relaxed);
            if (!idle) idle = SDL_GetTicksNS();
            /* Bounded batches keep publication/scene/stop responsive. Sleeping
             * is reserved for outside scenes; no scheduler call on a handoff. */
            for (spins = 0; spins < MJ_SPINS; ++spins) {
                Relax();
                if (atomic_load_explicit(&head, memory_order_acquire) != t
                    || !atomic_load_explicit(&scene, memory_order_acquire)
                    || atomic_load_explicit(&stop, memory_order_acquire)) break;
            }
        } else {
            idle = 0; spins = 0;
            atomic_store_explicit(&worker_step, MJ_PARK, memory_order_relaxed);
            atomic_exchange_explicit(&parked, 1, memory_order_acq_rel);
            /* Close the empty-queue -> sleep decision against Begin/Commit/Stop.
             * A token left by an aborted park merely causes another poll. */
            if (atomic_load_explicit(&head, memory_order_acquire) == t
                && !atomic_load_explicit(&scene, memory_order_acquire)
                && !atomic_load_explicit(&stop, memory_order_acquire)) {
                atomic_fetch_add_explicit(&sleep_count, 1, memory_order_relaxed);
                atomic_store_explicit(&worker_step, MJ_SLEEP, memory_order_relaxed);
                /* Also recover from a failed platform wake; never sleep forever. */
                if (SDL_WaitSemaphoreTimeout(work, 100))
                    atomic_fetch_add_explicit(&wake_done, 1, memory_order_relaxed);
            }
            atomic_exchange_explicit(&parked, 0, memory_order_acq_rel);
        }
    }
    atomic_store_explicit(&worker_step, MJ_EXIT, memory_order_relaxed);
    atomic_store_explicit(&exited, 1, memory_order_release);
    return 0;
}

void C2VitaMJConfigure(void) {
    const char* value;
    FILE* flag;
    int mode;
    if (configured) return;
    configured = 1;
    value = getenv("C2_TEST_MODELJOBS");
    if (!value || strcmp(value, "0") == 0) return;
    if (strcmp(value, "1") != 0 && strcmp(value, "2") != 0 && strcmp(value, "3") != 0 && strcmp(value, "4") != 0) {
        C2VitaLog("VITA MJ unsupported mode '%s'; off\n", value);
        return;
    }
    mode = value[0] - '0';
    flag = fopen("ux0:/data/c2port/GLTHREAD.ON", "rb");
    value = getenv("C2_TEST_AB");
    if (flag || C2VitaGLQueueActive() || (value && strcmp(value, "glthread") == 0)) {
        if (flag) fclose(flag);
        C2VitaLog("VITA MJ refused: GLTHREAD.ON/GL queue mode active; off\n");
        return;
    }
    value = getenv("C2_TEST_MJ_TIMING");
    mj_timing = value && strcmp(value, "1") == 0;
    value = getenv("C2_TEST_MODELJOBS_CHECK");
    check = value && strcmp(value, "1") == 0;
    C2VitaMJThreads[1] = C2VitaThreadRegister();
    if (C2VitaMJThreads[1] == 0) {
        C2VitaLog("VITA MJ no thread register; off\n");
        return;
    }
    power_callback = sceKernelCreateCallback("C2 model jobs power", 0, PowerCallback, NULL);
    if (power_callback < 0 || scePowerRegisterCallback(power_callback) < 0) {
        C2VitaLog("VITA MJ power callback unavailable; off\n");
        if (power_callback >= 0) sceKernelDeleteCallback(power_callback);
        power_callback = -1;
        return;
    }
    C2VitaModelJobsEnabled = mode;
    C2VitaMJDeferredChecks = mode == 4 && check;
    value = getenv("C2_TEST_DEFERHUD");
    C2VitaDeferHUD = mode == 4 && value && strcmp(value, "1") == 0;
    if (C2VitaDeferHUD) C2VitaLog("VITA MJ HUD and present deferred behind the next frame's game logic\n");
    C2VitaLog("VITA MJ mode=%d check=%d slots=%u payload=%u prepared_async=%d\n",
        mode, check, MJ_SLOTS, MJ_BYTES, mode != 2);
}

static void RestoreMain(void) {
    if (saved_mask >= 0) {
        int rc = sceKernelChangeThreadCpuAffinityMask(main_id, saved_mask);
        C2VitaLog("VITA MJ main restored mask=0x%x rc=%d\n",
            sceKernelGetThreadCpuAffinityMask(main_id), rc);
        saved_mask = -1;
    }
}
static int Start(void) {
    SDL_PropertiesID props;
    int rc, mask;
    if (thread) return 1;
    main_id = sceKernelGetThreadId();
    { extern void C2VitaWatchThread(const char*); C2VitaWatchThread("main"); }
    saved_mask = sceKernelGetThreadCpuAffinityMask(main_id);
    main_priority = sceKernelGetThreadCurrentPriority();
    if (saved_mask < 0 || main_priority < 0) goto fail;
    /* Same native pinning path as GLQ, but query the actual mask afterwards. */
    {
        const char* pin = getenv("C2_TEST_MJ_PIN");
        int m, w;
        if (pin && sscanf(pin, "%d,%d", &m, &w) == 2 && m >= -1 && m <= 2 && w >= 0 && w <= 2 && m != w) {
            pin_main_mask = m < 0 ? (0x70000 & ~(0x10000 << w)) : (0x10000 << m);
            pin_worker_mask = 0x10000 << w;
        }
    }
    rc = sceKernelChangeThreadCpuAffinityMask(main_id, pin_main_mask);
    mask = sceKernelGetThreadCpuAffinityMask(main_id);
    C2VitaLog("VITA MJ main mask=0x%x priority=%d affinity_rc=%d\n", mask, main_priority, rc);
    if (rc < 0 || mask != pin_main_mask) goto fail;
    ring = SDL_aligned_alloc(64, MJ_SLOTS * sizeof(*ring));
    store = SDL_aligned_alloc(64, MJ_STORE);
    store_used = 0;
    work = SDL_CreateSemaphore(0);
    if (!ring || !store || !work) goto fail;
    atomic_store(&stop, 0);
    atomic_store(&ready, 0); atomic_store(&exited, 0); atomic_store(&parked, 0);
    atomic_store(&worker_step, MJ_BOOT);
    props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void*)Worker);
    SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "C2 model jobs");
    SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, 1024 * 1024);
    thread = SDL_CreateThreadWithProperties(props);
    SDL_DestroyProperties(props);
    if (!thread) goto fail;
    {
        uint64_t start = SDL_GetTicksNS(), next_log = start + 2000000000ull;
        while (!atomic_load_explicit(&ready, memory_order_acquire)) {
            sceKernelDelayThread(1);
            WaitReport("start", 0, start, &next_log);
        }
    }
    if (atomic_load_explicit(&ready, memory_order_acquire) < 0) {
        SDL_WaitThread(thread, NULL); thread = NULL;
        C2VitaMJThreads[0] = ~0u; /* another thread may get the same register later */
        goto fail;
    }
    return 1;
fail:
    C2VitaLog("VITA MJ unavailable: %s; off\n", SDL_GetError());
    if (work) SDL_DestroySemaphore(work);
    SDL_aligned_free(ring); ring = NULL; work = NULL;
    SDL_aligned_free(store); store = NULL;
    RestoreMain();
    C2VitaModelJobsEnabled = 0;
    return 0;
}

void C2VitaMJWorld(int enabled) { C2VitaMJConfigure(); world = enabled; }
int C2VitaMJWorldRequested(void) { return C2VitaModelJobsEnabled && world; }
int C2VitaMJMainActive(void) { return active && C2VitaThreadRegister() == C2VitaMJThreads[1]; }
int C2VitaMJMainCanSubmit(void) { return C2VitaMJMainActive() && !depth
    && (C2VitaModelJobsEnabled != 4 || scene_open); }
int C2VitaMJCheck(void) { return check; }
void C2VitaMJDepthOffsetChange(void) {
    if (C2VitaModelJobsEnabled == 4 && C2VitaMJMainActive() && !main_owns)
        ++stats.depth_offset_avoided;
}
void C2VitaMJAssertOwner(void) {
    if (check) {
        int worker = C2VitaMJWorkerThread();
        if ((worker && !atomic_load_explicit(&worker_owns, memory_order_acquire))
            || (!worker && C2VitaThreadRegister() == C2VitaMJThreads[1]
                && atomic_load_explicit(&worker_owns, memory_order_acquire))) {
            C2VitaLog("VITA MJ OWNERSHIP worker=%d\n", worker);
            abort();
        }
    }
}

static uint64_t Drain(void) {
    unsigned target = atomic_load_explicit(&head, memory_order_relaxed);
    unsigned spins = 0;
    uint64_t start, next_log;
    if (atomic_load_explicit(&tail, memory_order_acquire) == target) {
        completed_stats = worker_stats;
        return 0;
    }
    ++stats.drains;
    start = SDL_GetTicksNS(); next_log = start + 2000000000ull;
    while (atomic_load_explicit(&tail, memory_order_acquire) != target) {
        Relax();
        if (++spins == MJ_SPINS) {
            spins = 0;
            WaitReport("drain", target, start, &next_log);
        }
    }
    completed_stats = worker_stats;
    return SDL_GetTicksNS() - start;
}
void* C2VitaMJFor; /* test log: who asked for the allocation that waits */
static void* slow_caller; /* C2_TEST_SLOW: who asked for the last barrier */
static void Take(int final_join) {
    uint64_t start, wait;
    /* Applying pending materials invokes nested hooks; retain the real caller. */
    unsigned who = final_join ? C2MJ_SITE_COUNT + 3 : take_site;
    if (C2VitaMJIsWorker()) {
        C2VitaLog("VITA MJ self-take rejected\n"); Trap();
    }
    if (reserved) { C2VitaLog("VITA MJ take during reservation\n"); Trap(); }
    if (main_owns) return;
    start = SDL_GetTicksNS();
    if (C2VitaModelJobsEnabled == 4 && deferred_start) {
        ++stats.deferred_joins;
        stats.deferred_cpu_ns += start - deferred_start;
    }
    C2VitaMJTimes[3] = start;
    wait = Drain();
    if (C2VitaModelJobsEnabled == 4 && deferred_start) stats.deferred_wait_ns += wait;
    if (final_join) stats.join_ns += wait;
    else stats.drain_ns += wait;
    transfer(0);
    C2VitaPerfMJMerge();
    /* The GL shadows are the same ownership-protected globals on both cores.
     * Keep them warm: handoff changes neither GL state nor the model UBO. */
    C2VitaMJGLWorker = 0;
    main_owns = 1;
    atomic_store_explicit(&worker_owns, 0, memory_order_release);
    /* Includes FREE, frame start, scene setup, fallback and shutdown takes.
     * Clear the count first: applying a material calls nested barrier hooks.
     * main_owns forbids re-deferral, and nested Take returns immediately. */
    if (pending_material_count) {
        unsigned count = pending_material_count, i;
        pending_material_count = 0;
        for (i = 0; i < count; ++i) {
            pending_materials[i].apply(pending_materials[i].material, pending_materials[i].flags);
            ++stats.material_applied;
        }
    }
    ++stats.handoffs; /* completed worker -> main acquisitions */
    wait = SDL_GetTicksNS() - start;
    stats.handoff_ns += wait;
    C2VitaSectWait(wait);
    {
        extern int C2VitaSlowLog;
        if (C2VitaSlowLog && wait > 4000000ull)
            C2VitaLog("SLOW TAKE site=%u %.1f ms caller=%p from=%p (C2VitaMJFrameStart=%p)\n", who, wait / 1e6,
                slow_caller, C2VitaMJFor, (void*)C2VitaMJFrameStart);
        C2VitaMJFor = NULL;
    }
    ++stats.take_n[who]; stats.take_ns[who] += wait;
    if (C2VitaModelJobsEnabled == 4 && !scene_open) {
        /* Finish has completed: no later draw may re-publish this scene. */
        deferred_start = 0; active = 0; C2VitaMJHooks = 0; depth = 0;
        atomic_store_explicit(&scene, 0, memory_order_release);
        /* something in the HUD needs GL now: first what was put off */
        if (C2VitaHUDRecording) C2VitaHUDRecordAbort();
    }
}
void* C2VitaMJLastCaller(void) { return slow_caller; }
/* No renderer calls or material dereferences until Take has acquired GL.
 * Repeat updates preserve first-insertion order and merge flags. */
int C2VitaMJDeferMaterial(void* material, unsigned short flags, int safe,
    void (*apply)(void*, unsigned short)) {
    unsigned i;
    if (C2VitaModelJobsEnabled != 4 || !C2VitaMJHooks || C2VitaMJIsWorker()) return 0;
    if (!active || scene_open || main_owns) return 0;
    if (!safe) { ++stats.material_fallback; return 0; }
    for (i = 0; i < pending_material_count; ++i) {
        if (pending_materials[i].material == material) {
            pending_materials[i].flags |= flags;
            ++stats.material_deferred;
            return 1;
        }
    }
    if (pending_material_count == MJ_PENDING_MATERIALS) {
        ++stats.material_fallback;
        return 0; /* caller's ordinary barrier drains and flushes the list */
    }
    pending_materials[i].material = material;
    pending_materials[i].flags = flags;
    pending_materials[i].apply = apply;
    ++pending_material_count;
    ++stats.material_deferred;
    return 1;
}
static void Give(void) {
    if (!main_owns) return;
    transfer(1);
    C2VitaMJGLWorker = 1;
    main_owns = 0;
    atomic_store_explicit(&worker_owns, 1, memory_order_release);
}

int C2VitaMJBegin(void (*handoff)(int), void (*finish)(void)) {
    if (!C2VitaMJWorldRequested() || active || depth || C2VitaMJWorkerThread()) return 0;
    if (C2VitaGLQueueActive()) {
        StopWorker(); C2VitaModelJobsEnabled = 0;
        C2VitaLog("VITA MJ refused: GL queue active at scene begin; off\n");
        return 0;
    }
    if (!Start()) return 0;
    transfer = handoff; finish_scene = finish;
    active = 1; C2VitaMJHooks = 1;
    scene_open = 1; hud = 0; depth = 0; main_owns = 1;
    ++stats.frames;
    /* Keep main ownership until the first job is actually published. */
    atomic_store_explicit(&scene, 1, memory_order_release);
    Wake();
    return 1;
}
void* C2VitaMJReserve(void (*execute)(const void*), size_t size) {
    unsigned h, t;
    if (!C2VitaMJCanSubmit() || size > MJ_BYTES) return 0;
    if (C2VitaModelJobsEnabled == 3 && present_pending) C2VitaMJPipeWait();
    h = atomic_load_explicit(&head, memory_order_relaxed);
    t = atomic_load_explicit(&tail, memory_order_acquire);
    if (h == t) store_used = 0;
    if (h - t >= MJ_SLOTS || store_used + size > MJ_STORE - 2 * MJ_BYTES) { /* the rest is for C2VitaMJTail */
        ++stats.ring_full; take_site = C2MJ_SITE_COUNT + 2; Take(0);
        store_used = 0;
    }
    if (reserved) abort();
    reserved = 1; reserved_head = h;
    ring[h % MJ_SLOTS].execute = execute;
    ring[h % MJ_SLOTS].present = 0;
    ring[h % MJ_SLOTS].bytes = (unsigned)size;
    ring[h % MJ_SLOTS].scopes = C2VitaPerfActiveMask();
    ring[h % MJ_SLOTS].frame_ns = C2VitaFrameNS;
    return ring[h % MJ_SLOTS].data = StoreTake(size);
}
void C2VitaMJCommit(void) {
    unsigned h = reserved_head;
    if (!reserved) abort();
    reserved = 0;
    if (check && (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4))
        ring[h % MJ_SLOTS].checksum = PayloadHash(ring[h % MJ_SLOTS].data, ring[h % MJ_SLOTS].bytes);
    /* Set spin permission before publishing: a fast present must be able to
     * clear it without a later producer store re-enabling idle spinning. */
    if (C2VitaModelJobsEnabled == 3) atomic_exchange_explicit(&scene, 1, memory_order_acq_rel);
    Give();
    atomic_store_explicit(&head, h + 1, memory_order_release);
    Wake();
    ++stats.jobs;
    if (hud) ++stats.hud_jobs;
}
int C2VitaMJSubmit(void (*execute)(const void*), const void* data, size_t size) {
    void* dst = C2VitaMJReserve(execute, size);
    if (!dst) return 0;
    if (size) memcpy(dst, data, size);
    C2VitaMJCommit();
    return 1;
}
/* A tail job does not go through the world's private renderer: the driver state it shares with the real one is
 * handed over around it, on the worker, and is the same in both when main takes it. */
typedef struct { void (*fn)(void); } mj_tail;
static void TailRun(const void* payload) {
    const mj_tail* job = payload;
    transfer(0);
    job->fn();
    transfer(1);
}
int C2VitaMJTailReady(void) {
    return C2VitaModelJobsEnabled == 4 && active && !scene_open && !main_owns && !reserved
        && C2VitaThreadRegister() == C2VitaMJThreads[1]
        && atomic_load_explicit(&head, memory_order_relaxed) - atomic_load_explicit(&tail, memory_order_acquire) < MJ_SLOTS - 4
        && store_used + 64 <= MJ_STORE;
}
int C2VitaMJTail(void (*fn)(void), int present) {
    unsigned h;
    mj_slot* slot;
    if (!C2VitaMJTailReady()) return 0;
    h = atomic_load_explicit(&head, memory_order_relaxed);
    slot = &ring[h % MJ_SLOTS];
    if (h == atomic_load_explicit(&tail, memory_order_acquire)) store_used = 0;
    slot->execute = TailRun;
    slot->data = StoreTake(sizeof(mj_tail));
    slot->present = present;
    slot->bytes = sizeof(mj_tail);
    slot->scopes = C2VitaPerfActiveMask();
    slot->frame_ns = C2VitaFrameNS;
    ((mj_tail*)slot->data)->fn = fn;
    if (check) slot->checksum = PayloadHash(slot->data, slot->bytes);
    atomic_store_explicit(&head, h + 1, memory_order_release);
    Wake();
    ++stats.hud_jobs;
    return 1;
}
int C2VitaMJPipeline(void) {
    return C2VitaModelJobsEnabled == 3 && C2VitaMJCanSubmit();
}
int C2VitaMJClosure(void (*execute)(const void*), const void* data, size_t size) {
    if (!C2VitaMJPipeline() || !C2VitaMJSubmit(execute, data, size)) return 0;
    ++stats.closure_jobs;
    return 1;
}
int C2VitaMJPresent(void (*execute)(const void*), const void* data, size_t size) {
    void* dst;
    if (!C2VitaMJPipeline()) return 0;
    /* A second present without a frame-start hook is still bounded. */
    C2VitaMJPipeWait();
    dst = C2VitaMJReserve(execute, size);
    if (!dst) return 0;
    if (size) memcpy(dst, data, size);
    ring[reserved_head % MJ_SLOTS].present = 1;
    present_target = reserved_head + 1;
    present_pending = 1; /* sequence zero is valid after unsigned wrap */
    C2VitaMJCommit();
    ++stats.present_jobs;
    return 1;
}
void C2VitaMJPipeWait(void) {
    uint64_t start, next_log;
    unsigned spins = 0;
    if (C2VitaModelJobsEnabled != 3 || !present_pending || C2VitaMJIsWorker()) return;
    start = SDL_GetTicksNS(); next_log = start + 2000000000ull;
    /* tail, rather than present_done alone, also protects worker_stats. */
    while ((int)(atomic_load_explicit(&tail, memory_order_acquire) - present_target) < 0) {
        Relax();
        if (++spins == MJ_SPINS) {
            spins = 0;
            WaitReport("present", present_target, start, &next_log);
        }
    }
    stats.pipe_wait_ns += SDL_GetTicksNS() - start;
    present_pending = 0;
}
void C2VitaMJFrameStart(void) {
    if (C2VitaModelJobsEnabled == 4 && !C2VitaMJIsWorker()) {
        C2VitaMJBarrierSite(C2MJ_FRAME_START);
        return;
    }
    if (C2VitaModelJobsEnabled != 3 || C2VitaMJIsWorker()) return;
    C2VitaMJPipeWait();
    C2VitaABFrameStart();
    /* Sky, shadow and pre-world clear conversion is a later step. They run
     * synchronously with this explicit, measurable ownership acquisition. */
    C2VitaMJBarrierSite(C2MJ_FRAME_START);
    C2VitaMJInlineRemainder(); /* next world starts a fresh renderer clone */
    hud = 0;
}
void C2VitaMJSceneOpen(void) { scene_open = 1; }
void C2VitaMJDeferredTake(unsigned site) {
    /* Finish calls the driver sceneEnd on worker while main closes scene_open.
     * Reject worker before reading that producer-only state. */
    if (C2VitaModelJobsEnabled == 4 && !C2VitaMJIsWorker() && active && !scene_open)
        C2VitaMJBarrierSite(site);
}
void C2VitaMJHUD(void) { hud = 1; }
static int MainBarrier(void) {
    if (C2VitaMJWorkerThread()) { C2VitaMJAssertOwner(); return 0; }
    return C2VitaMJMainActive();
}
void C2VitaMJBarrierSite(unsigned site) {
    if (!C2VitaMJIsWorker()) slow_caller = __builtin_return_address(0);
    if (!MainBarrier()) return;
    ++stats.inline_count[C2MJ_MUTATION];
    ++stats.sites[site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER];
    if (!depth || (C2VitaModelJobsEnabled == 4 && !scene_open))
        take_site = site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER;
    Take(0);
}
void C2VitaMJBarrier(void) { C2VitaMJBarrierSite(C2MJ_OTHER); }
void C2VitaMJEnter(unsigned reason) {
    if (!C2VitaMJActive()) return;
    if (reason < 4) ++stats.inline_count[reason];
    if (reason == C2MJ_PREPARED && depth && take_site < C2MJ_SITE_COUNT)
        ++stats.prepared_site[take_site];
    if (!depth && reason == C2MJ_PREPARED) take_site = C2MJ_SITE_COUNT;
    else if (!depth && reason == C2MJ_INELIGIBLE) take_site = C2MJ_SITE_COUNT + 1;
    else if (C2VitaModelJobsEnabled == 3 && reason == C2MJ_CALLBACK) take_site = C2MJ_CB_CUSTOM;
    Take(0); if (active) ++depth;
}
void C2VitaMJEnterSite(unsigned reason, unsigned site) {
    if (!C2VitaMJActive()) return;
    ++stats.sites[site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER];
    if (reason < 4) ++stats.inline_count[reason];
    take_site = site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER;
    Take(0); if (active) ++depth;
}
/* Suppress enqueueing now; the first render or protected mutation takes GL.
 * Actor reparenting and empty effect passes touch no queued inputs. */
void C2VitaMJLazyEnterSite(unsigned reason, unsigned site) {
    if (!C2VitaMJActive()) return;
    ++stats.sites[site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER];
    if (reason < 4) ++stats.inline_count[reason];
    take_site = site < C2MJ_SITE_COUNT ? site : C2MJ_OTHER;
    ++depth;
}
void C2VitaMJRefuse(unsigned reason) { ++stats.refuse[reason & 7]; }
unsigned long long C2VitaMJEmitClock(void) { return mj_timing ? SDL_GetTicksNS() : 0; }
void C2VitaMJEmitDone(unsigned long long start) { if (mj_timing) stats.emit_ns += SDL_GetTicksNS() - start; }
int C2VitaMJCallbackScope(void) {
    static int inline_scope = -1;
    if (!C2VitaMJActive()) return 0;
    if (inline_scope < 0) {
        const char* value = getenv("C2_TEST_MJ_CBINLINE");
        inline_scope = value && strcmp(value, "1") == 0;
    }
    ++stats.sites[C2MJ_CB_CUSTOM];
    if (!inline_scope) return 0;
    C2VitaMJEnter(C2MJ_CALLBACK);
    return 1;
}
void C2VitaMJLeave(void) {
    if (C2VitaMJActive() && depth) --depth;
    /* Lazy give-back: adjacent inline scopes retain main ownership. */
}
static void Finish(const void* unused) { (void)unused; finish_scene(); }
void C2VitaMJEnd(void) {
    if (!C2VitaMJActive() || !scene_open) return;
    if (depth) {
        C2VitaLog("VITA MJ unbalanced inline depth=%d at scene end\n", depth);
        depth = 0;
    }
    if (!C2VitaMJSubmit(Finish, NULL, 0)) {
        C2VitaLog("VITA MJ finish submission refused depth=%d reserved=%d\n", depth, reserved);
        Trap();
    }
    --stats.jobs;
    scene_open = 0;
    if (C2VitaModelJobsEnabled == 3) return; /* FIFO owns GL through present */
    if (C2VitaModelJobsEnabled == 4) {
        world = 0;
        deferred_start = SDL_GetTicksNS();
        /* Keep ownership/hooks active, but forbid any submission after Finish.
         * The worker can park once this already-published tail is complete. */
        atomic_store_explicit(&scene, 0, memory_order_release);
        return;
    }
    Take(1);
    active = 0; C2VitaMJHooks = 0;
    atomic_store_explicit(&scene, 0, memory_order_release);
}
static void StopWorker(void) {
    if (thread) {
        uint64_t start = SDL_GetTicksNS(), next_log = start + 2000000000ull;
        if (C2VitaMJWorkerThread()) {
            C2VitaLog("VITA MJ worker attempted self-join\n"); Trap();
        }
        atomic_store_explicit(&stop, 1, memory_order_release);
        Wake();
        while (!atomic_load_explicit(&exited, memory_order_acquire)) {
            sceKernelDelayThread(1);
            WaitReport("stop", atomic_load(&head), start, &next_log);
        }
        SDL_WaitThread(thread, NULL); thread = NULL;
        C2VitaMJThreads[0] = ~0u; /* another thread may get the same register later */
        completed_stats = worker_stats;
        SDL_DestroySemaphore(work); work = NULL;
        SDL_aligned_free(ring); ring = NULL;
        SDL_aligned_free(store); store = NULL;
        atomic_store(&head, 0); atomic_store(&tail, 0);
        atomic_store(&present_done, 0); present_target = 0; present_pending = 0;
    }
    RestoreMain();
}
void C2VitaMJInlineRemainder(void) {
    if (C2VitaMJActive()) {
        if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) { take_site = C2MJ_TRANSITION; Take(0); }
        else Take(1);
        active = 0; C2VitaMJHooks = 0; scene_open = 0; depth = 0;
        atomic_store_explicit(&scene, 0, memory_order_release);
    }
    world = 0;
}
void C2VitaMJSuspend(void) {
    /* SDL event polling reached from a worker allocator/failure callback must
     * not join this very thread. Main services the request at its next poll. */
    if (C2VitaMJIsWorker()) {
        atomic_store_explicit(&suspend_requested, 1, memory_order_release); return;
    }
    C2VitaMJInlineRemainder(); StopWorker();
    if (!C2VitaGLQueueActive()) { C2VitaDriverStateInvalidate(); gGLModelUboValid = 0; }
}
void C2VitaMJShutdown(void) {
    C2VitaMJEnd(); C2VitaMJInlineRemainder(); world = 0; StopWorker();
    if (!C2VitaGLQueueActive()) { C2VitaDriverStateInvalidate(); gGLModelUboValid = 0; }
}

static void Log(const mj_main_stats* base, const mj_worker_stats* wbase, unsigned m) {
    static const char* const names[C2MJ_SITE_COUNT] = {
        "cb_custom", "cb_bounds", "limbs", "lollipops", "smoke", "sparks", "rays", "batch_edit",
        "model_update", "material_update", "map_update", "table_update", "free", "pixelmap", "scratch", "other",
        "frame_start", "scene_setup", "overlay", "present", "transition", "stats", "glyph_reuse", "text", "shots", "hud_scene_begin", "overlay_upload", "tint_scene_begin"
    };
    char line[1536];
    int at;
#define MD(field) (unsigned long long)(stats.field - base->field)
#define WD(field) (unsigned long long)(completed_stats.field - wbase->field)
    at = snprintf(line, sizeof(line), "VITA MJ mode=%d frames=%llu jobs=%llu executed=%llu jobs_per_frame=%.2f inline_prepared=%llu inline_callback=%llu inline_mutation=%llu inline_ineligible=%llu drains=%llu ring_full=%llu handoffs=%llu handoff_us=%llu drain_wait_us=%llu join_wait_us=%llu worker_busy_us=%llu worker_scene_end_us=%llu worker_idle_spin_us=%llu mismatches=%u",
        C2VitaModelJobsEnabled, MD(frames), MD(jobs), WD(jobs),
        stats.frames != base->frames ? (double)(completed_stats.jobs - wbase->jobs) / (double)(stats.frames - base->frames) : 0.0,
        MD(inline_count[0]), MD(inline_count[1]),
        MD(inline_count[2]), MD(inline_count[3]), MD(drains), MD(ring_full), MD(handoffs),
        MD(handoff_ns)/1000, MD(drain_ns)/1000, MD(join_ns)/1000,
        WD(busy_ns)/1000, WD(finish_ns)/1000, WD(spin_ns)/1000,
        atomic_load_explicit(&mismatches, memory_order_relaxed)-m);
    if (C2VitaModelJobsEnabled == 4)
        at += snprintf(line+at, sizeof(line)-(size_t)at,
            " deferred_joins=%llu deferred_cpu_us=%llu deferred_wait_us=%llu depth_offset_avoided=%llu material_deferred=%llu material_applied=%llu material_fallback=%llu",
            MD(deferred_joins), MD(deferred_cpu_ns)/1000, MD(deferred_wait_ns)/1000, MD(depth_offset_avoided),
            MD(material_deferred), MD(material_applied), MD(material_fallback));
    if (C2VitaModelJobsEnabled == 3)
        at += snprintf(line+at, sizeof(line)-(size_t)at,
            " pipe_wait_us=%llu hud_jobs=%llu closure_jobs=%llu present_jobs=%llu worker_present_us=%llu",
            MD(pipe_wait_ns)/1000, MD(hud_jobs), MD(closure_jobs), MD(present_jobs), WD(present_ns)/1000);
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) {
        C2VitaLog("%s\n", line);
        at = snprintf(line, sizeof(line), "VITA MJ SITES");
    }
    for (unsigned i = 0; i < (C2VitaModelJobsEnabled == 4 ? C2MJ_SITE_COUNT : C2VitaModelJobsEnabled == 3 ? C2MJ_SHOTS + 1 : C2MJ_OTHER + 1) && at > 0 && at < (int)sizeof(line)-48; i++)
        at += snprintf(line+at, sizeof(line)-(size_t)at, " %s=%llu", names[i], MD(sites[i]));
    C2VitaLog("%s\n", line);
    at = snprintf(line, sizeof(line), "VITA MJ TAKES");
    for (unsigned i = 0; i < C2MJ_SITE_COUNT + 4 && at > 0 && at < (int)sizeof(line)-64; i++) {
        static const char* const extra[4] = { "inline_prepared", "ineligible", "ring_full", "scene_end" };
        if ((C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) && at > 740) {
            C2VitaLog("%s\n", line);
            at = snprintf(line, sizeof(line), "VITA MJ TAKES");
        }
        if (stats.take_n[i] != base->take_n[i])
            at += snprintf(line+at, sizeof(line)-(size_t)at, " %s=%llu/%lluus",
                i < C2MJ_SITE_COUNT ? names[i] : extra[i - C2MJ_SITE_COUNT], MD(take_n[i]), MD(take_ns[i])/1000);
    }
    if ((C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) && at > 740) {
        C2VitaLog("%s\n", line);
        at = snprintf(line, sizeof(line), "VITA MJ TAKES");
    }
    at += snprintf(line+at, sizeof(line)-(size_t)at, " refuse=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu emit_us=%llu state_mismatches=%u worker_busy_stretches=%llu",
        MD(refuse[0]), MD(refuse[1]), MD(refuse[2]), MD(refuse[3]), MD(refuse[4]), MD(refuse[5]), MD(refuse[6]), MD(refuse[7]),
        MD(emit_ns)/1000, atomic_load_explicit(&state_mismatches, memory_order_relaxed), WD(stretches));
    C2VitaLog("%s\n", line);
    C2VitaLog("VITA MJ INLINE prepared_smoke=%llu prepared_sparks=%llu prepared_rays=%llu\n",
        MD(prepared_site[C2MJ_SMOKE]), MD(prepared_site[C2MJ_SPARKS]), MD(prepared_site[C2MJ_RAYS]));
#undef MD
#undef WD
}
void C2VitaMJLog(void) {
    static const mj_main_stats zero;
    static const mj_worker_stats wzero;
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_STATS);
    if (C2VitaModelJobsEnabled) Log(&zero, &wzero, 0);
}
void C2VitaMJFrame(void) {
    static unsigned frames;
    if (C2VitaModelJobsEnabled && ++frames % 600 == 0) C2VitaMJLog();
}
void C2VitaMJBenchBegin(void) {
    if (!C2VitaModelJobsEnabled) return;
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_STATS);
    bench0 = stats; bench_worker = completed_stats;
    bench_mismatches = atomic_load(&mismatches);
}
void C2VitaMJBenchEnd(void) {
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_STATS);
    if (C2VitaModelJobsEnabled) Log(&bench0, &bench_worker, bench_mismatches);
}
void C2VitaMJStateMismatch(const char* part) {
    unsigned n = atomic_fetch_add_explicit(&state_mismatches, 1, memory_order_relaxed);
    atomic_fetch_add_explicit(&mismatches, 1, memory_order_relaxed);
    if (n < 8 || n % 600 == 0)
        C2VitaLog("VITA MJ STATEMISMATCH part=%s n=%u\n", part, n + 1);
}
void C2VitaMJMismatch(const char* name, unsigned expected, unsigned actual) {
    unsigned n = atomic_fetch_add_explicit(&mismatches, 1, memory_order_relaxed);
    if (n < 8 || n % 600 == 0) C2VitaLog("VITA MJ MISMATCH model=%.80s expected=%08x actual=%08x n=%u\n",
        name ? name : "?", expected, actual, n+1);
}
#endif
