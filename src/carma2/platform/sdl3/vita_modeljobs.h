#ifndef C2_VITA_MODELJOBS_H
#define C2_VITA_MODELJOBS_H

/* Main-thread API except IsWorker, Check, Mismatch and AssertOwner.
 * Geometry cache, GL shadows, transparent capture, resource lists, allocator
 * diagnostics and BrScratch belong to the worker during a published stretch.
 * Main may touch them only after a barrier; ownership stays main until Submit.
 * A worker-side barrier validates ownership and never waits on its own FIFO.
 * Mode 3 retains ownership through present, including next-frame simulation.
 * Mode 4 closes submissions at world end; the first protected main access joins.
 * Modes 0/1/2/3 retain their original scheduling and mutation barriers.
 * Scene/cache/overlay closures own their snapshots; geometry, stored material,
 * texture/palette and resource references require the existing mutation/free
 * barriers. A raw source-pixel writer must barrier BEFORE writing when lazy
 * palette conversion can still reference it. Glyph pools release after present.
 * No queued job borrows traversal actors, caller strings or per-frame scratch. */
enum { C2MJ_PREPARED, C2MJ_CALLBACK, C2MJ_MUTATION, C2MJ_INELIGIBLE };
/* API/scope hits, not handoffs: nested calls while main owns GL are cheap. */
enum {
    C2MJ_CB_CUSTOM, C2MJ_CB_BOUNDS, C2MJ_LIMBS, C2MJ_LOLLIPOPS,
    C2MJ_SMOKE, C2MJ_SPARKS, C2MJ_RAYS, C2MJ_BATCH_EDIT,
    C2MJ_MODEL_UPDATE, C2MJ_MATERIAL_UPDATE, C2MJ_MAP_UPDATE, C2MJ_TABLE_UPDATE,
    C2MJ_FREE, C2MJ_PIXELMAP, C2MJ_SCRATCH, C2MJ_OTHER,
    C2MJ_FRAME_START, C2MJ_SCENE_SETUP, C2MJ_OVERLAY, C2MJ_PRESENT,
    C2MJ_TRANSITION, C2MJ_STATS, C2MJ_GLYPH_REUSE, C2MJ_TEXT, C2MJ_SHOTS,
    C2MJ_HUD_SCENE_BEGIN, C2MJ_OVERLAY_UPLOAD, C2MJ_TINT_SCENE_BEGIN, C2MJ_SITE_COUNT
};
enum { C2MJ_PHASE_IDLE, C2MJ_PHASE_INSTALL, C2MJ_PHASE_LOOKUP, C2MJ_PHASE_REFILL,
    C2MJ_PHASE_DRAW, C2MJ_PHASE_TRANSPARENT, C2MJ_PHASE_FINISH, C2MJ_PHASE_PRESENT,
    C2MJ_PHASE_COUNT };
#ifdef __vita__
#include <stddef.h>
#include <stdatomic.h>
/* Only inspect GLWorker in code already holding GL/cache ownership. This avoids
 * TLS lookups per group/counter. Traversal and CPU overlays must use IsWorker.
 * Give publishes it with head; Take changes it only after acquiring completion. */
extern int C2VitaMJGLWorker;
extern _Atomic unsigned char C2VitaMJWorkerPhase;
static inline void C2VitaMJPhaseSet(unsigned char phase) {
    if (C2VitaMJGLWorker) atomic_store_explicit(&C2VitaMJWorkerPhase, phase, memory_order_relaxed);
}
extern int C2VitaModelJobsEnabled; /* configured once, before creating the worker */
/* Changed only before publication / after completion. No TLS or atomic access
 * on the synchronous path, including modes 1/2 between world scenes. */
