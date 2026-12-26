#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#endif
#include "render.h"

#include "actsupt.h"
#include "dbsetup.h"
#include "enables.h"
#include "modrend.h"
#include "otable.h"
#include "prepmesh.h"

#include "../core/math/matrix34.h"
#include "../core/math/transfrm.h"

#include "core/fw/diag.h"
#if defined(__vita__)
#include "../../../carma2/platform/sdl3/vita_perf.h"
#define VPB(x) do { if (C2VitaPerfDetail) C2VitaPerfBegin(x); else C2VitaPhasePush(x); } while (0)
#define VPE(x) do { if (C2VitaPerfDetail) C2VitaPerfEnd(x); else C2VitaPhasePop(); } while (0)
/* sampler-only phases (cheap: no timing) */
#define APB(x) C2VitaPhasePush(x)
#define APE() C2VitaPhasePop()
#else
#define VPB(x) ((void)0)
#define APB(x) ((void)0)
#define APE() ((void)0)
#define VPE(x) ((void)0)
#endif

#ifndef CARPOCALYPSE2_MATCHING
const char* gDebug_render_model_name;
const char* gDebug_render_material_name;
#endif

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#include <stdint.h>
#include <string.h>
#define VITA_SUBTREE_SLOTS 4096
typedef struct {
    const br_actor* actor;
    unsigned generation;
    int empty;
} vita_subtree_entry;
static vita_subtree_entry vita_subtrees[VITA_SUBTREE_SLOTS];
static unsigned vita_traversal_generation = 1;
void C2VitaInvalidateTraversal(void) {
    if (++vita_traversal_generation == 0) {
        memset(vita_subtrees, 0, sizeof(vita_subtrees));
        vita_traversal_generation = 1;
    }
}
/* Cache only for this traversal; rebuild against live actor fields every
 * RenderAdd, even without add/remove or BrModelUpdate notifications. Do not
 * infer emptiness from visibility, render style or inherited models. */
static int vita_subtree_empty(const br_actor* actor) {
    extern int C2TrackBatchSkipsActor(const br_actor*, const br_model*);
    uintptr_t key = (uintptr_t)actor;
    unsigned slot = (unsigned)((key >> 4) ^ (key >> 16)) & (VITA_SUBTREE_SLOTS - 1);
    vita_subtree_entry* entry = vita_subtrees + slot;
    const br_actor* child;
    int empty = 1;
    if (entry->actor == actor && entry->generation == vita_traversal_generation) return entry->empty;
    if (actor->type == BR_ACTOR_MODEL && (!actor->model || !C2TrackBatchSkipsActor(actor, actor->model))) {
        empty = 0;
    } else {
        for (child = actor->children; child; child = child->next) {
            if (!vita_subtree_empty(child)) { empty = 0; break; }
        }
    }
    entry->actor = actor; entry->generation = vita_traversal_generation; entry->empty = empty;
    return empty;
}
#endif

