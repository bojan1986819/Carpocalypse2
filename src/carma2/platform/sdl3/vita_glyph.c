#if defined(__vita__) || defined(C2_GLYPH_BATCH)
#include "vita_glyph.h"
#include "vita_text.h"
#ifdef __vita__
#include "vita_modeljobs.h"
#include "vita_hudjob.h"
#endif
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

/* Slots grow only to the scene's high-water mark. Neither the slot nor its
 * prepared model moves: the Vita geometry cache keys on that model pointer.
 * Keep detached slots held until sceneEnd, including deferred renderer work. */
/* The geometry cache compares a slot's whole block every frame: keep it to
 * 64 glyphs (longer strings split into further runs). */
#define GLYPH_VERTICES 256
#define GLYPH_FACES 128
/* The prepared geometry: one contiguous block, as the exact-byte geometry cache requires. */
typedef struct {
    v11model prepared;
    v11group group;
    fmt_vertex vertices[GLYPH_VERTICES];
    br_colour colours[GLYPH_VERTICES];
    v11face faces[GLYPH_FACES];
    br_colour face_colours[GLYPH_FACES];
    int end;
} glyph_block;
/* The slots are walked often (every string, scene end and frame end): small, side by side, and apart from
 * their geometry. */
typedef struct glyph_slot {
    struct glyph_slot* next;
    br_actor* actor;
    int held;
    int pinned; /* not reused: 1 = its material is used by cached text pages, 2 = its run by a kept string */
    glyph_block* b;
    br_material* material;
    br_material key;
    br_model model;
    br_token_value *extra_surf, *extra_prim;
    size_t surf_capacity, prim_capacity;
    int material_valid; /* slot->material holds key + tokens, already updated */
    /* hash of everything the run's geometry is built from (glyph models, UV transforms,
     * positions); the prepared block is re-stamped only when it changes, so the geometry
     * cache can trust an unchanged string instead of comparing ~18 KB every frame */
    unsigned long long input_hash, built_hash;
    unsigned changes; /* test log: content changes since the last log */
    float first_x, first_y; /* test log: position of the run's first glyph */
} glyph_slot;
#ifdef __vita__
extern void C2VitaStampPrepared(v11model* m);
#else
#define C2VitaStampPrepared(m) ((void)(m))
#endif
static unsigned long long glyph_hash(unsigned long long h, const void* data, size_t n) {
    const unsigned char* p = (const unsigned char*)data;
    while (n--) { h ^= *p++; h *= 1099511628211ull; }
    return h;
}

static glyph_slot *slots, *run;
static const char slot_identifier[] = "Glyph page run";
c2_text_cost C2VitaTextCost;
int C2VitaGlyphCopies;
int C2VitaGlyphCopyOn(void) {
    static int on = -1;
    if (on < 0) on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 1024);
    return on;
}
static glyph_slot* SlotOf(const br_actor* actor) {
    if (!actor->model || actor->model->identifier != slot_identifier) return NULL;
    return (glyph_slot*)((char*)actor->model - offsetof(glyph_slot, model));
}
static unsigned submitted, draws;
/* Strings of the HUD scene as laid out in the last frame (C2VitaGlyphStringReplay). */
#define STRING_RUNS 8
typedef struct {
    char text[60];
    int x, y, font, runs;
    unsigned frame;
    glyph_slot* run[STRING_RUNS];
} kept_string;
static kept_string kept[48];
static kept_string* keeping;
static unsigned cache_frame; /* frames presented */
static void ForgetString(kept_string* s) {
    int i;
    for (i = 0; i < s->runs; i++) s->run[i]->pinned &= ~2;
    s->runs = 0;
}
static void KeepRun(glyph_slot* slot) {
    if (!keeping) return;
    if (keeping->runs == STRING_RUNS) {
        ForgetString(keeping);
        keeping = NULL;
        return;
    }
    keeping->run[keeping->runs++] = slot;
    slot->pinned |= 2;
}
int C2VitaGlyphStringReplay(br_actor* root, const char* text, int x, int y, int font) {
    static int on = -1;
    kept_string *s, *free_one = NULL;
    size_t n = strlen(text);
    int i;
    keeping = NULL;
    if (on < 0) on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 128);
    if (!on || n == 0 || n >= sizeof(kept[0].text)) return 0;
    for (s = kept; s < kept + sizeof(kept) / sizeof(kept[0]); s++) {
        if (s->runs == 0) { if (!free_one) free_one = s; continue; }
        if (s->x != x || s->y != y || s->font != font || memcmp(s->text, text, n + 1) != 0) continue;
        if (s->frame == cache_frame) return 0; /* the same string twice in one frame */
        for (i = 0; i < s->runs; i++) {
            s->run[i]->held = 1;
            BrActorAdd(root, s->run[i]->actor);
            ++draws;
        }
        s->frame = cache_frame;
        return 1;
    }
    if (free_one) {
        memcpy(free_one->text, text, n + 1);
        free_one->x = x; free_one->y = y; free_one->font = font;
        free_one->frame = cache_frame;
        keeping = free_one;
    }
    return 0;
}
void C2VitaGlyphStringRecordEnd(void) { keeping = NULL; }

