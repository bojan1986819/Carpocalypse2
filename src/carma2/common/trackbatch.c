#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#include "sdl3/vita_modeljobs.h"
#endif
/* Port: static track batching.
 *
 * The track is split into columns of small models, and BRender draws every model as one draw per
 * material, so a race frame issues several hundred tiny draws (most under 10 faces) whose CPU cost
 * is almost all per-draw overhead. After the track has loaded, the opaque faces of the fixed track
 * models of each block of columns (by default one block: the whole track) are copied, in world space, into merged models,
 * which BRender prepares as one draw per material. RenderTrack draws the blocks overlapping the
 * visible columns. For a merged model BrDbModelRender draws a substitute holding only its
 * remaining faces (those the renderer draws blended, which must stay in its sorted transparent
 * pass), or nothing. The original models stay in the actor tree and keep being used for collision,
 * picking and everything else; only what is drawn changes.
 *
 * Only models that never change are merged: not non-car or smashable objects ('&' actors), not
 * animated (groovidelic) actors, not custom or hidden models. If a merged model is updated or its
 * actor changes model or render style (or a smashable object moves) during the race, its faces are
 * taken out of its block, which is prepared again, and its original is drawn again. TRACKBATCH.OFF (Vita) or C2_TEST_NOBATCH (desktop) disables it. */
#include "trackbatch.h"
#include "loadprof.h"

#ifndef CARPOCALYPSE2_MATCHING
#include "brender/brender.h"
#include "carpocalypse2_types.h"
#include "globvars.h"
#include "world.h"
#include "errors.h"
#ifdef __vita__
#include "sdl3/vita_perf.h"
#include "sdl3/vita_helper.h"
#include "sdl3/vita_hudjob.h"
extern void C2VitaInvalidateTraversal(void);
#endif

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BATCH_VERTICES 60000
#define MAX_BATCH_FACES 60000

typedef struct {
    br_actor* actor;
    br_model* model;
    br_model* substitute; /* the faces still drawn per model (blended ones), or NULL */
    br_uint_8 style;
    int block;
    int opaque_faces;
    br_actor* parent;   /* smashables: knocked off or removed when this changes */
    br_transform t;     /* smashables: moved when this changes */
    int face_first;     /* where its faces start in its block's model (as built) */
    int model_changed;  /* its model was updated (BrModelUpdate -> C2TrackBatchModelChanged) */
    int column;         /* index of the column it was collected from (column draw lists) */
    int glass_faces;    /* its sorted blended faces drawn by the glass model (0: none there) */
    int glass_first;    /* where they start in the glass model (as built) */
    br_matrix34 world;  /* its model-to-world matrix when merged (test check) */
} tBatch_source;

typedef struct {
    br_actor* actor;
    br_model* model;
    int first_source;
    int count_sources;
    int x0, z0, x1, z1; /* columns covered, inclusive */
    int enabled;
    int smash; /* a block of smashable objects (C2_TEST_AB=smashbatch toggles these) */
    int nfaces; /* faces of its model as built */
} tBatch_block;

static int gSmash_on = 1;


static int BlockActive(const tBatch_block* pBlock) {
    return pBlock->enabled && (!pBlock->smash || gSmash_on);
}

static tBatch_block* gBlocks;
static int gCount_blocks;
static tBatch_source* gSources;
static int gCount_sources;
static int gCapacity_sources;

/* pointer -> int, open addressing (actors -> source index, materials -> transparency) */
typedef struct {
    const void** keys;
    int* values;
    unsigned int size;
} tPointer_map;

static tPointer_map gActor_map;
static tPointer_map gMaterial_map;

/* Column draw lists.
 *
 * With the track merged, most actors of a column draw nothing themselves, but walking them (some
 * thousand actors a frame, each a cache miss or several) still cost the Vita about 3 ms. Each
 * column therefore keeps the list of its actors that do draw: the model actors not wholly drawn by
 * a block (those keeping blended faces, objects taken out of their block, animated and unmerged
 * things) and the actors that set a render style for their children. Only these are handed to
 * BRender, in tree order; BrZbsSceneRenderAdd works out their ancestors' transforms, material and
 * model as the walk from the column would, and walks their own subtrees as before.
 *
 * A list is built again when its column changes: actors added, removed or freed in it
 * (C2TrackBatchActorChanged), a source of it taken out of its block or its model updated. Writes
 * straight into actor fields are not announced, so a few visible columns are walked again each
 * frame and compared with what their list was built from (a signature of every actor's model,
 * style and links); a difference is logged and the list rebuilt. C2_TEST_OFF bit 1 switches the
 * lists off. */
typedef struct {
    br_actor* column;
    br_actor** roots;
    int count_roots;
    int capacity_roots;
    unsigned signature;
    int valid;
} tColumn_list;

static tColumn_list* gColumn_lists;
static int gColumns_x, gColumns_z;
static tPointer_map gColumn_map;
static unsigned gColumn_poll_at;
static unsigned gColumn_stats[4]; /* built, polled, poll mismatches, roots drawn */

static void InvalidateColumn(int pColumn) {
    if (gColumn_lists != NULL && pColumn >= 0 && pColumn < gColumns_x * gColumns_z) {
        gColumn_lists[pColumn].valid = 0;
    }
}

static void InvalidateAllColumns(void) {
    int i;
    if (gColumn_lists != NULL) {
        for (i = 0; i < gColumns_x * gColumns_z; i++) {
            gColumn_lists[i].valid = 0;
        }
    }
}

static unsigned int HashPointer(const void* p) {
    uintptr_t v = (uintptr_t)p;
    v ^= v >> 16;
    v *= 0x45d9f3bu;
    v ^= v >> 13;
    return (unsigned int)v;
}

static int MapInit(tPointer_map* pMap, unsigned int pEntries) {
    for (pMap->size = 64; pMap->size < pEntries * 2; pMap->size *= 2) {
    }
    pMap->keys = calloc(pMap->size, sizeof(void*));
    pMap->values = calloc(pMap->size, sizeof(int));
    return pMap->keys != NULL && pMap->values != NULL;
}

static void MapFree(tPointer_map* pMap) {
    free((void*)pMap->keys);
    free(pMap->values);
    pMap->keys = NULL;
    pMap->values = NULL;
    pMap->size = 0;
}

static void MapPut(tPointer_map* pMap, const void* pKey, int pValue) {
    unsigned int i = HashPointer(pKey) & (pMap->size - 1);
    while (pMap->keys[i] != NULL && pMap->keys[i] != pKey) {
        i = (i + 1) & (pMap->size - 1);
    }
    pMap->keys[i] = pKey;
    pMap->values[i] = pValue;
}

static int MapGet(const tPointer_map* pMap, const void* pKey) {
    unsigned int i;
    if (pMap->size == 0) {
        return -1;
    }
    i = HashPointer(pKey) & (pMap->size - 1);
    while (pMap->keys[i] != NULL) {
        if (pMap->keys[i] == pKey) {
            return pMap->values[i];
        }
        i = (i + 1) & (pMap->size - 1);
    }
    return -1;
}

/* SMASHBATCH.OFF (Vita) / C2_TEST_NOSMASHBATCH: smashable objects are not batched */
static int SmashDisabled(void) {
#ifdef __vita__
    FILE* f = fopen("ux0:/data/c2port/SMASHBATCH.OFF", "rb");
    if (f != NULL) {
        fclose(f);
        return 1;
    }
    return 0;
#else
    return getenv("C2_TEST_NOSMASHBATCH") != NULL;
#endif
}

static int Disabled(void) {
#ifdef __vita__
    FILE* f = fopen("ux0:/data/c2port/TRACKBATCH.OFF", "rb");
    if (f != NULL) {
        fclose(f);
        return 1;
    }
    return 0;
#else
    return getenv("C2_TEST_NOBATCH") != NULL;
#endif
}

/* How the GL renderer draws this material: 0 opaque (merged into the blocks), 1 in its sorted
 * transparent pass (as glrend decides it, RGBA 4444 textures are blended when any pixel is not
 * opaque and 32-bit RGBA ones always), 2 out of depth order. */
