#ifdef __vita__
#include "vita_hudjob.h"
#include "vita_hud.h"
#include "vita_widehud.h"
#include "vita_glyph.h"
#include "vita_text.h"
#include "vita_modeljobs.h"
#include "vita_video.h"
#include <stdlib.h>
#include <string.h>

extern void C2VitaLog(const char* format, ...);
extern br_scalar C2VitaMJWorkerDepthOffset, gScreenZOffset;

int C2VitaHUDRecording;
volatile int C2VitaHUDTailRunning;

enum { OP_DIAL, OP_UPLOAD, OP_BIND, OP_MATERIAL, OP_MODEL, OP_SCENE, OP_TEXT };
typedef struct {
    int kind, first, count;
    int wide; /* C2WideHUD */
    void *a, *b;
    c2_text_scene scene;
    br_scalar depth_offset;
} hud_op;
/* Written by the main thread before the submit, read by the drawing core until the next frame-start barrier. */
static hud_op ops[128];
static br_actor* refs[512];
static int op_count, ref_count;
static int draw_submitted, tail_pending;
static unsigned recorded, aborted;
/* Own root and camera: the game's HUD tree changes while the drawing core works. */
static br_actor own_root, own_camera;

int C2VitaHUDJobOn(void) {
    static int on = -1;
    if (on < 0) {
        const char* value = getenv("C2_TEST_HUDJOB");
        on = value != NULL && atoi(value) != 0;
        if (on) C2VitaLog("VITA HUDJOB: HUD and present on the drawing core\n");
    }
    return on && C2VitaModelJobsEnabled == 4;
}

static hud_op* NewOp(int kind, void* a, void* b) {
    hud_op* op;
    if (!C2VitaHUDRecording) return NULL;
    if (op_count == sizeof(ops) / sizeof(ops[0])) {
        C2VitaMJBarrierSite(C2MJ_TEXT); /* runs the list, ends the recording */
        return NULL;
    }
    op = &ops[op_count++];
    op->kind = kind;
    op->a = a;
    op->b = b;
    op->first = ref_count;
    op->count = 0;
    op->depth_offset = gScreenZOffset;
    op->wide = C2WideHUD;
    return op;
}
int C2VitaHUDRecordDial(br_pixelmap* map) { return NewOp(OP_DIAL, map, NULL) != NULL; }
int C2VitaHUDRecordUpload(br_pixelmap* map) { return NewOp(OP_UPLOAD, map, NULL) != NULL; }
int C2VitaHUDRecordBind(br_material* material, br_pixelmap* map) { return NewOp(OP_BIND, material, map) != NULL; }
int C2VitaHUDRecordMaterial(br_material* material) { return NewOp(OP_MATERIAL, material, NULL) != NULL; }
int C2VitaHUDRecordModel(br_model* model) { return NewOp(OP_MODEL, model, NULL) != NULL; }

static void OwnRoot(const br_actor* root, const br_actor* camera) {
    memset(&own_root, 0, sizeof(own_root));
    own_root.type = BR_ACTOR_NONE;
    own_root.identifier = "HUD job root";
    own_root.render_style = root->render_style;
    own_root.model = root->model;
    own_root.material = root->material;
    own_root.render_data = root->render_data;
    own_root.t = root->t;
    own_camera = *camera;
    own_camera.next = own_camera.children = own_camera.parent = NULL;
    own_camera.prev = NULL;
    BrActorAdd(&own_root, &own_camera);
}
int C2VitaHUDRecordScene(br_actor* root, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth, br_actor* strings) {
    hud_op* op;
    br_actor *child, *string;
    int count = 0, fits = camera->parent == root;
    if (!C2VitaHUDRecording) return 0;
    for (child = root->children; child != NULL; child = child->next) {
        if (child == strings) {
            /* its children are put directly under the root: only if it adds nothing itself */
            fits = fits && child->type == BR_ACTOR_NONE && child->model == NULL && child->material == NULL
                && child->render_data == NULL && child->render_style == BR_RSTYLE_DEFAULT
                && (child->t.type == BR_TRANSFORM_IDENTITY || (child->t.type == BR_TRANSFORM_TRANSLATION
                    && child->t.t.translate.t.v[0] == 0.f && child->t.t.translate.t.v[1] == 0.f
                    && child->t.t.translate.t.v[2] == 0.f));
            for (string = child->children; string != NULL; string = string->next) count++;
        } else {
            count++;
        }
    }
    if (!fits || ref_count + count > (int)(sizeof(refs) / sizeof(refs[0]))) {
        C2VitaMJBarrierSite(C2MJ_HUD_SCENE_BEGIN);
        return 0;
    }
    op = NewOp(OP_SCENE, NULL, NULL);
    if (op == NULL) return 0;
    for (child = root->children; child != NULL; child = child->next) {
        if (child == camera) continue;
        if (child == strings) {
            for (string = child->children; string != NULL; string = string->next) refs[ref_count++] = string;
        } else {
            refs[ref_count++] = child;
        }
    }
    op->count = ref_count - op->first;
    op->scene.root = root; op->scene.camera = camera;
    op->scene.colour = colour; op->scene.depth = depth;
    op->scene.x = colour->origin_x; op->scene.y = colour->origin_y;
    op->scene.bx = colour->base_x; op->scene.by = colour->base_y;
    op->scene.w = colour->width; op->scene.h = colour->height;
    return 1;
}
int C2VitaHUDRecordTextBegin(const c2_text_scene* scene) {
    hud_op* op;
    if (C2VitaHUDRecording && ref_count + 128 > (int)(sizeof(refs) / sizeof(refs[0]))) {
        C2VitaMJBarrierSite(C2MJ_TEXT); /* now, not between the pages of a kept text */
    }
    op = NewOp(OP_TEXT, NULL, NULL);
    if (op == NULL) return 0;
    op->scene = *scene;
    return 1;
}
/* A page of the text scene begun last. */
int C2VitaHUDRecordTextPage(br_actor* page) {
    if (!C2VitaHUDRecording) return 0;
    if (op_count == 0 || ops[op_count - 1].kind != OP_TEXT) { /* a material was updated in between */
        hud_op* op;
        int i;
        for (i = op_count - 1; i >= 0 && ops[i].kind != OP_TEXT; i--) {}
        if (i < 0 || (op = NewOp(OP_TEXT, NULL, NULL)) == NULL) {
            C2VitaMJBarrierSite(C2MJ_TEXT);
            return 0;
        }
        op->scene = ops[i].scene;
    }
    if (ref_count == sizeof(refs) / sizeof(refs[0])) {
        C2VitaMJBarrierSite(C2MJ_TEXT);
        return 0;
    }
    refs[ref_count++] = page;
    ops[op_count - 1].count++;
    return 1;
}