// FUNCTION: CARMA2_HW 0x00521890
#if defined(__vita__)
static void BrDbModelRender_timed(br_actor* actor, br_model* model, br_material* material, void* render_data, br_uint_8 style, int on_screen, int use_custom);
extern int C2VitaSlowLog;
void C2_HOOK_CDECL BrDbModelRender(br_actor* actor, br_model* model, br_material* material, void* render_data, br_uint_8 style, int on_screen, int use_custom) {
    VPB(C2VP_G_MODEL);
    if (C2VitaSlowLog) { /* C2_TEST_SLOW=1: which models make a frame's spike */
        extern unsigned long long C2VitaGLTicksNS(void);
        extern unsigned long long C2VitaModelUpdateNS;
        extern void C2VitaLog(const char* format, ...);
        unsigned long long t0 = C2VitaGLTicksNS(), u0 = C2VitaModelUpdateNS, t;
        BrDbModelRender_timed(actor, model, material, render_data, style, on_screen, use_custom);
        t = C2VitaGLTicksNS() - t0;
        if (t > 3000000ull && use_custom)
            C2VitaLog("SLOW MODEL %s actor %s us=%u update_us=%u groups=%d\n", model != NULL && model->identifier ? model->identifier : "?",
                actor != NULL && actor->identifier ? actor->identifier : "?", (unsigned)(t / 1000), (unsigned)((C2VitaModelUpdateNS - u0) / 1000),
                model != NULL && model->prepared != NULL ? (int)((v11model*)model->prepared)->ngroups : -1);
    } else
    BrDbModelRender_timed(actor, model, material, render_data, style, on_screen, use_custom);
    VPE(C2VP_G_MODEL);
}
static void BrDbModelRender_timed(br_actor* actor, br_model* model, br_material* material, void* render_data, br_uint_8 style, int on_screen, int use_custom) {
#else
void C2_HOOK_CDECL BrDbModelRender(br_actor* actor, br_model* model, br_material* material, void* render_data, br_uint_8 style, int on_screen, int use_custom) {
#endif
    br_token_value tv[5] = {
        { BRT_V1INSERT_FUNCTION_P },
        { BRT_V1INSERT_ARG1_P },
        { BRT_V1INSERT_ARG2_P },
        { BRT_V1INSERT_ARG3_P },
        { BR_NULL_TOKEN },
    };

#ifndef CARPOCALYPSE2_MATCHING
    { /* port debug: names of the model being drawn, for renderer diagnostics */
        extern const char* gDebug_render_model_name;
        extern const char* gDebug_render_material_name;
        gDebug_render_model_name = model != NULL ? model->identifier : NULL;
        gDebug_render_material_name = material != NULL ? material->identifier : NULL;
    }
    {
        /* port: fixed track models are drawn through merged track blocks (carma2 trackbatch.c) */
        extern br_model* C2TrackBatchRenderModel(const br_actor* pActor, br_model* pModel);
        model = C2TrackBatchRenderModel(actor, model);
        if (model == NULL) {
            return;
        }
    }
#endif
    v1db.model_to_screen_valid = 0;
    if (use_custom && (model->flags & BR_MODF_CUSTOM)) {
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        /* MJ: game model callbacks (JitModelUpdate, colour cycle, powerups, ped limbs)
         * only mutate through BrModelUpdate & co., which carry their own barriers,
         * so the callback itself needs no inline scope (C2_TEST_MJ_CBINLINE=1 restores it). */
        int c2_mj_cb_scope = C2VitaModelJobsEnabled && C2VitaMJCallbackScope();
#endif
        model->custom(actor, model, material, render_data, style, on_screen);
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        if (c2_mj_cb_scope) C2VitaMJLeave();
#endif
        return;
    }
    if (model->prepared == NULL && model->stored == NULL) {
#ifndef CARPOCALYPSE2_MATCHING
        { /* Capture the object that failed before BrFailure shuts the renderer down. */
            br_actor* parent;
            int depth;
            /* BrWarning uses a 128-byte scratch buffer: keep every line bounded. */
            BrWarning("Unprepared model=%p flags=0x%04x nv=%u nf=%u verts=%p faces=%p",
                model, (unsigned int)model->flags, (unsigned int)model->nvertices,
                (unsigned int)model->nfaces, model->vertices, model->faces);
            BrWarning("Unprepared model name=%.64s", model->identifier != NULL ? model->identifier : "<NULL>");
            BrWarning("Unprepared actor=%p own_model=%p material=%p",
                actor, actor != NULL ? actor->model : NULL, material);
            BrWarning("Unprepared style=%u screen=%d use_custom=%d callback=%p",
                (unsigned int)style, on_screen, use_custom, model->custom);
            BrWarning("Unprepared material=%.64s",
                material != NULL && material->identifier != NULL ? material->identifier : "<NULL>");
            parent = actor;
            for (depth = 0; parent != NULL && depth < 8; depth++, parent = parent->parent) {
                BrWarning("Unprepared actor[%d]=%p type=%u style=%u parent=%p",
                    depth, parent, (unsigned int)parent->type, (unsigned int)parent->render_style, parent->parent);
                BrWarning("Unprepared actor[%d] name=%.64s",
                    depth, parent->identifier != NULL ? parent->identifier : "<NULL>");
                BrWarning("Unprepared actor[%d] model=%p material=%p", depth, parent->model, parent->material);
            }
        }
#endif
        BrFailure("Tried to render un-prepared model %s", model->identifier != NULL ? model->identifier : "<NULL>");
        return;
    }
    if ((v1db.rendering == 2
        || (v1db.rendering == 3
            && ((model->flags & BR_MODF_USED_PREPARED_USER)
                || ((model->flags & _BR_MODF_RESERVED) && IsMaterialTransparent(material)))))
        && render_data != NULL) {
        br_order_table* order_table = render_data;
        SetOrderTableBounds(&model->bounds, order_table);
        if (order_table->visits == 0) {
            BrZsOrderTableClear(order_table);
            InsertOrderTableList(order_table);
        }
        order_table->visits += 1;
        v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_V1ORDER_TABLE_P, (uintptr_t)order_table);
        if (v1db.primitive_call != NULL) {
            tv[0].v.p = v1db.primitive_call;
            tv[1].v.p = actor;
            tv[2].v.p = model;
            tv[3].v.p = material;
            v1db.renderer->dispatch->_partSetMany(v1db.renderer, BRT_HIDDEN_SURFACE, 0, tv, &use_custom);
        }
    }
    if (v1db.bounds_call == NULL) {
        RenderStyleCalls[style](actor, model, material, render_data, style, on_screen);
    } else {
        char bounds_buffer[2 * sizeof(br_vector2)];
        br_int_32 r;
        br_int_32 int_bounds[4];
        br_token_value tv2[3] = {
            { BRT_MIN_V2_F },
            { BRT_MAX_V2_F },
            { BR_NULL_TOKEN },
        };
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        C2VitaMJEnterSite(C2MJ_CALLBACK, C2MJ_CB_BOUNDS);
#endif
        v1db.renderer->dispatch->_stateDefault(v1db.renderer, 0x20);
        RenderStyleCalls[style](actor, model, material, render_data, style, on_screen);
        v1db.renderer->dispatch->_partQueryMany(v1db.renderer, BRT_BOUNDS, 0, tv2, bounds_buffer, sizeof(bounds_buffer), &r);
        int_bounds[0] = (br_int_32)tv[0].v.v2_f->v[0];
        int_bounds[1] = (br_int_32)tv[0].v.v2_f->v[1];
        int_bounds[2] = (br_int_32)tv[1].v.v2_f->v[0];
        int_bounds[3] = (br_int_32)tv[1].v.v2_f->v[1];

        if (int_bounds[0] < 0) {
            int_bounds[0] = 0;
        }
        if (int_bounds[1] < 0) {
            int_bounds[1] = 0;
        }
        if (int_bounds[2] < 0) {
            int_bounds[2] = 0;
        }
        if (int_bounds[3] < 0) {
            int_bounds[3] = 0;
        }

        if (int_bounds[0] >= v1db.colour_buffer->width) {
            int_bounds[0] = v1db.colour_buffer->width - 1;
        }
        if (int_bounds[1] >= v1db.colour_buffer->height) {
            int_bounds[1] = v1db.colour_buffer->height - 1;
        }
        if (int_bounds[2] >= v1db.colour_buffer->width) {
            int_bounds[2] = v1db.colour_buffer->width - 1;
        }
        if (int_bounds[3] >= v1db.colour_buffer->height) {
            int_bounds[3] = v1db.colour_buffer->height - 1;
        }
        int_bounds[0] -= v1db.colour_buffer->origin_x;
        int_bounds[1] -= v1db.colour_buffer->origin_y;
        int_bounds[2] -= v1db.colour_buffer->origin_x;
        int_bounds[3] -= v1db.colour_buffer->origin_y;
        if (int_bounds[0] <= int_bounds[2] && int_bounds[1] <= int_bounds[3]) {
            v1db.bounds_call(actor, model, material, render_data, style, &v1db.model_to_screen, int_bounds);
        }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        C2VitaMJLeave();
#endif
    }
}