static int ComputeTransparent(const br_material* pMaterial) {
    const br_pixelmap* map;
    int x, y, cutout;

    if (pMaterial->flags & (BR_MATF_FORCE_FRONT | BR_MATF_FORCE_BACK)) {
        return 2; /* drawn at once, out of depth order: neither merged nor sorted */
    }
    if (pMaterial->opacity != 255 || pMaterial->index_blend != NULL) {
        return 1;
    }
    map = pMaterial->colour_map;
    if (map == NULL) {
        return 0;
    }
    if (map->type == BR_PMT_RGBA_8888 || map->type == BR_PMT_ARGB_8888) {
        return 1;
    }
    if (map->type != BR_PMT_RGBA_4444) {
        return 0;
    }
    if (map->pixels == NULL) {
        return 1;
    }
    /* alpha only 0 or 15 is a cut-out, drawn unblended (glrend sbuffer.c): opaque here too */
    cutout = getenv("C2_TEST_NOCUTOUT") == NULL;
    for (y = 0; y < map->height; y++) {
        const br_uint_16* row = (const br_uint_16*)((const br_uint_8*)map->pixels + (size_t)(map->base_y + y) * map->row_bytes) + map->base_x;
        for (x = 0; x < map->width; x++) {
            if ((row[x] >> 12) != 0xf && ((row[x] >> 12) != 0 || !cutout)) {
                return 1;
            }
        }
    }
    return 0;
}

/* For others that merge geometry (smashing.c): 0 = drawn opaque. Reads the texture: remember the answer. */
int C2MaterialClass(const br_material* pMaterial) {
    return ComputeTransparent(pMaterial);
}

static int IsTransparent(const br_material* pMaterial) {
    int known;

    if (pMaterial == NULL) {
        return 0;
    }
    known = MapGet(&gMaterial_map, pMaterial);
    if (known < 0) {
        known = ComputeTransparent(pMaterial);
        MapPut(&gMaterial_map, pMaterial, known);
    }
    return known;
}

static br_material* InheritedMaterial(br_actor* pActor) {
    br_actor* a;
    for (a = pActor; a != NULL; a = a->parent) {
        if (a->material != NULL) {
            return a->material;
        }
    }
    return NULL;
}

static int IsGrooved(const br_actor* pActor) {
    int i;
    for (i = 0; i < gGroovidelics_array_size; i++) {
        if (gGroovidelics_array[i].actor == pActor) {
            return 1;
        }
    }
    return 0;
}

static int Eligible(br_actor* pActor) {
    br_model* model = pActor->model;

    if (pActor->type != BR_ACTOR_MODEL || model == NULL) {
        return 0;
    }
    if (pActor->render_style != BR_RSTYLE_DEFAULT && pActor->render_style != BR_RSTYLE_FACES) {
        return 0;
    }
    if (model->flags & (BR_MODF_CUSTOM | BR_MODF_PREPREPARED)) {
        return 0;
    }
    if (model->nfaces == 0 || model->nvertices == 0 || model->faces == NULL || model->vertices == NULL || model->prepared == NULL) {
        return 0;
    }
    return model->nvertices <= MAX_BATCH_VERTICES && model->nfaces <= MAX_BATCH_FACES;
}

static int CountOpaque(br_actor* pActor, br_model* pModel) {
    br_material* inherited = InheritedMaterial(pActor);
    int f, opaque = 0;

    for (f = 0; f < pModel->nfaces; f++) {
        opaque += !IsTransparent(pModel->faces[f].material != NULL ? pModel->faces[f].material : inherited);
    }
    return opaque;
}

static int CountSorted(br_actor* pActor, br_model* pModel) {
    br_material* inherited = InheritedMaterial(pActor);
    int f, sorted = 0;

    for (f = 0; f < pModel->nfaces; f++) {
        sorted += IsTransparent(pModel->faces[f].material != NULL ? pModel->faces[f].material : inherited) == 1;
    }
    return sorted;
}

static int gGlass_on; /* sorted blended faces go into the glass model (Vita; C2_TEST_OFF bit 4 off) */

static void AddSource(br_actor* pActor) {
    br_model* model = pActor->model;
    int opaque = CountOpaque(pActor, model);

    if (opaque == 0 && (!gGlass_on || CountSorted(pActor, model) == 0)) {
        return; /* nothing to merge */
    }
    if (gCount_sources == gCapacity_sources) {
        int capacity = gCapacity_sources ? gCapacity_sources * 2 : 256;
        tBatch_source* grown = realloc(gSources, capacity * sizeof(tBatch_source));
        if (grown == NULL) {
            return;
        }
        gSources = grown;
        gCapacity_sources = capacity;
    }
    memset(&gSources[gCount_sources], 0, sizeof(tBatch_source));
    gSources[gCount_sources].actor = pActor;
    gSources[gCount_sources].model = model;
    gSources[gCount_sources].style = pActor->render_style;
    gSources[gCount_sources].block = -1;
    gSources[gCount_sources].opaque_faces = opaque;
    gSources[gCount_sources].parent = pActor->parent;
    gSources[gCount_sources].t = pActor->t;
    gCount_sources++;
}

/* Collects the eligible model actors of a column subtree. */
static void Collect(br_actor* pActor) {
    br_actor* child;

    if (pActor->identifier != NULL && pActor->identifier[0] == '&') {
        return; /* non-car / smashable object and everything attached to it */
    }
    if (pActor->render_style == BR_RSTYLE_NONE || IsGrooved(pActor)) {
        return;
    }
    if (Eligible(pActor)) {
        AddSource(pActor);
    }
    for (child = pActor->children; child != NULL; child = child->next) {
        Collect(child);
    }
}

/* Collects the smashable objects ('&' actors) of a column subtree that can be merged: childless,
 * not animated (groovidelic), drawn normally. They are batched in small blocks of their own; any
 * change to one (smashed, swapped model, knocked off, moved) switches its block off. */
static void CollectSmash(br_actor* pActor) {
    br_actor* child;

    if (pActor->render_style == BR_RSTYLE_NONE || IsGrooved(pActor)) {
        return;
    }
    if (pActor->identifier != NULL && pActor->identifier[0] == '&') {
        if (pActor->children == NULL && Eligible(pActor)) {
            AddSource(pActor);
        }
        return;
    }
    for (child = pActor->children; child != NULL; child = child->next) {
        CollectSmash(child);
    }
}

/* Copies the faces of pSource whose class (ComputeTransparent) is in the bit mask pClasses into
 * pDest (vertices are copied whole, positions and normals transformed by pMatrix when given). */
static void CopyFaces(br_model* pDest, int* pV_at, int* pF_at, const tBatch_source* pSource, const br_matrix34* pMatrix, int pClasses) {
    br_model* src = pSource->model;
    br_material* inherited = InheritedMaterial(pSource->actor);
    int v, f;

    for (v = 0; v < src->nvertices; v++) {
        br_vertex* dst = &pDest->vertices[*pV_at + v];
        *dst = src->vertices[v];
        if (pMatrix != NULL) {
            BrMatrix34ApplyP(&dst->p, &src->vertices[v].p, pMatrix);
            BrMatrix34ApplyV((br_vector3*)&dst->n, (const br_vector3*)&src->vertices[v].n, pMatrix);
        }
    }
    for (f = 0; f < src->nfaces; f++) {
        br_material* m = src->faces[f].material != NULL ? src->faces[f].material : inherited;
        br_face* dst;
        if (!((1 << IsTransparent(m)) & pClasses)) {
            continue;
        }
        dst = &pDest->faces[(*pF_at)++];
        *dst = src->faces[f];
        dst->vertices[0] = (br_uint_16)(src->faces[f].vertices[0] + *pV_at);
        dst->vertices[1] = (br_uint_16)(src->faces[f].vertices[1] + *pV_at);
        dst->vertices[2] = (br_uint_16)(src->faces[f].vertices[2] + *pV_at);
        if (pMatrix != NULL && dst->material == NULL) {
            dst->material = inherited;
        }
    }
    *pV_at += src->nvertices;
}

/* The merged model of gSources[first .. first + count) (those of block pOnly_block, if not -1):
 * their opaque faces in world space. */
static int gBuilt_faces; /* faces of the last BuildBlockModel (prepared models keep none) */
static int gBuilt_empty; /* the last BuildBlockModel had no faces to merge: no model, not a failure */