static br_material MaterialKey(const br_material* source) {
    br_material key = *source;
    key._reserved = 0;
    key.identifier = NULL;
    key.user = NULL;
    key.stored = NULL;
    key.extra_surf = NULL;
    key.extra_prim = NULL;
    BrMatrix23Identity(&key.map_transform);
    return key;
}

static int TokensEqual(const br_token_value* a, const br_token_value* b) {
    if (!a || !b) return a == b;
    for (; a->t == b->t; ++a, ++b) {
        if (a->t == BR_NULL_TOKEN) return 1;
        if (memcmp(&a->v, &b->v, sizeof(a->v)) != 0) return 0;
    }
    return 0;
}

static br_token_value* CopyTokens(const br_token_value* src,
        br_token_value** dst, size_t* capacity) {
    size_t n = 0;
    if (!src) return NULL;
    do { ++n; } while (src[n - 1].t != BR_NULL_TOKEN);
    if (n > *capacity) {
        br_token_value* grown = realloc(*dst, n * sizeof(**dst));
        if (!grown) BrFailure("Glyph token pool exhausted");
        *dst = grown;
        *capacity = n;
    }
    memcpy(*dst, src, n * sizeof(**dst));
    return *dst;
}

static glyph_slot* NewRun(br_actor* root, const br_material* material) {
    glyph_slot* slot;
    br_renderer_state_stored* stored;
    char* identifier;
    for (slot = slots; slot && slot->held; slot = slot->next) {}
    if (!slot) {
        static glyph_slot* chunk;
        static int left;
        if (left == 0) {
            left = 32;
            chunk = calloc(left, sizeof(*chunk));
            if (!chunk) BrFailure("Glyph model pool exhausted");
        }
        slot = chunk++;
        left--;
        slot->b = calloc(1, sizeof(*slot->b));
        if (!slot->b) BrFailure("Glyph model pool exhausted");
        C2VitaTextCost.new_slots++;
        slot->actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        slot->material = BrMaterialAllocate("Glyph page run");
        if (!slot->actor || !slot->material) BrFailure("Glyph actor pool exhausted");
        slot->actor->t.type = BR_TRANSFORM_IDENTITY;
        slot->actor->model = &slot->model;
        slot->actor->material = slot->material;
        slot->model.identifier = (char*)slot_identifier;
        slot->model.flags = BR_MODF_PREPREPARED | BR_MODF_CUSTOM_BOUNDS;
        slot->model.prepared = &slot->b->prepared;
        /* The exact-byte geometry cache requires a contiguous prepared block. */
        slot->b->prepared.size = offsetof(glyph_block, end);
        slot->b->prepared.ngroups = 1;
        slot->b->prepared.groups = &slot->b->group;
        slot->next = slots;
        slots = slot;
    }
    slot->held = 1;
    slot->b->group.nvertices = slot->b->group.nfaces = 0;
    slot->input_hash = 14695981039346656037ull;
    {
        /* Slots are reused in the same order every frame, so a slot usually gets
         * the same page material again: skip the driver state rebuild then. */
        br_material key = MaterialKey(material);
        if (slot->material_valid && memcmp(&slot->key, &key, sizeof(key)) == 0
                && TokensEqual(slot->material->extra_surf, material->extra_surf)
                && TokensEqual(slot->material->extra_prim, material->extra_prim)) {
            BrActorAdd(root, slot->actor);
            ++draws;
            KeepRun(slot);
            return slot;
        }
        slot->key = key;
    }
    stored = slot->material->stored;
    identifier = slot->material->identifier;
    *slot->material = slot->key;
    slot->material->stored = stored;
    slot->material->identifier = identifier;
    slot->material->extra_surf = CopyTokens(material->extra_surf,
        &slot->extra_surf, &slot->surf_capacity);
    slot->material->extra_prim = CopyTokens(material->extra_prim,
        &slot->extra_prim, &slot->prim_capacity);
    {
        unsigned long long t0 = C2VitaNowNS();
#ifdef __vita__
        if (!C2VitaHUDRecordMaterial(slot->material))
#endif
        BrMaterialUpdate(slot->material, BR_MATU_ALL);
        C2VitaTextCost.material_ns += C2VitaNowNS() - t0;
    }
    C2VitaTextCost.materials++;
    slot->material_valid = 1;
    /* BrActorAdd inserts at the head, as it does for the original glyphs. */
    BrActorAdd(root, slot->actor);
    ++draws;
    KeepRun(slot);
    return slot;
}

