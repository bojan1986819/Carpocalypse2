#ifdef __vita__
#include "vita_helper.h"
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <SDL3/SDL.h>
#include <stdatomic.h>

#define HELPER_JOBS 4
extern void C2VitaLog(const char* format, ...);
unsigned long long C2VitaHelperWaitNS, C2VitaHelperBusyNS;
static SceUID work = -1;
static struct {
    void (*fn)(void);
    SceUID done;
    Uint64 given, begun, ended; /* test log */
    int number; /* main thread: the job given out and not waited for yet, 0 none */
} slots[HELPER_JOBS];
static int issued; /* main thread */
static SceUID helper_thread_id = -1;
static int state; /* 0 not tried, 1 running, -1 not available */

static int HelperMain(SceSize pArgs, void* pArg) {
    unsigned next = 0;
    (void)pArgs; (void)pArg;
    helper_thread_id = sceKernelGetThreadId();
    { extern void C2VitaWatchThread(const char*); C2VitaWatchThread("helper"); }
    for (;;) {
        Uint64 start;
        if (sceKernelWaitSema(work, 1, NULL) < 0) return 0;
        atomic_thread_fence(memory_order_acquire);
        start = SDL_GetTicksNS();
        slots[next].begun = start;
        slots[next].fn();
        slots[next].ended = SDL_GetTicksNS();
        C2VitaHelperBusyNS += slots[next].ended - start;
        atomic_thread_fence(memory_order_release);
        sceKernelSignalSema(slots[next].done, 1);
        next = (next + 1) % HELPER_JOBS;
    }
}
int C2VitaHelperIsWorker(void) { return sceKernelGetThreadId() == helper_thread_id; }
static int Start(void) {
    SceUID thread;
    int i;
    work = sceKernelCreateSema("C2 helper work", 0, 0, HELPER_JOBS, NULL);
    if (work < 0) return -1;
    for (i = 0; i < HELPER_JOBS; i++) {
        slots[i].done = sceKernelCreateSema("C2 helper done", 0, 0, 1, NULL);
        if (slots[i].done < 0) return -1;
    }
    /* Ahead of the music decoder on the same core: with equal priority a job waited for a whole decoded piece
     * (up to 5 ms). The jobs are short, and the music has 0.7 seconds queued. */
    thread = sceKernelCreateThread("C2 helper", HelperMain, sceKernelGetThreadCurrentPriority() - 8, 0x10000, 0, 0x40000, NULL);
    if (thread < 0 || sceKernelStartThread(thread, 0, NULL) < 0) {
        C2VitaLog("VITA HELPER not available (0x%x)\n", thread);
        return -1;
    }
    C2VitaLog("VITA HELPER on the third core\n");
    return 1;
}
/* Called by a thread that decodes, reads files or logs: below the game's threads. With equal priority it kept any
 * core it had got while one of them waited, and that one went on only when a whole piece was done (up to 5 ms). */
void C2VitaBackgroundThread(void) {
    sceKernelChangeThreadPriority(sceKernelGetThreadId(), sceKernelGetThreadCurrentPriority() + 16);
}
/* SDL's mixer runs above every other thread and on any core: with the many sounds of a crash it took the main or the
 * drawing thread's core for up to 9 ms in one frame. It stays on the third core, just below the helper's short jobs. */
void C2VitaAudioThread(void) {
    extern void C2VitaWatchThread(const char* name);
    int id = sceKernelGetThreadId(), before = sceKernelGetThreadCurrentPriority();
    int core = sceKernelChangeThreadCpuAffinityMask(id, 0x40000);
    int priority = sceKernelChangeThreadPriority(id, 156);
    C2VitaWatchThread("audio");
    C2VitaLog("VITA AUDIO mixer thread: priority %d -> 156 (0x%x), third core (0x%x)\n", before, priority, core);
}
int C2VitaHelperRun(void (*pFn)(void)) {
    int slot = issued % HELPER_JOBS;
    if (state == 0) state = Start();
    if (state < 0 || slots[slot].number != 0) return 0;
    slots[slot].fn = pFn;
    slots[slot].given = SDL_GetTicksNS();
    slots[slot].number = ++issued;
    atomic_thread_fence(memory_order_release);
    sceKernelSignalSema(work, 1);
    return slots[slot].number;
}
void C2VitaHelperWait(int pJob) {
    Uint64 start;
    int slot = (pJob - 1) % HELPER_JOBS;
    if (pJob <= 0 || slots[slot].number != pJob) return;
    start = SDL_GetTicksNS();
    sceKernelWaitSema(slots[slot].done, 1, NULL);
    atomic_thread_fence(memory_order_acquire);
    C2VitaHelperWaitNS += SDL_GetTicksNS() - start;
    {
        extern int C2VitaSlowLog;
        static int logged;
        if (C2VitaSlowLog && SDL_GetTicksNS() - start > 1500000ull && logged++ < 200)
            C2VitaLog("SLOW HELPER job=%p wait=%.1f ms: begun %.1f after it was given, ran %.1f, asked for after %.1f\n",
                (void*)slots[slot].fn, (SDL_GetTicksNS() - start) / 1e6, (slots[slot].begun - slots[slot].given) / 1e6,
                (slots[slot].ended - slots[slot].begun) / 1e6, (start - slots[slot].given) / 1e6);
    }
    slots[slot].number = 0;
}
void C2VitaHelperWaitAll(void) {
    int i;
    for (i = 0; i < HELPER_JOBS; i++) {
        if (slots[i].number != 0) C2VitaHelperWait(slots[i].number);
    }
}
#endif
