/* Alpha surfaces in a combined bucket/Z-buffer scene must follow opaque geometry.
 * Snapshot geometry and resolved uniforms: effects reuse/update/free source models
 * and materials between RenderAdd calls. Never retain their mutable pointers.
 * The old BRender 1.4 bucket adaptation remains disabled.
 */
#include "drv.h"
#include "transparency.h"
#ifdef __vita__
#include "../../../carma2/platform/sdl3/vita_perf.h"
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#endif
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

typedef struct transparent_vertex {
    float p[3], uv[2], normal[3], colour[4];
} transparent_vertex;

typedef struct transparent_gl_state {
    GLint texture, min_filter, mag_filter, wrap_s, wrap_t;
    GLint src_rgb, dst_rgb, src_alpha, dst_alpha, depth_func, cull_mode;
    GLint viewport[4], framebuffer;
    GLfloat anisotropy, offset_factor, offset_units;
    GLboolean blend, depth, depth_write, cull, offset, colour_write[4];
} transparent_gl_state;

/* What a queued draw needs besides its geometry; all items of one group of a fixed model share one,
 * so that equal pointers mean equal state. */
typedef struct transparent_share {
    shader_data_model model;
#ifdef __vita__
    /* Native Cg reads only this128byte prefix, not the4608byte light array.
     * Thousands of transparent groups otherwise exhaust the Vita game heap. */
    unsigned char scene[offsetof(shader_data_scene, lights)];
#else
    shader_data_scene scene;
#endif
    transparent_gl_state gl;
} transparent_share;

typedef struct gl_transparent_draw {
    float depth;
    unsigned int seq; /* queue order: equal depths keep it */
    GLsizei vertex_count, index_count;
    /* drawn from the owner's buffers (ref_vao != 0, no vertices follow) or from the copy below */
    GLuint ref_vao;
    br_geometry_stored* ref_owner;
    size_t ref_first; /* first index in the owner's index buffer */
    transparent_share* share;
    /* Followed by vertex_count vertices, then index_count ushort indices. */
} gl_transparent_draw;

#ifdef __vita__
/* The driver shadow (vita_state.h) answers most of the questions of a capture, 70 of them a frame in a busy view. */
static int shadow_capture(transparent_gl_state* s) {
    const vita_state_value* v = C2VitaDriverState.value;
    const vita_texture_value* t;
    if (!C2VitaOptEnabled(1) || !C2VitaDriverState.active_valid || !C2VitaDriverState.bound_valid[C2VitaDriverState.active]
        || !v[VS_BLEND_FUNC].valid || !v[VS_DEPTH_FUNC].valid || !v[VS_CULL_FACE].valid || !v[VS_DEPTH_MASK].valid
        || !v[VS_COLOUR_MASK].valid || !v[VS_BLEND].valid || !v[VS_DEPTH].valid || !v[VS_CULL].valid || !v[VS_OFFSET].valid) return 0;
    s->texture = (GLint)C2VitaDriverState.bound[C2VitaDriverState.active];
    if (s->texture != 0) {
        t = &C2VitaDriverState.texture[s->texture & (VS_TEXTURES - 1)];
        if (t->name != (GLuint)s->texture || (t->valid & 15u) != 15u) return 0;
        if (GLAD_GL_EXT_texture_filter_anisotropic) {
            if (!(t->valid & 16u)) return 0;
            memcpy(&s->anisotropy, &t->value[4], sizeof(s->anisotropy));
        }
        s->min_filter = t->value[0]; s->mag_filter = t->value[1]; s->wrap_s = t->value[2]; s->wrap_t = t->value[3];
    }
    s->src_rgb = v[VS_BLEND_FUNC].value[0]; s->dst_rgb = v[VS_BLEND_FUNC].value[1];
    s->src_alpha = v[VS_BLEND_FUNC].value[2]; s->dst_alpha = v[VS_BLEND_FUNC].value[3];
    s->depth_func = v[VS_DEPTH_FUNC].value[0]; s->cull_mode = v[VS_CULL_FACE].value[0];
    s->depth_write = (GLboolean)v[VS_DEPTH_MASK].value[0];
    s->colour_write[0] = (GLboolean)v[VS_COLOUR_MASK].value[0]; s->colour_write[1] = (GLboolean)v[VS_COLOUR_MASK].value[1];
    s->colour_write[2] = (GLboolean)v[VS_COLOUR_MASK].value[2]; s->colour_write[3] = (GLboolean)v[VS_COLOUR_MASK].value[3];
    s->blend = (GLboolean)v[VS_BLEND].value[0]; s->depth = (GLboolean)v[VS_DEPTH].value[0];
    s->cull = (GLboolean)v[VS_CULL].value[0]; s->offset = (GLboolean)v[VS_OFFSET].value[0];
    glGetIntegerv(GL_VIEWPORT, s->viewport);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &s->framebuffer);
    glGetFloatv(GL_POLYGON_OFFSET_FACTOR, &s->offset_factor);
    glGetFloatv(GL_POLYGON_OFFSET_UNITS, &s->offset_units);
    return 1;
}
#endif
static void capture_gl(transparent_gl_state* s) {
#ifdef __vita__
    if (shadow_capture(s)) return;
#endif
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &s->texture);
    if (s->texture != 0) {
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &s->min_filter);
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &s->mag_filter);
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &s->wrap_s);
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &s->wrap_t);
        if (GLAD_GL_EXT_texture_filter_anisotropic)
            glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, &s->anisotropy);
    }
    glGetIntegerv(GL_BLEND_SRC_RGB, &s->src_rgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &s->dst_rgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &s->src_alpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &s->dst_alpha);
    glGetIntegerv(GL_DEPTH_FUNC, &s->depth_func);
    glGetIntegerv(GL_CULL_FACE_MODE, &s->cull_mode);
    glGetIntegerv(GL_VIEWPORT, s->viewport);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &s->framebuffer);
    glGetFloatv(GL_POLYGON_OFFSET_FACTOR, &s->offset_factor);
    glGetFloatv(GL_POLYGON_OFFSET_UNITS, &s->offset_units);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &s->depth_write);
    glGetBooleanv(GL_COLOR_WRITEMASK, s->colour_write);
    s->blend = glIsEnabled(GL_BLEND);
    s->depth = glIsEnabled(GL_DEPTH_TEST);
    s->cull = glIsEnabled(GL_CULL_FACE);
    s->offset = glIsEnabled(GL_POLYGON_OFFSET_FILL);
}