void C2VitaGlyphStringBegin(void) { run = NULL; }

void C2VitaGlyphStringEnd(void) {
    unsigned f, v, axis, base;
    if (!run) return;
    base = GLYPH_VERTICES - run->b->group.nvertices;
    run->b->group.vertices = run->b->vertices + base;
    run->b->group.vertex_colours = run->b->colours + base;
    run->b->group.faces = run->b->faces + GLYPH_FACES - run->b->group.nfaces;
    run->b->group.face_colours.colours = run->b->face_colours + GLYPH_FACES - run->b->group.nfaces;
    for (f = 0; f < run->b->group.nfaces; ++f)
        for (v = 0; v < 3; ++v)
            run->b->group.faces[f].vertices[v] -= base;
    if (run->input_hash != run->built_hash || run->built_hash == 0) {
        run->changes++;
        run->built_hash = run->input_hash;
        C2VitaStampPrepared(&run->b->prepared);
    }
    run->model.bounds.min = run->model.bounds.max = run->b->group.vertices[0].p;
    for (v = 1; v < run->b->group.nvertices; ++v)
        for (axis = 0; axis < 3; ++axis) {
            float p = run->b->group.vertices[v].p.v[axis];
            if (p < run->model.bounds.min.v[axis]) run->model.bounds.min.v[axis] = p;
            if (p > run->model.bounds.max.v[axis]) run->model.bounds.max.v[axis] = p;
        }
    run = NULL;
}

static float glyph_scale_x = 1.f, glyph_scale_y = 1.f;
const br_colour* C2VitaGlyphColours; /* NULL: those of the model, else the corners' (vita_widehud.c) */
void C2VitaGlyphScale(float pX, float pY) {
    glyph_scale_x = pX;
    glyph_scale_y = pY;
}

