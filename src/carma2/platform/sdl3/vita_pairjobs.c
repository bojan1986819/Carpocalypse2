#ifdef __vita__
#include "vita_pairjobs.h"
#include <psp2/kernel/threadmgr.h>
#include <stdint.h>
#include <stdlib.h>

/* The test of two objects (FUN_00425ca0) only reads them, except for what it notes down when they touch. The other
 * core runs it with records of its own (C2PairProbe) and stops at the first thing it would have to note down. The main
 * thread uses nothing but the answer "they do not touch"; in every other case it makes the test itself, at the same
 * place as always. Nothing else can come out of it than without this thread.
 * The objects stay as they are between C2VitaPairBegin and C2VitaPairEnd. */
#define PAIRS 64
enum { PAIR_TAKEN, PAIR_WAITING, PAIR_RUNNING, PAIR_CLEAR, PAIR_UNKNOWN };
extern void C2VitaLog(const char* format, ...);
extern unsigned long long C2VitaGLTicksNS(void);
extern void C2PairProbeInit(void);
extern int C2PairProbe(struct tPhysics_object* pObject1, struct tPhysics_object* pObject2);

int C2VitaPairJobs = -1;
static struct { struct tPhysics_object *a, *b; int state; } pairs[PAIRS];
static int count, next_look;   /* main thread writes count */
static int running;            /* a physics step is in its collisions */
static uint32_t main_fpscr;
static SceUID work = -1;
static unsigned stat_ticks, stat_pairs, stat_clear, stat_unknown, stat_own, stat_waits, stat_wrong;
static unsigned long long stat_wait_ns, stat_wait_max;

static int PairMain(SceSize pArgs, void* pArg) {
    (void)pArgs; (void)pArg;
    { extern void C2VitaWatchThread(const char*); C2VitaWatchThread("pairs"); }
    for (;;) {
        if (sceKernelWaitSema(work, 1, NULL) < 0) return 0;
        /* the same rounding and denormals as the main thread */
        __asm__ volatile("vmsr fpscr, %0" : : "r"(main_fpscr) : "cc");
        while (__atomic_load_n(&running, __ATOMIC_ACQUIRE)) {
            int n = __atomic_load_n(&count, __ATOMIC_ACQUIRE), i;
            for (i = 0; i < n; i++) {
                int waiting = PAIR_WAITING;
                if (__atomic_load_n(&pairs[i].state, __ATOMIC_RELAXED) == PAIR_WAITING
                        && __atomic_compare_exchange_n(&pairs[i].state, &waiting, PAIR_RUNNING, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
                    int touch = C2PairProbe(pairs[i].a, pairs[i].b);
                    __atomic_store_n(&pairs[i].state, touch ? PAIR_UNKNOWN : PAIR_CLEAR, __ATOMIC_RELEASE);
                }
            }
            __asm__ volatile("yield");
        }
    }
}

static int Start(void) {
    const char* value = getenv("C2_TEST_PAIRJOBS");
    SceUID thread;
    if (value == NULL || atoi(value) <= 0) return 0;
    C2PairProbeInit();
    work = sceKernelCreateSema("C2 pairs work", 0, 0, 1, NULL);
    /* below the sound mixer (156) and the helper's short jobs on the same core, above the music decoder */
    thread = work < 0 ? work : sceKernelCreateThread("C2 pairs", PairMain, 158, 0x10000, 0, 0x40000, NULL);
    if (thread < 0 || sceKernelStartThread(thread, 0, NULL) < 0) {
        C2VitaLog("VITA PAIRS thread not available (0x%x)\n", thread);
        return 0;
    }
    C2VitaLog("VITA PAIRS on the third core, mode %d\n", atoi(value));
    return atoi(value);
}

void C2VitaPairTick(int pRunning) {
    if (C2VitaPairJobs < 0) C2VitaPairJobs = Start();
    if (!C2VitaPairJobs) return;
    if (pRunning) {
        __asm__ volatile("vmrs %0, fpscr" : "=r"(main_fpscr));
        main_fpscr &= 0x07ffffffu; /* without the flags of the last comparison */
        __atomic_store_n(&running, 1, __ATOMIC_RELEASE);
        sceKernelSignalSema(work, 1);
        return;
    }
    C2VitaPairEnd();
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
    if (++stat_ticks % 200 == 0) {
        C2VitaLog("PAIRJOBS ticks=%u pairs=%u clear=%u unknown=%u not yet begun=%u waits=%u of %.1f us (max %.0f us) wrong=%u\n", stat_ticks,
            stat_pairs, stat_clear, stat_unknown, stat_own, stat_waits, stat_waits ? stat_wait_ns / 1e3 / stat_waits : 0.,
            stat_wait_max / 1e3, stat_wrong);
    }
}

void C2VitaPairBegin(void) {
    next_look = 0;
}
void C2VitaPairAdd(struct tPhysics_object* pObject1, struct tPhysics_object* pObject2) {
    if (count >= PAIRS) return;
    pairs[count].a = pObject1;
    pairs[count].b = pObject2;
    __atomic_store_n(&pairs[count].state, PAIR_WAITING, __ATOMIC_RELEASE);
    __atomic_store_n(&count, count + 1, __ATOMIC_RELEASE);
}
/* The state of a pair that nobody else touches any more: taken back when it had not been begun, else waited for. */
static int Settle(int i) {
    int state = PAIR_WAITING;
    if (__atomic_compare_exchange_n(&pairs[i].state, &state, PAIR_TAKEN, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE)) {
        stat_own++;
        return PAIR_TAKEN;
    }
    if (state == PAIR_RUNNING) {
        unsigned long long start = C2VitaGLTicksNS(), ns;
        while ((state = __atomic_load_n(&pairs[i].state, __ATOMIC_ACQUIRE)) == PAIR_RUNNING) {
            __asm__ volatile("yield");
        }
        ns = C2VitaGLTicksNS() - start;
        stat_waits++;
        stat_wait_ns += ns;
        if (ns > stat_wait_max) stat_wait_max = ns;
    }
    return state;
}
int C2VitaPairIsClear(struct tPhysics_object* pObject2) {
    int i, state;
    for (i = next_look; i < count && pairs[i].b != pObject2; i++) {
    }
    if (i >= count) return 0;
    next_look = i + 1;
    state = Settle(i);
    stat_pairs++;
    if (state == PAIR_CLEAR) stat_clear++;
    else if (state == PAIR_UNKNOWN) stat_unknown++;
    return state == PAIR_CLEAR;
}
void C2VitaPairEnd(void) {
    int i;
    for (i = next_look; i < count; i++) Settle(i);
    __atomic_store_n(&count, 0, __ATOMIC_RELEASE);
    next_look = 0;
}
void C2VitaPairWrong(void) { stat_wrong++; }
#endif