static void enable(GLenum cap, GLboolean value) {
    if (value) glEnable(cap); else glDisable(cap);
}

static void apply_gl(const transparent_gl_state* s) {
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s->framebuffer);
    glViewport(s->viewport[0], s->viewport[1], s->viewport[2], s->viewport[3]);
    glBindTexture(GL_TEXTURE_2D, s->texture);
    if (s->texture != 0) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, s->min_filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, s->mag_filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, s->wrap_s);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, s->wrap_t);
        if (GLAD_GL_EXT_texture_filter_anisotropic)
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, s->anisotropy);
    }
    enable(GL_BLEND, s->blend);
    enable(GL_DEPTH_TEST, s->depth);
    enable(GL_CULL_FACE, s->cull);
    enable(GL_POLYGON_OFFSET_FILL, s->offset);
    glBlendFuncSeparate(s->src_rgb, s->dst_rgb, s->src_alpha, s->dst_alpha);
    glDepthFunc(s->depth_func);
    glDepthMask(s->depth_write);
    glCullFace(s->cull_mode);
    glPolygonOffset(s->offset_factor, s->offset_units);
    glColorMask(s->colour_write[0], s->colour_write[1], s->colour_write[2], s->colour_write[3]);
}

/* The queued groups of a frame live in reused memory chunks and a pointer array, sorted once at the
 * flush (a group's copy and a sorted list insert each cost an allocation and a list walk; a tree-lined
 * view queues 100+ groups a frame). */
typedef struct transparent_chunk {
    struct transparent_chunk* next;
    size_t size, used;
} transparent_chunk;
#define CHUNK_HEADER ((sizeof(transparent_chunk) + 15) & ~(size_t)15)
static transparent_chunk* chunks;
static transparent_chunk* chunk_current;
static gl_transparent_draw** queued;
static int queued_count, queued_capacity;

static void* arena_alloc(size_t bytes) {
    transparent_chunk* c;
    bytes = (bytes + 15) & ~(size_t)15;
    for (c = chunk_current; c != NULL; c = c->next) {
        if (c->size - c->used >= bytes) {
            void* p = (unsigned char*)c + CHUNK_HEADER + c->used;
            c->used += bytes;
            chunk_current = c;
            return p;
        }
    }
    {
        size_t size = bytes > 1024 * 1024 ? bytes : 1024 * 1024;
        transparent_chunk** link = &chunks;
        c = malloc(CHUNK_HEADER + size);
        if (c == NULL) return NULL;
        c->next = NULL;
        c->size = size;
        c->used = bytes;
        while (*link != NULL) link = &(*link)->next;
        *link = c;
        chunk_current = c;
        return (unsigned char*)c + CHUNK_HEADER;
    }
}

static void arena_reset(void) {
    transparent_chunk* c;
    for (c = chunks; c != NULL; c = c->next) c->used = 0;
    chunk_current = chunks;
    queued_count = 0;
}

