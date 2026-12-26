/* Inclusive main-thread timings, with a bounded diagnostic monitor thread. */
#include "vita_glyph.h"
#include "vita_perf.h"
#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <psp2/kernel/threadmgr.h>
static Uint64 starts[C2VP_COUNT], elapsed[C2VP_COUNT], frame_start;
static unsigned depths[C2VP_COUNT], frame;
int C2VitaPerfDetail; /* main-thread detail timers; disabled unless profiling */
unsigned long long C2VitaFrameNS;
unsigned long C2VitaOptDisabled;
int C2VitaGLCheck; /* C2_TEST_GLCHECK: glGetError after every driver step (850 calls a frame) */
_Alignas(64) static unsigned long long counters[C2VPC_COUNT];
_Alignas(64) static unsigned long long mj_counters[(C2VPC_COUNT + 7) & ~7u];
void C2VitaPerfMJMerge(void) {
    unsigned i;
    for (i = 0; i < C2VPC_COUNT; i++) { counters[i] += mj_counters[i]; mj_counters[i] = 0; }
}
void C2VitaPerfAddActive(unsigned counter, unsigned long long value) {
    if (counter < C2VPC_COUNT) {
        if (C2VitaMJIsWorker()) mj_counters[counter] += value;
        else counters[counter] += value;
    }
}

void C2VitaPerfGLAddActive(unsigned counter, unsigned long long value) {
    if (counter < C2VPC_COUNT) {
        if (C2VitaMJGLWorker) mj_counters[counter] += value;
        else counters[counter] += value;
    }
}

int C2VitaTestFrozen(unsigned pRace_ms) {
    static int freeze_ms = -1;
    if (freeze_ms < 0) freeze_ms = getenv("C2_TEST_FREEZE") != NULL ? atoi(getenv("C2_TEST_FREEZE")) * 1000 : 0;
    return freeze_ms > 0 && pRace_ms > (unsigned)freeze_ms && pRace_ms < 0x80000000u;
}

/* In-run A/B (C2_TEST_AB=<feature>): the named feature is switched on and off every 120-frame
 * FPS window (logged as ab=0/1), so both variants see the same frozen scene. */
int C2VitaAB;
static _Atomic int pipe_ab_toggle;
void C2VitaABFrameComplete(void) { atomic_store_explicit(&pipe_ab_toggle, 1, memory_order_release); }
void C2VitaABFrameStart(void) {
    if (atomic_exchange_explicit(&pipe_ab_toggle, 0, memory_order_acq_rel)) C2VitaAB = !C2VitaAB;
}
const char* C2VitaABName(void) {
    static int read;
    static const char* name;
    if (!read) {
        read = 1;
        name = getenv("C2_TEST_AB");
    }
    return name;
}
int C2VitaABFeature(const char* pFeature, int pDefault) {
    const char* name = C2VitaABName();
    if (name != NULL && strcmp(name, "all61") == 0 && (strcmp(pFeature, "uboskip") == 0 || strcmp(pFeature, "cleanflush") == 0 || strcmp(pFeature, "flagskip") == 0)) {
        return C2VitaAB; /* the 00.61 overlay/uniform savings together */
    }
    return name != NULL && strcmp(name, pFeature) == 0 ? C2VitaAB : pDefault;
}

_Atomic unsigned char C2VitaPhase = 255;
unsigned char C2VitaPhaseStack[256];
int C2VitaPhaseDepth;
static SDL_Thread* sampler_thread;
static SDL_AtomicInt sampler_stop;
/* 100 us requested delay: nominal 10 kHz, actual rate printed from sample count/time.
 * One packed publication makes parent and innermost phase a coherent observation. */
static _Atomic unsigned sample_state;
static _Atomic unsigned sample_hist[4][256];
static unsigned long long bench_samples[4][256], window_samples[256];
static Uint64 sample_begin_ns;
static _Atomic unsigned sample_ticks;
static unsigned sample_ticks0;
static int SDLCALL sampler_main(void* unused) {
    (void)unused;
    if (sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), 0x40000) < 0) {
        extern void C2VitaLog(const char*, ...);
        C2VitaLog("VITA SAMPLE unavailable: cannot pin sampler to core 2\n");
        return 0;
    }
    while (!SDL_GetAtomicInt(&sampler_stop)) {
        unsigned state;
        sceKernelDelayThread(100);
        state = atomic_load_explicit(&sample_state, memory_order_relaxed);
        atomic_fetch_add_explicit(&sample_hist[state >> 8][state & 255], 1, memory_order_relaxed);
        if (C2VitaModelJobsEnabled) {
            unsigned worker = atomic_load_explicit(&C2VitaMJWorkerPhase, memory_order_relaxed);
            atomic_fetch_add_explicit(&sample_hist[3][worker], 1, memory_order_relaxed);
        }
        atomic_fetch_add_explicit(&sample_ticks, 1, memory_order_relaxed);
    }
    return 0;
}
unsigned C2VitaActorCounts[4], C2VitaNonTrackActors;
/* vita-elf-create puts some 4.7 KB behind the code segment and fails ("segment 1 overlaps") when the code happens to
 * end closer than that to the next 64 KB: then change this size by 16 KB. */
/* C2_TEST_ADAPT=1: 3 while the pictures are not ready in time. The drawing waits for a free display buffer in every frame
 * that is ahead of the display; no wait for 3 frames: 3; a wait of 2.5 ms in 60 frames in a row: 0 again. Bit 1: the far cars
 * change to their simpler models earlier; bit 2: they have no shadow (looks only, nothing of the race). */
int C2VitaLoad;
static unsigned load_frames, load_times;
void C2VitaLoadTick(void) {
    extern int C2VitaGetFrameMode(void);
    extern uint32_t vgl_c2_swap_queue_us;
    static int on = -1;
    static unsigned last, late, early;
    unsigned wait = vgl_c2_swap_queue_us - last;
    if (on < 0) on = getenv("C2_TEST_ADAPT") != NULL ? atoi(getenv("C2_TEST_ADAPT")) : 0;
    if (!on) return;
    if (C2VitaGetFrameMode() != 1) { /* only the 60 fps mode waits there for the display */
        C2VitaLoad = 0;
        last += wait;
        return;
    }
    last += wait;
    late = wait < 800 ? late + 1 : 0;
    early = wait > 2500 ? early + 1 : 0;
    if (!C2VitaLoad && late >= 3) { C2VitaLoad = 3; early = 0; load_times++; }
    else if (C2VitaLoad && early >= 60) C2VitaLoad = 0;
    if (on > 1) C2VitaLoad = on == 2 ? 3 : on - 2; /* test: always both (2), only the models (3), only the shadows (4) */
    load_frames += C2VitaLoad != 0;
}
static const volatile char segment_pad[16384] = { 1 };
static const char* const phase_names[] = { "input", "ai", "ped", "physics", "render", "sky", "shadows", "world", "hud", "present",
        "tint", "damage", "apo", "hud_scene", "hud_geometry", "hud_redraw", "rays", "g_lookup", "g_render", "g_updatemodel", "g_statecopy",
        "g_props", "g_ubo", "g_draw", "g_actors", "g_model", "g_overlay", "g_transp",
        "p_fill", "p_cull", "p_tex", "p_texparam", "p_blend", "p_depth", "a_push", "a_onscreen", "a_pop", "w_begin", "w_track", "w_nontrack", "w_limbs", "w_effects", "w_end", "h_dim", "h_headups", "h_instruments", "h_powerups", "h_map", "h_pipe", "w_batchcheck", "w_batchadd", "m_copy", "m_overlays", "m_rotate", "m_markers", "m_status", "h_test", "h_stoppre", "h_stoppost", "t_map", "t_mat", "o_pre", "o_cargfx", "o_net", "o_camera", "o_carmunge", "o_headups", "o_effects", "o_skids", "o_glass", "o_lod", "refill", "trans_flush", "scene_cache", "gl_draw", "gl_buffer", "gl_uniform", "gl_state", "group_pass", "columns", "ovl_scan", "ovl_upload", "ovl_composite" };