void C2VitaGlyphSubmit(br_actor* root, const br_model* model,
        const br_material* material, float x, float y) {
    const v11group* source = &model->prepared->groups[0];
    br_material key = MaterialKey(material);
    unsigned vb, fb, i, j;
    if (model->prepared->ngroups != 1 || source->nvertices > GLYPH_VERTICES
            || source->nfaces > GLYPH_FACES)
        BrFailure("Unexpected polyfont glyph geometry");
    if (run && (memcmp(&run->key, &key, sizeof(key)) != 0
            || !TokensEqual(run->material->extra_surf, material->extra_surf)
            || !TokensEqual(run->material->extra_prim, material->extra_prim)
            || run->b->group.nvertices + source->nvertices > GLYPH_VERTICES
            || run->b->group.nfaces + source->nfaces > GLYPH_FACES))
        C2VitaGlyphStringEnd();
    if (!run) run = NewRun(root, material);
    /* Fill backwards to preserve the legacy reverse actor traversal WITHIN
     * each page run too. Overlapping glyphs must retain their painter order. */
    if (run->b->group.nvertices == 0) {
        run->first_x = x;
        run->first_y = y;
    }
    vb = GLYPH_VERTICES - run->b->group.nvertices - source->nvertices;
    fb = GLYPH_FACES - run->b->group.nfaces - source->nfaces;
    for (i = 0; i < source->nvertices; ++i) {
        fmt_vertex* dest = &run->b->vertices[vb + i];
        float u = source->vertices[i].map.v[0];
        float v = source->vertices[i].map.v[1];
        *dest = source->vertices[i];
        dest->p.v[0] = dest->p.v[0] * glyph_scale_x + x;
        dest->p.v[1] = dest->p.v[1] * glyph_scale_y - y;
        dest->p.v[2] -= 1.1f;
        dest->map.v[0] = u * material->map_transform.m[0][0]
            + v * material->map_transform.m[1][0] + material->map_transform.m[2][0];
        dest->map.v[1] = u * material->map_transform.m[0][1]
            + v * material->map_transform.m[1][1] + material->map_transform.m[2][1];
        run->b->colours[vb + i] = C2VitaGlyphColours != NULL ? C2VitaGlyphColours[(v > .5f) * 2 + (u > .5f)]
            : source->vertex_colours[i];
    }
    for (i = 0; i < source->nfaces; ++i) {
        run->b->faces[fb + i] = source->faces[i];
        for (j = 0; j < 3; ++j) {
            run->b->faces[fb + i].vertices[j] += vb;
            run->b->faces[fb + i].edges[j] = 0;
        }
        run->b->faces[fb + i].eqn.v[3] += source->faces[i].eqn.v[0] * x
            - source->faces[i].eqn.v[1] * y - source->faces[i].eqn.v[2] * 1.1f;
        run->b->face_colours[fb + i] = source->face_colours.colours[i];
    }
    run->b->group.nvertices += source->nvertices;
    run->b->group.nfaces += source->nfaces;
    {
        const void* model_id = model;
        run->input_hash = glyph_hash(run->input_hash, &model_id, sizeof(model_id));
        run->input_hash = glyph_hash(run->input_hash, &material->map_transform, sizeof(material->map_transform));
        run->input_hash = glyph_hash(run->input_hash, &x, sizeof(x));
        run->input_hash = glyph_hash(run->input_hash, &y, sizeof(y));
        run->input_hash = glyph_hash(run->input_hash, &glyph_scale_x, sizeof(glyph_scale_x));
        run->input_hash = glyph_hash(run->input_hash, &source->nvertices, sizeof(source->nvertices));
    }
    ++submitted;
}

int C2VitaGlyphHasActors(void) {
    glyph_slot* slot;
    for (slot = slots; slot; slot = slot->next)
        if (slot->actor->parent) return 1;
    return 0;
}

/* The HUD draws its text in two batches per frame. Releasing the slots after the first batch let the
 * second one reuse them, so six slots alternated between two strings and were rebuilt and re-uploaded
 * twice a frame (~170 KB). Held until the frame swap, every batch keeps its own slots and their
 * geometry stays unchanged from frame to frame. */
static int HoldUntilFrameEnd(void) {
#ifdef __vita__
    extern int C2VitaABFeature(const char* pFeature, int pDefault);
    return C2VitaModelJobsEnabled == 3 || C2VitaABFeature("glyphhold", 1);
#else
    return 0;
#endif
}

static void HUDPagesFrameEnd(void);
void C2VitaGlyphFrameEnd(void) {
#ifdef __vita__
    /* A caller outside the regular frame-start hook must also protect reuse. */
    if (C2VitaModelJobsEnabled == 3 || C2VitaModelJobsEnabled == 4) C2VitaMJBarrierSite(C2MJ_GLYPH_REUSE);
#endif
    {
        kept_string* s; /* not drawn in this frame: let go */
        for (s = kept; s < kept + sizeof(kept) / sizeof(kept[0]); s++)
            if (s->runs && s->frame != cache_frame) ForgetString(s);
    }
    ++cache_frame;
    HUDPagesFrameEnd();
    glyph_slot* slot;
    for (slot = slots; slot; slot = slot->next)
        if (!slot->actor->parent && !slot->pinned) slot->held = 0;
}

void C2VitaGlyphClean(void) {
    glyph_slot* slot;
    unsigned long long t0 = C2VitaNowNS();
    C2VitaGlyphStringEnd();
    for (slot = slots; slot; slot = slot->next) {
        if (slot->actor->parent) BrActorRemove(slot->actor);
        if (!C2VitaTextSceneIsOpen() && !HoldUntilFrameEnd() && !slot->pinned) slot->held = 0;
    }
    C2VitaTextCost.clean_ns += C2VitaNowNS() - t0;
}