static int compare_draws(const void* a, const void* b) {
    const gl_transparent_draw* x = *(gl_transparent_draw* const*)a;
    const gl_transparent_draw* y = *(gl_transparent_draw* const*)b;
    if (x->depth != y->depth) return x->depth > y->depth ? -1 : 1; /* back to front */
    return x->seq < y->seq ? -1 : x->seq > y->seq;
}

#ifdef __vita__
/* Converted vertices are object-space: a changing model-view matrix only changes
 * uniforms and the sort key. Exact source comparisons also catch prepared data
 * edited without BrModelUpdate. Never retain a cache pointer in the draw queue:
 * effects can modify/free the owner before flush. */
#define TRANS_CACHE_SLOTS 512
#define TRANS_CACHE_BUDGET (2u * 1024u * 1024u)
typedef struct {
    br_geometry_stored* owner;
    const struct v11group* group;
    size_t raw_bytes, converted_bytes;
    unsigned nv, nf;
    unsigned char* data;
} transparent_cache;
static transparent_cache converted_cache[TRANS_CACHE_SLOTS];
static size_t converted_cache_bytes;
static void cache_drop(transparent_cache* c) {
    if (c->data) {
        converted_cache_bytes -= c->raw_bytes + c->converted_bytes;
        free(c->data);
    }
    memset(c, 0, sizeof(*c));
}
void GLForgetTransparentGeometry(br_geometry_stored* owner) {
    C2VitaMJAssertOwner();
    for (unsigned i = 0; i < TRANS_CACHE_SLOTS; ++i)
        if (!owner || converted_cache[i].owner == owner) cache_drop(converted_cache + i);
    /* queued draws from its buffers go with it */
    for (int k = 0; k < queued_count; k++)
        if (queued[k]->ref_vao != 0 && (!owner || queued[k]->ref_owner == owner)) queued[k]->index_count = 0;
}
static transparent_cache* cache_find(br_geometry_stored* owner, const struct v11group* g, int* hit) {
    size_t vb = g->nvertices * sizeof(*g->vertices);
    size_t cb = g->nvertices * sizeof(*g->vertex_colours);
    size_t fb = g->nfaces * sizeof(*g->faces);
    size_t raw = vb + cb + fb;
    size_t out = g->nvertices * sizeof(transparent_vertex) + g->nfaces * 3 * sizeof(br_uint_16);
    uintptr_t key = (uintptr_t)owner ^ ((uintptr_t)g >> 4);
    transparent_cache* c = converted_cache + ((key ^ (key >> 12)) & (TRANS_CACHE_SLOTS - 1));
    *hit = 0;
    if (c->owner == owner && c->group == g && c->nv == g->nvertices && c->nf == g->nfaces
            && c->data && !memcmp(c->data, g->vertices, vb)
            && !memcmp(c->data + vb, g->vertex_colours, cb)
            && !memcmp(c->data + vb + cb, g->faces, fb)) {
        *hit = 1;
        return c;
    }
    cache_drop(c);
    if (raw + out > TRANS_CACHE_BUDGET - converted_cache_bytes) return NULL;
    c->data = malloc(raw + out);
    if (!c->data) return NULL; /* optional optimisation */
    c->owner = owner; c->group = g; c->nv = g->nvertices; c->nf = g->nfaces;
    c->raw_bytes = raw; c->converted_bytes = out;
    memcpy(c->data, g->vertices, vb);
    memcpy(c->data + vb, g->vertex_colours, cb);
    memcpy(c->data + vb + cb, g->faces, fb);
    converted_cache_bytes += raw + out;
    return c;
}
#else
void GLForgetTransparentGeometry(br_geometry_stored* owner) { (void)owner; }
#endif