static br_model* BuildBlockModel(int pFirst, int pCount, int pOnly_block) {
    int nvertices = 0, nfaces = 0, i, v_at = 0, f_at = 0;
    br_model* model;

    for (i = pFirst; i < pFirst + pCount; i++) {
        if (pOnly_block >= 0 && gSources[i].block != pOnly_block) {
            continue;
        }
        /* counted again: CopyFaces below copies exactly these */
        gSources[i].opaque_faces = CountOpaque(gSources[i].actor, gSources[i].model);
        if (gSources[i].opaque_faces != 0) {
            nvertices += gSources[i].model->nvertices;
        }
        nfaces += gSources[i].opaque_faces;
    }
    gBuilt_faces = nfaces;
    gBuilt_empty = nfaces == 0;
    if (gBuilt_empty) {
        return NULL;
    }
    unsigned long long note_t = C2LoadDetail() ? C2LoadMicros() : 0;
    model = BrModelAllocate("C2 track batch", nvertices, nfaces);
    if (model == NULL) {
        return NULL;
    }
    for (i = pFirst; i < pFirst + pCount; i++) {
        br_matrix34 m;
        if (pOnly_block >= 0 && gSources[i].block != pOnly_block) {
            continue;
        }
        BrActorToActorMatrix34(&m, gSources[i].actor, gUniverse_actor);
        gSources[i].face_first = f_at;
        gSources[i].world = m;
        if (gSources[i].opaque_faces == 0) {
            continue;
        }
        CopyFaces(model, &v_at, &f_at, &gSources[i], &m, 1);
    }
    /* keep every source's own vertices: welding coincident vertices across sources would change
     * their shared normals */
    model->flags = BR_MODF_DONT_WELD;
    if (getenv("C2_TEST_BLOCKIMMEDIATE") == NULL) {
        /* drawn from GPU buffers built once (the renderer's stored geometry), not from the prepared
         * data each frame; the prepared faces stay, so HideFaces can edit them */
        model->flags |= BR_MODF_FACES_ONLY;
    }
    if (C2LoadDetail()) { unsigned long long now_ = C2LoadMicros(); C2LoadNote("batch-copy", now_ - note_t); note_t = now_; }
    BrModelAdd(model);
    if (C2LoadDetail()) C2LoadNote("batch-prepare", C2LoadMicros() - note_t);
    return model;
}

/* The faces a merged source still draws itself, in its own space: those out of depth order, and
 * the sorted blended ones unless the glass model draws them. */
static br_model* BuildSubstitute(const tBatch_source* pSource) {
    int nfaces = pSource->model->nfaces - pSource->opaque_faces - pSource->glass_faces;
    int v_at = 0, f_at = 0;
    br_model* model;

    if (nfaces <= 0) {
        return NULL;
    }
    model = BrModelAllocate("C2 track batch rest", pSource->model->nvertices, nfaces);
    if (model == NULL) {
        return NULL;
    }
    CopyFaces(model, &v_at, &f_at, pSource, NULL, pSource->glass_faces != 0 ? 4 : 6);
    model->flags = pSource->model->flags & ~(C2_MODF_BATCHED | BR_MODF_UPDATEABLE);
    BrModelAdd(model);
    return model;
}

static void LogBatch(const char* pFormat, int pA, int pB, unsigned int pC, int pD) {
    dr_dprintf(pFormat, pA, pB, pC, pD);
#ifdef __vita__
    {
        extern void C2VitaLog(const char* format, ...);
        char line[256];
        snprintf(line, sizeof(line), pFormat, pA, pB, pC, pD);
        C2VitaLog("%s\n", line);
    }
#endif
}

/* Splits gSources[pFirst ..) into merged block models under the 16-bit vertex/face limits. */
static void MakeBlocks(int pFirst, int pCapacity, int pX0, int pZ0, int pX1, int pZ1, int pSmash, unsigned int* pFaces, int* pSubstitutes) {
    int at = pFirst, i;

    while (at < gCount_sources && gCount_blocks < pCapacity) {
        int end = at, nv = 0, nf = 0;
        tBatch_block* block = &gBlocks[gCount_blocks];

        while (end < gCount_sources && nv + gSources[end].model->nvertices <= MAX_BATCH_VERTICES
                && nf + gSources[end].opaque_faces <= MAX_BATCH_FACES) {
            if (gSources[end].opaque_faces != 0) {
                nv += gSources[end].model->nvertices;
            }
            nf += gSources[end].opaque_faces;
            end++;
        }
        block->model = BuildBlockModel(at, end - at, -1);
        block->nfaces = gBuilt_faces;
        if (block->model == NULL && !gBuilt_empty) {
            gCount_sources = at; /* drop these sources: their originals keep drawing */
            break;
        }
        (void)pSubstitutes; /* built by C2TrackBatchBuild, after the glass model */
        if (block->model != NULL) { /* a block of glass-only objects has nothing merged to draw */
#ifdef __vita__
            if (block->model->stored != NULL) {
                extern void StoredGLSetGroupCulling(void* self);
                StoredGLSetGroupCulling(block->model->stored);
            }
#endif
            block->actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
            block->actor->model = block->model;
            block->actor->render_style = BR_RSTYLE_DEFAULT;
        }
        block->first_source = at;
        block->count_sources = end - at;
        block->x0 = pX0;
        block->z0 = pZ0;
        block->x1 = pX1;
        block->z1 = pZ1;
        block->enabled = 1;
        block->smash = pSmash;
        for (i = at; i < end; i++) {
            gSources[i].block = gCount_blocks;
            gSources[i].model->flags |= C2_MODF_BATCHED;
        }
        *pFaces += nf;
        gCount_blocks++;
        at = end;
    }
    /* sources past a failed block were dropped above; any left over (no block capacity) too */
    if (at < gCount_sources) {
        gCount_sources = at;
    }
}

#ifdef __vita__
/* The glass model.
 *
 * The blended faces of the merged objects (windows, fences, foliage) used to stay with their
 * objects: some forty to a hundred small models a frame, each walked, set up and copied into the
 * sorted transparent pass, about 4 ms of a Vita frame. They are fixed, so they are copied once, in
 * world space, into one stored model whose prepared groups (one per material) are cut into items:
 * the run of faces of one object in one group. The renderer culls and depth-sorts the items and
 * draws each straight from the model's GPU buffers (glrend GLQueueTransparentItems); an object
 * that changes has its items switched off and draws itself again. */
#include "../../brender/drivers/glrend/vita_items.h"
static br_model* gGlass_model;
static br_actor* gGlass_actor;
static vita_transparent_item* gGlass_items;
static int gGlass_count;
static int* gGlass_owner; /* the source of each face of the glass model as built */
static int gGlass_faces;
extern void StoredGLMarkIndexRefresh(void* pStored);

/* The source draws itself again: its faces in the glass model become degenerate (the GPU skips
 * them) and the model's index buffer is uploaded again; items may span several sources. */
static void GlassSourceOff(int pSource) {
    v11model* prepared;
    int g, f, hidden = 0;

    if (gSources[pSource].glass_faces == 0 || gGlass_model == NULL || gGlass_model->prepared == NULL) {
        return;
    }
    gSources[pSource].glass_faces = 0;
    prepared = (v11model*)gGlass_model->prepared;
    for (g = 0; g < prepared->ngroups; g++) {
        v11group* group = &prepared->groups[g];
        for (f = 0; f < group->nfaces; f++) {
            if (group->face_user[f] < gGlass_faces && gGlass_owner[group->face_user[f]] == pSource) {
                group->faces[f].vertices[1] = group->faces[f].vertices[0];
                group->faces[f].vertices[2] = group->faces[f].vertices[0];
                hidden++;
            }
        }
    }
    if (hidden != 0 && gGlass_model->stored != NULL) {
        StoredGLMarkIndexRefresh(gGlass_model->stored);
    }
}

/* Joins neighbouring items of a group (objects of one column with the same material follow each
 * other in the index buffer) while their common bounding sphere stays small: they are then sorted
 * and drawn as one surface. The limit keeps the depth order against cars and smoke fine enough. */