void C2VitaGlyphSceneEnded(void) {
    glyph_slot* slot;
#ifdef __vita__
    if (C2VitaModelJobsEnabled == 3 && C2VitaMJActive()) return;
    if (C2VitaHUDRecording) return; /* their materials are used later: held until the frame's end */
#endif
    for (slot = slots; slot; slot = slot->next)
        if (!slot->actor->parent && !slot->pinned) slot->held = 0;
}

/* test log (C2_TEST_GLYPHLOG): per slot, content changes over the last 600 frames */
void C2VitaGlyphLog(unsigned pFrames) {
    static int on = -1;
    glyph_slot* slot;
    int i = 0;
    extern void C2VitaLog(const char* format, ...);
    if (on < 0) on = getenv("C2_TEST_GLYPHLOG") != NULL;
    if (!on) return;
    for (slot = slots; slot; slot = slot->next, i++) {
        C2VitaLog("VITA GLYPH slot=%d changes=%u/%u vertices=%u first=%.1f,%.1f\n", i, slot->changes, pFrames,
            (unsigned)slot->b->group.nvertices, (double)slot->first_x, (double)slot->first_y);
        slot->changes = 0;
    }
}

void C2VitaGlyphStats(unsigned* glyphs, unsigned* batches) {
    *glyphs = submitted;
    *batches = draws;
    submitted = draws = 0;
}

void C2VitaGlyphPendingDraw(void);
/* Final HUD text: join consecutive compatible page runs across strings.
 * Never sort by texture: alpha and overlapping glyphs retain their exact
 * submission/triangle order. Source slots/materials stay held until sceneEnd.
 * Output slots stay held until swap, just like the source geometry pool. */
typedef struct hud_page {
    struct hud_page* next;
    br_actor* actor;
    br_model model;
    v11model prepared;
    v11group group;
    fmt_vertex vertices[GLYPH_VERTICES];
    br_colour colours[GLYPH_VERTICES];
    v11face faces[GLYPH_FACES];
    br_colour face_colours[GLYPH_FACES];
    unsigned used_vertices, used_faces, previous_vertices, previous_faces;
    int held, changed, pinned;
    int stale; /* the content was changed without a new stamp */
    unsigned stamped; /* cache_frame of the last new stamp */
    br_actor* root;
    br_material key;
} hud_page;
static hud_page *hud_pages, *hud_page_run;
static unsigned hud_inputs, hud_draws, hud_bytes;
/* The pages of the last redraw of the final text (vita_text.c), drawn again while the text stays the same. */
#define CACHE_PAGES 96
static struct {
    hud_page* page[CACHE_PAGES];
    int count, recording, overflow, ready;
    unsigned frame;
} cache;
/* Finished pages of the open scene, not drawn yet: joined first (C2VitaGlyphPendingDraw). A message whose
 * glyphs alternate between texture pages was up to 84 draws in the frame it appeared. */
static struct { hud_page* page[CACHE_PAGES]; int count; } pending;

static int HUDOld(void) {
#ifdef __vita__
    extern int C2VitaHUDOld(void);
    return C2VitaHUDOld();
#elif defined(C2_HUD_BATCH_TEST)
    return 0;
#else
    return 1; /* This path is Vita-only; desktop glyph batching is unchanged. */
#endif
}

static void FinishPage(hud_page* page) {
    page->group.nvertices = page->used_vertices;
    page->group.nfaces = page->used_faces;
    if (page->changed || page->stale || page->previous_vertices != page->used_vertices
            || page->previous_faces != page->used_faces) {
        C2VitaStampPrepared(&page->prepared);
        page->stamped = cache_frame;
        page->stale = 0;
    }
    page->changed = 0;
    page->previous_vertices = page->used_vertices;
    page->previous_faces = page->used_faces;
}