br_boolean GLQueueTransparent(br_renderer* renderer, br_geometry_stored* owner, const struct v11group* group, const shader_data_model* model) {
    const state_stack* state = renderer->state.current;
    gl_transparent_draw* draw;
    transparent_vertex* vertices;
    br_uint_16* indices;
    float z = 0.f;
    br_size_t bytes;
    int i, j;
#ifdef __vita__
    transparent_cache* cached = NULL;
    int cache_hit = 0;
#else
    (void)owner;
#endif

#ifdef __vita__
    C2VitaMJAssertOwner();
#endif
    /* Pure Z-buffer/UI/shadow passes keep their immediate ordering. */
    if (state->hidden.type != BRT_BUCKET_AND_BUFFER && state->hidden.type != BRT_BUCKET_SORT)
        return BR_FALSE;
    if (state->output.depth == NULL || state->surface.force_front || state->surface.force_back)
        return BR_FALSE;
    if (!(state->prim.flags & PRIMF_BLEND) &&
        !(state->prim.colour_map != NULL && state->prim.colour_map->blended))
        return BR_FALSE;
    if (group->nvertices == 0 || group->nfaces == 0)
        return BR_FALSE;

    if (queued_count == queued_capacity) {
        int capacity = queued_capacity ? queued_capacity * 2 : 256;
        gl_transparent_draw** grown = realloc(queued, capacity * sizeof(*queued));
        if (grown == NULL) BrFailure("Out of memory queueing transparent geometry");
        queued = grown;
        queued_capacity = capacity;
    }
#ifdef __vita__
    C2VitaPerfGLCount(C2VPC_TRANSPARENT);
    if (C2_VITA_SPLIT_ACTIVE) {
        /* Reasons overlap: distinguish material opacity/blend from texture alpha
         * without guessing from aggregate group counts or changing classification. */
        const br_buffer_stored* map = state->prim.colour_map;
        if (state->prim.flags & PRIMF_BLEND) C2VitaPerfGLCount(C2VPC_TRANS_BLEND);
        if (state->prim.index_blend) C2VitaPerfGLCount(C2VPC_TRANS_TABLE);
        if (model->alpha != 1.f) C2VitaPerfGLCount(C2VPC_TRANS_OPACITY);
        if (map && map->blended) {
            C2VitaPerfGLCount(C2VPC_TRANS_TEXTURE);
            if (map->source && map->source->type == BR_PMT_RGBA_4444) C2VitaPerfGLCount(C2VPC_TRANS_4444);
            if (map->source && (map->source->type == BR_PMT_RGBA_8888 || map->source->type == BR_PMT_ARGB_8888))
                C2VitaPerfGLCount(C2VPC_TRANS_8888);
        }
    }
    C2VitaPerfGLCount(C2VPC_REFILLS);
    C2VitaPerfGLAdd(C2VPC_VERTICES, group->nvertices);
    C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, group->nvertices*sizeof(*vertices) + group->nfaces*3*sizeof(*indices));
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
#endif
    bytes = sizeof(*draw) + group->nvertices * sizeof(*vertices) + group->nfaces * 3 * sizeof(*indices);
    draw = arena_alloc(bytes);
    if (draw != NULL) draw->share = arena_alloc(sizeof(*draw->share));
    if (draw == NULL || draw->share == NULL) BrFailure("Out of memory snapshotting transparent geometry");
    draw->vertex_count = group->nvertices;
    draw->index_count = group->nfaces * 3;
    draw->ref_vao = 0;
    draw->ref_owner = NULL;
    draw->ref_first = 0;
    draw->share->model = *model;
    memcpy(&draw->share->scene, &renderer->state.cache.scene, sizeof(draw->share->scene));
    capture_gl(&draw->share->gl);
    /* Opaque depth is complete at replay; sorted alpha must not occlude itself. */
    draw->share->gl.depth_write = GL_FALSE;
    vertices = (transparent_vertex*)(draw + 1);
    indices = (br_uint_16*)(vertices + group->nvertices);
#ifdef __vita__
    if (C2VitaOptEnabled(0)) cached = cache_find(owner, group, &cache_hit);
    if (cache_hit) {
        memcpy(vertices, cached->data + cached->raw_bytes, cached->converted_bytes);
        C2VitaPerfGLCount(C2VPC_TRANS_CACHE);
    } else
#endif
    {
        for (i = 0; i < group->nvertices; i++) {
            const struct fmt_vertex* v = &group->vertices[i];
            br_colour c = group->vertex_colours[i];
            for (j = 0; j < 3; j++) {
                vertices[i].p[j] = v->p.v[j];
                vertices[i].normal[j] = v->n.v[j];
            }
            vertices[i].uv[0] = v->map.v[0];
            vertices[i].uv[1] = v->map.v[1];
            vertices[i].colour[0] = BR_RED(c) / 255.f;
            vertices[i].colour[1] = BR_GRN(c) / 255.f;
            vertices[i].colour[2] = BR_BLU(c) / 255.f;
            vertices[i].colour[3] = BR_ALPHA(c) / 255.f;
            z += v->p.v[0] * model->model_view.m[0][2]
                + v->p.v[1] * model->model_view.m[1][2]
                + v->p.v[2] * model->model_view.m[2][2] + model->model_view.m[3][2];
        }
        for (i = 0; i < group->nfaces; i++)
            for (j = 0; j < 3; j++) indices[3 * i + j] = group->faces[i].vertices[j];
#ifdef __vita__
        if (cached) memcpy(cached->data + cached->raw_bytes, vertices, cached->converted_bytes);
#endif
    }