static int MergeGlassItems(vita_transparent_item* pItems, int pCount, float pLimit) {
    int i, out = 0;

    for (i = 0; i < pCount; i++) {
        vita_transparent_item* a = out > 0 ? &pItems[out - 1] : NULL;
        const vita_transparent_item* b = &pItems[i];
        if (a != NULL && a->group == b->group && a->first_index + a->index_count == b->first_index) {
            float dx = b->centre[0] - a->centre[0], dy = b->centre[1] - a->centre[1], dz = b->centre[2] - a->centre[2];
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d + b->radius <= a->radius) {
                a->index_count += b->index_count; /* b lies inside a */
                a->user = -1;
                continue;
            }
            if (d + a->radius <= b->radius) {
                if (b->radius <= pLimit) { /* a lies inside b */
                    a->centre[0] = b->centre[0]; a->centre[1] = b->centre[1]; a->centre[2] = b->centre[2];
                    a->radius = b->radius;
                    a->index_count += b->index_count;
                    a->user = -1;
                    continue;
                }
            } else {
                float r = (d + a->radius + b->radius) * 0.5f;
                if (r <= pLimit && d > 0.f) {
                    float t = (r - a->radius) / d;
                    a->centre[0] += dx * t; a->centre[1] += dy * t; a->centre[2] += dz * t;
                    a->radius = r;
                    a->index_count += b->index_count;
                    a->user = -1;
                    continue;
                }
            }
        }
        pItems[out++] = *b;
    }
    return out;
}

static void DisposeGlass(void) {
    if (gGlass_actor != NULL) {
        gGlass_actor->model = NULL;
        BrActorFree(gGlass_actor);
        gGlass_actor = NULL;
    }
    if (gGlass_model != NULL) {
        if (gGlass_model->stored != NULL) {
            StoredGLSetTransparentItems(gGlass_model->stored, NULL, 0);
        }
        BrModelRemove(gGlass_model);
        BrModelFree(gGlass_model);
        gGlass_model = NULL;
    }
    free(gGlass_items);
    gGlass_items = NULL;
    gGlass_count = 0;
    free(gGlass_owner);
    gGlass_owner = NULL;
    gGlass_faces = 0;
}

/* Builds the glass model from the sources that are in a block. Their substitutes are built
 * afterwards (BuildSubstitute leaves out what the glass draws). */
static void BuildGlass(void) {
    int i, g, f, nv = 0, nf = 0, v_at = 0, f_at = 0, count = 0, capacity = 0;
    int* owner;
    v11model* prepared;
    br_model* model;

    for (i = 0; i < gCount_sources; i++) {
        int sorted = gSources[i].block >= 0 ? CountSorted(gSources[i].actor, gSources[i].model) : 0;
        gSources[i].glass_faces = 0;
        if (sorted == 0 || nv + gSources[i].model->nvertices > MAX_BATCH_VERTICES || nf + sorted > MAX_BATCH_FACES) {
            continue;
        }
        gSources[i].glass_faces = sorted;
        nv += gSources[i].model->nvertices;
        nf += sorted;
    }
    if (nf == 0) {
        return;
    }
    model = BrModelAllocate("C2 track glass", nv, nf);
    owner = malloc(nf * sizeof(int));
    if (model == NULL || owner == NULL) {
        goto fail;
    }
    for (i = 0; i < gCount_sources; i++) {
        br_matrix34 m;
        int before = f_at;
        if (gSources[i].glass_faces == 0) {
            continue;
        }
        BrActorToActorMatrix34(&m, gSources[i].actor, gUniverse_actor);
        gSources[i].glass_first = f_at;
        CopyFaces(model, &v_at, &f_at, &gSources[i], &m, 2);
        for (f = before; f < f_at; f++) {
            owner[f] = i;
        }
    }
    model->flags = BR_MODF_DONT_WELD | BR_MODF_FACES_ONLY;
    BrModelAdd(model);
    prepared = (v11model*)model->prepared;
    if (prepared == NULL || model->stored == NULL) {
        BrModelRemove(model);
        goto fail;
    }
    for (g = 0; g < prepared->ngroups; g++) {
        v11group* group = &prepared->groups[g];
        int run_owner = -1;
        for (f = 0; f < group->nfaces; f++) {
            int o = group->face_user[f] < nf ? owner[group->face_user[f]] : -1;
            if (o < 0) {
                BrModelRemove(model);
                goto fail;
            }
            if (o != run_owner) {
                if (count == capacity) {
                    vita_transparent_item* grown;
                    capacity = capacity ? capacity * 2 : 256;
                    grown = realloc(gGlass_items, capacity * sizeof(*gGlass_items));
                    if (grown == NULL) {
                        BrModelRemove(model);
                        goto fail;
                    }
                    gGlass_items = grown;
                }
                memset(&gGlass_items[count], 0, sizeof(gGlass_items[count]));
                gGlass_items[count].group = (unsigned short)g;
                gGlass_items[count].enabled = 1;
                gGlass_items[count].first_index = (unsigned)f * 3;
                gGlass_items[count].user = o;
                count++;
                run_owner = o;
            }
            gGlass_items[count - 1].index_count += 3;
        }
    }
    /* each item's centre and reach */
    for (i = 0; i < count; i++) {
        vita_transparent_item* it = &gGlass_items[i];
        v11group* group = &prepared->groups[it->group];
        int first = (int)it->first_index / 3, faces = (int)it->index_count / 3, k;
        float sum[3] = { 0.f, 0.f, 0.f }, radius = 0.f;
        for (f = first; f < first + faces; f++) {
            for (k = 0; k < 3; k++) {
                const fmt_vertex* v = &group->vertices[group->faces[f].vertices[k]];
                sum[0] += v->p.v[0]; sum[1] += v->p.v[1]; sum[2] += v->p.v[2];
            }
        }
        it->centre[0] = sum[0] / (faces * 3); it->centre[1] = sum[1] / (faces * 3); it->centre[2] = sum[2] / (faces * 3);
        for (f = first; f < first + faces; f++) {
            for (k = 0; k < 3; k++) {
                const fmt_vertex* v = &group->vertices[group->faces[f].vertices[k]];
                float dx = v->p.v[0] - it->centre[0], dy = v->p.v[1] - it->centre[1], dz = v->p.v[2] - it->centre[2];
                float d = dx * dx + dy * dy + dz * dz;
                if (d > radius) {
                    radius = d;
                }
            }
        }
        it->radius = sqrtf(radius);
    }
    {
        float sum = 0.f, largest = 0.f;
        for (i = 0; i < count; i++) {
            sum += gGlass_items[i].radius;
            if (gGlass_items[i].radius > largest) largest = gGlass_items[i].radius;
        }
        LogBatch("TRACK BATCH: glass item radius x1000: mean %d, largest %d", (int)(sum * 1000.f / (count ? count : 1)), (int)(largest * 1000.f), 0u, 0);
    }
    {
        const char* limit = getenv("C2_TEST_GLASSR");
        int merged = MergeGlassItems(gGlass_items, count, limit != NULL ? (float)atof(limit) : 8.f);
        LogBatch("TRACK BATCH: glass items merged: %d -> %d", count, merged, 0u, 0);
        count = merged;
    }
    gGlass_owner = owner;
    gGlass_faces = nf;
    gGlass_count = count;
    gGlass_model = model;
    StoredGLSetTransparentItems(model->stored, gGlass_items, count);
    gGlass_actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
    gGlass_actor->model = model;
    gGlass_actor->render_style = BR_RSTYLE_DEFAULT;
    LogBatch("TRACK BATCH: glass model: %d faces in %d groups, %u items (%d vertices)", nf, (int)prepared->ngroups, (unsigned)count, nv);
    return;
fail:
    if (model != NULL) {
        BrModelFree(model);
    }
    free(owner);
    free(gGlass_items);
    gGlass_items = NULL;
    for (i = 0; i < gCount_sources; i++) {
        gSources[i].glass_faces = 0;
    }
    LogBatch("TRACK BATCH: glass model not built", 0, 0, 0u, 0);
}
#endif

/* Columns per side of a smashable block. Each block costs a draw per material, every source of a
 * drawn block is checked each frame, and a changed source is hidden in place (HideFaces); test:
 * C2_TEST_SMASHCELL=<n>. */
#define SMASH_CELL_DEFAULT 4

void C2TrackBatchBuild(tTrack_spec* pTrack_spec) {
    int bx, bz, i;
    int blocks_x, blocks_z;
    int capacity_blocks;
    unsigned int faces = 0;
    int substitutes = 0;

    int block_size;
    int track_sources, track_blocks;
    int smash_cell = SMASH_CELL_DEFAULT;

    C2TrackBatchDispose();
    if (pTrack_spec->columns == NULL || Disabled()) {
        return;
    }
#ifdef __vita__
    gGlass_on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 4);
#else
    gGlass_on = 0;
#endif
    /* Blocks cover the whole track by default: its opaque geometry is only some 15-20k faces, a
     * trivial load for the GPU, and one block means about one draw per track material. Geometry
     * outside the view is clipped (beyond the draw distance by the far plane, as before). */
    block_size = pTrack_spec->ncolumns_x > pTrack_spec->ncolumns_z ? pTrack_spec->ncolumns_x : pTrack_spec->ncolumns_z;