_Static_assert(sizeof(phase_names)/sizeof(phase_names[0]) == C2VP_COUNT, "phase names");
_Static_assert(C2VP_COUNT < 255, "phase publication fits a byte");
static void sample_print(const char* tag, const char* parent, const unsigned long long hist[256]) {
    extern void C2VitaLog(const char*, ...);
    unsigned order[256], i, j;
    unsigned long long n = 0;
    char line[768];
    int at = 0;
    unsigned part = 0;
    for (i = 0; i < 256; i++) { order[i] = i; n += hist[i]; }
    if (!n) return;
    for (i = 1; i < 256; i++) {
        unsigned v = order[i];
        for (j = i; j && hist[order[j-1]] < hist[v]; j--) order[j] = order[j-1];
        order[j] = v;
    }
    for (j = 0; j < 256; j++) {
        i = order[j];
        if (!hist[i]) continue;
        if (at > (int)sizeof(line)-80) {
            C2VitaLog("%s n=%llu parent=%s part=%u%s\n", tag, n, parent, part++, line);
            at = 0;
        }
        {
            static const char* const worker_names[C2MJ_PHASE_COUNT] = {
                "idle", "state_install", "lookup", "refill", "group_draw", "transparent_capture", "scene_end", "present"
            };
            const char* name = strcmp(parent, "worker") == 0
                ? (i < C2MJ_PHASE_COUNT ? worker_names[i] : "other")
                : (i < C2VP_COUNT ? phase_names[i] : "other");
            at += snprintf(line+at, sizeof(line)-at, " %s:%.3f%%", name, 100.0*hist[i]/n);
        }
    }
    C2VitaLog("%s n=%llu parent=%s part=%u%s\n", tag, n, parent, part, line);
}
static void sampler_log(void) {
    sample_print("VITA SAMPLE", "all", window_samples);
    memset(window_samples, 0, sizeof(window_samples));
    if (sampler_thread) {
        extern void C2VitaLog(const char*, ...);
        C2VitaLog("VITA ACTORS per frame: walked=%u models=%u identity=%u batch_skipped=%u non_track=%u\n", C2VitaActorCounts[0]/600, C2VitaActorCounts[1]/600, C2VitaActorCounts[2]/600, C2VitaActorCounts[3]/600, C2VitaNonTrackActors/600);
        memset(C2VitaActorCounts, 0, sizeof(C2VitaActorCounts)); C2VitaNonTrackActors = 0;
    }
}
/* Timers only at coarse bucket changes, never at fine phase changes. Recursive
 * actor phases inherit traversal; per-group detail phases inherit group_driver.
 * Each transition charges the elapsed interval to exactly one (root,bucket). */
enum { SP_OTHER, SP_GAME_TRACK, SP_GAME_NONTRACK, SP_GAME_EFFECTS, SP_SCENE_SETUP,
    SP_TRAVERSAL, SP_MODEL_GROUPS, SP_GROUP_DRIVER, SP_REFILL, SP_TRANSPARENT, SP_SOFTWARE,
    SP_HUD_SCENE, SP_TEXT, SP_OVERLAY, SP_GL_DRAW, SP_GL_BUFFER, SP_GL_UNIFORM,
    SP_GL_STATE, SP_COUNT };
static const char* const split_names[] = { "other", "game_track", "game_nontrack", "game_effects", "scene_setup",
    "traversal", "model_setup", "group_driver", "refill", "transparent", "software", "scene", "text", "overlay",
    "gl_draw", "gl_buffer", "gl_uniform", "gl_state" };
_Static_assert(sizeof(split_names)/sizeof(split_names[0]) == SP_COUNT, "split names");
int C2VitaSplitEnabled, C2VitaSplitGL;
static unsigned split_root, split_bucket, root_stack[256], bucket_stack[256];
static Uint64 split_tick, split_frame[2][SP_COUNT], split_total[2][SP_COUNT];
static unsigned long long count_total[C2VPC_COUNT];
static _Atomic unsigned gl_count[4];
static _Atomic unsigned long long gl_ns[4];
static unsigned long long gl_count0[4], gl_ns0[4];
void C2VitaGLQueueSync(void);
static void split_change(unsigned root, unsigned bucket) {
    if (root != split_root || bucket != split_bucket) {
        Uint64 now = SDL_GetTicksNS();
        counters[C2VPC_TIMERS]++;
        if (split_root) split_frame[split_root-1][split_bucket] += now - split_tick;
        split_tick = now; split_root = root; split_bucket = bucket;
    }
}
void C2VitaSplitMark(unsigned phase) {
    atomic_store_explicit(&C2VitaPhase, phase, memory_order_relaxed);
    atomic_store_explicit(&sample_state, phase, memory_order_relaxed);
}
void C2VitaSplitPush(unsigned phase) {
    unsigned root = split_root, bucket = split_bucket;
    if (C2VitaPhaseDepth >= 256) { C2VitaPhaseDepth++; return; }
    root_stack[C2VitaPhaseDepth] = root; bucket_stack[C2VitaPhaseDepth] = bucket;
    C2VitaPhaseStack[C2VitaPhaseDepth++] = atomic_load_explicit(&C2VitaPhase, memory_order_relaxed);
    if (phase == C2VP_WORLD || phase == C2VP_HUD) { root = phase == C2VP_WORLD ? 1 : 2; bucket = SP_OTHER; }
    if (root) switch (phase) {
    case C2VP_W_TRACK: bucket = SP_GAME_TRACK; break;
    case C2VP_W_NONTRACK: case C2VP_W_LIMBS: bucket = SP_GAME_NONTRACK; break;
    case C2VP_W_EFFECTS: bucket = SP_GAME_EFFECTS; break;
    case C2VP_W_BEGIN: case C2VP_W_END: bucket = SP_SCENE_SETUP; break;
    case C2VP_G_ACTORS: bucket = SP_TRAVERSAL; break;
    case C2VP_G_MODEL: bucket = SP_MODEL_GROUPS; break;
    case C2VP_GROUP_PASS: bucket = SP_GROUP_DRIVER; break;
    case C2VP_REFILL: bucket = SP_REFILL; break;
    case C2VP_TRANS_FLUSH: bucket = SP_TRANSPARENT; break;
    case C2VP_H_DIM: case C2VP_H_HEADUPS: case C2VP_H_INSTRUMENTS:
    case C2VP_H_POWERUPS: case C2VP_H_MAP: case C2VP_DAMAGE: case C2VP_TINT: case C2VP_APO: bucket = SP_SOFTWARE; break;
    case C2VP_HUD_SCENE: bucket = SP_HUD_SCENE; break;
    case C2VP_HUD_REDRAW: bucket = SP_TEXT; break;
    case C2VP_G_OVERLAY: bucket = SP_OVERLAY; break;
    default: break;
    }
    /* GL phases are sampled in normal mode, separately timed in detail mode. */
    if (root && C2_VITA_SPLIT_GL && phase >= C2VP_GL_DRAW && phase <= C2VP_GL_STATE)
        bucket = SP_GL_DRAW + phase - C2VP_GL_DRAW;
    split_change(root, bucket);
    atomic_store_explicit(&C2VitaPhase, phase, memory_order_relaxed);
    atomic_store_explicit(&sample_state, (root << 8) | phase, memory_order_relaxed);
}
void C2VitaSplitPop(void) {
    if (!C2VitaPhaseDepth || --C2VitaPhaseDepth >= 256) return;
    split_change(root_stack[C2VitaPhaseDepth], bucket_stack[C2VitaPhaseDepth]);
    atomic_store_explicit(&C2VitaPhase, C2VitaPhaseStack[C2VitaPhaseDepth], memory_order_relaxed);
    atomic_store_explicit(&sample_state, (split_root << 8) | C2VitaPhaseStack[C2VitaPhaseDepth], memory_order_relaxed);
}
unsigned long long C2VitaSplitGLBegin(unsigned kind) {
    if (C2VitaMJGLWorker) return 0;
    if (!C2_VITA_SPLIT_ACTIVE) return 0;
    atomic_fetch_add_explicit(&gl_count[kind], 1, memory_order_relaxed);
    return C2_VITA_SPLIT_GL ? SDL_GetTicksNS() : 0;
}
void C2VitaSplitGLEnd(unsigned kind, unsigned long long start) {
    if (start) atomic_fetch_add_explicit(&gl_ns[kind], SDL_GetTicksNS()-start, memory_order_relaxed);
}
/* The monitor never calls GL or inspects a heap that may itself be stuck.
 * Atomics publish only the current main-thread frame, scope mask and heartbeat. */