#ifdef __vita__
    if (cache_hit) {
        /* Preserve the original sum order, including floating-point rounding. */
        for (i = 0; i < group->nvertices; i++) {
            const struct fmt_vertex* v = &group->vertices[i];
            z += v->p.v[0] * model->model_view.m[0][2]
                + v->p.v[1] * model->model_view.m[1][2]
                + v->p.v[2] * model->model_view.m[2][2] + model->model_view.m[3][2];
        }
    }
#endif
    draw->depth = -z / group->nvertices;
    /* back to front at the flush, groups of equal depth in queue order */
    draw->seq = (unsigned int)queued_count;
    queued[queued_count++] = draw;
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
    return BR_TRUE;
}

#ifdef __vita__
static int items_sorted(const state_stack* state) {
    if (state->hidden.type != BRT_BUCKET_AND_BUFFER && state->hidden.type != BRT_BUCKET_SORT) return 0;
    if (state->output.depth == NULL || state->surface.force_front || state->surface.force_back) return 0;
    return (state->prim.flags & PRIMF_BLEND) || (state->prim.colour_map != NULL && state->prim.colour_map->blended);
}

/* How far a unit sphere reaches along each clip coordinate. */
static void item_reach(const br_matrix4* mvp, float reach[4]) {
    int k;
    for (k = 0; k < 4; k++)
        reach[k] = __builtin_sqrtf(mvp->m[0][k] * mvp->m[0][k] + mvp->m[1][k] * mvp->m[1][k] + mvp->m[2][k] * mvp->m[2][k]);
}
/* Whether the item's bounding sphere reaches into the view volume. */
static int item_visible(const vita_transparent_item* it, const br_matrix4* mvp, const float reach[4]) {
    float clip[4], r = it->radius, w;
    int k;
    if (!it->enabled || it->index_count == 0) return 0;
    for (k = 0; k < 4; k++)
        clip[k] = it->centre[0] * mvp->m[0][k] + it->centre[1] * mvp->m[1][k] + it->centre[2] * mvp->m[2][k] + mvp->m[3][k];
    w = clip[3] + r * reach[3];
    if (w <= 0.f) return 0; /* behind the eye */
    if (clip[0] - r * reach[0] > w || clip[0] + r * reach[0] < -w) return 0;
    if (clip[1] - r * reach[1] > w || clip[1] + r * reach[1] < -w) return 0;
    if (clip[2] - r * reach[2] > w) return 0; /* beyond the far plane */
    return 1;
}
/* The items of the group last asked about that are in view (for the queueing that follows). */
static struct { br_geometry_stored* owner; int group, count, capacity; int* item; } in_view;
int GLTransparentItemsAnyVisible(br_geometry_stored* owner, int group_index, const shader_data_model* model) {
    float reach[4];
    int i, first = owner->vita_item_first[group_index], end = owner->vita_item_first[group_index + 1];
    C2VitaMJAssertOwner();
    if (end - first > in_view.capacity) {
        int* grown = realloc(in_view.item, (end - first) * sizeof(int));
        if (grown == NULL) BrFailure("Out of memory culling transparent geometry");
        in_view.item = grown;
        in_view.capacity = end - first;
    }
    in_view.owner = owner;
    in_view.group = group_index;
    in_view.count = 0;
    item_reach(&model->mvp, reach);
    for (i = first; i < end; i++)
        if (item_visible(&owner->vita_items[i], &model->mvp, reach)) in_view.item[in_view.count++] = i;
    return in_view.count;
}

/* Fixed blended geometry: no vertices are copied or uploaded; each visible item becomes a queued
 * draw of a range of the owner's index buffer, sorted by the depth of its centre. */
br_boolean GLQueueTransparentItems(br_renderer* renderer, br_geometry_stored* owner, int group_index, const gl_groupinfo* gi, const shader_data_model* model) {
    const br_matrix4* mv = &model->model_view;
    transparent_share* share = NULL;
    int n;

    C2VitaMJAssertOwner();
    if (!items_sorted(renderer->state.current)) return BR_FALSE;
    if (in_view.owner != owner || in_view.group != group_index) GLTransparentItemsAnyVisible(owner, group_index, model);
    for (n = 0; n < in_view.count; n++) {
        const vita_transparent_item* it = &owner->vita_items[in_view.item[n]];
        gl_transparent_draw* draw;
        if (queued_count == queued_capacity) {
            int capacity = queued_capacity ? queued_capacity * 2 : 256;
            gl_transparent_draw** grown = realloc(queued, capacity * sizeof(*queued));
            if (grown == NULL) BrFailure("Out of memory queueing transparent geometry");
            queued = grown;
            queued_capacity = capacity;
        }
        if (share == NULL) {
            share = arena_alloc(sizeof(*share));
            if (share == NULL) BrFailure("Out of memory snapshotting transparent geometry");
            share->model = *model;
            memcpy(&share->scene, &renderer->state.cache.scene, sizeof(share->scene));
            capture_gl(&share->gl);
            share->gl.depth_write = GL_FALSE;
        }
        draw = arena_alloc(sizeof(*draw));
        if (draw == NULL) BrFailure("Out of memory snapshotting transparent geometry");
        C2VitaPerfGLCount(C2VPC_TRANSPARENT);
        draw->vertex_count = 0;
        draw->index_count = (GLsizei)it->index_count;
        draw->ref_vao = owner->gl_vao;
        draw->ref_owner = owner;
        draw->ref_first = (size_t)(br_uintptr_t)gi->offset / sizeof(br_uint_16) + it->first_index;
        draw->share = share;
        draw->depth = -(it->centre[0] * mv->m[0][2] + it->centre[1] * mv->m[1][2] + it->centre[2] * mv->m[2][2] + mv->m[3][2]);
        draw->seq = (unsigned int)queued_count;
        queued[queued_count++] = draw;
    }
    in_view.owner = NULL;
    return BR_TRUE;
}