#ifndef __vita__
    if (getenv("C2_TEST_BATCHBLOCK") != NULL && atoi(getenv("C2_TEST_BATCHBLOCK")) > 0) {
        block_size = atoi(getenv("C2_TEST_BATCHBLOCK"));
    }
#endif
    if (!MapInit(&gMaterial_map, 4096)) {
        return;
    }
    if (getenv("C2_TEST_SMASHCELL") != NULL && atoi(getenv("C2_TEST_SMASHCELL")) > 0) {
        smash_cell = atoi(getenv("C2_TEST_SMASHCELL"));
    }
    blocks_x = (pTrack_spec->ncolumns_x + block_size - 1) / block_size;
    blocks_z = (pTrack_spec->ncolumns_z + block_size - 1) / block_size;
    capacity_blocks = blocks_x * blocks_z * 4
        + ((pTrack_spec->ncolumns_x + smash_cell - 1) / smash_cell) * ((pTrack_spec->ncolumns_z + smash_cell - 1) / smash_cell) * 2;
    gBlocks = calloc(capacity_blocks, sizeof(tBatch_block));
    if (gBlocks == NULL) {
        MapFree(&gMaterial_map);
        return;
    }
    for (bz = 0; bz < blocks_z; bz++) {
        for (bx = 0; bx < blocks_x; bx++) {
            int first = gCount_sources;
            int x, z;

            for (z = bz * block_size; z < (bz + 1) * block_size && z < pTrack_spec->ncolumns_z; z++) {
                for (x = bx * block_size; x < (bx + 1) * block_size && x < pTrack_spec->ncolumns_x; x++) {
                    br_actor* column = pTrack_spec->columns[z][x].actor_0x0;
                    if (column != NULL) {
                        int before = gCount_sources;
                        Collect(column);
                        for (; before < gCount_sources; before++) {
                            gSources[before].column = z * pTrack_spec->ncolumns_x + x;
                        }
                    }
                }
            }
            MakeBlocks(first, capacity_blocks, bx * block_size, bz * block_size, bx * block_size + block_size - 1,
                bz * block_size + block_size - 1, 0, &faces, &substitutes);
        }
    }
    track_sources = gCount_sources;
    track_blocks = gCount_blocks;
    if (!SmashDisabled()) {
        for (bz = 0; bz < pTrack_spec->ncolumns_z; bz += smash_cell) {
            for (bx = 0; bx < pTrack_spec->ncolumns_x; bx += smash_cell) {
                int first = gCount_sources;
                int x, z;

                for (z = bz; z < bz + smash_cell && z < pTrack_spec->ncolumns_z; z++) {
                    for (x = bx; x < bx + smash_cell && x < pTrack_spec->ncolumns_x; x++) {
                        br_actor* column = pTrack_spec->columns[z][x].actor_0x0;
                        if (column != NULL) {
                            int before = gCount_sources;
                            CollectSmash(column);
                            for (; before < gCount_sources; before++) {
                                gSources[before].column = z * pTrack_spec->ncolumns_x + x;
                            }
                        }
                    }
                }
                MakeBlocks(first, capacity_blocks, bx, bz, bx + smash_cell - 1, bz + smash_cell - 1, 1, &faces, &substitutes);
            }
        }
    }
#ifdef __vita__
    if (gGlass_on) {
        BuildGlass();
    }
#endif
    {
        unsigned long long note_t = C2LoadDetail() ? C2LoadMicros() : 0;
        for (i = 0; i < gCount_sources; i++) {
            gSources[i].substitute = BuildSubstitute(&gSources[i]);
            substitutes += gSources[i].substitute != NULL;
        }
        if (C2LoadDetail()) C2LoadNote("batch-substitutes", C2LoadMicros() - note_t);
    }
    if (!MapInit(&gActor_map, gCount_sources)) {
        C2TrackBatchDispose();
        return;
    }
    for (i = 0; i < gCount_sources; i++) {
        MapPut(&gActor_map, gSources[i].actor, i);
    }
    {
        const char* off = getenv("C2_TEST_OFF");
        int ncolumns = pTrack_spec->ncolumns_x * pTrack_spec->ncolumns_z;
        if ((off == NULL || !(atoi(off) & 1)) && ncolumns > 1 && MapInit(&gColumn_map, ncolumns)) {
            gColumn_lists = calloc(ncolumns, sizeof(tColumn_list));
            if (gColumn_lists != NULL) {
                int x, z;
                gColumns_x = pTrack_spec->ncolumns_x;
                gColumns_z = pTrack_spec->ncolumns_z;
                for (z = 0; z < gColumns_z; z++) {
                    for (x = 0; x < gColumns_x; x++) {
                        if (pTrack_spec->columns[z][x].actor_0x0 != NULL) {
                            MapPut(&gColumn_map, pTrack_spec->columns[z][x].actor_0x0, z * gColumns_x + x);
                        }
                    }
                }
            } else {
                MapFree(&gColumn_map);
            }
        }
        LogBatch("TRACK BATCH: column draw lists %d (%d columns)", gColumn_lists != NULL, ncolumns, 0u, 0);
    }
    LogBatch("TRACK BATCH: %d blocks from %d track models (%u merged faces, %d keep their blended faces)",
        gCount_blocks, gCount_sources, faces, substitutes);
    LogBatch("TRACK BATCH: of these %d smashable blocks from %d objects", gCount_blocks - track_blocks,
        gCount_sources - track_sources, 0u, 0);
    for (i = 0; i < gCount_blocks; i++) {
        LogBatch("TRACK BATCH: block %d: %d groups, %u faces, smash %d", i,
            gBlocks[i].model != NULL && gBlocks[i].model->prepared != NULL ? (int)((v11model*)gBlocks[i].model->prepared)->ngroups : -1, (unsigned)gBlocks[i].nfaces, gBlocks[i].smash);
    }
    if (gCount_blocks > 0 && gBlocks[0].model != NULL) {
        LogBatch("TRACK BATCH: block 0 has stored geometry %d, prepared %d bytes, %u faces", gBlocks[0].model->stored != NULL,
            gBlocks[0].model->prepared != NULL ? (int)((v11model*)gBlocks[0].model->prepared)->size : -1, (unsigned)gBlocks[0].nfaces, 0);
    }
}

static void DisableBlock(int pBlock, const char* pReason) {
    if (gBlocks[pBlock].enabled) {
#ifdef __vita__
        C2VitaInvalidateTraversal();
#endif
        gBlocks[pBlock].enabled = 0;
        InvalidateAllColumns();
#ifdef __vita__
        {
            int i;
            for (i = gBlocks[pBlock].first_source; i < gBlocks[pBlock].first_source + gBlocks[pBlock].count_sources; i++) {
                GlassSourceOff(i);
            }
        }
#endif
        dr_dprintf("TRACK BATCH: block %d off (%s)", pBlock, pReason);
    }
}

#ifdef __vita__
/* The check of the merged objects (C2TrackBatchCheck) done ahead by the third core, while the main thread draws
 * the HUD of the last frame: it reads a thousand actors and nearly never finds a change. The game logic is over
 * by then; what changes until the check is announced (scan.spoilt) or found in the next frame. */
#define C2_SCAN_POLL 4
static struct {
    int job; /* the helper's number of it */
    int running, spoilt, min_x, max_x, min_z, max_z, seen;
    int blocks;            /* size of clean */
    unsigned char* clean;  /* per block: 1 = checked, nothing changed */
    int polls;
    int poll_column[C2_SCAN_POLL];
    unsigned poll_signature[C2_SCAN_POLL];
} scan;
unsigned C2VitaScanStats[4]; /* frames ahead, blocks clean ahead, blocks checked by main, changes missed (check mode) */
static void ScanJoin(void) {
    if (scan.running == 1) {
        C2VitaHelperWait(scan.job);
        scan.running = 2;
    }
}
#endif