extern int C2VitaMJHooks;
extern int C2VitaMJDeferredChecks; /* check-mode adapter assertions, no TLS when off */
void C2VitaMJConfigure(void);
extern int C2VitaDeferHUD;
/* Which thread this is, asked thousands of times a frame: the CPU's thread register instead of SDL_GetTLS. */
extern unsigned C2VitaMJThreads[2]; /* worker, main */
static inline unsigned C2VitaThreadRegister(void) {
    unsigned id;
    __asm__("mrc p15, 0, %0, c13, c0, 3" : "=r"(id));
    return id;
}
static inline int C2VitaMJWorkerThread(void) { return C2VitaThreadRegister() == C2VitaMJThreads[0]; }
static inline int C2VitaMJIsWorker(void) {
    return C2VitaMJHooks && C2VitaMJWorkerThread();
}
void C2VitaMJWorld(int enabled);
int C2VitaMJWorldRequested(void);
int C2VitaMJMainActive(void);
static inline int C2VitaMJActive(void) {
    return C2VitaMJHooks && C2VitaMJMainActive();
}
int C2VitaMJMainCanSubmit(void);
static inline int C2VitaMJCanSubmit(void) {
    return C2VitaMJHooks && C2VitaMJMainCanSubmit();
}
int C2VitaMJBegin(void (*handoff)(int), void (*finish)(void));
int C2VitaMJSubmit(void (*execute)(const void*), const void* data, size_t size);
/* Reserve/commit is producer-only, single outstanding reservation. A failed
 * reserve publishes nothing. Do not submit, barrier, or dispatch callbacks between reserve/commit.
 * Closure payloads are copied; pointed-to memory must remain immutable until
 * completion (or be owned and freed by the closure). No borrowed stack pointers. */
void* C2VitaMJReserve(void (*execute)(const void*), size_t size);
void C2VitaMJCommit(void);
int C2VitaMJPipeline(void);
int C2VitaMJClosure(void (*execute)(const void*), const void* data, size_t size);
int C2VitaMJPresent(void (*execute)(const void*), const void* data, size_t size);
/* Mode 4, after the world is closed and while the worker still owns it: more work behind it (vita_hudjob.c). The
 * function runs with the real renderer and everything the worker owns; it must not wait for the main thread. */
int C2VitaMJTailReady(void);
int C2VitaMJTail(void (*fn)(void), int present);
void* C2VitaMJLastCaller(void);
void C2VitaMJPipeWait(void);
void C2VitaMJSceneOpen(void);
/* Mode 4: join a closed world before touching next-scene state. */
void C2VitaMJDeferredTake(unsigned site);
void C2VitaMJDepthOffsetChange(void);
/* Producer-only, closed mode-4 world. Applied by Take, never a worker job. */
int C2VitaMJDeferMaterial(void* material, unsigned short flags, int safe,
    void (*apply)(void*, unsigned short));
/* Producer scope for the copied, single-group smoke prepared model. */
extern int C2VitaMJSmokeActive;
void C2VitaMJSmokeBegin(int opacity);
void C2VitaMJSmokeEnd(void);
void C2VitaMJFrameStart(void);
unsigned C2VitaMJWorkerScopes(void);
/* Frame clock for code holding GL/cache ownership; no thread lookup. */
unsigned long long C2VitaMJClock(void);
void C2VitaMJHUD(void);
void C2VitaMJEnd(void);
void C2VitaMJBarrier(void);
void C2VitaMJBarrierSite(unsigned site);
void C2VitaMJEnterSite(unsigned reason, unsigned site);
void C2VitaMJLazyEnterSite(unsigned reason, unsigned site);
void C2VitaMJAssertOwner(void);
void C2VitaMJEnter(unsigned reason);
int C2VitaMJCallbackScope(void);
void C2VitaMJRefuse(unsigned reason);
unsigned long long C2VitaMJEmitClock(void);
void C2VitaMJEmitDone(unsigned long long start);
void C2VitaMJLeave(void);
void C2VitaMJShutdown(void);
void C2VitaMJSuspend(void);
void C2VitaMJInlineRemainder(void);
void C2VitaMJPowerPoll(void);
void C2VitaMJFrame(void);
void C2VitaMJLog(void);
void C2VitaMJBenchBegin(void);
void C2VitaMJBenchEnd(void);
int C2VitaMJCheck(void);
void C2VitaMJMismatch(const char* name, unsigned expected, unsigned actual);
void C2VitaMJStateMismatch(const char* part);
/* Driver bridge (defined with private GL renderer types in gstored.c). */
void C2VitaMJSceneBegin(void* renderer);
int C2VitaMJSceneEnd(void* renderer);
/* Keep disabled hooks to a predictable branch; no calls/TLS/atomics on mode 0.
 * The implementation defines C2_VITA_MJ_IMPLEMENTATION before including this file. */