void GLDrawTransparentItems(br_geometry_stored* owner, int group_index, const gl_groupinfo* gi) {
    int i;
    for (i = owner->vita_item_first[group_index]; i < owner->vita_item_first[group_index + 1]; i++) {
        const vita_transparent_item* it = &owner->vita_items[i];
        if (it->enabled && it->index_count != 0)
            glDrawElements(GL_TRIANGLES, (GLsizei)it->index_count, GL_UNSIGNED_SHORT,
                (const void*)((br_uintptr_t)gi->offset + (size_t)it->first_index * sizeof(br_uint_16)));
    }
}
#endif

static void init_buffers(br_renderer* renderer, HVIDEO video) {
    const GLint attributes[] = {video->brenderProgram.attributes.aPosition, video->brenderProgram.attributes.aUV,
        video->brenderProgram.attributes.aNormal, video->brenderProgram.attributes.aColour};
    const GLint sizes[] = {3, 2, 3, 4};
    const size_t offsets[] = {offsetof(transparent_vertex, p), offsetof(transparent_vertex, uv),
        offsetof(transparent_vertex, normal), offsetof(transparent_vertex, colour)};
    int i;
    if (renderer->transparent_vao != 0) return;
    glGenVertexArrays(1, &renderer->transparent_vao);
    glGenBuffers(1, &renderer->transparent_vbo);
    glGenBuffers(1, &renderer->transparent_ibo);
    glBindVertexArray(renderer->transparent_vao);
    glBindBuffer(GL_ARRAY_BUFFER, renderer->transparent_vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, renderer->transparent_ibo);
    for (i = 0; i < 4; i++) {
        if (attributes[i] < 0) continue;
        glEnableVertexAttribArray(attributes[i]);
        glVertexAttribPointer(attributes[i], sizes[i], GL_FLOAT, GL_FALSE, sizeof(transparent_vertex), (void*)offsets[i]);
    }
}

/* Only the state that differs from the previous group (all of it for the first). */
static void apply_gl_changes(const transparent_gl_state* s, const transparent_gl_state* last) {
    if (last == NULL) {
        apply_gl(s);
        return;
    }
    if (s->framebuffer != last->framebuffer) glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s->framebuffer);
    if (memcmp(s->viewport, last->viewport, sizeof(s->viewport)) != 0)
        glViewport(s->viewport[0], s->viewport[1], s->viewport[2], s->viewport[3]);
    if (s->texture != last->texture) glBindTexture(GL_TEXTURE_2D, s->texture);
    if (s->texture != 0 && (s->texture != last->texture || s->min_filter != last->min_filter || s->mag_filter != last->mag_filter
            || s->wrap_s != last->wrap_s || s->wrap_t != last->wrap_t || s->anisotropy != last->anisotropy)) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, s->min_filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, s->mag_filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, s->wrap_s);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, s->wrap_t);
        if (GLAD_GL_EXT_texture_filter_anisotropic)
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, s->anisotropy);
    }
    if (s->blend != last->blend) enable(GL_BLEND, s->blend);
    if (s->depth != last->depth) enable(GL_DEPTH_TEST, s->depth);
    if (s->cull != last->cull) enable(GL_CULL_FACE, s->cull);
    if (s->offset != last->offset) enable(GL_POLYGON_OFFSET_FILL, s->offset);
    if (s->src_rgb != last->src_rgb || s->dst_rgb != last->dst_rgb || s->src_alpha != last->src_alpha || s->dst_alpha != last->dst_alpha)
        glBlendFuncSeparate(s->src_rgb, s->dst_rgb, s->src_alpha, s->dst_alpha);
    if (s->depth_func != last->depth_func) glDepthFunc(s->depth_func);
    if (s->depth_write != last->depth_write) glDepthMask(s->depth_write);
    if (s->cull_mode != last->cull_mode) glCullFace(s->cull_mode);
    if (s->offset_factor != last->offset_factor || s->offset_units != last->offset_units)
        glPolygonOffset(s->offset_factor, s->offset_units);
    if (memcmp(s->colour_write, last->colour_write, sizeof(s->colour_write)) != 0)
        glColorMask(s->colour_write[0], s->colour_write[1], s->colour_write[2], s->colour_write[3]);
}