void C2TrackBatchDispose(void) {
    int i;

#ifdef __vita__
    ScanJoin();
    scan.running = scan.seen = 0;
    free(scan.clean);
    scan.clean = NULL;
    scan.blocks = 0;
#endif
#ifdef __vita__
    C2VitaInvalidateTraversal();
#endif
#ifdef __vita__
    DisposeGlass();
#endif
    for (i = 0; i < gCount_sources; i++) {
        gSources[i].model->flags &= ~C2_MODF_BATCHED;
        if (gSources[i].substitute != NULL) {
            BrModelRemove(gSources[i].substitute);
            BrModelFree(gSources[i].substitute);
        }
    }
    for (i = 0; i < gCount_blocks; i++) {
        if (gBlocks[i].actor != NULL) {
            gBlocks[i].actor->model = NULL;
            BrActorFree(gBlocks[i].actor);
        }
        if (gBlocks[i].model != NULL) {
            BrModelRemove(gBlocks[i].model);
            BrModelFree(gBlocks[i].model);
        }
    }
    if (gColumn_lists != NULL) {
        for (i = 0; i < gColumns_x * gColumns_z; i++) {
            free(gColumn_lists[i].roots);
        }
        free(gColumn_lists);
        gColumn_lists = NULL;
        MapFree(&gColumn_map);
    }
    gColumns_x = gColumns_z = 0;
    free(gBlocks);
    free(gSources);
    MapFree(&gActor_map);
    MapFree(&gMaterial_map);
    gBlocks = NULL;
    gSources = NULL;
    gCount_blocks = gCount_sources = gCapacity_sources = 0;
}

static int SourceStillValid(const tBatch_source* pSource, int pSmash);

/* The source of pActor drawn with pModel, if a block that is on draws it (-1 if not). Blocks are
 * checked only when drawn (C2TrackBatchRender), so a source of an unseen block is checked here, as
 * its actor is walked (e.g. a smashable knocked into view): a changed one draws itself, and its
 * block takes it out when next drawn. */
static int ClaimedSource(const br_actor* pActor, const br_model* pModel) {
    int s = MapGet(&gActor_map, pActor);
    if (s < 0 || gSources[s].model != pModel || gSources[s].block < 0 || !BlockActive(&gBlocks[gSources[s].block])
            || !SourceStillValid(&gSources[s], gBlocks[gSources[s].block].smash)) {
        return -1;
    }
    return s;
}

br_model* C2TrackBatchRenderModel(const br_actor* pActor, br_model* pModel) {
    int s;

    if (gCount_blocks == 0 || pActor == NULL) {
        return pModel;
    }
#ifdef __vita__
    if (C2VitaHUDTailRunning) { /* only the HUD, on the other core */
        return pModel;
    }
    C2VitaPhasePush(C2VP_W_BATCHCHECK);
#endif
    s = ClaimedSource(pActor, pModel);
#ifdef __vita__
    C2VitaPhasePop();
#endif
    return s < 0 ? pModel : gSources[s].substitute; /* NULL: everything of it is in the block */
}

/* Whether pActor draws nothing itself: its model is merged into an enabled block whole. */
int C2TrackBatchSkipsActor(const br_actor* pActor, const br_model* pModel) {
    int s;
    if (gCount_blocks == 0) {
        return 0;
    }
#ifdef __vita__
    if (C2VitaHUDTailRunning) {
        return 0;
    }
    C2VitaPhasePush(C2VP_W_BATCHCHECK);
#endif
    s = ClaimedSource(pActor, pModel);
#ifdef __vita__
    C2VitaPhasePop();
#endif
    return s >= 0 && gSources[s].substitute == NULL;
}

void C2TrackBatchModelChanged(br_model* pModel) {
    int i;

#ifdef __vita__
    C2VitaInvalidateTraversal();
#endif
#ifdef __vita__
    ScanJoin();
    scan.spoilt = 1;
#endif
    pModel->flags &= ~C2_MODF_BATCHED;
    for (i = 0; i < gCount_sources; i++) {
        if (gSources[i].model == pModel) {
            if (gSources[i].block >= 0 && !gSources[i].model_changed) {
                dr_dprintf("TRACK BATCH: model %s updated", pModel->identifier != NULL ? pModel->identifier : "?");
            }
            gSources[i].model_changed = 1;
            InvalidateColumn(gSources[i].column);
        }
    }
}

static int gTest_hide_half; /* C2_TEST_HIDEHALF: every other source counts as changed */

/* Called for every merged source every frame, so it reads as little as it can: the model's own
 * changes are flagged by C2TrackBatchModelChanged; the transform is compared as words (newlib's
 * memcmp goes byte by byte). */
static int SourceStillValid(const tBatch_source* pSource, int pSmash) {
    const br_actor* actor = pSource->actor;

    if (gTest_hide_half && ((pSource - gSources) & 1)) {
        return 0;
    }
    if (pSource->model_changed || actor->model != pSource->model || actor->render_style != pSource->style) {
        return 0;
    }
    if (pSmash) {
        const uint32_t* a = (const uint32_t*)&actor->t;
        const uint32_t* b = (const uint32_t*)&pSource->t;
        unsigned i;
        C2_HOOK_BUG_ON(sizeof(br_transform) % 4 != 0);
        if (actor->parent != pSource->parent) {
            return 0;
        }
        for (i = 0; i < sizeof(br_transform) / 4; i++) {
            if (a[i] != b[i]) {
                return 0;
            }
        }
    }
    return 1;
}

#ifdef __vita__
extern void StoredGLMarkIndexRefresh(void* pStored);
extern unsigned long long C2VitaGLTicksNS(void);

/* Hides the faces of the sources marked -2 in the prepared block model, in place: they become
 * degenerate (the GPU skips them) and only the index buffer is uploaded again. Building the merged
 * track again instead takes the Vita some 400 ms. 0: not possible here. */
static int HideFaces(tBatch_block* pBlock) {
    v11model* prepared = pBlock->model != NULL ? (v11model*)pBlock->model->prepared : NULL;
    unsigned char* hide;
    int i, g, f;

    if (prepared == NULL || pBlock->model->stored == NULL || pBlock->nfaces <= 0) {
        return 0;
    }
    hide = calloc(pBlock->nfaces, 1);
    if (hide == NULL) {
        return 0;
    }
    for (i = pBlock->first_source; i < pBlock->first_source + pBlock->count_sources; i++) {
        if (gSources[i].block == -2 && gSources[i].face_first + gSources[i].opaque_faces <= pBlock->nfaces) {
            memset(hide + gSources[i].face_first, 1, gSources[i].opaque_faces);
        }
    }
    for (g = 0; g < prepared->ngroups; g++) {
        v11group* group = &prepared->groups[g];
        for (f = 0; f < group->nfaces; f++) {
            if (group->face_user[f] < pBlock->nfaces && hide[group->face_user[f]]) {
                group->faces[f].vertices[1] = group->faces[f].vertices[0];
                group->faces[f].vertices[2] = group->faces[f].vertices[0];
            }
        }
    }
    free(hide);
    StoredGLMarkIndexRefresh(pBlock->model->stored);
    return 1;
}
#endif

/* Takes the changed sources out of block pBlock: they draw themselves again, and the block stops
 * drawing their faces. */