static SDL_Thread* watchdog_thread;
static SDL_AtomicInt watchdog_stop, watchdog_armed, watchdog_tick, watchdog_frame, watchdog_scopes;
static unsigned watchdog_mask;
static int watchdog_attempted;
static void watchdog_progress(Uint64 now) {
    SDL_SetAtomicInt(&watchdog_tick, (int)(Uint32)(now/1000000));
    SDL_SetAtomicInt(&watchdog_scopes, (int)watchdog_mask);
}
static void watchdog_poll(void) {
    static Uint32 reported_tick;
    static int reported_frame;
    Uint32 tick = (Uint32)SDL_GetAtomicInt(&watchdog_tick);
    Uint32 age = (Uint32)SDL_GetTicks() - tick;
    int current = SDL_GetAtomicInt(&watchdog_frame);
    extern void C2VitaLog(const char* format, ...);
    if (SDL_GetAtomicInt(&watchdog_armed) && age >= 5000
            && tick == (Uint32)SDL_GetAtomicInt(&watchdog_tick)
            && current == SDL_GetAtomicInt(&watchdog_frame)
            && (reported_frame != current || reported_tick != tick)) {
        reported_frame = current; reported_tick = tick;
        {
            extern void C2VitaGLStallInfo(unsigned*, unsigned*, unsigned*, unsigned*, unsigned*);
            unsigned draws, count, mode, program, texture;
            C2VitaGLStallInfo(&draws, &count, &mode, &program, &texture);
            C2VitaLog("VITA STALL last draw #%u this frame: mode=%u indices=%u program=%u texture=%u\n",
                draws, count, mode, program, texture);
        }
        C2VitaLog("VITA STALL frame=%u no_progress_ms=%u active_scopes=0x%04x (input/ai/ped/physics/render/sky/shadows/world/hud/present/tint/damage/apo/hud_scene/geometry/redraw/rays bits0..16)\n",
            (unsigned)current, age, (unsigned)SDL_GetAtomicInt(&watchdog_scopes));
    }
    /* A race frame that has not finished for 20 s will not recover (input is dead and the game would
     * have to be closed). Crash on purpose so the system writes
     * a core dump with every thread's PC and stack, which shows where the main thread is waiting. */
    if (SDL_GetAtomicInt(&watchdog_armed) && age >= 20000
            && tick == (Uint32)SDL_GetAtomicInt(&watchdog_tick)
            && current == SDL_GetAtomicInt(&watchdog_frame)) {
        extern void C2VitaLogFlush(void);
        C2VitaLog("VITA STALL frame=%u no_progress_ms=%u active_scopes=0x%04x: crashing on purpose for a core dump\n",
            (unsigned)current, age, (unsigned)SDL_GetAtomicInt(&watchdog_scopes));
        C2VitaLogFlush();
        *(volatile int*)0 = 0x57A11;
    }
}
static int SDLCALL watchdog_main(void* unused) {
    (void)unused;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    while (!SDL_GetAtomicInt(&watchdog_stop)) {
        SDL_Delay(1000);
        if (!SDL_GetAtomicInt(&watchdog_stop)) watchdog_poll();
    }
    return 0;
}
void C2VitaPerfShutdown(void) {
    extern void C2VitaLogFlush(void);
    C2VitaLogFlush();
    SDL_SetAtomicInt(&sampler_stop, 1);
    if (sampler_thread) SDL_WaitThread(sampler_thread, NULL);
    sampler_thread = NULL;
    SDL_SetAtomicInt(&watchdog_armed, 0);
    SDL_SetAtomicInt(&watchdog_stop, 1);
    if (watchdog_thread) SDL_WaitThread(watchdog_thread, NULL);
    watchdog_thread = NULL;
    watchdog_attempted = 0;
}
/* Experiment: C2_TEST_SPIN=<kind>[,<core>] starts an unrelated thread on another core
 * (kind 1 = yield spin, 2 = 256 KB memcpy loop, 3 = float arithmetic loop) to measure
 * how much a second busy core costs the single-thread frame. */
static int spin_kind, spin_core = 2;
static int SpinThread(void* unused) {
    static unsigned char a[256 * 1024], b[256 * 1024];
    extern void C2VitaLog(const char*, ...);
    volatile float f = 1.0f;
    (void)unused;
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), 0x10000 << spin_core);
    C2VitaLog("VITA SPIN kind=%d mask=0x%x\n", spin_kind, sceKernelGetThreadCpuAffinityMask(sceKernelGetThreadId()));
    for (;;) {
        if (spin_kind == 2) { memcpy(a, b, sizeof(a)); b[0]++; }
        else if (spin_kind == 3) { int i; for (i = 0; i < 1000; i++) f = f * 1.0001f + 0.5f; }
        else __asm__ volatile("yield" ::: "memory");
    }
    return 0;
}
void C2VitaPerfConfigure(void) {
    static int configured;
    if (!configured) {
        {
            const char* spin = getenv("C2_TEST_SPIN");
            if (spin && sscanf(spin, "%d,%d", &spin_kind, &spin_core) >= 1 && spin_kind > 0 && spin_core >= 0 && spin_core <= 2) {
                sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), 0x70000 & ~(0x10000 << spin_core));
                SDL_DetachThread(SDL_CreateThread(SpinThread, "C2 spin test", NULL));
            }
        }
        const char* gl = getenv("C2_TEST_SPLITGL");
        const char* profile = getenv("C2_TEST_PROFILE");
        configured = 1;
        C2VitaSplitEnabled = profile && strcmp(profile, "1") == 0;
        C2VitaSplitGL = C2VitaSplitEnabled && gl && strcmp(gl, "1") == 0;
        C2VitaOptDisabled = getenv("C2_TEST_NOOPT") ? strtoul(getenv("C2_TEST_NOOPT"), NULL, 0) : 0;
        C2VitaGLCheck = getenv("C2_TEST_GLCHECK") != NULL;
        C2VitaMJConfigure();
        if (C2VitaModelJobsEnabled) (void)C2VitaABName();
    }
}
void C2VitaPerfReset(void) {
    C2VitaPerfConfigure();
    if (C2_VITA_SPLIT_ACTIVE) memset(split_frame, 0, sizeof(split_frame));
    memset(elapsed, 0, sizeof(elapsed));
    memset(depths, 0, sizeof(depths));
    memset(counters, 0, sizeof(counters));
    C2VitaPerfDetail = 0; /* split timings replace the old per-group detail timers */
    frame_start = SDL_GetTicksNS();
    C2VitaFrameNS = frame_start;
    watchdog_mask = 0;
    watchdog_progress(frame_start);
    SDL_SetAtomicInt(&watchdog_frame, (int)(frame+1));
    SDL_SetAtomicInt(&watchdog_armed, 1);
    if (!watchdog_attempted) {
        watchdog_attempted = 1;
        if (C2_VITA_SPLIT_ACTIVE && sampler_thread == NULL) {
            extern void C2VitaLog(const char*, ...);
            if (sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), 0x10000) >= 0) {
                SDL_SetAtomicInt(&sampler_stop, 0);
                sampler_thread = SDL_CreateThread(sampler_main, "C2 sampler", NULL);
                if (!sampler_thread) C2VitaLog("VITA SAMPLE unavailable: %s\n", SDL_GetError());
            } else C2VitaLog("VITA SAMPLE unavailable: cannot pin game to core 0\n");
        }
        SDL_SetAtomicInt(&watchdog_stop, 0);
        watchdog_thread = SDL_CreateThread(watchdog_main, "C2 stall monitor", NULL);
        if (!watchdog_thread) {
            extern void C2VitaLog(const char* format, ...);
            C2VitaLog("VITA stall monitor unavailable: %s\n", SDL_GetError());
        }
    }
}
void C2VitaPerfBegin(unsigned scope) {
    if (C2VitaMJIsWorker()) return;
    if (scope <= C2VP_PHYSICS) C2VitaSect(22 + scope);
    C2VitaPhasePush(scope);
    if (scope < C2VP_COUNT && depths[scope]++ == 0) {
        starts[scope] = SDL_GetTicksNS();
        if (scope <= C2VP_RAYS) watchdog_mask |= 1u << scope;
        watchdog_progress(starts[scope]);
    }
}
void C2VitaPerfEnd(unsigned scope) {
    if (C2VitaMJIsWorker()) return;
    if (scope <= C2VP_PHYSICS) C2VitaSect(0);
    C2VitaPhasePop();
    if (scope < C2VP_COUNT && depths[scope] && --depths[scope] == 0) {
        Uint64 now = SDL_GetTicksNS();
        elapsed[scope] += now - starts[scope];
        if (scope <= C2VP_RAYS) watchdog_mask &= ~(1u << scope);
        watchdog_progress(now);
    }
}
/* Benchmark statistics (C2_TEST_BENCH, mainloop.c): frame times between two C2VitaPerfFinish calls, a 0.1 ms
 * histogram (1% / 0.1% worst frames, counts over 16.7 / 33.3 / 50 ms), the slowest 120-frame window, and the
 * mean main-thread time per scope, for the whole run and for each camera stop. */