void GLFlushTransparent(br_renderer* renderer) {
    static transparent_vertex* vertex_buffer;
    static br_uint_16* index_buffer;
    static size_t vertex_capacity, index_capacity;
    HVIDEO video;
    transparent_gl_state saved;
    const transparent_gl_state* last = NULL;
    const void* last_scene = NULL;
    const shader_data_model* last_model = NULL;
    const transparent_share* last_share = NULL;
#ifdef __vita__
    static br_uint_16* joined; /* the indices of consecutive items drawn as one */
    static size_t joined_capacity;
    static int join = -1;
    if (join < 0) join = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 16);
#endif
    GLint vao, array_buffer, uniform_buffer;
    unsigned int groups = 0, bytes = 0;
    int i = 0, fast = 1;
#ifdef __vita__
    C2VitaMJAssertOwner();
#endif
    if (queued_count == 0) return;
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_TRANS_FLUSH);
#endif
#ifdef __vita__
    {
        /* test: C2_TEST_AB=transp alternates with one upload and full state per group */
        extern int C2VitaABFeature(const char* pFeature, int pDefault);
        fast = C2VitaABFeature("transp", 1);
    }
#endif
    video = &renderer->pixelmap->screen->asFront.video;
#ifdef __vita__
    {
        extern int gGLModelUboValid;
        gGLModelUboValid = 0; /* this pass writes the model block */
    }
#endif
    qsort(queued, (size_t)queued_count, sizeof(*queued), compare_draws);
    capture_gl(&saved);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer);
    glGetIntegerv(GL_UNIFORM_BUFFER_BINDING, &uniform_buffer);
    init_buffers(renderer, video);
    glBindVertexArray(renderer->transparent_vao);
    GLuint bound_vao = renderer->transparent_vao;
    while (i < queued_count) {
        /* the next run of groups whose vertices fit 16-bit indices: one upload for all of them */
        int first = i, k;
        size_t nv = 0, ni = 0, at_v = 0, at_i = 0;
        while (i < queued_count && (i == first || (fast && nv + queued[i]->vertex_count <= 65535))) {
            if (queued[i]->ref_vao == 0) {
                nv += queued[i]->vertex_count;
                ni += queued[i]->index_count;
            }
            i++;
        }
        if (nv > vertex_capacity) {
            transparent_vertex* grown = realloc(vertex_buffer, nv * sizeof(*vertex_buffer));
            if (grown == NULL) BrFailure("Out of memory drawing transparent geometry");
            vertex_buffer = grown;
            vertex_capacity = nv;
        }
        if (ni > index_capacity) {
            br_uint_16* grown = realloc(index_buffer, ni * sizeof(*index_buffer));
            if (grown == NULL) BrFailure("Out of memory drawing transparent geometry");
            index_buffer = grown;
            index_capacity = ni;
        }
#ifdef __vita__
        if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
        C2VitaPerfGLCount(C2VPC_REFILLS);
        C2VitaPerfGLAdd(C2VPC_VERTICES, nv);
        C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, nv*sizeof(*vertex_buffer) + ni*sizeof(*index_buffer));
#endif
        for (k = first; k < i; k++) {
            const gl_transparent_draw* draw = queued[k];
            const transparent_vertex* vertices = (const transparent_vertex*)(draw + 1);
            const br_uint_16* indices = (const br_uint_16*)(vertices + draw->vertex_count);
            int n;
            if (draw->ref_vao != 0) continue; /* drawn from its owner's buffers */
            memcpy(vertex_buffer + at_v, vertices, draw->vertex_count * sizeof(*vertices));
            for (n = 0; n < draw->index_count; n++) index_buffer[at_i + n] = (br_uint_16)(indices[n] + at_v);
            at_v += draw->vertex_count;
            at_i += draw->index_count;
            groups++;
            bytes += sizeof(*draw) + draw->vertex_count * sizeof(*vertices) + draw->index_count * sizeof(*indices);
        }