static void RunScene(const hud_op* op) {
    br_pixelmap* pm = op->scene.colour;
    int x = pm->origin_x, y = pm->origin_y, bx = pm->base_x, by = pm->base_y, w = pm->width, h = pm->height, i;
    pm->origin_x = op->scene.x; pm->origin_y = op->scene.y;
    pm->base_x = op->scene.bx; pm->base_y = op->scene.by;
    pm->width = op->scene.w; pm->height = op->scene.h;
    OwnRoot(op->scene.root, op->scene.camera);
    if (op->wide) C2WideHUDSceneBegin(pm);
    if (op->kind == OP_SCENE) {
        /* BrActorAdd puts each one in front of the others */
        for (i = op->count - 1; i >= 0; i--) {
            br_actor* a = refs[op->first + i];
            if (a->parent != NULL) BrActorRemove(a); /* the list runs before the main thread took them out */
            BrActorAdd(&own_root, a);
        }
        BrZbSceneRender(&own_root, &own_camera, pm, op->scene.depth);
        for (i = 0; i < op->count; i++) BrActorRemove(refs[op->first + i]);
    } else if (op->count > 0) {
        BrZbSceneRenderBegin(&own_root, &own_camera, pm, op->scene.depth);
        for (i = 0; i < op->count; i++) {
            br_actor* a = refs[op->first + i];
            BrActorAdd(&own_root, a);
            BrZbSceneRenderAdd(a);
            BrActorRemove(a);
        }
        BrZbSceneRenderEnd();
    }
    if (op->wide) C2WideHUDSceneEnd();
    pm->origin_x = x; pm->origin_y = y; pm->base_x = bx; pm->base_y = by; pm->width = w; pm->height = h;
}
static void RunOps(void) {
    int i;
    for (i = 0; i < op_count; i++) {
        const hud_op* op = &ops[i];
        C2VitaMJWorkerDepthOffset = op->depth_offset;
        switch (op->kind) {
        case OP_DIAL: C2VitaHUDUpdateMap(op->a); break;
        case OP_UPLOAD: C2VitaHUDMapUpload(op->a); break;
        case OP_BIND: C2VitaHUDUpdateMaterial(op->a, op->b); break;
        case OP_MATERIAL: BrMaterialUpdate(op->a, BR_MATU_ALL); break;
        case OP_MODEL: BrModelUpdate(op->a, BR_MODU_VERTICES); break;
        default: RunScene(op); break;
        }
    }
    op_count = ref_count = 0;
}

int C2VitaHUDRecordBegin(void) {
    if (!C2VitaMJTailReady()) return 0;
    op_count = ref_count = draw_submitted = 0;
    C2VitaHUDRecording = 1;
    recorded++;
    return 1;
}
void C2VitaHUDRecordAbort(void) {
    C2VitaHUDRecording = 0;
    if (++aborted <= 20 || aborted % 100 == 0)
        C2VitaLog("VITA HUDJOB drawn directly: %u of %u, asked for by %p\n", aborted, recorded, C2VitaMJLastCaller());
    RunOps();
    C2VitaTextSceneReopen();
}
static void TailDraw(void) {
    C2VitaHUDTailRunning = 1;
    RunOps();
    C2VitaHUDTailRunning = 0;
}
void C2VitaHUDSubmitDraw(void) {
    if (!C2VitaHUDRecording) return;
    C2VitaHUDRecording = 0;
    draw_submitted = C2VitaMJTail(TailDraw, 0);
    if (!draw_submitted) {
        C2VitaMJBarrierSite(C2MJ_HUD_SCENE_BEGIN);
        RunOps();
    }
}
static br_pixelmap *present_screen, *present_back;
static void TailPresent(void) { BrPixelmapDoubleBuffer(present_screen, present_back); }
int C2VitaHUDSubmitPresent(br_pixelmap* screen, br_pixelmap* back) {
    if (!draw_submitted) return 0;
    draw_submitted = 0;
    present_screen = screen;
    present_back = back;
    C2VitaVideoPipelinePrepare();
    if (!C2VitaMJTail(TailPresent, 1)) return 0;
    tail_pending = 1;
    return 1;
}
int C2VitaHUDTailPending(void) { return tail_pending; }
void C2VitaHUDTailJoined(void) {
    extern void C2VitaGlyphFrameEnd(void);
    if (!tail_pending) return;
    tail_pending = 0;
    C2VitaGlyphFrameEnd(); /* the texts' models are free again */
}
#endif