void C2VitaGlyphBatchFlush(void) {
    hud_page* page = hud_page_run;
    unsigned v, axis;
    if (!page) return;
#ifdef __vita__
    if (!C2VitaHUDRecording) {
        C2VitaMJDeferredTake(C2MJ_TEXT);
        if (C2VitaMJDeferredChecks) C2VitaMJAssertOwner();
    }
#endif
    FinishPage(page);
    page->model.bounds.min = page->model.bounds.max = page->vertices[0].p;
    for (v = 1; v < page->used_vertices; ++v)
        for (axis = 0; axis < 3; ++axis) {
            float p = page->vertices[v].p.v[axis];
            if (p < page->model.bounds.min.v[axis]) page->model.bounds.min.v[axis] = p;
            if (p > page->model.bounds.max.v[axis]) page->model.bounds.max.v[axis] = p;
        }
    if (pending.count == CACHE_PAGES) C2VitaGlyphPendingDraw();
    pending.page[pending.count++] = page;
    hud_bytes += page->used_vertices * (sizeof(fmt_vertex) + sizeof(br_colour))
        + page->used_faces * (sizeof(v11face) + sizeof(br_colour));
    hud_page_run = NULL;
}

static hud_page* NewPage(br_actor* root, const br_material* key, br_material* material) {
    hud_page* page;
    for (page = hud_pages; page && page->held; page = page->next) {}
    if (!page) {
        page = calloc(1, sizeof(*page));
        if (!page) BrFailure("HUD page pool exhausted");
        C2VitaTextCost.new_pages++;
        page->actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        if (!page->actor) BrFailure("HUD page actor exhausted");
        page->actor->t.type = BR_TRANSFORM_IDENTITY;
        page->actor->model = &page->model;
        page->model.identifier = "HUD text page";
        page->model.flags = BR_MODF_PREPREPARED | BR_MODF_CUSTOM_BOUNDS;
        page->model.prepared = &page->prepared;
        page->prepared.size = offsetof(hud_page, used_vertices) - offsetof(hud_page, prepared);
        page->prepared.ngroups = 1;
        page->prepared.groups = &page->group;
        page->group.vertices = page->vertices;
        page->group.vertex_colours = page->colours;
        page->group.faces = page->faces;
        page->group.face_colours.colours = page->face_colours;
        page->next = hud_pages;
        hud_pages = page;
    }
    page->held = 1;
    page->pinned = 0;
    page->changed = 0;
    page->used_vertices = page->used_faces = 0;
    page->root = root;
    page->key = *key;
    page->actor->material = material;
    return page;
}

static void AppendGroup(hud_page* page, const v11group* source) {
    unsigned i, j, vb, fb;
    vb = page->used_vertices;
    fb = page->used_faces;
    if (memcmp(page->vertices + vb, source->vertices, source->nvertices * sizeof(fmt_vertex)) != 0
            || memcmp(page->colours + vb, source->vertex_colours, source->nvertices * sizeof(br_colour)) != 0
            || memcmp(page->face_colours + fb, source->face_colours.colours, source->nfaces * sizeof(br_colour)) != 0)
        page->changed = 1;
    memcpy(page->vertices + vb, source->vertices, source->nvertices * sizeof(fmt_vertex));
    memcpy(page->colours + vb, source->vertex_colours, source->nvertices * sizeof(br_colour));
    memcpy(page->face_colours + fb, source->face_colours.colours, source->nfaces * sizeof(br_colour));
    for (i = 0; i < source->nfaces; ++i) {
        v11face face = source->faces[i];
        for (j = 0; j < 3; ++j) face.vertices[j] += vb;
        if (memcmp(page->faces + fb + i, &face, sizeof(face)) != 0) page->changed = 1;
        page->faces[fb + i] = face;
    }
    page->used_vertices += source->nvertices;
    page->used_faces += source->nfaces;
}

static void HUDAppend(br_actor* root, glyph_slot* slot) {
    hud_page* page = hud_page_run;
    v11group* source = &slot->b->group;
    if (page && (page->root != root
            || memcmp(&page->key, &slot->key, sizeof(page->key)) != 0
            || !TokensEqual(page->actor->material->extra_surf, slot->material->extra_surf)
            || !TokensEqual(page->actor->material->extra_prim, slot->material->extra_prim)
            || page->used_vertices + source->nvertices > GLYPH_VERTICES
            || page->used_faces + source->nfaces > GLYPH_FACES)) {
        C2VitaGlyphBatchFlush();
        page = NULL;
    }
    if (!page) {
        page = NewPage(root, &slot->key, slot->material);
        hud_page_run = page;
    }
    AppendGroup(page, source);
    ++hud_inputs;
}

/* Only flatten the untransformed, unstyled string container and our own
 * identity actors. Anything else is a barrier and follows the original path. */