#ifdef __vita__
        if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
        if (nv != 0) {
            if (bound_vao != renderer->transparent_vao) {
                glBindVertexArray(renderer->transparent_vao);
                bound_vao = renderer->transparent_vao;
            }
            glBindBuffer(GL_ARRAY_BUFFER, renderer->transparent_vbo);
            glBufferData(GL_ARRAY_BUFFER, nv * sizeof(*vertex_buffer), vertex_buffer, GL_STREAM_DRAW);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, ni * sizeof(*index_buffer), index_buffer, GL_STREAM_DRAW);
        }
        at_i = 0;
        for (k = first; k < i; k++) {
            const gl_transparent_draw* draw = queued[k];
            if (draw->index_count == 0) continue; /* its owner was freed */
            if (draw->share != last_share || !fast) {
                const transparent_share* share = draw->share;
                last_share = share;
                apply_gl_changes(&share->gl, last);
                last = fast ? &share->gl : NULL;
                if (!fast || last_scene == NULL || memcmp(last_scene, &share->scene, sizeof(share->scene)) != 0) {
                    glBindBuffer(GL_UNIFORM_BUFFER, video->brenderProgram.uboScene);
                    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(share->scene), &share->scene);
                    last_scene = &share->scene;
                }
                if (!fast || last_model == NULL || memcmp(last_model, &share->model, sizeof(share->model)) != 0) {
                    glBindBuffer(GL_UNIFORM_BUFFER, video->brenderProgram.uboModel);
                    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(share->model), &share->model);
                    last_model = &share->model;
                }
            }
            if (draw->ref_vao != 0) {
                if (bound_vao != draw->ref_vao) {
                    glBindVertexArray(draw->ref_vao);
                    bound_vao = draw->ref_vao;
                }
#ifdef __vita__
                /* items with the same state that follow each other in depth order: one draw */
                if (join && !C2VitaGLQueueActive() && fast && draw->ref_owner->vita_item_indices != NULL) {
                    int next = k + 1;
                    size_t count = draw->index_count;
                    while (next < i && queued[next]->share == draw->share) count += queued[next++]->index_count;
                    if (count != (size_t)draw->index_count) {
                        size_t at = 0;
                        if (count > joined_capacity) {
                            br_uint_16* grown = realloc(joined, count * sizeof(*joined));
                            if (grown == NULL) BrFailure("Out of memory drawing transparent geometry");
                            joined = grown;
                            joined_capacity = count;
                        }
                        for (; k < next; k++) {
                            memcpy(joined + at, queued[k]->ref_owner->vita_item_indices + queued[k]->ref_first,
                                queued[k]->index_count * sizeof(*joined));
                            at += queued[k]->index_count;
                        }
                        k = next - 1;
                        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); /* vitaGL copies client indices to its frame memory */
                        glDrawElements(GL_TRIANGLES, (GLsizei)count, GL_UNSIGNED_SHORT, joined);
                        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, draw->ref_owner->gl_ibo);
                        continue;
                    }
                }
#endif
                glDrawElements(GL_TRIANGLES, draw->index_count, GL_UNSIGNED_SHORT, (const void*)(draw->ref_first * sizeof(br_uint_16)));
                continue;
            }
            if (bound_vao != renderer->transparent_vao) {
                glBindVertexArray(renderer->transparent_vao);
                bound_vao = renderer->transparent_vao;
            }
            glDrawElements(GL_TRIANGLES, draw->index_count, GL_UNSIGNED_SHORT, (const void*)(at_i * sizeof(*index_buffer)));
            at_i += draw->index_count;
        }
    }
    arena_reset();
    glBindBuffer(GL_UNIFORM_BUFFER, video->brenderProgram.uboScene);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, GL_SCENE_UNIFORM_BYTES, &renderer->state.cache.scene);
    glBindBuffer(GL_UNIFORM_BUFFER, uniform_buffer);
    apply_gl(&saved);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, array_buffer);
    {
        static int logging = -1;
        static unsigned int scenes;
        if (logging < 0) logging = getenv("C2_OBJLOG") != NULL;
        if (logging && (++scenes % 120) == 1)
            BrWarning("ALPHALOG groups=%u snapshot_bytes=%u", groups, bytes);
    }
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
}

void GLFreeTransparent(br_renderer* renderer) {
    arena_reset();
    GLForgetTransparentGeometry(NULL);
    renderer->transparent_head = NULL;
    if (renderer->transparent_vao != 0) glDeleteVertexArrays(1, &renderer->transparent_vao);
    if (renderer->transparent_vbo != 0) glDeleteBuffers(1, &renderer->transparent_vbo);
    if (renderer->transparent_ibo != 0) glDeleteBuffers(1, &renderer->transparent_ibo);
    renderer->transparent_vao = renderer->transparent_vbo = renderer->transparent_ibo = 0;
}