// FUNCTION: CARMA2_HW 0x00521bf0
br_uint_32 C2_HOOK_CDECL BrOnScreenCheck(br_bounds3* bounds) {
    br_token r;

    v1db.renderer->dispatch->_boundsTestF(v1db.renderer, &r, (br_bounds3_f*)bounds);
    return r;
}

br_uint_16 C2_HOOK_STDCALL prependActorTransform(br_actor* ap, br_uint_16 t) {
    br_matrix34 mt;

    if (ap->t.type <= BR_TRANSFORM_MATRIX34_LP) {
        v1db.renderer->dispatch->_modelMulF(v1db.renderer, (br_matrix34_f*)&ap->t.t.mat);
    } else {
        BrTransformToMatrix34(&mt, &ap->t);
        v1db.renderer->dispatch->_modelMulF(v1db.renderer, (br_matrix34_f*)&mt);
    }
    return v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_MODEL_TO_VIEW_HINT_T, ap->t.type == BR_TRANSFORM_MATRIX34_LP ? BRT_LENGTH_PRESERVING : BRT_NONE);
}

// FUNCTION: CARMA2_HW 0x005221e0
#if defined(__vita__)
static void actorRender_timed(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t);
void C2_HOOK_STDCALL actorRender(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t) {
    VPB(C2VP_G_ACTORS);
    actorRender_timed(ap, model, material, render_data, style, t);
    VPE(C2VP_G_ACTORS);
}
static void actorRender_timed(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t) {
#else
void C2_HOOK_STDCALL actorRender(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t) {
#endif
    br_material* this_material;
    br_model* this_model;
    void* this_render_data;
    br_actor* a;
    br_token s;

#if !defined(CARPOCALYPSE2_MATCHING) && defined(__vita__)
    {
        extern unsigned C2VitaActorCounts[4]; /* test: actors walked (all, model, identity transform, skipped) */
        __builtin_prefetch(ap->next); /* harmless for NULL */
        __builtin_prefetch((const char*)ap->next + 32);
        __builtin_prefetch(ap->children);
        C2VitaPerfCount(C2VPC_ACTORS);
        C2VitaActorCounts[0]++;
        C2VitaActorCounts[1] += ap->type == BR_ACTOR_MODEL;
        C2VitaActorCounts[2] += ap->t.type == BR_TRANSFORM_IDENTITY;
        if (ap->type == BR_ACTOR_MODEL) {
            extern void C2VitaActorProfile(const char* pName);
            C2VitaActorProfile(ap->identifier != NULL ? ap->identifier : ap->model != NULL ? ap->model->identifier : model != NULL ? model->identifier : NULL);
        }
    }
#endif
    if (ap->children == NULL && ap->type != BR_ACTOR_MODEL) {
        return;
    }
    if (ap->render_style != BR_RSTYLE_DEFAULT) {
        style = ap->render_style;
    }
    if (style == BR_RSTYLE_NONE) {
        return;
    }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    if (C2VitaOptEnabled(2) && vita_subtree_empty(ap)) {
        C2VitaPerfCount(C2VPC_SUBTREES);
        return;
    }
#endif
    this_material = ap->material != NULL ? ap->material : material;
    this_model = ap->model != NULL ? ap->model : model;
    this_render_data = ap->render_data != NULL ? ap->render_data : render_data;
#if !defined(CARPOCALYPSE2_MATCHING) && defined(__vita__)
    {
        /* port: a childless track model drawn entirely by a merged block needs no transform,
         * bounds test or state push at all (carma2 trackbatch.c) */
        extern int C2TrackBatchSkipsActor(const br_actor* pActor, const br_model* pModel);
        extern int C2VitaABFeature(const char* pFeature, int pDefault);
        if (ap->type == BR_ACTOR_MODEL && ap->children == NULL && C2TrackBatchSkipsActor(ap, this_model)
                && C2VitaABFeature("batchskip", 1)) {
            extern unsigned C2VitaActorCounts[4];
            C2VitaActorCounts[3]++;
            return;
        }
    }
#endif
    if (ap->t.type == BR_TRANSFORM_IDENTITY) {
        switch (ap->type) {
        case BR_ACTOR_MODEL:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck(&this_model->bounds); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            if (s != BRT_REJECT) {
                BrDbModelRender(ap, this_model, this_material, this_render_data, style, s, 1);
            }
            break;
        case BR_ACTOR_BOUNDS:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck((br_bounds3*)ap->type_data); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            if (s == BRT_REJECT) {
                return;
            }
            break;
        case BR_ACTOR_BOUNDS_CORRECT:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck((br_bounds3*)ap->type_data); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            switch (s) {
            case BRT_ACCEPT:
                for (a = ap->children; a != NULL; a = a->next) {
                    actorRenderOnScreen(a, this_model, this_material, this_render_data, style, t);
                }
                return;
            case BRT_REJECT:
                return;
#ifdef BRENDER_FIX_BUGS
            default:
                break;
#endif
            }
            break;
        }
        for (a = ap->children; a != NULL; a = a->next) {
            actorRender(a, this_model, this_material, this_render_data, style, t);
        }
    } else {
        APB(C2VP_A_PUSH);
        v1db.renderer->dispatch->_statePush(v1db.renderer, 0x2);
        t = prependActorTransform(ap, t);
        APE();
        switch (ap->type) {
        case BR_ACTOR_MODEL:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck(&this_model->bounds); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            if (s != BRT_REJECT) {
                BrDbModelRender(ap, this_model, this_material, this_render_data, style, s, 1);
            }
            break;
        case BR_ACTOR_BOUNDS:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck((br_bounds3*)ap->type_data); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            if (s == BRT_REJECT) {
                v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
                return;
            }
            break;
        case BR_ACTOR_BOUNDS_CORRECT:
            APB(C2VP_A_ONSCREEN); s = BrOnScreenCheck((br_bounds3*)ap->type_data); APE();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
            if (s == BRT_REJECT) C2VitaPerfCount(C2VPC_CULLED);
#endif
            if (s == BRT_ACCEPT) {
                for (a = ap->children; a != NULL; a = a->next) {
                    actorRenderOnScreen(a, this_model, this_material, this_render_data, style, t);
                }
                v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
                return; /* the children are drawn: not a second time below */
            } else if (s == BRT_REJECT) {
                v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
                return;
            }
            break;
        }
        for (a = ap->children; a != NULL; a = a->next) {
            actorRender(a, this_model, this_material, this_render_data, style, t);
        }
        APB(C2VP_A_POP);
        v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
        APE();
    }
}

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
static void C2_HOOK_STDCALL actorRenderOnScreen_profile(br_actor*, br_model*, br_material*, void*, br_uint_8, br_uint_16);
void C2_HOOK_STDCALL actorRenderOnScreen(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t) {
    C2VitaPerfCount(C2VPC_ACTORS);
    APB(C2VP_G_ACTORS);
    actorRenderOnScreen_profile(ap, model, material, render_data, style, t);
    APE();
}
#define actorRenderOnScreen actorRenderOnScreen_profile
#endif
// FUNCTION: CARMA2_HW 0x00522510
void C2_HOOK_STDCALL actorRenderOnScreen(br_actor* ap, br_model* model, br_material* material, void* render_data, br_uint_8 style, br_uint_16 t) {
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#undef actorRenderOnScreen
#endif
    br_material* this_material;
    br_model* this_model;
    void* this_render_data;
    br_actor* a;

    if (ap->render_style != BR_RSTYLE_DEFAULT) {
        style = ap->render_style;
    }
    if (style == BR_RSTYLE_NONE) {
        return;
    }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    if (C2VitaOptEnabled(2) && vita_subtree_empty(ap)) {
        C2VitaPerfCount(C2VPC_SUBTREES);
        return;
    }
#endif
    this_material = ap->material != NULL ? ap->material : material;
    this_model = ap->model != NULL ? ap->model : model;
    this_render_data = ap->render_data != NULL ? ap->render_data : render_data;
    if (ap->t.type == BR_TRANSFORM_IDENTITY) {
        if (ap->type == BR_ACTOR_MODEL) {
            BrDbModelRender(ap, this_model, this_material, this_render_data, style, BRT_ACCEPT, 1);
        }
        for (a = ap->children; a != NULL; a = a->next) {
            actorRenderOnScreen(a, this_model, this_material, this_render_data, style, t);
        }
    } else {
        v1db.renderer->dispatch->_statePush(v1db.renderer, 0x2);
        t = prependActorTransform(ap, t);
        if (ap->type == BR_ACTOR_MODEL) {
            BrDbModelRender(ap, this_model, this_material, this_render_data, style, BRT_ACCEPT, 1);
        }
        for (a = ap->children; a != NULL; a = a->next) {
            actorRenderOnScreen(a, this_model, this_material, this_render_data, style, t);
        }
        v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
    }
}

void C2_HOOK_STDCALL sceneRenderWorld(br_actor* world) {
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_actor* a;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaInvalidateTraversal();
#endif
    model = world->model != NULL ? world->model : v1db.default_model;
    material = world->material != NULL ? world->material : v1db.default_material;
    render_data = world->render_data != NULL ? world->render_data : v1db.default_render_data;
    style = world->render_style != BR_RSTYLE_DEFAULT ? world->render_style : BR_RSTYLE_DEFAULT;
    for (a = world->children; a != NULL; a = a->next) {
        actorRender(a, model, material, render_data, style, v1db.ttype);
    }
}

// FUNCTION: CARMA2_HW 0x00521fe0
void C2_HOOK_STDCALL sceneRenderAdd(br_actor* tree) {
    br_int_32 t;
    void* render_data;
    br_actor* a;
    br_material* material;
    br_model* model;
    br_uint_8 style;
    br_matrix34 m;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaInvalidateTraversal();
#endif
    material = NULL;
    model = NULL;
    render_data = NULL;
    style = BR_RSTYLE_DEFAULT;
    if (tree->parent == NULL) {
        actorRender(tree, v1db.default_model, v1db.default_material, v1db.default_render_data, BR_RSTYLE_DEFAULT, v1db.ttype);
        return;
    }
    t = BR_TRANSFORM_IDENTITY;
    BrMatrix34Identity(&m);
    for (a = tree->parent; a != NULL; a = a->parent) {
        if (material == NULL && a->material != NULL) {
            material = a->material;
        }
        if (model == NULL && a->model != NULL) {
            model = a->model;
        }
        if (render_data == NULL && a->render_data != NULL) {
            render_data = a->render_data;
        }
        if (a->render_style != BR_RSTYLE_DEFAULT) {
            style = a->render_style;
        }
        if (a == v1db.render_root) {
            break;
        }
        if (a->t.type != BR_TRANSFORM_IDENTITY) {
            BrMatrix34PostTransform(&m, &a->t);
            t = _CombineTransforms[t][a->t.type];
        }
    }
    if (material == NULL) {
        material = v1db.default_material;
    }
    if (model == NULL) {
        model = v1db.default_model;
    }
    if (render_data == NULL) {
        render_data = v1db.default_render_data;
    }
    if (t == BR_TRANSFORM_IDENTITY) {
        actorRender(tree, model, material, render_data, style, v1db.ttype);
    } else {
        v1db.renderer->dispatch->_statePush(v1db.renderer, 0x2);
        v1db.renderer->dispatch->_modelMulF(v1db.renderer, (br_matrix34_f*)&m);
        t = _CombineTransforms[(br_uint_16)v1db.ttype][(br_uint_16)t];
        v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_MODEL_TO_VIEW_HINT_T, (t == BR_TRANSFORM_MATRIX34_LP) ? BRT_LENGTH_PRESERVING : BRT_NONE);
        actorRender(tree, model, material, render_data, style, t);
        v1db.renderer->dispatch->_statePop(v1db.renderer, 0x2);
    }
}