int C2VitaGlyphBatchAdd(br_actor* root, br_actor* tree) {
    br_actor* child;
    glyph_slot* slot;
    if (HUDOld()) return 0;
    /* actorRender returns immediately for every non-model leaf. */
    if (tree->type == BR_ACTOR_CAMERA && !tree->children) return 1;
    if (tree->type != BR_ACTOR_NONE || tree->model || tree->material
            || tree->render_data || tree->render_style != BR_RSTYLE_DEFAULT
            || tree->parent != root) return 0;
    if (tree->t.type != BR_TRANSFORM_IDENTITY
            && (tree->t.type != BR_TRANSFORM_TRANSLATION
                || tree->t.t.translate.t.v[0] != 0.f
                || tree->t.t.translate.t.v[1] != 0.f
                || tree->t.t.translate.t.v[2] != 0.f)) return 0;
    /* Validate the entire tree before appending any part of it. */
    for (child = tree->children; child; child = child->next) {
        slot = SlotOf(child);
        if (!slot || slot->actor != child || child->children || child->t.type != BR_TRANSFORM_IDENTITY
                || child->render_style != BR_RSTYLE_DEFAULT || child->render_data
                || child->model != &slot->model || child->material != slot->material
                || !slot->b->group.nvertices || !slot->b->group.nfaces) return 0;
    }
    for (child = tree->children; child; child = child->next) {
        HUDAppend(root, SlotOf(child));
    }
    return 1;
}

static void HUDPagesFrameEnd(void) {
    hud_page* page;
    for (page = hud_pages; page; page = page->next) if (!page->pinned) page->held = 0;
}

static void PinSlots(int pin) {
    glyph_slot* slot;
    int i;
    for (slot = slots; slot; slot = slot->next) slot->pinned &= ~1;
    if (!pin) return;
    for (i = 0; i < cache.count; i++)
        for (slot = slots; slot; slot = slot->next)
            if (slot->material == cache.page[i]->actor->material) { slot->pinned |= 1; slot->held = 1; break; }
}

void C2VitaGlyphCacheDrop(void) {
    hud_page* page;
    /* Released, not reused before the frame ends: the renderer may still be drawing from them. */
    for (page = hud_pages; page; page = page->next) page->pinned = 0;
    PinSlots(0);
    cache.count = cache.recording = cache.overflow = cache.ready = 0;
}

void C2VitaGlyphCacheBegin(void) {
    C2VitaGlyphCacheDrop();
    cache.recording = 1;
}

void C2VitaGlyphCacheEnd(void) {
    int i;
    cache.recording = 0;
    if (cache.overflow) { C2VitaGlyphCacheDrop(); return; }
    for (i = 0; i < cache.count; i++) cache.page[i]->pinned = 1;
    PinSlots(1);
    cache.ready = 1;
    cache.frame = cache_frame;
}

/* Only for the very next frame: after a pause, a menu or a new race the textures may be others. */
int C2VitaGlyphCacheReady(void) { return cache.ready && cache_frame == cache.frame + 1; }

static int PagesOverlap(const hud_page* a, const hud_page* b) {
    return a->model.bounds.min.v[0] < b->model.bounds.max.v[0] && b->model.bounds.min.v[0] < a->model.bounds.max.v[0]
        && a->model.bounds.min.v[1] < b->model.bounds.max.v[1] && b->model.bounds.min.v[1] < a->model.bounds.max.v[1];
}

/* A page of an earlier redraw with this content is already in the driver's geometry cache: draw that one. Only
 * the page of the text that changed is uploaded, not all of them. */
static hud_page* SamePage(hud_page* page) {
    hud_page* q;
    if (!page->changed && !page->stale && page->previous_vertices == page->used_vertices
            && page->previous_faces == page->used_faces) return page;
#ifdef __vita__
    if (C2VitaModelJobsEnabled == 3 || !C2VitaGlyphCopyOn()) return page;
#endif
    for (q = hud_pages; q; q = q->next) {
        if (q == page || q->stale || q->stamped == cache_frame || q->previous_vertices != page->used_vertices
                || q->previous_faces != page->used_faces || q->used_vertices != page->used_vertices
                || q->used_faces != page->used_faces || q->group.nvertices != page->used_vertices
                || memcmp(&q->key, &page->key, sizeof(q->key)) != 0
                || memcmp(q->vertices, page->vertices, page->used_vertices * sizeof(fmt_vertex)) != 0
                || memcmp(q->colours, page->colours, page->used_vertices * sizeof(br_colour)) != 0
                || memcmp(q->faces, page->faces, page->used_faces * sizeof(v11face)) != 0
                || memcmp(q->face_colours, page->face_colours, page->used_faces * sizeof(br_colour)) != 0) continue;
        q->actor->material = page->actor->material; /* the same state, and held as long as the page */
        q->root = page->root;
        q->model.bounds = page->model.bounds;
        q->held = 1;
        q->pinned = 0;
        page->stale = 1;
        C2VitaTextCost.reused++;
        return q;
    }
    return page;
}