static void CheckBlock(int pBlock) {
    tBatch_block* block = &gBlocks[pBlock];
    br_model* model;
    int i, ejected = 0, left = 0;

    for (i = block->first_source; i < block->first_source + block->count_sources; i++) {
#ifdef __vita__
        /* A thousand objects all over the heap, and nearly all the time was cache misses. */
        if (i + 6 < block->first_source + block->count_sources) {
            const char* source = (const char*)&gSources[i + 6];
            __builtin_prefetch(source);
            __builtin_prefetch(source + 32);
            __builtin_prefetch(source + 64);
            if (gSources[i + 3].block == pBlock) {
                const char* actor = (const char*)gSources[i + 3].actor;
                __builtin_prefetch(actor);
                __builtin_prefetch(actor + 32);
                if (block->smash) {
                    __builtin_prefetch(actor + 64);
                    __builtin_prefetch(actor + 96);
                }
            }
        }
#endif
        if (gSources[i].block == pBlock) {
            if (!SourceStillValid(&gSources[i], block->smash)) {
#ifdef __vita__
                C2VitaInvalidateTraversal();
#endif
                gSources[i].block = -2;
                InvalidateColumn(gSources[i].column);
                ejected++;
            } else {
                left++;
            }
        }
    }
    if (ejected == 0) {
        return;
    }
#ifdef __vita__
    { extern void C2VitaTraceLine(const char* what, int value); C2VitaTraceLine("batch-eject-block", pBlock); }
#endif
#ifdef __vita__
    /* MJ: before HideFaces edits prepared indices or any rebuild/free. */
    C2VitaMJBarrierSite(C2MJ_BATCH_EDIT);
#endif
    {
#ifdef __vita__
        unsigned long long t0 = C2VitaGLTicksNS();
        int hidden = left > 0 && block->model != NULL && HideFaces(block);
#else
        int hidden = 0;
#endif
        for (i = block->first_source; i < block->first_source + block->count_sources; i++) {
            if (gSources[i].block == -2) {
#ifdef __vita__
                GlassSourceOff(i);
#endif
                gSources[i].block = -1;
            }
        }
        if (left == 0) {
            DisableBlock(pBlock, "all its objects changed");
            return;
        }
        if (block->model == NULL) {
            return; /* glass-only objects: nothing merged to rebuild */
        }
        if (!hidden) {
            /* merged models keep no faces once prepared: build it again from the others */
            model = BuildBlockModel(block->first_source, block->count_sources, pBlock);
            if (model == NULL) {
                for (i = block->first_source; i < block->first_source + block->count_sources; i++) {
                    if (gSources[i].block == pBlock) {
                        gSources[i].block = -1;
                    }
                }
                DisableBlock(pBlock, "no memory to build it again");
                return;
            }
            block->actor->model = model;
            BrModelRemove(block->model);
            BrModelFree(block->model);
            block->model = model;
            block->nfaces = gBuilt_faces;
        }
#ifdef __vita__
        LogBatch(hidden ? "TRACK BATCH: block %d hides %d objects (%d left, %d us)" : "TRACK BATCH: block %d rebuilt without %d objects (%d left, %d us)",
            pBlock, ejected, (unsigned)left, (int)((C2VitaGLTicksNS() - t0) / 1000));
#else
        LogBatch("TRACK BATCH: block %d rebuilt without %d objects (%d left)", pBlock, ejected, (unsigned)left, 0);
#endif
    }
}

/* Test check (C2_TEST_BATCHCHECK, once, ten seconds after the first batched frame): logs the merged
 * objects whose model-to-world matrix has changed since they were merged without their own
 * transform or parent changing (an ancestor moved: the block draws them in the wrong place). */
static void CheckWorldMatrices(void) {
    static int frames;
    int i, moved = 0;
    if (getenv("C2_TEST_BATCHCHECK") == NULL || ++frames != 300) {
        return;
    }
    for (i = 0; i < gCount_sources; i++) {
        br_matrix34 m;
        float diff = 0.f;
        int r, c;
        if (gSources[i].block < 0) {
            continue;
        }
        BrActorToActorMatrix34(&m, gSources[i].actor, gUniverse_actor);
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 3; c++) {
                diff += fabsf(m.m[r][c] - gSources[i].world.m[r][c]);
            }
        }
        if (diff > 1e-3f) {
            moved++;
            dr_dprintf("TRACK BATCH CHECK: %s (block %d) moved by %.3f: y %.2f -> %.2f", gSources[i].actor->identifier != NULL ? gSources[i].actor->identifier : "?",
                gSources[i].block, diff, gSources[i].world.m[3][1], m.m[3][1]);
        }
    }
    LogBatch("TRACK BATCH CHECK: %d of %d merged objects moved since merging", moved, gCount_sources, 0u, 0);
}

/* ---- column draw lists ---- */

static unsigned SigMix(unsigned pHash, uintptr_t pValue) {
    pHash ^= (unsigned)pValue;
    pHash *= 16777619u;
    return pHash;
}

/* Walks the column subtree at pActor as actorRender would, adds the actors that must be handed to
 * BRender to pList (if given) and mixes what the decisions depend on into *pSig. */
static void ColumnWalk(tColumn_list* pList, br_actor* pActor, unsigned* pSig) {
    br_actor* child;
    unsigned h = *pSig;
    int whole = 0;

    h = SigMix(h, (uintptr_t)pActor);
    h = SigMix(h, (uintptr_t)pActor->type | ((uintptr_t)pActor->render_style << 8));
    h = SigMix(h, (uintptr_t)pActor->model);
    h = SigMix(h, (uintptr_t)pActor->children);
    h = SigMix(h, (uintptr_t)pActor->next);
    if ((pActor->children == NULL && pActor->type != BR_ACTOR_MODEL) || pActor->render_style == BR_RSTYLE_NONE) {
        *pSig = h; /* draws nothing, and neither does anything below it */
        return;
    }
    if (pActor->type == BR_ACTOR_MODEL && pActor->model != NULL) {
        int s = ClaimedSource(pActor, pActor->model);
        whole = s >= 0 && gSources[s].substitute == NULL;
    }
    h = SigMix(h, (uintptr_t)whole);
    *pSig = h;
    if ((pActor->type == BR_ACTOR_MODEL && !whole)
            || (pActor->render_style != BR_RSTYLE_DEFAULT && pActor->children != NULL)) {
        /* draws itself, or styles its children: BRender walks it and everything below it */
        if (pList != NULL) {
            if (pList->count_roots == pList->capacity_roots) {
                int capacity = pList->capacity_roots ? pList->capacity_roots * 2 : 8;
                br_actor** grown = realloc(pList->roots, capacity * sizeof(br_actor*));
                if (grown == NULL) {
                    pList->valid = -1; /* no memory: this column is walked as before */
                    return;
                }
                pList->roots = grown;
                pList->capacity_roots = capacity;
            }
            pList->roots[pList->count_roots++] = pActor;
        }
        return;
    }
    for (child = pActor->children; child != NULL; child = child->next) {
        ColumnWalk(pList, child, pSig);
    }
}

int C2TrackBatchRenderColumn(int pX, int pZ, br_actor* pColumn) {
    tColumn_list* list;
    int i;

    if (gColumn_lists == NULL || pX < 0 || pZ < 0 || pX >= gColumns_x || pZ >= gColumns_z) {
        return 0;
    }
    list = &gColumn_lists[pZ * gColumns_x + pX];
    if (list->valid <= 0 || list->column != pColumn) {
        unsigned sig = 2166136261u;
        list->count_roots = 0;
        list->column = pColumn;
        list->valid = 1;
        ColumnWalk(list, pColumn, &sig);
        list->signature = sig;
        gColumn_stats[0]++;
        if (list->valid < 0) {
            return 0;
        }
    }
    for (i = 0; i < list->count_roots; i++) {
        BrZbsSceneRenderAdd(list->roots[i]);
        gColumn_stats[3]++;
        if (list->valid <= 0) {
            break; /* the column changed while it was drawn (a model callback): the rest next frame */
        }
    }
    return 1;
}

void C2TrackBatchActorChanged(br_actor* pActor) {
    br_actor* a;
    int depth;

    if (gColumn_lists == NULL) {
        return;
    }
    for (a = pActor, depth = 0; a != NULL && depth < 64; a = a->parent, depth++) {
        int column = MapGet(&gColumn_map, a);
        if (column >= 0) {
#ifdef __vita__
            ScanJoin(); /* the actor may be freed next */
            scan.spoilt = 1;
#endif
            InvalidateColumn(column);
            return;
        }
    }
}

/* Walks a few of the visible columns again and compares them with what their lists were built
 * from: finds changes written straight into actor fields. */
static void PollResult(tColumn_list* pList, unsigned pSignature) {
    gColumn_stats[1]++;
    if (pSignature != pList->signature) {
        int at = (int)(pList - gColumn_lists);
        pList->valid = 0;
        if (gColumn_stats[2]++ < 50) {
            LogBatch("TRACK BATCH: column %d,%d changed without notice (list rebuilt, %u so far)", at % gColumns_x, at / gColumns_x, gColumn_stats[2], 0);
        }
    }
}
static void PollColumns(int pMin_x, int pMax_x, int pMin_z, int pMax_z) {
    int width = pMax_x - pMin_x + 1, height = pMax_z - pMin_z + 1, k;

    if (gColumn_lists == NULL || width <= 0 || height <= 0) {
        return;
    }
    for (k = 0; k < 4; k++) {
        unsigned at = gColumn_poll_at++ % (unsigned)(width * height);
        int x = pMin_x + (int)(at % (unsigned)width), z = pMin_z + (int)(at / (unsigned)width);
        tColumn_list* list;
        unsigned sig = 2166136261u;
        if (x >= gColumns_x || z >= gColumns_z) {
            continue;
        }
        list = &gColumn_lists[z * gColumns_x + x];
        if (list->valid <= 0 || list->column == NULL) {
            continue;
        }
        ColumnWalk(NULL, list->column, &sig);
        PollResult(list, sig);
    }
}

