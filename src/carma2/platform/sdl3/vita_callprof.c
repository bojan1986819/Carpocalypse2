/* Measuring build only (C2_VITA_CALLPROFILE with -finstrument-functions, vita-prof.sh): the time of every function
 * during chosen benchmark frames. C2_TEST_CALLPROF=340-342,445-445 lists the frames; each range is logged by itself,
 * for the main and the drawing thread. Addresses are turned into names by callprof.py. */
#ifdef C2_VITA_CALLPROFILE
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NOHOOK __attribute__((no_instrument_function))
#define SLOTS 4096
#define DEPTH 200
typedef struct { void* fn; uint32_t calls, incl, excl; } slot;
typedef struct {
    uintptr_t tls;
    unsigned generation;
    int depth, lost;
    struct { slot* s; uint32_t start, child; } stack[DEPTH];
    slot slots[SLOTS];
    uint32_t calls;
} thread_prof;
static thread_prof profs[2]; /* 0 main, 1 the drawing thread */
static volatile int on;
static volatile unsigned generation;
static unsigned ranges[8][2];
static int nranges = -1;

static inline NOHOOK uintptr_t tls(void) {
    uintptr_t p;
    __asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(p));
    return p;
}
void NOHOOK C2VitaCallProfThread(const char* name) {
    if (strcmp(name, "main") == 0) profs[0].tls = tls();
    if (strcmp(name, "worker") == 0) profs[1].tls = tls();
}
static inline NOHOOK thread_prof* current(void) {
    uintptr_t t = tls();
    return t == profs[0].tls ? &profs[0] : t == profs[1].tls ? &profs[1] : NULL;
}
void NOHOOK __cyg_profile_func_enter(void* fn, void* site) {
    thread_prof* p;
    unsigned h;
    (void)site;
    if (!on || (p = current()) == NULL) return;
    if (p->generation != generation) {
        p->generation = generation;
        p->depth = p->lost = 0;
        p->calls = 0;
        memset(p->slots, 0, sizeof(p->slots));
    }
    if (p->depth >= DEPTH) { p->lost++; return; }
    h = ((uintptr_t)fn >> 1) * 2654435761u >> 20;
    while (p->slots[h].fn != fn && p->slots[h].fn != NULL) h = (h + 1) & (SLOTS - 1);
    p->slots[h].fn = fn;
    p->slots[h].calls++;
    p->calls++;
    p->stack[p->depth].s = &p->slots[h];
    p->stack[p->depth].child = 0;
    p->stack[p->depth++].start = sceKernelGetProcessTimeLow();
}
void NOHOOK __cyg_profile_func_exit(void* fn, void* site) {
    thread_prof* p;
    uint32_t now, spent;
    int d;
    (void)site;
    if (!on || (p = current()) == NULL || p->generation != generation) return;
    now = sceKernelGetProcessTimeLow();
    if (p->lost) { p->lost--; return; }
    for (d = p->depth - 1; d >= 0 && p->stack[d].s->fn != fn; d--) {}
    if (d < 0) return; /* entered before the measurement began */
    p->depth = d;
    spent = now - p->stack[d].start;
    p->stack[d].s->incl += spent;
    p->stack[d].s->excl += spent - p->stack[d].child;
    if (d > 0) p->stack[d - 1].child += spent;
}
static NOHOOK void dump(unsigned from, unsigned to) {
    extern void C2VitaLog(const char* format, ...);
    int t, k, n;
    for (t = 0; t < 2; t++) {
        if (profs[t].generation != generation) continue;
        C2VitaLog("CALLPROF frames=%u-%u thread=%d calls=%u anchor=%p\n", from, to, t, profs[t].calls, (void*)C2VitaCallProfThread);
        for (k = 0; k < 2; k++) {
            for (n = 0; n < 90; n++) {
                int i, best = -1;
                uint32_t most = 9;
                for (i = 0; i < SLOTS; i++) {
                    slot* s = &profs[t].slots[i];
                    uint32_t v = k == 0 ? s->excl : s->incl;
                    if (s->fn != NULL && v > most) { best = i; most = v; }
                }
                if (best < 0) break;
                C2VitaLog("CP%d%c %p %u %u %u\n", t, k == 0 ? 'x' : 'i', profs[t].slots[best].fn, profs[t].slots[best].calls,
                    profs[t].slots[best].incl, profs[t].slots[best].excl);
                if (k == 0) profs[t].slots[best].excl = 0; else profs[t].slots[best].incl = 0;
            }
        }
    }
}
/* main thread: benchmark frame pFrame has ended */
void NOHOOK C2VitaCallProfFrame(unsigned pFrame) {
    int i;
    if (nranges < 0) {
        const char* s = getenv("C2_TEST_CALLPROF");
        for (nranges = 0; s != NULL && nranges < 8 && sscanf(s, "%u-%u", &ranges[nranges][0], &ranges[nranges][1]) == 2; ) {
            nranges++;
            s = strchr(s, ',');
            if (s != NULL) s++;
        }
    }
    for (i = 0; i < nranges; i++) {
        if (on && pFrame == ranges[i][1]) {
            on = 0;
            sceKernelDelayThread(3000); /* the other thread leaves its hook */
            dump(ranges[i][0], ranges[i][1]);
        }
    }
    for (i = 0; i < nranges; i++) {
        if (!on && pFrame + 1 == ranges[i][0]) {
            generation++;
            on = 1;
        }
    }
}
#endif