static void DrawPage(hud_page* page) {
#ifdef __vita__
    if (C2VitaHUDRecording && C2VitaHUDRecordTextPage(page->actor)) {
        ++hud_draws;
        return;
    }
#endif
    BrActorAdd(page->root, page->actor);
    BrZbSceneRenderAdd(page->actor);
    BrActorRemove(page->actor);
    ++hud_draws;
}

/* Draws the finished pages of the open scene. A page moves back to an earlier one with the same material
 * state if it overlaps nothing drawn in between, so the picture is that of the original order. */
void C2VitaGlyphPendingDraw(void) {
    hud_page* out[CACHE_PAGES];
    int i, k, axis, n = 0;
    unsigned long long t0 = C2VitaNowNS(), t1;
    if (!pending.count) return;
#ifdef __vita__
    if (!C2VitaHUDRecording) {
        C2VitaMJDeferredTake(C2MJ_TEXT);
        if (C2VitaMJDeferredChecks) C2VitaMJAssertOwner();
    }
#endif
    for (i = 0; i < pending.count; i++) {
        hud_page* page = pending.page[i];
        hud_page* to = NULL;
        for (k = n - 1; k >= 0; k--) {
            hud_page* q = out[k];
            if (q->root == page->root && memcmp(&q->key, &page->key, sizeof(q->key)) == 0
                    && TokensEqual(q->actor->material->extra_surf, page->actor->material->extra_surf)
                    && TokensEqual(q->actor->material->extra_prim, page->actor->material->extra_prim)
                    && q->used_vertices + page->used_vertices <= GLYPH_VERTICES
                    && q->used_faces + page->used_faces <= GLYPH_FACES) {
                to = q;
                break;
            }
            if (PagesOverlap(q, page)) break;
        }
        if (to == NULL) {
            to = NewPage(page->root, &page->key, page->actor->material);
            to->model.bounds = page->model.bounds;
            out[n++] = to;
        }
        AppendGroup(to, &page->group);
        for (axis = 0; axis < 3; axis++) {
            if (page->model.bounds.min.v[axis] < to->model.bounds.min.v[axis]) to->model.bounds.min.v[axis] = page->model.bounds.min.v[axis];
            if (page->model.bounds.max.v[axis] > to->model.bounds.max.v[axis]) to->model.bounds.max.v[axis] = page->model.bounds.max.v[axis];
        }
    }
    pending.count = 0;
    t1 = C2VitaNowNS();
    C2VitaTextCost.join_ns += t1 - t0;
    C2VitaTextCost.draws += n;
    for (i = 0; i < n; i++) {
        out[i] = SamePage(out[i]);
        FinishPage(out[i]);
        DrawPage(out[i]);
        if (cache.recording) {
            if (cache.count < CACHE_PAGES) cache.page[cache.count++] = out[i];
            else cache.overflow = 1;
        }
    }
    C2VitaTextCost.draw_ns += C2VitaNowNS() - t1;
}

void C2VitaGlyphCacheDraw(void) {
    int i;
#ifdef __vita__
    if (!C2VitaHUDRecording) {
        C2VitaMJDeferredTake(C2MJ_TEXT);
        if (C2VitaMJDeferredChecks) C2VitaMJAssertOwner();
    }
#endif
    for (i = 0; i < cache.count; i++) DrawPage(cache.page[i]);
    cache.frame = cache_frame;
}

void C2VitaGlyphBatchStats(unsigned* inputs, unsigned* outputs, unsigned* bytes) {
    *inputs = hud_inputs; *outputs = hud_draws; *bytes = hud_bytes;
    hud_inputs = hud_draws = hud_bytes = 0;
}
#endif