// FUNCTION: CARMA2_HW 0x00521c10
void C2_HOOK_CDECL BrDbSceneRenderBegin(br_actor* world, br_actor* camera) {
    br_matrix34 tfm;
    br_matrix4 vtos;
    br_actor* a;
    int i;
    br_token vtos_type;
    br_uint_32 dummy;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaMJDeferredTake(C2MJ_HUD_SCENE_BEGIN);
    C2VitaInvalidateTraversal();
#endif
    vtos_type = CameraToScreenMatrix4(&vtos, camera);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_VIEW_TO_SCREEN_M4_F, (uintptr_t)&vtos);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_VIEW_TO_SCREEN_HINT_T, vtos_type);
    for (i = 0; i < (int)BR_ASIZE(v1db.camera_path); i++) {
        v1db.camera_path[i].a = NULL;
    }
    i = camera->depth;
    BrMatrix34Identity(&v1db.camera_path[i].m);
    v1db.camera_path[i].transform_type = BR_TRANSFORM_IDENTITY;
    for (a = camera; i > 0 && a != world; i--, a = a->parent) {
        BrTransformToMatrix34(&tfm, &a->t);
        BrMatrix34Mul(&v1db.camera_path[i - 1].m, &v1db.camera_path[i].m, &tfm);
        v1db.camera_path[i - 1].transform_type = _CombineTransforms[v1db.camera_path[i].transform_type][a->t.type];
        v1db.camera_path[i].a = a;
    }
    if (world != a) {
        BrFailure("camera is not in world hierachy");
    }
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_MODEL_TO_VIEW_M34_F, (uintptr_t)&v1db.camera_path[i].m);
    v1db.ttype = v1db.camera_path[i].transform_type;
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_MATRIX, 0, BRT_MODEL_TO_VIEW_HINT_T, v1db.ttype != BR_TRANSFORM_MATRIX34 ? BRT_LENGTH_PRESERVING : BRT_NONE);
    v1db.renderer->dispatch->_modelInvert(v1db.renderer);
    v1db.renderer->dispatch->_partQueryBuffer(v1db.renderer, BRT_MATRIX, 0, &dummy, (br_uint_32*)&tfm, sizeof(tfm), BRT_MODEL_TO_VIEW_M34_F);
    BrSetupLights(world, &tfm, v1db.ttype);
    BrSetupClipPlanes(world, &tfm, v1db.ttype, &vtos);
    BrSetupEnvironment(world, &tfm, v1db.ttype);
    BrSetupHorizons(world,&tfm, v1db.ttype);
