#ifndef C2_VITA_PERF_H
#define C2_VITA_PERF_H
#include <stdatomic.h>
#include "vita_modeljobs.h"
enum {
    C2VP_INPUT, C2VP_AI, C2VP_PED, C2VP_PHYSICS, C2VP_RENDER,
    C2VP_SKY, C2VP_SHADOWS, C2VP_WORLD, C2VP_HUD, C2VP_PRESENT, C2VP_TINT, C2VP_DAMAGE, C2VP_APO, C2VP_HUD_SCENE, C2VP_HUD_GEOMETRY, C2VP_HUD_REDRAW, C2VP_RAYS,
    /* detail scopes: only timed on logged frames (C2VitaPerfDetail) */
    C2VP_G_LOOKUP, C2VP_G_RENDER, C2VP_G_UPDATEMODEL, C2VP_G_STATECOPY, C2VP_G_PROPS, C2VP_G_UBO, C2VP_G_DRAW, C2VP_G_ACTORS, C2VP_G_MODEL, C2VP_G_OVERLAY, C2VP_G_TRANSP,
    /* sampler-only phases inside the state setup (StoredGLApplyProperties) */
    C2VP_P_FILL, C2VP_P_CULL, C2VP_P_TEX, C2VP_P_TEXPARAM, C2VP_P_BLEND, C2VP_P_DEPTH,
    /* sampler-only phases inside actorRender */
    C2VP_A_PUSH, C2VP_A_ONSCREEN, C2VP_A_POP,
    /* sampler-only phases inside the world pass (graphics.c) */
    C2VP_W_BEGIN, C2VP_W_TRACK, C2VP_W_NONTRACK, C2VP_W_LIMBS, C2VP_W_EFFECTS, C2VP_W_END,
    C2VP_H_DIM, C2VP_H_HEADUPS, C2VP_H_INSTRUMENTS, C2VP_H_POWERUPS, C2VP_H_MAP, C2VP_H_PIPE, C2VP_W_BATCHCHECK, C2VP_W_BATCHADD,
    C2VP_M_COPY, C2VP_M_OVERLAYS, C2VP_M_ROTATE, C2VP_M_MARKERS, C2VP_M_STATUS,
    C2VP_H_TEST, C2VP_H_STOPPRE, C2VP_H_STOPPOST, C2VP_T_MAP, C2VP_T_MAT,
    /* main loop regions outside the timed scopes (C2VitaPhaseMark) */
    C2VP_O_PRE, C2VP_O_CARGFX, C2VP_O_NET, C2VP_O_CAMERA, C2VP_O_CARMUNGE, C2VP_O_HEADUPS, C2VP_O_EFFECTS, C2VP_O_SKIDS, C2VP_O_GLASS, C2VP_O_LOD,
    C2VP_REFILL, C2VP_TRANS_FLUSH, C2VP_SCENE_CACHE,
    C2VP_GL_DRAW, C2VP_GL_BUFFER, C2VP_GL_UNIFORM, C2VP_GL_STATE,
    C2VP_GROUP_PASS, C2VP_COLUMNS, C2VP_OVL_SCAN, C2VP_OVL_UPLOAD, C2VP_OVL_COMPOSITE,
    C2VP_COUNT
};
void C2VitaPerfConfigure(void);
void C2VitaPerfReset(void);
void C2VitaPerfShutdown(void);
void C2VitaPerfBegin(unsigned scope);
void C2VitaPerfEnd(unsigned scope);
void C2VitaPerfFinish(void);
void C2VitaBenchBegin(void);
void C2VitaBenchSkip(unsigned pFrames);
void C2VitaBenchStop(int pStop);
void C2VitaBenchEnd(void);
void C2VitaSect(unsigned id); /* benchmark: the frame section that starts here (vita_perf.c) */
unsigned long long C2VitaNowNS(void);
void C2VitaSlowText(unsigned long long pNS, const void* pCost);
void C2VitaSlowStep(const char* pName); /* C2_TEST_SLOW: logs the steps between two calls that take over 5 ms; NULL starts */
void C2VitaSectWait(unsigned long long ns); /* part of the running section spent waiting for the second core */
extern int C2VitaPerfDetail; /* nonzero on frames whose timings are logged */
enum { C2VPC_MODELS, C2VPC_GROUPS, C2VPC_CACHE_MISSES,
    C2VPC_ACTORS, C2VPC_CULLED, C2VPC_FAST, C2VPC_STORED, C2VPC_DYNAMIC,
    C2VPC_TRANSPARENT, C2VPC_VERTICES, C2VPC_REFILL_BYTES, C2VPC_REFILLS,
    C2VPC_UPDATE_MISSES, C2VPC_STATIC, C2VPC_DYNAMIC_GROUPS, C2VPC_TIMERS, C2VPC_TRANS_CACHE, C2VPC_TRANS_BLEND, C2VPC_TRANS_TABLE, C2VPC_TRANS_TEXTURE, C2VPC_TRANS_4444, C2VPC_TRANS_8888, C2VPC_TRANS_OPACITY, C2VPC_SUBTREES, C2VPC_MJ_ORDER_HITS, C2VPC_MJ_ORDER_BUILDS, C2VPC_MJ_LIGHT_COPIES, C2VPC_MJ_STATE_SAMPLES, C2VPC_COUNT };