typedef struct { unsigned hist[2048], n, o16, o33, o50; Uint64 sum, max, scope[C2VP_RAYS + 1]; } BenchAcc;
static BenchAcc bench_total, bench_stop;
int C2VitaBenchOn;
static unsigned bench_skip, bench_ring_pos, bench_ring_n;
static Uint64 bench_last, bench_ring[120], bench_ring_sum, bench_window_min = ~0ull;
static void acc_add(BenchAcc* a, Uint64 ns) {
    unsigned b = (unsigned)(ns / 100000), s;
    if (b > 2047) b = 2047;
    a->hist[b]++; a->n++; a->sum += ns;
    if (ns > a->max) a->max = ns;
    if (ns > 16700000) a->o16++;
    if (ns > 33300000) a->o33++;
    if (ns > 50000000) a->o50++;
    for (s = 0; s <= C2VP_RAYS; s++) a->scope[s] += elapsed[s];
}
static double acc_pct(const BenchAcc* a, double frac) { /* frame time (ms) that frac of the frames do not exceed */
    unsigned long long want = (unsigned long long)(a->n * frac), seen = 0;
    unsigned i;
    for (i = 0; i < 2048; i++) { seen += a->hist[i]; if (seen >= want) return (i + 1) * 0.1; }
    return 204.8;
}
static double acc_worst_mean(const BenchAcc* a, double frac) { /* mean frame time (ms) of the slowest frac of the frames */
    unsigned long long want = (unsigned long long)(a->n * frac), got = 0;
    double sum = 0;
    int i;
    if (want == 0) want = 1;
    for (i = 2047; i >= 0 && got < want; i--) {
        unsigned long long take = a->hist[i] < want - got ? a->hist[i] : want - got;
        sum += take * (i + 0.5) * 0.1; got += take;
    }
    return got ? sum / got : 0;
}
static void acc_log(const char* tag, int stop, const BenchAcc* a) {
    extern void C2VitaLog(const char* format, ...);
    double avg;
    if (a->n == 0) return;
    avg = a->sum / 1e6 / a->n;
    C2VitaLog("BENCH %s %d frames=%u avg_ms=%.2f fps=%.1f p50_ms=%.1f p99_ms=%.1f p999_ms=%.1f worst1pct_ms=%.1f worst1pct_fps=%.1f max_ms=%.1f over16=%u over33=%u over50=%u\n",
        tag, stop, a->n, avg, 1000.0 / avg, acc_pct(a, 0.5), acc_pct(a, 0.99), acc_pct(a, 0.999), acc_worst_mean(a, 0.01),
        1000.0 / acc_worst_mean(a, 0.01), a->max / 1e6, a->o16, a->o33, a->o50);
}
extern unsigned long long C2VitaBenchGL[12];
extern uint32_t vgl_c2_swap_endscene_us, vgl_c2_swap_queue_us, vgl_c2_swap_gc_us;
void C2VitaGLQueueTotals(unsigned long long pOut[6]);
static uint32_t bench_end0, bench_queue0, bench_gc0;
static unsigned long long bench_glq0[6];
static void C2VitaBenchDisplayBegin(void);
void C2VitaBenchBegin(void) {
    extern int C2VitaSlowLog;
    extern int C2VitaMicro;
    C2VitaSlowLog = getenv("C2_TEST_SLOW") != NULL && getenv("C2_TEST_SLOW")[0] != '0';
    C2VitaMicro = getenv("C2_TEST_MICRO") != NULL ? 6 : 0;
    unsigned r, p;
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_STATS);
    C2VitaGLQueueSync(); /* boundary only; exclude work queued before the benchmark */
    memset(split_total, 0, sizeof(split_total)); memset(count_total, 0, sizeof(count_total));
    memset(bench_samples, 0, sizeof(bench_samples));
    for (r = 0; r < 4; r++) for (p = 0; p < 256; p++) atomic_exchange_explicit(&sample_hist[r][p], 0, memory_order_relaxed);
    for (p = 0; p < 4; p++) { gl_count0[p] = atomic_load_explicit(&gl_count[p], memory_order_relaxed); gl_ns0[p] = atomic_load_explicit(&gl_ns[p], memory_order_relaxed); }
    sample_begin_ns = SDL_GetTicksNS();
    sample_ticks0 = atomic_load_explicit(&sample_ticks, memory_order_relaxed);
    memset(C2VitaBenchGL, 0, sizeof(C2VitaBenchGL));
    bench_end0 = vgl_c2_swap_endscene_us; bench_queue0 = vgl_c2_swap_queue_us; bench_gc0 = vgl_c2_swap_gc_us;
    C2VitaGLQueueTotals(bench_glq0);
    C2VitaMJBenchBegin();
    memset(&bench_total, 0, sizeof(bench_total)); memset(&bench_stop, 0, sizeof(bench_stop));
    memset(bench_ring, 0, sizeof(bench_ring));
    bench_ring_pos = bench_ring_n = 0; bench_ring_sum = 0; bench_window_min = ~0ull; bench_last = 0; bench_skip = 0; C2VitaBenchOn = 1;
    C2VitaBenchDisplayBegin();
}
void C2VitaBenchSkip(unsigned pFrames) { bench_skip = pFrames; } /* frames not counted (the hitch of a teleport) */
void C2VitaBenchStop(int pStop) { if (C2VitaBenchOn) { acc_log("STOP", pStop, &bench_stop); memset(&bench_stop, 0, sizeof(bench_stop)); } }
/* Section breakdown (benchmark): the frame as a sequence of sections. Each call charges the time and the
 * actors walked / models / groups since the previous call to the section that was running. */