#ifndef C2_VITA_MJ_IMPLEMENTATION
/* GL procedure resolution configures this before the game can start a scene. */
#define C2VitaMJWorld(enabled) do { if (C2VitaModelJobsEnabled) C2VitaMJWorld(enabled); } while (0)
#define C2VitaMJPipeline() (C2VitaMJHooks && C2VitaMJPipeline())
#define C2VitaMJDeferredTake(site) do { if (C2VitaModelJobsEnabled == 4 && C2VitaMJHooks) C2VitaMJDeferredTake(site); } while (0)
#define C2VitaMJCallbackScope() (C2VitaMJHooks && C2VitaMJCallbackScope())
#define C2VitaMJBarrierSite(site) do { if (C2VitaMJHooks) C2VitaMJBarrierSite(site); } while (0)
#define C2VitaMJEnterSite(reason, site) do { if (C2VitaMJHooks) C2VitaMJEnterSite(reason, site); } while (0)
#define C2VitaMJLazyEnterSite(reason, site) do { if (C2VitaMJHooks) C2VitaMJLazyEnterSite(reason, site); } while (0)
#define C2VitaMJAssertOwner() do { if (C2VitaMJHooks) C2VitaMJAssertOwner(); } while (0)
#define C2VitaMJBarrier() do { if (C2VitaMJHooks) C2VitaMJBarrier(); } while (0)
#define C2VitaMJEnter(reason) do { if (C2VitaMJHooks) C2VitaMJEnter(reason); } while (0)
#define C2VitaMJLeave() do { if (C2VitaMJHooks) C2VitaMJLeave(); } while (0)
#define C2VitaMJEnd() do { if (C2VitaMJHooks) C2VitaMJEnd(); } while (0)
#define C2VitaMJShutdown() do { if (C2VitaModelJobsEnabled) C2VitaMJShutdown(); } while (0)
#define C2VitaMJSuspend() do { if (C2VitaModelJobsEnabled) C2VitaMJSuspend(); } while (0)
#define C2VitaMJPowerPoll() do { if (C2VitaModelJobsEnabled) C2VitaMJPowerPoll(); } while (0)
#define C2VitaMJFrame() do { if (C2VitaModelJobsEnabled) C2VitaMJFrame(); } while (0)
#define C2VitaMJBenchBegin() do { if (C2VitaModelJobsEnabled) C2VitaMJBenchBegin(); } while (0)
#define C2VitaMJBenchEnd() do { if (C2VitaModelJobsEnabled) C2VitaMJBenchEnd(); } while (0)
#define C2VitaMJSceneBegin(renderer) do { if (C2VitaModelJobsEnabled) C2VitaMJSceneBegin(renderer); } while (0)
#define C2VitaMJSceneEnd(renderer) (C2VitaMJHooks && C2VitaMJSceneEnd(renderer))
#endif
#else
#include <stddef.h>
static inline void* C2VitaMJReserve(void (*fn)(const void*), size_t size) { (void)fn; (void)size; return NULL; }
static inline void C2VitaMJCommit(void) {}
static inline int C2VitaMJClosure(void (*fn)(const void*), const void* data, size_t size) { (void)fn; (void)data; (void)size; return 0; }
static inline int C2VitaMJPresent(void (*fn)(const void*), const void* data, size_t size) { (void)fn; (void)data; (void)size; return 0; }
static inline void C2VitaMJFrameStart(void) {}
static inline void C2VitaMJSceneOpen(void) {}
static inline void C2VitaMJDeferredTake(unsigned site) { (void)site; }
static inline void C2VitaMJDepthOffsetChange(void) {}
static inline void C2VitaMJHUD(void) {}
static inline unsigned C2VitaMJWorkerScopes(void) { return 0; }
static inline unsigned long long C2VitaMJClock(void) { return 0; }
static inline int C2VitaMJPipeline(void) { return 0; }
static inline void C2VitaMJPipeWait(void) {}
static inline void C2VitaMJConfigure(void) {}
static inline int C2VitaMJIsWorker(void) { return 0; }
static inline void C2VitaMJWorld(int enabled) { (void)enabled; }
static inline int C2VitaMJActive(void) { return 0; }
static inline void C2VitaMJBarrier(void) {}
static inline void C2VitaMJBarrierSite(unsigned site) { (void)site; }
static inline void C2VitaMJEnterSite(unsigned reason, unsigned site) { (void)reason; (void)site; }
static inline void C2VitaMJLazyEnterSite(unsigned reason, unsigned site) { (void)reason; (void)site; }
static inline void C2VitaMJAssertOwner(void) {}
static inline void C2VitaMJEnter(unsigned reason) { (void)reason; }
static inline void C2VitaMJLeave(void) {}
static inline void C2VitaMJShutdown(void) {}
static inline void C2VitaMJSuspend(void) {}
static inline void C2VitaMJInlineRemainder(void) {}
static inline void C2VitaMJPowerPoll(void) {}
#endif
#endif