#ifndef CARPOCALYPSE2_MATCHING
    /* port: every scene render path (Zb/Zs/Zbs, Begin and full) comes through here after its output partSets */
    if (v1db.renderer->dispatch->_sceneBegin != NULL) {
        v1db.renderer->dispatch->_sceneBegin(v1db.renderer);
    }
#endif
}

// FUNCTION: CARMA2_HW 0x00521e10
br_renderbounds_cbfn* C2_HOOK_CDECL BrDbSetRenderBoundsCallback(br_renderbounds_cbfn* new_cbfn) {
    br_renderbounds_cbfn* old_cbfn;

    old_cbfn = v1db.bounds_call;
    v1db.bounds_call = new_cbfn;
    if (v1db.renderer != NULL) {
        v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_ENABLE, 0, BRT_BOUNDS_B, new_cbfn != NULL);
    }
    return old_cbfn;
}

void C2_HOOK_STDCALL SetOrigin(br_pixelmap* buffer) {

    v1db.origin.v[0] = (br_scalar)(buffer->origin_x - buffer->width / 2) / (buffer->width / 2);
    v1db.origin.v[1] = -((br_scalar)(buffer->origin_y - buffer->height / 2) / (buffer->height / 2));
}

void C2_HOOK_STDCALL SetViewport(br_pixelmap* buffer) {

    v1db.vp_ox = (br_scalar)(buffer->base_x + buffer->width / 2) + 0.5f;
    v1db.vp_width = (br_scalar)(buffer->width / 2);
    v1db.vp_oy = (br_scalar)(buffer->height / 2) + 0.5f;
    v1db.vp_height = -(br_scalar)(buffer->height / 2);
}