static const char* const sect_names[] = { "rest", "w_begin", "w_cars", "w_columns", "w_batch", "w_nontrack", "w_limbs",
    "w_effects", "w_end", "sky", "shadows", "h_tint_dim", "h_damage", "h_headups", "h_instruments", "h_powerups", "h_misc",
    "h_map", "h_stop", "h_pipe", "present", "w_after",
    "l_input", "l_ai", "l_ped", "l_physics", "l_pre", "l_cargfx", "l_net", "l_camera", "l_carmunge", "l_headups", "l_effects", "l_skids", "l_glass", "l_lod" };
#define SECT_N (sizeof(sect_names) / sizeof(sect_names[0]))
static unsigned sect_now, sect_frames;
static Uint64 sect_t, sect_ns[SECT_N], sect_frame_ns[SECT_N], sect_max_ns[SECT_N];
static Uint64 sect_slow_ns[SECT_N], sect_wait_ns[SECT_N];
/* test log: processor time of the threads in a slow frame (a thread that waits or is pushed aside gets none) */
static struct { const char* name; int id; Uint64 last, delta; } watched[8];
void C2VitaWatchThread(const char* name) {
    int i, id = sceKernelGetThreadId();
#ifdef C2_VITA_CALLPROFILE
    { extern void C2VitaCallProfThread(const char* name); C2VitaCallProfThread(name); }
#endif
    for (i = 0; i < 8 && watched[i].id != 0 && strcmp(watched[i].name, name) != 0; i++) {}
    if (i < 8) { watched[i].name = name; watched[i].last = 0; watched[i].id = id; }
}
static Uint64 worker_wall; /* what the drawing thread needed for its jobs of the last frame, waits in them included */
static float frame_times[7];
extern uint32_t vgl_c2_swap_endscene_us, vgl_c2_swap_queue_us, vgl_c2_swap_gc_us;
static void WatchedClocks(void) {
    extern unsigned long long C2VitaMJWorkerBusy(void);
    static Uint64 busy_seen;
    Uint64 busy = C2VitaMJWorkerBusy();
    int i;
    extern uint32_t vgl_c2_gc_us;
    static uint32_t gc_seen, queue_seen, end_seen;
    extern unsigned long long C2VitaMJTimes[4];
    static Uint64 frame_began;
    worker_wall = busy - busy_seen;
    busy_seen = busy;
    for (i = 0; i < 4; i++) {
        frame_times[i] = C2VitaMJTimes[i] > frame_began ? (C2VitaMJTimes[i] - frame_began) / 1e6f : -1.f;
        C2VitaMJTimes[i] = 0;
    }
    frame_began = SDL_GetTicksNS();
    frame_times[4] = (vgl_c2_gc_us - gc_seen) / 1e3f; gc_seen = vgl_c2_gc_us;
    frame_times[5] = (vgl_c2_swap_queue_us - queue_seen) / 1e3f; queue_seen = vgl_c2_swap_queue_us;
    frame_times[6] = (vgl_c2_swap_endscene_us - end_seen) / 1e3f; end_seen = vgl_c2_swap_endscene_us;
    for (i = 0; i < 8 && watched[i].id != 0; i++) {
        SceKernelThreadInfo info;
        Uint64 clocks;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelGetThreadInfo(watched[i].id, &info) < 0) { watched[i].delta = 0; continue; }
        memcpy(&clocks, &info.runClocks, sizeof(clocks));
        watched[i].delta = clocks - watched[i].last;
        watched[i].last = clocks;
    }
}
static Uint64 sect_wait_total, sect_wait_seen;
void C2VitaSlowStep(const char* pName) {
    extern int C2VitaSlowLog;
    extern void C2VitaLog(const char* format, ...);
    static Uint64 last;
    Uint64 now;
    if (!C2VitaSlowLog || !C2VitaBenchOn) return;
    now = SDL_GetTicksNS();
    if (pName != NULL && last && now - last > 5000000ull) C2VitaLog("SLOW STEP %s %.1f ms\n", pName, (now - last) / 1e6);
    last = now;
}
unsigned long long C2VitaNowNS(void) { return SDL_GetTicksNS(); }
void C2VitaSlowText(unsigned long long pNS, const void* pCost) {
    const c2_text_cost* c = pCost;
    extern int C2VitaSlowLog;
    extern void C2VitaLog(const char* format, ...);
    if (C2VitaSlowLog && C2VitaBenchOn && pNS > 1500000ull)
        C2VitaLog("SLOW TEXT %.1f ms glyphs=%u layout=%.2f (materials %u: %.2f, recycled %u, new %u) clean=%.2f join=%.2f draws=%u (same %u): %.2f\n",
            pNS / 1e6, c->glyphs, c->layout_ns / 1e6, c->materials, c->material_ns / 1e6, c->recycled, c->new_slots,
            c->clean_ns / 1e6, c->join_ns / 1e6, c->draws, c->reused, c->draw_ns / 1e6);
}
void C2VitaSectWait(unsigned long long ns) { if (sect_t) { sect_wait_ns[sect_now] += ns; sect_wait_total += ns; } }
static unsigned sect_slow_frames;
static int sect_always = -1; /* C2_TEST_SECT=1: also outside benchmarks, logged every 600 frames */
static unsigned long long sect_cnt[SECT_N][3], sect_base[3];
static unsigned short sect_work[2400]; /* each frame's work in 0.1 ms, present and its wait left out */
extern unsigned C2VitaDisplayImages, C2VitaDisplayMissed;
static unsigned display_images0, display_missed0;
void C2VitaSect(unsigned id) {
    extern void C2VitaLog(const char* format, ...);
    extern int C2VitaSlowLog;
    Uint64 now;
    unsigned long long v[3];
    int i;
    if (sect_always < 0) sect_always = getenv("C2_TEST_SECT") != NULL;
    if ((!C2VitaBenchOn && !sect_always) || id >= SECT_N || C2VitaMJIsWorker()) return;
    now = SDL_GetTicksNS();
    v[0] = C2VitaActorCounts[0]; v[1] = counters[C2VPC_MODELS]; v[2] = counters[C2VPC_GROUPS];
    if (sect_t) {
        if (C2VitaSlowLog) { /* what a section's spike consists of */
            extern unsigned long long C2VitaModelUpdateNS, C2VitaSlow[8];
            extern unsigned C2VitaModelUpdateCount;
            static unsigned long long u0, s0, l0;
            static unsigned c0;
            if (now - sect_t > 12000000ull && sect_now >= 1 && sect_now <= 19)
                C2VitaLog("SLOW SECT %s ms=%.1f actors=%u models=%u groups=%u updates=%u update_ms=%.1f refill_ms=%.1f lookup_ms=%.1f\n",
                    sect_names[sect_now], (now - sect_t) / 1e6, (unsigned)(v[0] - sect_base[0]), (unsigned)(v[1] >= sect_base[1] ? v[1] - sect_base[1] : v[1]),
                    (unsigned)(v[2] >= sect_base[2] ? v[2] - sect_base[2] : v[2]), C2VitaModelUpdateCount - c0, (C2VitaModelUpdateNS - u0) / 1e6,
                    (C2VitaSlow[0] - s0) / 1e6, (C2VitaSlow[3] - l0) / 1e6);
            u0 = C2VitaModelUpdateNS; c0 = C2VitaModelUpdateCount; s0 = C2VitaSlow[0]; l0 = C2VitaSlow[3];
        }
        sect_ns[sect_now] += now - sect_t;
        sect_frame_ns[sect_now] += now - sect_t;
        for (i = 0; i < 3; i++) sect_cnt[sect_now][i] += v[i] >= sect_base[i] ? v[i] - sect_base[i] : v[i];
    }
    for (i = 0; i < 3; i++) sect_base[i] = v[i];
    sect_t = now; sect_now = id;
    if (id == 1) {
        Uint64 work = 0;
        for (i = 0; i < (int)SECT_N; i++) if (i != 20) work += sect_frame_ns[i];
        if (work > 16000000ull) { /* the frames that miss 60 fps, present (20) and its wait left out */
            for (i = 0; i < (int)SECT_N; i++) sect_slow_ns[i] += sect_frame_ns[i];
            sect_slow_frames++;
        }
        if (C2VitaSlowLog && C2VitaBenchOn) WatchedClocks();
        static int all_from = -1, all_to; /* C2_TEST_SLOWFROM=a-b: these frames are logged however fast they are */
        if (all_from < 0) {
            const char* range = getenv("C2_TEST_SLOWFROM");
            all_from = 0;
            if (range != NULL) sscanf(range, "%d-%d", &all_from, &all_to);
        }
        if (C2VitaSlowLog && C2VitaBenchOn && (work > 22000000ull || ((int)sect_frames >= all_from && (int)sect_frames < all_to))) { /* the few worst frames: their dearest sections */
            Uint64 left[SECT_N];
            char line[256];
            int at = 0, k;
            memcpy(left, sect_frame_ns, sizeof(left));
            left[20] = 0;
            line[0] = 0;
            for (k = 0; k < 5; k++) {
                int best = 0;
                for (i = 1; i < (int)SECT_N; i++) if (left[i] > left[best]) best = i;
                at += snprintf(line + at, sizeof(line) - at, " %s=%.1f", sect_names[best], left[best] / 1e6);
                left[best] = 0;
            }
            {
                int n = 0;
                char cpu[160];
                cpu[0] = 0;
                for (i = 0; i < 8 && watched[i].id != 0; i++)
                    n += snprintf(cpu + n, sizeof(cpu) - n, " %s=%.1f", watched[i].name, watched[i].delta / 1e3);
                C2VitaLog("SLOW FRAME %u work=%.1f%s wait=%.1f cpu:%s worker jobs=%.1f; from the frame's start: worker first %.1f, last job %.1f-%.1f, main asked %.1f; freeing %.1f queue %.1f endscene %.1f\n", sect_frames, work / 1e6, line,
                    (sect_wait_total - sect_wait_seen) / 1e6, cpu, worker_wall / 1e6, frame_times[0],
                    frame_times[1], frame_times[2], frame_times[3], frame_times[4], frame_times[5], frame_times[6]);
            }
        }
        if (C2VitaBenchOn) {
            extern void C2VitaDrawProfileFrame(unsigned pFrame);
            C2VitaDrawProfileFrame(sect_frames);
#ifdef C2_VITA_CALLPROFILE
            { extern void C2VitaCallProfFrame(unsigned pFrame); C2VitaCallProfFrame(sect_frames); }
#endif
        }
        if (C2VitaBenchOn && sect_frames < sizeof(sect_work) / sizeof(sect_work[0])) sect_work[sect_frames] = (unsigned short)(work / 100000u);
        sect_wait_seen = sect_wait_total;
        /* a frame is complete: keep each section's slowest frame */
        for (i = 0; i < (int)SECT_N; i++) {
            if (sect_frame_ns[i] > sect_max_ns[i]) sect_max_ns[i] = sect_frame_ns[i];
            sect_frame_ns[i] = 0;
        }
        sect_frames++;
    }
}
static void C2VitaBenchDisplayBegin(void) { display_images0 = C2VitaDisplayImages; display_missed0 = C2VitaDisplayMissed; }
static void sect_log(void) {
    extern void C2VitaLog(const char* format, ...);
    extern int C2VitaSlowLog;
    unsigned i;
    if (!sect_frames) return;
    {
        unsigned images = C2VitaDisplayImages - display_images0, missed = C2VitaDisplayMissed - display_missed0;
        C2VitaLog("BENCH DISPLAY images=%u refreshes without a new image=%u shown fps=%.2f\n", images, missed,
            images ? 59.94 * images / (images + missed) : 0.0);
    }
    if (C2VitaSlowLog) {
        unsigned n = sect_frames < sizeof(sect_work) / sizeof(sect_work[0]) ? sect_frames : sizeof(sect_work) / sizeof(sect_work[0]);
        for (i = 0; i < n; ) {
            char line[400];
            int at = 0;
            unsigned first = i;
            for (line[0] = 0; i < n && i < first + 60; i++) at += snprintf(line + at, sizeof(line) - at, " %u", sect_work[i]);
            C2VitaLog("BENCH WORK %u:%s\n", first, line);
        }
    }
    for (i = 0; i < SECT_N; i++)
        C2VitaLog("BENCH SECT %s ms=%.3f max_ms=%.2f actors=%.1f models=%.1f groups=%.1f\n", sect_names[i], sect_ns[i] / 1e6 / sect_frames,
            sect_max_ns[i] / 1e6, (double)sect_cnt[i][0] / sect_frames, (double)sect_cnt[i][1] / sect_frames, (double)sect_cnt[i][2] / sect_frames);
    {
        char line[1200];
        int at = 0;
        line[0] = 0;
        for (i = 0; i < SECT_N; i++) if (sect_wait_ns[i])
            at += snprintf(line + at, sizeof(line) - at, " %s=%.2f", sect_names[i], sect_wait_ns[i] / 1e6 / sect_frames);
        C2VitaLog("BENCH WAITS for the second core, mean ms:%s\n", line);
        memset(sect_wait_ns, 0, sizeof(sect_wait_ns));
    }
    if (sect_slow_frames) {
        char line[1200];
        int at = 0;
        for (i = 0; i < SECT_N; i++) at += snprintf(line + at, sizeof(line) - at, " %s=%.2f", sect_names[i], sect_slow_ns[i] / 1e6 / sect_slow_frames);
        C2VitaLog("BENCH SLOWFRAMES (work over 16 ms) %u of %u, mean ms:%s\n", sect_slow_frames, sect_frames, line);
    } else C2VitaLog("BENCH SLOWFRAMES none of %u\n", sect_frames);
    {
        extern unsigned long long C2VitaShadowNS[6], C2VitaTrackCheckNS;
        double n = sect_frames;
        C2VitaLog("BENCH TRACKCHECK %.3f ms per frame\n", C2VitaTrackCheckNS / 1e6 / n);
        {
            extern unsigned C2VitaScanStats[4];
            extern unsigned long long C2VitaHelperWaitNS, C2VitaHelperBusyNS;
            C2VitaLog("BENCH AHEAD frames=%u blocks clean ahead=%u checked by main=%u missed=%u helper busy=%.3f waited for=%.3f ms per frame\n",
                C2VitaScanStats[0], C2VitaScanStats[1], C2VitaScanStats[2], C2VitaScanStats[3], C2VitaHelperBusyNS / 1e6 / n, C2VitaHelperWaitNS / 1e6 / n);
        }
        {
            extern unsigned C2CollStats[5];
            C2VitaLog("BENCH COLLISION left out/tested: rays %u/%u edges %u/%u, mistakes %u\n", C2CollStats[0], C2CollStats[1],
                C2CollStats[2], C2CollStats[3], C2CollStats[4]);
            {
                extern unsigned C2CollTimes[8], C2CollShapes, C2CollObjects;
                extern unsigned C2PairStats[4];
                extern unsigned C2PairEdges[2];
                C2VitaLog("BENCH PAIRS all=%u left out=%u same pose=%u mistakes=%u; edges left out/tested: %u/%u\n", C2PairStats[0], C2PairStats[1],
                    C2PairStats[2], C2PairStats[3], C2PairEdges[0], C2PairEdges[1]);
                C2VitaLog("BENCH COLLTIME objects=%u shapes=%u total ms (C2_TEST_COLLTIME): faces=%u marks=%u shape=%u inside=%u points=%u edges=%u\n",
                    C2CollObjects, C2CollShapes, C2CollTimes[0] / 10000, C2CollTimes[1] / 10000, C2CollTimes[3] / 10000,
                    C2CollTimes[4] / 10000, C2CollTimes[5] / 10000, C2CollTimes[6] / 10000);
            }
        }
        C2VitaTrackCheckNS = 0;
        { extern unsigned C2ShadowFacesStat[2]; C2VitaLog("BENCH SHADOW faces searched ahead=%u used=%u\n", C2ShadowFacesStat[0], C2ShadowFacesStat[1]); }
        C2VitaLog("BENCH LOAD frames with less detail=%u in %u stretches\n", load_frames, load_times);
        C2VitaLog("BENCH SHADOWS per frame: count=%.2f prepare=%.3f begin=%.3f model=%.3f draw=%.3f end=%.3f ms\n", C2VitaShadowNS[5] / n,
            C2VitaShadowNS[0] / 1e6 / n, C2VitaShadowNS[1] / 1e6 / n, C2VitaShadowNS[2] / 1e6 / n, C2VitaShadowNS[3] / 1e6 / n, C2VitaShadowNS[4] / 1e6 / n);
        memset(C2VitaShadowNS, 0, sizeof(C2VitaShadowNS));
    }
    memset(sect_slow_ns, 0, sizeof(sect_slow_ns)); sect_slow_frames = 0;
    memset(sect_ns, 0, sizeof(sect_ns)); memset(sect_cnt, 0, sizeof(sect_cnt)); memset(sect_max_ns, 0, sizeof(sect_max_ns)); sect_frames = 0; sect_t = 0;
}
void C2VitaBenchEnd(void) {
    extern void C2VitaLog(const char* format, ...);
    extern int C2VitaSlowLog;
    static const char* const names[] = { "input", "ai", "ped", "physics", "render", "sky", "shadows", "world", "hud", "present", "tint", "damage", "apo", "hud_scene", "hud_geometry", "hud_redraw", "rays" };
    char line[400];
    int at = 0;
    unsigned s;
    if (!C2VitaBenchOn) return;
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_STATS);
    C2VitaGLQueueSync(); /* include the final worker frame before reading execution totals */
    acc_log("TOTAL", 0, &bench_total);
    if (C2VitaSlowLog && bench_total.n) {
        extern unsigned long long C2VitaSlow[8];
        double n = bench_total.n;
        C2VitaLog("BENCH REFILL per frame: refreshes=%.2f vertices=%.0f index_builds=%.2f total_us=%.0f uploads_us=%.0f lookup_us=%.0f\n",
            C2VitaSlow[2] / n, C2VitaSlow[4] / n, C2VitaSlow[5] / n, C2VitaSlow[0] / 1e3 / n, C2VitaSlow[1] / 1e3 / n, C2VitaSlow[3] / 1e3 / n);
    }
    C2VitaMJBenchEnd();
    C2VitaLog("BENCH WINDOW120 min_fps=%.1f\n", bench_window_min == ~0ull ? 0.0 : 120.0 * 1000.0 / (bench_window_min / 1e6));
    for (s = 0; s <= C2VP_RAYS && bench_total.n; s++)
        at += snprintf(line + at, sizeof(line) - at, " %s=%.2f", names[s], bench_total.scope[s] / 1e6 / bench_total.n);
    C2VitaLog("BENCH SCOPES avg ms per frame:%s\n", line);
    sect_log();
    if (C2VitaBenchGL[0]) {
        unsigned long long q[6], f = C2VitaBenchGL[0];
        C2VitaGLQueueTotals(q);
        C2VitaLog("BENCH GL per frame (n=%llu): draws=%.0f variant_draws=%.0f program_switches=%.1f texture_switches=%.1f buffer_kb=%.1f upload_kb=%.1f draw_ms=%.2f buffer_ms=%.2f upload_ms=%.2f vaos=%.2f swap_ms=%.2f endscene_us=%.0f swapqueue_us=%.0f swapgc_us=%.0f\n",
            f, (double)C2VitaBenchGL[1] / f, (double)C2VitaBenchGL[2] / f, (double)C2VitaBenchGL[3] / f, (double)C2VitaBenchGL[4] / f,
            C2VitaBenchGL[5] / 1024.0 / f, C2VitaBenchGL[6] / 1024.0 / f, (double)C2VitaBenchGL[7] / f, (double)C2VitaBenchGL[8] / f,
            (double)C2VitaBenchGL[9] / f, (double)C2VitaBenchGL[10] / f, (double)C2VitaBenchGL[11] / f,
            (double)(vgl_c2_swap_endscene_us - bench_end0) / f, (double)(vgl_c2_swap_queue_us - bench_queue0) / f, (double)(vgl_c2_swap_gc_us - bench_gc0) / f);
        C2VitaLog("BENCH GLQ per frame: queued=%.0f syncs=%.1f sync_wait_us=%.0f space_wait_us=%.0f frame_wait_us=%.0f worker_busy_us=%.0f\n",
            (double)(q[0] - bench_glq0[0]) / f, (double)(q[1] - bench_glq0[1]) / f, (double)(q[2] - bench_glq0[2]) / f,
            (double)(q[3] - bench_glq0[3]) / f, (double)(q[4] - bench_glq0[4]) / f, (double)(q[5] - bench_glq0[5]) / f);
    }
    if (C2_VITA_SPLIT_ACTIVE && bench_total.n) {
        static const char* const cn[] = { "models", "groups", "geometry_misses", "actors", "culled", "fast_texture", "stored_groups", "dynamic_refills", "transparent_groups", "refill_vertices", "refill_bytes", "refill_passes", "UpdateModel_misses", "static_hits", "dynamic_groups", "timer_reads", "transparent_cache_hits", "transparent_blend", "transparent_table", "transparent_texture", "transparent_rgba4444", "transparent_rgba8888", "transparent_opacity", "empty_subtrees", "mj_order_hits", "mj_order_builds", "mj_light_copies", "mj_state_samples" };
        _Static_assert(sizeof(cn)/sizeof(cn[0]) == C2VPC_COUNT, "counter names");
        unsigned r, p;
        double f = bench_total.n;
        char out[4096];
        for (r = 0; r < 2; r++) {
            Uint64 sum = 0, parent = bench_total.scope[r ? C2VP_HUD : C2VP_WORLD];
            int n = 0;
            /* Residual includes unlabelled work and the tiny scope/transition timer boundary discrepancy. */
            for (p = 1; p < SP_COUNT; p++) sum += split_total[r][p];
            for (p = 1; p < SP_COUNT; p++) n += snprintf(out+n, sizeof(out)-n, " %s_%s=%.3f", r ? "hud" : "world", split_names[p], split_total[r][p]/1000.0/f);
            C2VitaLog("BENCH SPLIT avg us per frame:%s %s_other=%.3f sum=%.3f parent=%.3f residual_negative=%d\n", out, r ? "hud" : "world", ((double)parent-(double)sum)/1000.0/f, parent/1000.0/f, parent/1000.0/f, sum > parent);
            sample_print("BENCH SAMPLE", r ? "hud" : "world", bench_samples[r+1]);
        }
        at = 0;
        for (p = 0; p < C2VPC_COUNT; p++) at += snprintf(out+at, sizeof(out)-at, " %s=%.3f", cn[p], count_total[p]/f);
        C2VitaLog("BENCH COUNTS per frame:%s\n", out);
        for (p = 0; p < 4; p++) {
            /* Executed GL commands span all benchmark swaps, including teleport skips,
             * matching BENCH GL. They are not main-thread self time in queue mode. */
            double gf = C2VitaBenchGL[0] ? (double)C2VitaBenchGL[0] : f;
            C2VitaLog("BENCH COUNTS per frame: gl_%s=%.3f execution_n=%.0f includes_skipped=1\n", split_names[SP_GL_DRAW+p]+3, (atomic_load_explicit(&gl_count[p], memory_order_relaxed)-gl_count0[p])/gf, gf);
            if (C2_VITA_SPLIT_GL) C2VitaLog("BENCH SPLITGL execution avg us per frame: %s=%.3f n=%.0f includes_skipped=1\n", split_names[SP_GL_DRAW+p], (atomic_load_explicit(&gl_ns[p], memory_order_relaxed)-gl_ns0[p])/1000.0/gf, gf);
        }
        {
            unsigned long long all[256] = {0};
            for (r = 0; r < 3; r++) for (p = 0; p < 256; p++) all[p] += bench_samples[r][p];
            sample_print("BENCH SAMPLE", "all", all);
            if (C2VitaModelJobsEnabled) sample_print("BENCH SAMPLE", "worker", bench_samples[3]);
            C2VitaLog("BENCH SAMPLE rate requested_hz=10000 observed_hz=%.0f (scheduler may reduce rate)\n", (atomic_load_explicit(&sample_ticks, memory_order_relaxed)-sample_ticks0)*1e9/(double)(SDL_GetTicksNS()-sample_begin_ns));
        }
    }
    C2VitaBenchOn = 0;
}
static void bench_frame(void) {
    Uint64 now = SDL_GetTicksNS(), dt;
    unsigned samples[4][256], r, p;
    if (C2_VITA_SPLIT_ACTIVE) for (r = 0; r < 4; r++) for (p = 0; p < 256; p++) {
        samples[r][p] = atomic_exchange_explicit(&sample_hist[r][p], 0, memory_order_relaxed);
        if (r < 3) window_samples[p] += samples[r][p];
    }
    if (!C2VitaBenchOn) return;
    if (bench_last && bench_skip == 0) {
        if (C2_VITA_SPLIT_ACTIVE) {
            for (r = 0; r < 2; r++) for (p = 0; p < SP_COUNT; p++) split_total[r][p] += split_frame[r][p];
            for (p = 0; p < C2VPC_COUNT; p++) count_total[p] += counters[p];
            for (r = 0; r < 4; r++) for (p = 0; p < 256; p++) bench_samples[r][p] += samples[r][p];
        }
        dt = now - bench_last;
        acc_add(&bench_total, dt); acc_add(&bench_stop, dt);
        bench_ring_sum += dt - bench_ring[bench_ring_pos]; bench_ring[bench_ring_pos] = dt;
        bench_ring_pos = (bench_ring_pos + 1) % 120;
        if (bench_ring_n < 120) bench_ring_n++;
        if (bench_ring_n == 120 && bench_ring_sum > 0 && bench_ring_sum < bench_window_min) bench_window_min = bench_ring_sum;
    } else if (bench_skip) {
        bench_skip--;
    }
    bench_last = now;
}
int C2VitaSlowLog; /* C2_TEST_SLOW=1 */
int C2VitaMicro; /* groups still to be measured step by step (modelrender.c) */
int C2VitaTrace = -1; /* C2_TEST_TRACE=1: a flushed log line per frame and around risky steps (finding hard freezes) */
void C2VitaTraceLine(const char* what, int value) {
    extern void C2VitaLog(const char* format, ...);
    extern void C2VitaLogFlush(void);
    if (C2VitaTrace < 0) C2VitaTrace = getenv("C2_TEST_TRACE") != NULL;
    if (!C2VitaTrace) return;
    C2VitaLog("TRACE %s %d frame=%u\n", what, value, frame);
    C2VitaLogFlush();
}
void C2VitaPerfFinish(void) {
    C2VitaTraceLine("frame", 0);
    C2VitaMJFrame();
    Uint64 total = SDL_GetTicksNS() - frame_start;
    SDL_SetAtomicInt(&watchdog_armed, 0);
    bench_frame();
    { extern void C2BenchAdvanceClock(void); C2BenchAdvanceClock(); }
    extern void C2VitaLog(const char* format, ...);
    if ((frame + 1) % 600 == 0) sampler_log();
    if (sect_always > 0 && !C2VitaBenchOn && (frame + 1) % 600 == 0) sect_log();
    if (++frame <= 30 || frame % 600 == 0)
        C2VitaLog("VITA CPU frame=%u total_us=%llu input_us=%llu ai_us=%llu ped_us=%llu physics_us=%llu render_us=%llu sky_us=%llu shadows_us=%llu world_us=%llu hud_us=%llu present_us=%llu tint_us=%llu damage_us=%llu apo_us=%llu hud_scene_us=%llu hud_geometry_us=%llu hud_redraw_us=%llu\n",
            frame, (unsigned long long)(total/1000), (unsigned long long)(elapsed[C2VP_INPUT]/1000),
            (unsigned long long)(elapsed[C2VP_AI]/1000), (unsigned long long)(elapsed[C2VP_PED]/1000),
            (unsigned long long)(elapsed[C2VP_PHYSICS]/1000), (unsigned long long)(elapsed[C2VP_RENDER]/1000),
            (unsigned long long)(elapsed[C2VP_SKY]/1000), (unsigned long long)(elapsed[C2VP_SHADOWS]/1000),
            (unsigned long long)(elapsed[C2VP_WORLD]/1000), (unsigned long long)(elapsed[C2VP_HUD]/1000),
            (unsigned long long)(elapsed[C2VP_PRESENT]/1000), (unsigned long long)(elapsed[C2VP_TINT]/1000),
            (unsigned long long)(elapsed[C2VP_DAMAGE]/1000), (unsigned long long)(elapsed[C2VP_APO]/1000),
            (unsigned long long)(elapsed[C2VP_HUD_SCENE]/1000),
            (unsigned long long)(elapsed[C2VP_HUD_GEOMETRY]/1000), (unsigned long long)(elapsed[C2VP_HUD_REDRAW]/1000));
    extern unsigned long long C2VitaGeometryBytesCompared;
    extern unsigned long long C2VitaGeometryStaticTrusted, C2VitaGeometryStampMisses;
    static unsigned long long trusted_last;
    unsigned long long trusted = C2VitaGeometryStaticTrusted - trusted_last;
    static unsigned long long compared_last;
    unsigned long long compared = C2VitaGeometryBytesCompared - compared_last;
    compared_last = C2VitaGeometryBytesCompared;
    trusted_last = C2VitaGeometryStaticTrusted;
    if (C2VitaPerfDetail)
        C2VitaLog("VITA DRAW frame=%u compared_kb=%llu trusted=%llu stamp_misses_total=%llu models=%u groups=%u cache_misses=%u lookup_us=%llu stored_render_us=%llu updatemodel_us=%llu statecopy_us=%llu props_us=%llu ubo_us=%llu draw_us=%llu actors_us=%llu dbmodel_us=%llu overlay_us=%llu\n",
            frame, compared / 1024, trusted, C2VitaGeometryStampMisses, (unsigned)counters[C2VPC_MODELS], (unsigned)counters[C2VPC_GROUPS], (unsigned)counters[C2VPC_CACHE_MISSES],
            (unsigned long long)(elapsed[C2VP_G_LOOKUP]/1000), (unsigned long long)(elapsed[C2VP_G_RENDER]/1000),
            (unsigned long long)(elapsed[C2VP_G_UPDATEMODEL]/1000), (unsigned long long)(elapsed[C2VP_G_STATECOPY]/1000),
            (unsigned long long)(elapsed[C2VP_G_PROPS]/1000), (unsigned long long)(elapsed[C2VP_G_UBO]/1000),
            (unsigned long long)(elapsed[C2VP_G_DRAW]/1000), (unsigned long long)(elapsed[C2VP_G_ACTORS]/1000),
            (unsigned long long)(elapsed[C2VP_G_MODEL]/1000), (unsigned long long)(elapsed[C2VP_G_OVERLAY]/1000));
}
unsigned C2VitaPerfActiveMask(void) {
    (void)segment_pad[0]; /* keeps it */
    return (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) && C2VitaMJIsWorker() ? C2VitaMJWorkerScopes() : watchdog_mask;
}

#ifdef __vita__
/* vita-elf-create needs room for its SCE data between segment 0 and segment 1; when the code segment ends just
   below the alignment boundary the link fails ("Cannot allocate ... segment 1 overlaps"). This pad moves the end.
   Remove or resize it if that error comes back. */
__attribute__((used)) const char C2VitaLinkPad[14336] = { 1 };
#endif