/* Immutable after configuration; the worker also reads these switches. Configure before
 * submitting the first profiled frame. No atomic loads in disabled hot paths. */
extern int C2VitaSplitEnabled, C2VitaSplitGL;
#define C2_VITA_SPLIT_ACTIVE C2VitaSplitEnabled
#define C2_VITA_SPLIT_GL C2VitaSplitGL
extern unsigned long C2VitaOptDisabled; /* C2_TEST_NOOPT, read once by C2VitaPerfConfigure, bits 0..3 */
static inline int C2VitaOptEnabled(unsigned bit) { return (C2VitaOptDisabled & (1ul << bit)) == 0; } /* thousands of calls a frame */
extern unsigned long long C2VitaFrameNS; /* main-thread frame clock for geometry */
void C2VitaPerfAddActive(unsigned counter, unsigned long long value);
/* New events compile to a predictable branch when diagnostics are disabled.
 * Preserve the three pre-existing VITA DRAW diagnostic counters. */
static inline void C2VitaPerfAdd(unsigned counter, unsigned long long value) {
    if (counter <= C2VPC_CACHE_MISSES || C2_VITA_SPLIT_ACTIVE) C2VitaPerfAddActive(counter, value);
}
static inline void C2VitaPerfCount(unsigned counter) { C2VitaPerfAdd(counter, 1); }
/* Below the model cut, caller already holds exclusive GL/cache ownership. */
void C2VitaPerfGLAddActive(unsigned counter, unsigned long long value);
static inline void C2VitaPerfGLAdd(unsigned counter, unsigned long long value) {
    if (counter <= C2VPC_CACHE_MISSES || C2_VITA_SPLIT_ACTIVE) C2VitaPerfGLAddActive(counter, value);
}
static inline void C2VitaPerfGLCount(unsigned counter) { C2VitaPerfGLAdd(counter, 1); }
void C2VitaSplitPush(unsigned phase);
void C2VitaSplitPop(void);
void C2VitaSplitMark(unsigned phase);
/* GL execution totals are atomic: the worker never writes main-thread phase/bucket state. */
unsigned long long C2VitaSplitGLBegin(unsigned kind);
void C2VitaSplitGLEnd(unsigned kind, unsigned long long start);
/* Sampling profiler (C2_TEST_PROFILE=1): the innermost scope the main thread is in, read every
 * 100 us by a thread on core 2. 255 = outside every scope. */
int C2VitaTestFrozen(unsigned pRace_ms);
extern int C2VitaAB;
const char* C2VitaABName(void);
int C2VitaABFeature(const char* pFeature, int pDefault);
extern _Atomic unsigned char C2VitaPhase;
extern unsigned char C2VitaPhaseStack[256];
extern int C2VitaPhaseDepth;
static inline void C2VitaPhasePush(unsigned pPhase) {
    if (C2_VITA_SPLIT_ACTIVE && !C2VitaMJIsWorker()) C2VitaSplitPush(pPhase);
}
/* Disabled phases do not maintain a stack or publish sampler state. */
static inline void C2VitaPhaseMark(unsigned pPhase) {
    if (pPhase >= C2VP_O_PRE && pPhase <= C2VP_O_LOD) C2VitaSect(26 + pPhase - C2VP_O_PRE);
    if (C2_VITA_SPLIT_ACTIVE && !C2VitaMJIsWorker() && C2VitaPhaseDepth == 0) C2VitaSplitMark(pPhase);
}
static inline void C2VitaPhasePop(void) {
    if (C2_VITA_SPLIT_ACTIVE && !C2VitaMJIsWorker()) C2VitaSplitPop();
}
#endif