// FUNCTION: CARMA2_HW 0x00521e50
void C2_HOOK_CDECL BrZbSceneRenderBegin(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer, br_pixelmap* depth_buffer) {

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaMJDeferredTake(C2MJ_HUD_SCENE_BEGIN);
#endif

    v1db.rendering = BR_ZB_RENDERING;
    v1db.render_root = world;
    v1db.colour_buffer = colour_buffer;
    SetOrigin(colour_buffer);
    SetViewport(colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)depth_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_TYPE_T, 1);
    v1db.default_render_data = NULL;
    BrDbSceneRenderBegin(world, camera);
}

// FUNCTION: CARMA2_HW 0x00521fd0
void C2_HOOK_CDECL BrZbSceneRenderAdd(br_actor* tree) {

    sceneRenderAdd(tree);
}

// FUNCTION: CARMA2_HW 0x005226a0
void C2_HOOK_CDECL BrZbSceneRenderEnd(void) {

    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
#ifndef CARPOCALYPSE2_MATCHING
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }
#endif
    v1db.rendering = 0;
    v1db.render_root = NULL;
}

// FUNCTION: CARMA2_HW 0x005226d0
void C2_HOOK_CDECL BrZbSceneRender(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer, br_pixelmap* depth_buffer) {
#ifdef CARPOCALYPSE2_MATCHING
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }

    v1db.rendering = BR_ZB_RENDERING;
    v1db.render_root = world;
    v1db.colour_buffer = colour_buffer;

    v1db.origin.v[0] = (br_scalar)(colour_buffer->origin_x - colour_buffer->width / 2) / (br_scalar)(colour_buffer->width / 2);
    v1db.origin.v[1] = -(br_scalar)(colour_buffer->origin_y - colour_buffer->height / 2) / (br_scalar)(colour_buffer->height / 2);
    v1db.vp_ox = (br_scalar)(colour_buffer->base_x + colour_buffer->width / 2) + 0.5f;
    v1db.vp_width = (br_scalar)(colour_buffer->width / 2);
    v1db.vp_oy = (br_scalar)(colour_buffer->height / 2) + 0.5f;
    v1db.vp_height = -(br_scalar)(colour_buffer->height / 2);

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)depth_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_TYPE_T, 1);
    v1db.default_render_data = NULL;

    BrDbSceneRenderBegin(world, camera);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_flush(v1db.renderer, 0);

    v1db.rendering = 0;
    v1db.render_root = NULL;