#ifdef __vita__
static int BlockUnchanged(int pBlock) {
    const tBatch_block* block = &gBlocks[pBlock];
    int i;
    for (i = block->first_source; i < block->first_source + block->count_sources; i++) {
        if (i + 6 < block->first_source + block->count_sources) {
            const char* source = (const char*)&gSources[i + 6];
            const char* actor = (const char*)gSources[i + 3].actor;
            __builtin_prefetch(source);
            __builtin_prefetch(source + 32);
            __builtin_prefetch(source + 64);
            __builtin_prefetch(actor);
            __builtin_prefetch(actor + 32);
            if (block->smash) {
                __builtin_prefetch(actor + 64);
                __builtin_prefetch(actor + 96);
            }
        }
        if (gSources[i].block == pBlock && !SourceStillValid(&gSources[i], block->smash)) {
            return 0;
        }
    }
    return 1;
}
#define C2_BLOCK_SEEN(b, x0_, x1_, z0_, z1_) (BlockActive(b) && (b)->x1 >= (x0_) && (b)->x0 <= (x1_) && (b)->z1 >= (z0_) && (b)->z0 <= (z1_))
/* third core: reads only, but for the results in scan */
static void ScanJob(void) {
    int i, k;
    int width = scan.max_x - scan.min_x + 1, height = scan.max_z - scan.min_z + 1;
    for (i = 0; i < scan.blocks; i++) {
        scan.clean[i] = C2_BLOCK_SEEN(&gBlocks[i], scan.min_x - 1, scan.max_x + 1, scan.min_z - 1, scan.max_z + 1) && BlockUnchanged(i);
    }
    scan.polls = 0;
    if (gColumn_lists == NULL) {
        return;
    }
    for (k = 0; k < C2_SCAN_POLL; k++) {
        unsigned at = (gColumn_poll_at + k) % (unsigned)(width * height);
        int x = scan.min_x + (int)(at % (unsigned)width), z = scan.min_z + (int)(at / (unsigned)width);
        unsigned sig = 2166136261u;
        if (x >= gColumns_x || z >= gColumns_z || gColumn_lists[z * gColumns_x + x].valid <= 0
                || gColumn_lists[z * gColumns_x + x].column == NULL) {
            continue;
        }
        ColumnWalk(NULL, gColumn_lists[z * gColumns_x + x].column, &sig);
        scan.poll_column[scan.polls] = z * gColumns_x + x;
        scan.poll_signature[scan.polls++] = sig;
    }
}
static int ScanOn(void) {
    static int on = -1;
    if (on < 0) {
        const char* off = getenv("C2_TEST_OFF");
        on = off == NULL || !(atoi(off) & 4096);
    }
    return on;
}
/* From the end of the game logic, with some milliseconds of other drawing to do before the track. */
void C2TrackBatchCheckAhead(void) {
    ScanJoin();
    scan.running = 0; /* the last one was not used: no world was drawn */
    if (!ScanOn() || !scan.seen || gCount_blocks == 0 || gTest_hide_half) {
        return;
    }
    if (scan.blocks != gCount_blocks) {
        free(scan.clean);
        scan.clean = malloc(gCount_blocks);
        scan.blocks = scan.clean != NULL ? gCount_blocks : 0;
        if (scan.clean == NULL) {
            return;
        }
    }
    scan.spoilt = 0;
    scan.job = C2VitaHelperRun(ScanJob);
    scan.running = scan.job != 0;
}
#endif

#ifdef __vita__
unsigned long long C2VitaTrackCheckNS; /* benchmark */
#endif
void C2TrackBatchCheck(int pMin_x, int pMax_x, int pMin_z, int pMax_z) {
    int i;

#ifdef __vita__
    unsigned long long check_start = C2VitaGLTicksNS();
    int ahead, polled = 0;
    C2VitaPhasePush(C2VP_W_BATCHCHECK);
    ScanJoin();
    ahead = scan.running == 2 && !scan.spoilt;
    scan.running = 0;
#endif
    CheckWorldMatrices();
    if (getenv("C2_TEST_HIDEHALF") != NULL && !gTest_hide_half) {
        /* test: C2_TEST_HIDEHALF=<frames> takes every other source out of its block after that many
         * batched frames; a frozen scene must look the same before and after */
        static int frames;
        if (++frames == atoi(getenv("C2_TEST_HIDEHALF"))) {
            gTest_hide_half = 1;
            InvalidateAllColumns();
            LogBatch("TRACK BATCH: test: every other source taken out", 0, 0, 0u, 0);
        }
    }

#ifdef __vita__
    {
        extern int C2VitaABFeature(const char* pFeature, int pDefault);
        int smash_on = C2VitaABFeature("smashbatch", 1);
        if (gSmash_on != smash_on) {
            C2VitaInvalidateTraversal();
            InvalidateAllColumns();
        }
        gSmash_on = smash_on;
    }
#endif
    /* Only the blocks drawn now are checked, and before the columns are drawn: a changed object
     * is out of its block, and in its column's list, in the same frame. (Reading every merged
     * actor each frame cost the Vita 1 ms.) An unseen block's changed sources are found as their
     * actors are walked (ClaimedSource). */
    for (i = 0; i < gCount_blocks; i++) {
        tBatch_block* block = &gBlocks[i];
        if (!BlockActive(block) || block->x1 < pMin_x || block->x0 > pMax_x || block->z1 < pMin_z || block->z0 > pMax_z) {
            continue;
        }
#ifdef __vita__
        if (ahead && i < scan.blocks && scan.clean[i]) {
            static int check = -1;
            if (check < 0) {
                check = getenv("C2_TEST_SCANCHECK") != NULL;
            }
            C2VitaScanStats[1]++;
            if (!check || BlockUnchanged(i)) {
                continue;
            }
            C2VitaScanStats[3]++;
        }
        C2VitaScanStats[2]++;
#endif
        CheckBlock(i);
    }
#ifdef __vita__
    if (ahead && !scan.spoilt) {
        C2VitaScanStats[0]++;
        for (i = 0; i < scan.polls; i++) {
            tColumn_list* list = &gColumn_lists[scan.poll_column[i]];
            if (list->valid > 0) {
                PollResult(list, scan.poll_signature[i]);
            }
        }
        gColumn_poll_at += C2_SCAN_POLL;
        polled = 1;
    }
    scan.min_x = pMin_x;
    scan.max_x = pMax_x;
    scan.min_z = pMin_z;
    scan.max_z = pMax_z;
    scan.seen = pMax_x >= pMin_x && pMax_z >= pMin_z;
    if (!polled)
#endif
    PollColumns(pMin_x, pMax_x, pMin_z, pMax_z);
    {
        static unsigned frames;
        if (gColumn_lists != NULL && ++frames % 600 == 0) {
            LogBatch("TRACK BATCH: column lists per frame: built %d/100, polled %d/100, roots drawn %u/100, mismatches %d",
                (int)(gColumn_stats[0] / 6), (int)(gColumn_stats[1] / 6), gColumn_stats[3] / 6, (int)gColumn_stats[2]);
            gColumn_stats[0] = gColumn_stats[1] = gColumn_stats[3] = 0;
        }
    }
#ifdef __vita__
    C2VitaTrackCheckNS += C2VitaGLTicksNS() - check_start;
    C2VitaPhasePop();
#endif
}

int C2TrackBatchBlocksFirst(void) {
    static int first = -1;
    if (first < 0) {
        const char* off = getenv("C2_TEST_OFF");
        first = off == NULL || !(atoi(off) & 2);
    }
    return first;
}

void C2TrackBatchRender(int pMin_x, int pMax_x, int pMin_z, int pMax_z) {
    int i;

#ifdef __vita__
    C2VitaPhasePush(C2VP_W_BATCHADD);
#endif
    for (i = 0; i < gCount_blocks; i++) {
        tBatch_block* block = &gBlocks[i];
        if (!BlockActive(block) || block->x1 < pMin_x || block->x0 > pMax_x || block->z1 < pMin_z || block->z0 > pMax_z) {
            continue;
        }
        if (block->actor != NULL) {
            BrZbsSceneRenderAdd(block->actor);
        }
    }
#ifdef __vita__
    if (gGlass_actor != NULL) {
        BrZbsSceneRenderAdd(gGlass_actor);
    }
#endif
#ifdef __vita__
    C2VitaPhasePop();
#endif
}
#endif