#else
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }

    v1db.rendering = BR_ZB_RENDERING;
    v1db.render_root = world;
    v1db.colour_buffer = colour_buffer;

    v1db.origin.v[0] = (br_scalar)(colour_buffer->origin_x - colour_buffer->width / 2) / (br_scalar)(colour_buffer->width / 2);
    v1db.origin.v[1] = -(br_scalar)(colour_buffer->origin_y - colour_buffer->height / 2) / (br_scalar)(colour_buffer->height / 2);
    v1db.vp_ox = (br_scalar)(colour_buffer->base_x + colour_buffer->width / 2) + 0.5f;
    v1db.vp_width = (br_scalar)(colour_buffer->width / 2);
    v1db.vp_oy = (br_scalar)(colour_buffer->height / 2) + 0.5f;
    v1db.vp_height = -(br_scalar)(colour_buffer->height / 2);

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)depth_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_TYPE_T, 1);
    v1db.default_render_data = NULL;

    BrDbSceneRenderBegin(world, camera);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }

    v1db.rendering = 0;
    v1db.render_root = NULL;
#endif
}

// FUNCTION: CARMA2_HW 0x005228e0
void C2_HOOK_CDECL BrZsSceneRenderBegin(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer) {
    br_camera* camera_data;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaMJDeferredTake(C2MJ_HUD_SCENE_BEGIN);
#endif

    v1db.rendering = BR_ZS_RENDERING;
    v1db.render_root = world;
    v1db.colour_buffer = colour_buffer;

    SetOrigin(colour_buffer);
    SetViewport(colour_buffer);

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)NULL);
    v1db.heap.current = v1db.heap.base;
    camera_data = camera->type_data;
    v1db.default_order_table->max_z = camera_data->yon_z;
    v1db.default_order_table->min_z = camera_data->hither_z;
    v1db.default_order_table->visits = 0;
    v1db.order_table_list = NULL;
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_V1ORDER_TABLE_P, (uintptr_t)&v1db.default_order_table);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_V1PRIMITIVE_HEAP_P, (uintptr_t)&v1db.heap);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_TYPE_T, BRT_BUCKET_SORT);
    v1db.default_render_data = v1db.default_order_table;
    BrDbSceneRenderBegin(world, camera);
}

// FUNCTION: CARMA2_HW 0x00522ae0
void C2_HOOK_CDECL BrZsSceneRenderAdd(br_actor* tree) {

    sceneRenderAdd(tree);
}

// FUNCTION: CARMA2_HW 0x00522af0
void C2_HOOK_CDECL BrZsSceneRenderEnd(void) {

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
#ifndef CARPOCALYPSE2_MATCHING
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }
#endif
    v1db.rendering = 0;
    v1db.render_root = NULL;
}

// FUNCTION: CARMA2_HW 0x00522b70
void C2_HOOK_CDECL BrZsSceneRender(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer) {
#ifdef CARPOCALYPSE2_MATCHING
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }
    BrZsSceneRenderBegin(world, camera, colour_buffer);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
    v1db.rendering = 0;
    v1db.render_root = NULL;
#else
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }
    BrZsSceneRenderBegin(world, camera, colour_buffer);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }
    v1db.rendering = 0;
    v1db.render_root = NULL;
#endif
}

// FUNCTION: CARMA2_HW 0x00522c70
br_primitive_cbfn* C2_HOOK_CDECL BrZsPrimitiveCallbackSet(br_primitive_cbfn* new_cbfn) {
    br_primitive_cbfn* old_cbfn;

    old_cbfn = v1db.primitive_call;
    v1db.primitive_call = new_cbfn;
    return old_cbfn;
}

// FUNCTION: CARMA2_HW 0x00522c80
void C2_HOOK_CDECL BrZbsSceneRenderBegin(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer, br_pixelmap* depth_buffer) {
    br_camera* camera_data;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaMJDeferredTake(C2MJ_HUD_SCENE_BEGIN);
#endif

    v1db.rendering = BR_ZB_RENDERING | BR_ZS_RENDERING;
    v1db.render_root = world;
    v1db.colour_buffer = colour_buffer;

    SetOrigin(colour_buffer);
    SetViewport(colour_buffer);

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)colour_buffer);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)NULL);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_DEPTH_BUFFER_O, (uintptr_t)depth_buffer);
    v1db.heap.current = v1db.heap.base;
    camera_data = camera->type_data;
    v1db.default_order_table->max_z = camera_data->yon_z;
    v1db.default_order_table->min_z = camera_data->hither_z;
    v1db.default_order_table->visits = 0;
    v1db.order_table_list = NULL;
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_V1ORDER_TABLE_P, (uintptr_t)v1db.default_order_table);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_V1PRIMITIVE_HEAP_P, (uintptr_t)&v1db.heap);
    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_HIDDEN_SURFACE, 0, BRT_TYPE_T, BRT_BUCKET_AND_BUFFER);
    v1db.default_render_data = v1db.default_order_table;
    BrDbSceneRenderBegin(world, camera);
}

// FUNCTION: CARMA2_HW 0x00522ea0
void C2_HOOK_CDECL BrZbsSceneRenderAdd(br_actor* tree) {

    sceneRenderAdd(tree);
}

// FUNCTION: CARMA2_HW 0x00522eb0
void C2_HOOK_CDECL BrZbsSceneRenderEnd(void) {

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
#ifndef CARPOCALYPSE2_MATCHING
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }
#endif
    v1db.rendering = 0;
    v1db.render_root = NULL;
}

// FUNCTION: CARMA2_HW 0x00522f30
void C2_HOOK_CDECL BrZbsSceneRender(br_actor* world, br_actor* camera, br_pixelmap* colour_buffer, br_pixelmap* depth_buffer) {
#ifdef CARPOCALYPSE2_MATCHING
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }
    BrZbsSceneRenderBegin(world, camera, colour_buffer, depth_buffer);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
    v1db.rendering = 0;
    v1db.render_root = NULL;
#else
    br_actor* child;
    br_model* model;
    br_material* material;
    void* render_data;
    br_uint_8 style;
    br_uint_16 ttype;

    if (v1db.renderer == NULL) {
        return;
    }
    BrZbsSceneRenderBegin(world, camera, colour_buffer, depth_buffer);

    model = v1db.default_model;
    if (world->model) {
        model = world->model;
    }
    material = v1db.default_material;
    if (world->material) {
        material = world->material;
    }
    render_data = v1db.default_render_data;
    if (world->render_data) {
        render_data = world->render_data;
    }
    style = 0;
    if (world->render_style) {
        style = world->render_style;
    }
    ttype = v1db.ttype;

    child = world->children;
    while (child) {
        actorRender(child, model, material, render_data, style, ttype);
        child = child->next;
    }

    v1db.renderer->dispatch->_partSet(v1db.renderer, BRT_OUTPUT, 0, BRT_COLOUR_BUFFER_O, (uintptr_t)v1db.colour_buffer);
    if (v1db.format_buckets == NULL) {
        BrFailure("Renderer does not support buckets");
    }
    if (v1db.primary_order_table != NULL) {
        RenderPrimaryOrderTable();
    } else {
        RenderOrderTableList();
    }
    v1db.renderer->dispatch->_flush(v1db.renderer, 0);
    if (v1db.renderer->dispatch->_sceneEnd != NULL) {
        v1db.renderer->dispatch->_sceneEnd(v1db.renderer);
    }
    v1db.rendering = 0;
    v1db.render_root = NULL;
#endif
}

// FUNCTION: CARMA2_HW 0x00523040
void C2_HOOK_CDECL BrZbModelRender(br_actor* actor, br_model* model, br_material* material, br_uint_8 style, int on_screen, int use_custom) {

    BrDbModelRender(actor, model, material, NULL, style, on_screen, use_custom);
}

// FUNCTION: CARMA2_HW 0x00523070
void C2_HOOK_CDECL BrZsModelRender(br_actor* actor, br_model* model, br_material* material, br_order_table* order_table, br_uint_8 style, int on_screen, int use_custom) {

    BrDbModelRender(actor, model, material, order_table, style, on_screen, use_custom);
}

// FUNCTION: CARMA2_HW 0x005230a0
br_renderbounds_cbfn* C2_HOOK_CDECL BrZbRenderBoundsCallbackSet(br_renderbounds_cbfn* new_cbfn) {

    if (!(v1db.zx_active & BR_ZX_ZB_ACTIVE_MASK)) {
        BrFailure("BrZbSetRenderBoundsCallback called before BrZbBegin");
        return NULL;
    }
    return BrDbSetRenderBoundsCallback(new_cbfn);
}

// FUNCTION: CARMA2_HW 0x00523100
br_renderbounds_cbfn* C2_HOOK_CDECL BrZsRenderBoundsCallbackSet(br_renderbounds_cbfn* new_cbfn) {

    if ((v1db.zx_active & BR_ZX_ZS_ACTIVE_MASK) == 0) {
        BrFailure("BrZsSetRenderBoundsCallback called before BrZsBegin");
        return NULL;
    }
    return BrDbSetRenderBoundsCallback(new_cbfn);
}
