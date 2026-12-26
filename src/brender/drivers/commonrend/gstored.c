#if defined(__vita__) && defined(BREND_DRIVER_GL)
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#include <stdio.h>
#include <stdlib.h>
#endif
/*
 * Geometry format for version 1 models — shared glrend/sdl3gpurend.
 *
 * The two drivers differ only in how they build and free the GPU-side
 * vertex/index storage and in GL's legacy order-table (bucket) divert path,
 * which is never enabled by the game (state_hidden.divert stays BRT_NONE).
 * Everything else — the template/object bookkeeping, the allocate scaffolding
 * and the per-group render loop — is identical and lives here.
 */
#include "brassert.h"
#include "drv.h"
#include "formats.h"
#include "commonrend.h"
#if defined(BREND_DRIVER_GL)
#include "transparency.h"
#endif
#include "state.h"
#include <math.h>
#include <string.h>
#if defined(__vita__) && defined(BREND_DRIVER_GL)
#include "../../../carma2/platform/sdl3/vita_perf.h"
#include "core/v1db/custsupt.h"
#endif

/*
 * Default dispatch table for geometry type (defined at end of file)
 */
static const struct br_geometry_stored_dispatch geometryStoredDispatch;

/*
 * Geometry format info. template
 */
#define F(f) offsetof(br_geometry_stored, f)

static struct br_tv_template_entry templateEntries[] = {
    { BRT(IDENTIFIER_CSTR), F(identifier), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
    { BRT(GEOMETRY_V1_MODEL), F(gv1model), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
    { BRT(SHARED_B), F(shared), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
};
#undef F

#if defined(BREND_DRIVER_GL)
/* ------------------------------------------------------------------ GL --- */
#include "edge_indices.h"

static GLuint create_vao(HVIDEO hVideo, GLuint vbo_posn, GLuint vbo, GLuint ibo) {
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    /* Separate buffer for positions. Makes it easier on tiling (i.e. mobile) GPUs. */
    glBindBuffer(GL_ARRAY_BUFFER, vbo_posn);
    glEnableVertexAttribArray(hVideo->brenderProgram.attributes.aPosition);
    glVertexAttribPointer(hVideo->brenderProgram.attributes.aPosition, 3, GL_FLOAT, GL_FALSE, 0, NULL);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    if (hVideo->brenderProgram.attributes.aUV >= 0) {
        glEnableVertexAttribArray(hVideo->brenderProgram.attributes.aUV);
        glVertexAttribPointer(hVideo->brenderProgram.attributes.aUV, 2, GL_FLOAT, GL_FALSE, sizeof(gl_vertex_f),
            (void*)offsetof(gl_vertex_f, map));
    }

    if (hVideo->brenderProgram.attributes.aNormal >= 0) {
        glEnableVertexAttribArray(hVideo->brenderProgram.attributes.aNormal);
        glVertexAttribPointer(hVideo->brenderProgram.attributes.aNormal, 3, GL_FLOAT, GL_FALSE, sizeof(gl_vertex_f),
            (void*)offsetof(gl_vertex_f, n));
    }

    if (hVideo->brenderProgram.attributes.aColour >= 0) {
        glEnableVertexAttribArray(hVideo->brenderProgram.attributes.aColour);
        glVertexAttribPointer(hVideo->brenderProgram.attributes.aColour, 4, GL_FLOAT, GL_FALSE,
            sizeof(gl_vertex_f), (void*)offsetof(gl_vertex_f, c));
    }

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBindVertexArray(0);
    return vao;
}

#ifdef __vita__
extern int C2VitaSlowLog; /* C2_TEST_SLOW=1: where refills spend their time */
extern unsigned long long C2VitaGLTicksNS(void);
unsigned long long C2VitaSlow[8]; /* refresh total ns, its buffer uploads, refreshes, cache refresh lookups ns, vertices, index builds */
#endif
static GLuint build_vbo_posn(const struct v11model* model, size_t total_vertices, GLuint buf) {
    br_vector3_f* vtx = BrScratchAllocate(total_vertices * sizeof(br_vector3_f));
    br_vector3_f* next = vtx;

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
    C2VitaPerfGLCount(C2VPC_REFILLS);
    C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, total_vertices * sizeof(br_vector3_f));
    C2VitaPerfGLAdd(C2VPC_VERTICES, total_vertices);
#endif

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        for (br_uint_16 v = 0; v < gp->nvertices; ++v) {
            *next++ = *(br_vector3_f*)&gp->vertices[v].p; /* our core: array-of-structs fmt_vertex */
        }
    }

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
    if (buf == 0) glGenBuffers(1, &buf);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
#ifdef __vita__
    unsigned long long slow_t0 = C2VitaSlowLog ? C2VitaGLTicksNS() : 0;
#endif
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(total_vertices * sizeof(br_vector3_f)), vtx, GL_STATIC_DRAW);
#ifdef __vita__
    if (slow_t0) { C2VitaSlow[1] += C2VitaGLTicksNS() - slow_t0; C2VitaSlow[4] += total_vertices; }
#endif
    BrScratchFree(vtx);
    return buf;
}

static GLuint build_vbo(const struct v11model* model, size_t total_vertices, GLuint buf) {
    /* Collate and upload the vertex data. */
    gl_vertex_f* vtx = (gl_vertex_f*)BrScratchAllocate(total_vertices * sizeof(gl_vertex_f));
    gl_vertex_f* nextVtx = vtx;

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
    C2VitaPerfGLCount(C2VPC_REFILLS);
    C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, total_vertices * sizeof(gl_vertex_f));
#endif

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        for (br_uint_16 v = 0; v < gp->nvertices; ++v, ++nextVtx) {
            nextVtx->map = *(br_vector2_f*)&gp->vertices[v].map;
            nextVtx->n = *(br_vector3_f*)&gp->vertices[v].n;
            /* multiply, not divide: four VFP divisions per vertex showed up in animated-model refills */
            nextVtx->c.v[0] = BR_RED(gp->vertex_colours[v]) * (1.0f / 255.0f);
            nextVtx->c.v[1] = BR_GRN(gp->vertex_colours[v]) * (1.0f / 255.0f);
            nextVtx->c.v[2] = BR_BLU(gp->vertex_colours[v]) * (1.0f / 255.0f);
            nextVtx->c.v[3] = BR_ALPHA(gp->vertex_colours[v]) * (1.0f / 255.0f);
        }
    }

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
    if (buf == 0) glGenBuffers(1, &buf);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
#ifdef __vita__
    unsigned long long slow_t0 = C2VitaSlowLog ? C2VitaGLTicksNS() : 0;
#endif
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(total_vertices * sizeof(gl_vertex_f)), vtx, GL_STATIC_DRAW);
#ifdef __vita__
    if (slow_t0) C2VitaSlow[1] += C2VitaGLTicksNS() - slow_t0;
#endif
    BrScratchFree(vtx);
    return buf;
}

static GLuint build_ibo(const struct v11model* model, size_t total_faces, gl_groupinfo* groups, GLuint buf) {
    br_uint_16* idx = (br_uint_16*)BrScratchAllocate(total_faces * 3 * sizeof(br_uint_16));

    br_uint_16* nextIdx = idx;
    br_uint_16 offset = 0;
    br_size_t face_offset = 0;

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
    C2VitaPerfGLCount(C2VPC_REFILLS);
    C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, total_faces * 3 * sizeof(br_uint_16));
#endif

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        for (br_uint_16 f = 0; f < gp->nfaces; ++f) {
            const v11face* fp = gp->faces + f;
            /* port: a face indexing outside its group (or past the 16-bit range) would make the GPU
             * read beyond the vertex buffer; desktop drivers tolerate that, the Vita GPU can hang.
             * Draw such a face as a degenerate triangle instead and report the model. */
            if (fp->vertices[0] >= gp->nvertices || fp->vertices[1] >= gp->nvertices
                    || fp->vertices[2] >= gp->nvertices || (br_uint_32)offset + gp->nvertices > 0x10000u) {
                static int reported;
                if (reported < 8) {
                    ++reported;
                    BrWarning("glrend: bad face %u/%u in group %u/%u: vertices %u,%u,%u of %u (offset %u)",
                        (unsigned)f, (unsigned)gp->nfaces, (unsigned)i, (unsigned)model->ngroups,
                        (unsigned)fp->vertices[0], (unsigned)fp->vertices[1], (unsigned)fp->vertices[2],
                        (unsigned)gp->nvertices, (unsigned)offset);
                }
                *nextIdx++ = offset;
                *nextIdx++ = offset;
                *nextIdx++ = offset;
                continue;
            }
            *nextIdx++ = fp->vertices[0] + offset;
            *nextIdx++ = fp->vertices[1] + offset;
            *nextIdx++ = fp->vertices[2] + offset;
        }

        groups[i].count = (GLsizei)gp->nfaces * 3;
        groups[i].offset = (void*)(br_uintptr_t)face_offset;
        groups[i].group = model->groups + i;

        face_offset += (br_size_t)gp->nfaces * 3 * sizeof(br_uint_16);

        offset += model->groups[i].nvertices;
    }

#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
    if (buf == 0) glGenBuffers(1, &buf);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buf);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)face_offset, idx, GL_STATIC_DRAW);
    BrScratchFree(idx);
    return buf;
}

static br_primitive* heapPrimitiveAdd(br_primitive_heap* heap, br_token type) {
    br_primitive* p = (br_primitive*)heap->current;

    ASSERT_MESSAGE("Out of heap space", p != NULL);

    p->type = type;

    heap->current += sizeof(br_primitive);
    return p;
}

enum {
    RM_FORCE_BACK = 0,
    RM_OPAQUE = 1,
    RM_TRANS = 2,
    RM_FORCE_FRONT = 3,
    RM_MAX = 4,
};

static int get_render_mode(const state_stack* state) {
    if (state->valid & MASK_STATE_SURFACE) {
        if (state->surface.force_back)
            return RM_FORCE_BACK;

        if (state->surface.force_front)
            return RM_FORCE_FRONT;

        /* Transparent? Defer. */
        if (state->surface.opacity < BR_SCALAR(1.0f))
            return RM_TRANS;
    }

    if (state->valid & MASK_STATE_PRIMITIVE) {
        /* Blend flags set? Defer.*/
        if (state->prim.flags & PRIMF_BLEND)
            return RM_TRANS;

        /* Has a blend table? Defer. */
        if (state->prim.index_blend != NULL)
            return RM_TRANS;

        if (state->prim.colour_map && state->prim.colour_map->source) {
            /* Keyed transparency? Defer. */
            if (state->prim.colour_map->source->flags & BR_PMF_KEYED_TRANSPARENCY)
                return RM_TRANS;
        }
    }

    return RM_OPAQUE;
}

/*
 * Determine which bucket to dump things into. At least four are needed
 * for the various render types.
 *
 * | Type        | Ratio | DT | Order |
 * |-------------|-------|----|-------|
 * | Force back  |  5%   |    | BtF   |
 * | Opaque      | 80%   | X  | FtB   |
 * | Transparent | 10%   | X  | BtF   |
 * | Force front |  5%   |    | BtF   |
 *
 * DT  = Depth Tested
 * BtF = Back-to-front
 * TtB = Front-to-back
 */
static br_uint_16 calculate_bucket(const br_order_table* ot, const state_stack* state, br_scalar* depth) {
    const br_scalar ratio_force_frontback = BR_SCALAR(0.05);
    const br_scalar ratio_transparent = BR_SCALAR(0.10);
    br_uint_16 count_forced, count_opaque, count_trans;
    int render_mode;
    br_scalar ot_size;
    br_uint_16 base, count;
    br_scalar tmp_depth;
    br_boolean force_btf = (state->valid & MASK_STATE_OUTPUT) && state->output.depth == NULL;

    ASSERT(BR_ADD(BR_MUL(ratio_force_frontback, BR_SCALAR(2)), ratio_transparent) < BR_SCALAR(1.0));

    render_mode = get_render_mode(state);

    /*
     * Case 1 - A single bucket.
     * Force back/front geometry to the back/front and pray
     * for the best
     */
    if (ot->size == 1) {
        if (render_mode == RM_FORCE_BACK)
            *depth = BR_SCALAR_MAX;
        else if (render_mode == RM_FORCE_FRONT)
            *depth = BR_SCALAR(0.0);
        return 0;
    }

    /*
     * Case 2 - 2 buckets.
     */
    if (ot->size == 2) {
        switch (render_mode) {
        case RM_FORCE_BACK:
            *depth = BR_SCALAR_MAX;
        case RM_OPAQUE:
        default:
            return 1;
        case RM_FORCE_FRONT:
            *depth = BR_SCALAR(0.0);
        case RM_TRANS:
            return 0;
        }
    }

    /*
     * Case 3 - 3 buckets.
     */
    if (ot->size == 3) {
        switch (render_mode) {
        case RM_FORCE_BACK:
            *depth = BR_SCALAR_MAX;
        case RM_OPAQUE:
        default:
            return 2;

        case RM_TRANS:
            return 1;
        case RM_FORCE_FRONT:
            return 0;
        }
    }

    /*
     * Case 4 - 4 buckets.
     */
    if (ot->size == 4) {
        switch (render_mode) {
        case RM_FORCE_BACK:
            return 3;
        case RM_OPAQUE:
        default:
            return 2;
        case RM_TRANS:
            return 1;
        case RM_FORCE_FRONT:
            return 0;
        }
    }

    /*
     * Case 5 - >4 buckets
     */
    ot_size = BR_SCALAR(ot->size);
    count_forced = (br_uint_16)ceilf(ot_size * ratio_force_frontback);
    count_trans = (br_uint_16)((float)(ot->size - (count_forced << 1)) - ceilf(ot_size * ratio_transparent));
    count_opaque = ot->size - count_trans - (count_forced << 1);

    ASSERT(count_forced + count_opaque + count_trans + count_forced == ot->size);

    tmp_depth = *depth;
    switch (render_mode) {
    case RM_FORCE_FRONT:
        base = 0;
        count = count_forced;
        break;
    case RM_TRANS:
        base = count_forced;
        count = count_opaque;
        break;
    case RM_OPAQUE:
    default:
        base = count_forced + count_trans;
        count = count_opaque;

        if (!force_btf)
            tmp_depth = -tmp_depth;
        break;
    case RM_FORCE_BACK:
        base = count_forced + count_trans + count_opaque;
        count = count_forced;
        break;
    }

    (void)tmp_depth; (void)count;
    return base; /* unused: want_defer() is off in the port */
}

static br_boolean want_defer(const state_hidden* hidden) {
    /* port: our core has no 1.4 order-table bucket helpers (BrZsPrimitiveBucketSelect); draw immediately */
    return BR_FALSE;
    if (hidden->type != BRT_BUCKET_SORT)
        return BR_FALSE;

    if (hidden->divert == BRT_NONE)
        return BR_FALSE;

    if (hidden->divert == BRT_ALL)
        return BR_TRUE;

    UASSERT(hidden->divert == BRT_BLENDED);

    return hidden->order_table != NULL && hidden->heap != NULL;
}

#else
/* ------------------------------------------------------------ SDL3GPUREND --- */

#define SDL3GPUREND_DYN_SMALL_MAX_VERTEX_BYTES (16u * 1024u)
#define SDL3GPUREND_DYN_SMALL_MAX_INDEX_BYTES (16u * 1024u)

static sdl3_vertex_f* GenerateVBOData(const struct v11model* model, size_t total_vertices) {
    sdl3_vertex_f* vtx = BrScratchAllocate(total_vertices * sizeof(sdl3_vertex_f));
    sdl3_vertex_f* next = vtx;

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        for (br_uint_16 v = 0; v < gp->nvertices; ++v, ++next) {
            next->p = *(br_vector3_f*)(gp->position + v);
            next->map = *(br_vector2_f*)(gp->map + v);
            next->n = *(br_vector3_f*)(gp->normal + v);
            next->c.v[0] = BR_RED(gp->vertex_colours[v]) / 255.0f;
            next->c.v[1] = BR_GRN(gp->vertex_colours[v]) / 255.0f;
            next->c.v[2] = BR_BLU(gp->vertex_colours[v]) / 255.0f;
            next->c.v[3] = BR_ALPHA(gp->vertex_colours[v]) / 255.0f;
        }
    }
    return vtx;
}

static br_uint_16* GenerateIBOData(const struct v11model* model, size_t total_faces, br_size_t* out_size, sdl3_groupinfo* sdl3_groups) {
    br_uint_16* idx = BrScratchAllocate(total_faces * 3 * sizeof(br_uint_16));
    br_uint_16* next = idx;
    br_uint_16 offset = 0;
    br_size_t face_offset = 0;

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        if (sdl3_groups != NULL) {
            sdl3_groups[i].count = gp->nfaces * 3;
            sdl3_groups[i].offset = (uint32_t)(face_offset);
            sdl3_groups[i].group = model->groups + i;
            sdl3_groups[i].stored = NULL;
        }

        for (br_uint_16 f = 0; f < gp->nfaces; ++f) {
            const br_vector3_u16* fp = gp->vertex_numbers + f;
            *next++ = fp->v[0] + offset;
            *next++ = fp->v[1] + offset;
            *next++ = fp->v[2] + offset;
        }

        face_offset += (br_size_t)gp->nfaces * 3 * sizeof(br_uint_16);
        offset += model->groups[i].nvertices;
    }

    *out_size = face_offset;
    return idx;
}

static void UploadVBOToDedicated(HVIDEO hVideo, br_geometry_stored* self, const sdl3_vertex_f* vtx, size_t size) {
    self->inDynamicRing = 0;
    self->vboOffset = 0;

    SDL_GPUBufferCreateInfo bi = {0};
    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bi.size = (Uint32)size;
    self->vbo = SDL3_CreateGPUBuffer(hVideo->device, &bi);
    if (!self->vbo) {
        BR_FATAL("SDL3GPU: Failed to create dedicated VBO.");
        return;
    }
    SDL3GPUREND_UploadBufferToBuffer(hVideo, self->vbo, vtx, size);
}

static void UploadIBOToDedicated(HVIDEO hVideo, br_geometry_stored* self, const br_uint_16* idx, size_t size) {
    self->iboOffset = 0;

    SDL_GPUBufferCreateInfo bi = {0};
    bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    bi.size = (Uint32)size;
    self->ibo = SDL3_CreateGPUBuffer(hVideo->device, &bi);
    if (!self->ibo) {
        BR_FATAL("SDL3GPU: Failed to create dedicated IBO.");
        return;
    }
    SDL3GPUREND_UploadBufferToBuffer(hVideo, self->ibo, idx, size);
}

static void build_vbo(HVIDEO hVideo, br_geometry_stored* self, const struct v11model* model, size_t total_vertices) {
    sdl3_vertex_f* vtx = GenerateVBOData(model, total_vertices);

    size_t size = total_vertices * sizeof(sdl3_vertex_f);
    int f = hVideo->currentFrame;

    /* Small models rebuilt during frame recording (electro-ray segments, sparks,
     * dim quads, pratcam quad) are sub-allocated from the persistent ring: a plain
     * memcpy, no SDL_CreateGPUBuffer/upload per rebuild. The ring cursor only
     * advances within a frame (no wrap), so every build gets its own slot; it
     * resets next frame after the fence wait. Models built outside recording
     * (load time) and oversized models keep dedicated buffers. Ring data is only
     * valid until the next frame's reset, so ringEpoch stamps the frame and a
     * stale model is re-uploaded at render time. */
    if (hVideo->isRecording && hVideo->dynVboMapped[f] != NULL &&
        size <= SDL3GPUREND_DYN_SMALL_MAX_VERTEX_BYTES &&
        hVideo->dynVboOffset[f] + size <= hVideo->dynVboCapacity) {
        memcpy((char*)hVideo->dynVboMapped[f] + hVideo->dynVboOffset[f], vtx, size);
        self->vbo = hVideo->dynVbo[f];
        self->inDynamicRing = 1;
        self->vboOffset = hVideo->dynVboOffset[f];
        self->ringEpoch = hVideo->frameEpoch;
        hVideo->dynVboOffset[f] += size;
        hVideo->dynVboWritten[f] = hVideo->dynVboOffset[f];
    } else {
        UploadVBOToDedicated(hVideo, self, vtx, size);
    }

    BrScratchFree(vtx);
}

static void build_ibo(HVIDEO hVideo, br_geometry_stored* self, const struct v11model* model, size_t total_faces) {
    br_size_t size = 0;
    br_uint_16* idx = GenerateIBOData(model, total_faces, &size, self->sdl3_groups);
    int f = hVideo->currentFrame;

    if (hVideo->isRecording && hVideo->dynIboMapped[f] != NULL &&
        size <= SDL3GPUREND_DYN_SMALL_MAX_INDEX_BYTES &&
        hVideo->dynIboOffset[f] + size <= hVideo->dynIboCapacity) {
        memcpy((char*)hVideo->dynIboMapped[f] + hVideo->dynIboOffset[f], idx, size);
        self->ibo = hVideo->dynIbo[f];
        self->inDynamicRing = 1;
        self->iboOffset = hVideo->dynIboOffset[f];
        self->ringEpoch = hVideo->frameEpoch;
        hVideo->dynIboOffset[f] += size;
        hVideo->dynIboWritten[f] = hVideo->dynIboOffset[f];
    } else {
        UploadIBOToDedicated(hVideo, self, idx, size);
    }

    BrScratchFree(idx);
}

/* Re-uploads a stale ring sub-allocation into the current frame's ring slot.
 * The ring cursors are reset every frame in SDL3GPUREND_EnsureRecording, so any
 * ring model that is not rebuilt this frame (built during a previous frame's
 * recording and persisted) references clobbered data. This regenerates the
 * vertex/index data from the v11model and copies it into the current slot,
 * updating the bind offsets. Falls back to a dedicated buffer if the ring is
 * full, permanently graduating the model out of the ring. Only the components
 * actually in the ring (inDynamicRing) are refreshed; a mixed
 * vbo-in-ring/ibo-dedicated model keeps its dedicated component. */
void SDL3GPUREND_RefreshRingStored(HVIDEO hVideo, br_geometry_stored* self) {
    int f = hVideo->currentFrame;
    int wasInRing = self->inDynamicRing;

    size_t total_vertices = 0, total_faces = 0;
    for (br_uint_16 i = 0; i < self->model->ngroups; ++i) {
        total_vertices += self->model->groups[i].nvertices;
        total_faces += self->model->groups[i].nfaces;
    }

    if (wasInRing) {
        sdl3_vertex_f* vtx = GenerateVBOData(self->model, total_vertices);
        size_t size = total_vertices * sizeof(sdl3_vertex_f);
        if (hVideo->dynVboMapped[f] != NULL &&
            hVideo->dynVboOffset[f] + size <= hVideo->dynVboCapacity) {
            memcpy((char*)hVideo->dynVboMapped[f] + hVideo->dynVboOffset[f], vtx, size);
            self->vbo = hVideo->dynVbo[f];
            self->vboOffset = hVideo->dynVboOffset[f];
            hVideo->dynVboOffset[f] += size;
            hVideo->dynVboWritten[f] = hVideo->dynVboOffset[f];
        } else {
            UploadVBOToDedicated(hVideo, self, vtx, size);
        }
        BrScratchFree(vtx);
    }

    if (wasInRing) {
        br_size_t size = 0;
        br_uint_16* idx = GenerateIBOData(self->model, total_faces, &size, NULL);
        if (hVideo->dynIboMapped[f] != NULL &&
            hVideo->dynIboOffset[f] + size <= hVideo->dynIboCapacity) {
            memcpy((char*)hVideo->dynIboMapped[f] + hVideo->dynIboOffset[f], idx, size);
            self->ibo = hVideo->dynIbo[f];
            self->iboOffset = hVideo->dynIboOffset[f];
            hVideo->dynIboOffset[f] += size;
            hVideo->dynIboWritten[f] = hVideo->dynIboOffset[f];
        } else {
            UploadIBOToDedicated(hVideo, self, idx, size);
        }
        BrScratchFree(idx);
    }

    self->ringEpoch = hVideo->frameEpoch;
}

#endif /* BREND_DRIVER_GL / SDL3GPUREND */

/* --------------------------------------------------------- Allocate --- */

br_geometry_stored* BREND_FN(GeometryStored, Allocate)(br_geometry_v1_model* gv1model, const char* id, br_renderer* r, struct v11model* model) {
    size_t total_vertices = 0, total_faces = 0;
    br_geometry_stored* self;

#if defined(__vita__) && defined(BREND_DRIVER_GL)
    C2VitaMJBarrierSite(C2MJ_OTHER);
    C2VitaMJAssertOwner();
#endif
    self = BrResAllocate(gv1model->renderer_facility->object_list, sizeof(*self), BR_MEMORY_OBJECT);
    self->dispatch = &geometryStoredDispatch;
    self->identifier = id;
    self->device = gv1model->device;
    self->gv1model = gv1model;

    ObjectContainerAddFront(gv1model->renderer_facility, (br_object*)self);

    self->model = model;
    self->shared = BR_TRUE;

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        total_vertices += model->groups[i].nvertices;
        total_faces += model->groups[i].nfaces;
    }

#if defined(BREND_DRIVER_GL)
    /* Immediate models free this object after each draw; its groups must share
     * that lifetime rather than accumulating under the geometry factory. */
    self->groups = BrResAllocate(self, sizeof(gl_groupinfo) * model->ngroups, BR_MEMORY_OBJECT_DATA);

    glBindVertexArray(0);

    self->gl_primitive = GL_TRIANGLES;
    self->vita_pending_refresh = 0;
    self->gl_vbo_posn = build_vbo_posn(model, total_vertices, 0);
    self->gl_vbo = build_vbo(model, total_vertices, 0);
    self->gl_ibo = build_ibo(model, total_faces, self->groups, 0);
    self->gl_vao = create_vao(&r->pixelmap->screen->asFront.video, self->gl_vbo_posn, self->gl_vbo, self->gl_ibo);

    glBindVertexArray(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#else
    {
        br_device_pixelmap* screen = r->pixelmap->screen;
        HVIDEO hVideo = &screen->asFront.video;

        self->deviceHandle = hVideo->device;
        self->hVideo = hVideo;

        self->num_groups = model->ngroups;
        self->sdl3_groups = BrResAllocate(gv1model, sizeof(sdl3_groupinfo) * model->ngroups, BR_MEMORY_OBJECT_DATA);

        build_vbo(hVideo, self, model, total_vertices);
        build_ibo(hVideo, self, model, total_faces);
    }
#endif

    return (br_geometry_stored*)self;
}

#if defined(BREND_DRIVER_GL)
/* Refills this object's buffers from its (changed) model, keeping the buffer and vertex array
 * names: an animated model costs uploads, not new GL objects. The model must still have the same
 * number of groups (the group table is sized for them). Triangle geometry only. */
void StoredGLRefresh(br_geometry_stored* self, int rebuild_indices) {
#ifdef __vita__
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
#endif
    const struct v11model* model = self->model;
    size_t total_vertices = 0, total_faces = 0;

    for (br_uint_16 i = 0; i < model->ngroups; ++i) {
        total_vertices += model->groups[i].nvertices;
        total_faces += model->groups[i].nfaces;
    }
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
#endif
    glBindVertexArray(0);
    build_vbo_posn(model, total_vertices, self->gl_vbo_posn);
    build_vbo(model, total_vertices, self->gl_vbo);
    if (rebuild_indices) {
        build_ibo(model, total_faces, self->groups, self->gl_ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
}

#ifdef __vita__
/* The index buffer of an itemised model again in CPU memory (reading it back from the GPU's is slow). */
static void fill_item_indices(br_geometry_stored* self) {
    const struct v11model* model = self->model;
    br_uint_16* at;
    br_uint_16 offset = 0;
    size_t faces = 0;
    int g, f, k;
    for (g = 0; g < model->ngroups; g++) faces += model->groups[g].nfaces;
    if (self->vita_item_indices == NULL)
        self->vita_item_indices = BrResAllocate(self, faces * 3 * sizeof(br_uint_16), BR_MEMORY_OBJECT_DATA);
    at = self->vita_item_indices;
    for (g = 0; g < model->ngroups; g++) {
        const struct v11group* gp = model->groups + g;
        for (f = 0; f < gp->nfaces; f++)
            for (k = 0; k < 3; k++)
                *at++ = (br_uint_16)((gp->faces[f].vertices[k] < gp->nvertices ? gp->faces[f].vertices[k] : 0) + offset);
        offset += gp->nvertices;
    }
}
#endif

/* Performs a pending refill: vertices always; indices when the faces changed (for line geometry the
 * visible-edge indices are rebuilt instead of the triangle ones). */
void StoredGLApplyRefresh(br_geometry_stored* self) {
#ifdef __vita__
    C2VitaMJBarrierSite(C2MJ_OTHER);
    C2VitaMJAssertOwner();
    unsigned char previous_phase = atomic_load_explicit(&C2VitaMJWorkerPhase, memory_order_relaxed);
    C2VitaMJPhaseSet(C2MJ_PHASE_REFILL);
    unsigned long long slow_start = C2VitaSlowLog ? C2VitaGLTicksNS() : 0;
#endif
    int pending = self->vita_pending_refresh;
    self->vita_pending_refresh = 0;
#ifdef __vita__
    if ((pending & 2) && self->vita_items != NULL) fill_item_indices(self);
#endif
    if (pending == 2 && self->gl_primitive == GL_TRIANGLES) {
        /* StoredGLMarkIndexRefresh: only the faces changed */
        size_t total_faces = 0;
        for (br_uint_16 i = 0; i < self->model->ngroups; ++i) {
            total_faces += self->model->groups[i].nfaces;
        }
        glBindVertexArray(0);
        build_ibo(self->model, total_faces, self->groups, self->gl_ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
#ifdef __vita__
        C2VitaMJPhaseSet(previous_phase);
#endif
        return;
    }
    if (self->gl_primitive == GL_LINES) {
        StoredGLRefresh(self, 0);
        if (pending & 2) StoredGLUseEdges(self);
    } else {
        StoredGLRefresh(self, (pending & 2) != 0);
    }
#ifdef __vita__
    if (slow_start) { C2VitaSlow[0] += C2VitaGLTicksNS() - slow_start; C2VitaSlow[2]++; C2VitaSlow[5] += (pending & 2) != 0; }
#endif
#ifdef __vita__
    C2VitaMJPhaseSet(previous_phase);
#endif
}

#ifdef __vita__
void StoredGLSetGroupCulling(void* stored) {
    br_geometry_stored* self = stored;
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
    self->vita_group_cull = 1;
}
/* Centre and radius of the vertices of each group (kept when faces are hidden later: still bounds them). */
static void group_spheres(br_geometry_stored* self) {
    const struct v11model* model = self->model;
    self->vita_group_spheres = BrResAllocate(self, model->ngroups * 4 * sizeof(float), BR_MEMORY_OBJECT_DATA);
    for (int g = 0; g < model->ngroups; g++) {
        const struct v11group* gp = model->groups + g;
        float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, r = 0.f;
        float* s = self->vita_group_spheres + 4 * g;
        for (int v = 0; v < gp->nvertices; v++)
            for (int k = 0; k < 3; k++) {
                float x = gp->vertices[v].p.v[k];
                if (x < lo[k]) lo[k] = x;
                if (x > hi[k]) hi[k] = x;
            }
        for (int k = 0; k < 3; k++) {
            s[k] = gp->nvertices ? (lo[k] + hi[k]) * 0.5f : 0.f;
            if (gp->nvertices) r += (hi[k] - s[k]) * (hi[k] - s[k]);
        }
        s[3] = __builtin_sqrtf(r);
    }
}
#endif

#ifdef __vita__
void StoredGLSetTransparentItems(void* stored, vita_transparent_item* items, int count) {
    br_geometry_stored* self = stored;
    int g, i = 0;
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
    self->vita_items = NULL;
    self->vita_item_count = 0;
    if (items == NULL || count <= 0) return;
    if (self->vita_item_first == NULL)
        self->vita_item_first = BrResAllocate(self, (self->model->ngroups + 1) * sizeof(int), BR_MEMORY_OBJECT_DATA);
    for (g = 0; g < self->model->ngroups; g++) {
        self->vita_item_first[g] = i;
        while (i < count && items[i].group == g) i++;
    }
    self->vita_item_first[self->model->ngroups] = i;
    if (i != count) return; /* not sorted by group, or a group out of range: drawn as ordinary groups */
    fill_item_indices(self);
    self->vita_items = items;
    self->vita_item_count = count;
}
#endif

/* The model's faces were edited in place (vertices unchanged): rebuild only the index buffer. */
void StoredGLMarkIndexRefresh(br_geometry_stored* self) {
#ifdef __vita__
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
#endif
    self->vita_pending_refresh |= 2;
}

/* Deferred form of StoredGLRefresh: modelrender.c refills before the first draw from the buffers. */
void StoredGLMarkRefresh(br_geometry_stored* self, int rebuild_indices) {
#ifdef __vita__
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
#endif
    self->vita_pending_refresh |= 1 | (rebuild_indices ? 2 : 0);
}

/* Reuse the immediate model's vertex buffers with its prepared visible edges. */
void StoredGLUseEdges(br_geometry_stored* self) {
#ifdef __vita__
    C2VitaMJBarrier(); /* MJ: direct driver mutation */
#endif
    br_size_t faces = 0, max_edges = 0, count;
    br_uint_8* scratch;
    br_uint_16* indices;
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_REFILL);
    C2VitaPerfGLCount(C2VPC_REFILLS);
#endif
    for (br_uint_16 g = 0; g < self->model->ngroups; ++g) {
        const struct v11group* group = &self->model->groups[g];
        faces += group->nfaces;
        if (group->nedges > max_edges) max_edges = group->nedges;
    }
    scratch = BrScratchAllocate(faces * 6 * sizeof(br_uint_16) + max_edges + 1);
    indices = (br_uint_16*)scratch;
    count = GLBuildEdgeIndices(self->model, indices, self->groups,
        scratch + faces * 6 * sizeof(br_uint_16));
#ifdef __vita__
    C2VitaPerfGLAdd(C2VPC_REFILL_BYTES, count * sizeof(br_uint_16));
#endif
    self->gl_primitive = GL_LINES;
    glBindVertexArray(self->gl_vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, self->gl_ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(br_uint_16), indices, GL_STATIC_DRAW);
    glBindVertexArray(0);
    BrScratchFree(scratch);
#ifdef __vita__
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
}
#endif

/* ------------------------------------------------------------ Object --- */

#if defined(BREND_DRIVER_GL)
static void BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), free)(br_object* _self) {
    br_geometry_stored* self = (br_geometry_stored*)_self;
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    C2VitaMJBarrierSite(C2MJ_FREE);
    C2VitaMJAssertOwner();
#endif

#ifdef __vita__
    extern void GLVitaGeometryCacheForget(br_geometry_stored*);
    GLVitaGeometryCacheForget(self);
    GLForgetTransparentGeometry(self);
#endif
    ObjectContainerRemove(self->gv1model->renderer_facility, (br_object*)self);

    glDeleteVertexArrays(1, &self->gl_vao);
    glDeleteBuffers(1, &self->gl_vbo_posn);
    glDeleteBuffers(1, &self->gl_vbo);
    glDeleteBuffers(1, &self->gl_ibo);
    BrResFreeNoCallback(self);
}
#else
static void BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), free)(br_object* _self) {
    br_geometry_stored* self = (br_geometry_stored*)_self;

    ObjectContainerRemove(self->gv1model->renderer_facility, (br_object*)self);

    /* SDL3 GPU resources are reference-counted: SDL_ReleaseGPUBuffer schedules
     * the safe destruction, so freeing a buffer that may still be referenced by
     * in-flight command buffers is handled by the backend. Ring sub-allocations
     * (inDynamicRing) share the video context's ring buffers (owned by the video
     * context, released in ReleaseRings) and must not be released here. */
    HVIDEO hVideo = self->hVideo;
    if (hVideo != NULL && !self->inDynamicRing) {
        if (self->vbo) SDL3GPUREND_DeferFreeBuffer(hVideo, self->vbo);
        if (self->ibo) SDL3GPUREND_DeferFreeBuffer(hVideo, self->ibo);
        self->vbo = NULL;
        self->ibo = NULL;
    }

    BrResFreeNoCallback(self);
}
#endif

static char* BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), identifier)(br_object* self) {
    return (char*)((br_geometry_stored*)self)->identifier;
}

static br_device* BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), device)(br_object* self) {
    return ((br_geometry_stored*)self)->device;
}

static br_token BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), type)(br_object* self) {
    (void)self;
    return BRT_GEOMETRY_STORED;
}

static br_boolean BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), isType)(br_object* self, br_token t) {
    (void)self;
    return (t == BRT_GEOMETRY_STORED) || (t == BRT_GEOMETRY) || (t == BRT_OBJECT);
}

static br_int_32 BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), space)(br_object* self) {
    (void)self;
    return (br_int_32)sizeof(br_geometry_stored);
}

static struct br_tv_template* BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), templateQuery)(br_object* _self) {
    br_geometry_stored* self = (br_geometry_stored*)_self;

    if (self->device->templates.geometryStoredTemplate == NULL) {
        self->device->templates.geometryStoredTemplate = BrTVTemplateAllocate(self->device, templateEntries,
            BR_ASIZE(templateEntries));
    }

    return self->device->templates.geometryStoredTemplate;
}

/* ------------------------------------------------------- Render loop --- */

#if defined(__vita__) && defined(BREND_DRIVER_GL)
extern int gGLGroupDrawnDirect;
extern int C2VitaGLFastTextureDraw(GLuint pTexture, GLsizei pCount, const void* pOffset);
extern int C2VitaABFeature(const char* pFeature, int pDefault);

/* Whether group state b is group state a with another texture: then b's draw needs only that
 * texture changed (C2VitaGLFastTextureDraw), not the whole material state resolved and applied
 * again. Most groups of the merged track (one per texture) and many of the cars are such runs. */
static int same_texture_state(const br_renderer_state_stored* a, const br_renderer_state_stored* b, int check_palette) {
    const br_buffer_stored* map;

    /* sort_hash (64 bits, C2StoredStateChanged) stands for the state but its texture: comparing the states
     * themselves read some 1 KB of scattered memory for each of the 300-700 groups of a frame */
    if (a == NULL || b == NULL || a->sort_hash != b->sort_hash) {
        return 0;
    }
    map = b->state.prim.colour_map;
    if (map == NULL || a->state.prim.colour_map == NULL || map->blended || (b->state.prim.flags & PRIMF_BLEND)
            || b->state.surface.force_front || b->state.surface.force_back) {
        return 0; /* untextured, or drawn by the transparent pass, or ordered against it */
    }
    if (check_palette && (map->paletted_source_dirty || (map->palette_pointer != NULL && map->palette_revision != map->palette_pointer->revision))) {
        return 0; /* its texture is converted on the way (StoredGLApplyProperties) */
    }
    return 1;
}

static int same_but_texture(const br_renderer_state_stored* a, const br_renderer_state_stored* b) {
    return same_texture_state(a, b, 1);
}
/* Sorting depends only on material/map inputs protected by update barriers.
 * Palette dirty/revision fields are upload scratch, changed by the consumer.
 * Grouping a dirty texture is safe: the draw shortcut still requires it clean.
 * Both cores use this predicate so main inherits the actual final material. */
static int same_sort_state(const br_renderer_state_stored* a, const br_renderer_state_stored* b) {
    return same_texture_state(a, b, !C2VitaMJHooks);
}

/* The inputs of same_sort_state in MJ mode: sort_hash covers the state but its texture (flags: whether it has
 * one, and a blended one). By content, not by a count of updates: every car's shadow switches the lighting of
 * the road's materials on and off again, which had the order of the track's blocks worked out anew in every
 * frame. Palette upload scratch is intentionally excluded; actual fast draws still test palette cleanliness.
 * Each cache belongs to one core. */
typedef struct {
    br_uint_64 hash;
    br_uint_32 flags;
} mj_order_key;
static int mj_order_keys(mj_order_key* keys, const struct v11model* model, int save) {
    for (unsigned i = 0; i < model->ngroups; ++i) {
        const br_renderer_state_stored* m = model->groups[i].stored;
        const br_buffer_stored* map = m ? m->state.prim.colour_map : NULL;
        mj_order_key* k = keys + i;
        br_uint_64 hash = m ? m->sort_hash : 0;
        br_uint_32 flags = m ? 1u | (map ? 2u : 0u) | (map && map->blended ? 4u : 0u) : 0u;
        if (save) {
            k->hash = hash;
            k->flags = flags;
        } else if (k->hash != hash || k->flags != flags) return 0;
    }
    return 1;
}

/* The order the groups of a model are drawn in: those whose states differ only in the texture
 * together (where the first of them is), so that most draws are texture-only. BRender prepares the
 * groups in material address order; opaque groups of one model are depth tested, so drawing them in
 * another order gives the same picture. Worked out on the first draw of a prepared model. */
static const br_uint_16* draw_order(br_geometry_stored* self) {
    int n = self->model->ngroups, i, j, at = 0;
    unsigned char* placed;

    if (n < 3) {
        return NULL;
    }
    if (self->vita_order != NULL && self->vita_order_groups == n && !C2VitaMJHooks
        && !self->vita_order_mj) return self->vita_order;
    if (C2VitaMJHooks && self->vita_order_mj && self->vita_order
        && self->vita_order_groups == n && mj_order_keys(self->vita_order_inputs, self->model, 0)) {
        C2VitaPerfGLCount(C2VPC_MJ_ORDER_HITS);
        return self->vita_order;
    }
    if (C2VitaMJHooks) C2VitaPerfGLCount(C2VPC_MJ_ORDER_BUILDS);
    /* Changes in any sorting input rebuild; handovers do not. */
    if (self->vita_order == NULL || self->vita_order_groups != n) {
        if (self->vita_order != NULL) BrResFree(self->vita_order);
        if (self->vita_order_inputs != NULL) BrResFree(self->vita_order_inputs);
        self->vita_order_inputs = NULL;
        self->vita_order = BrResAllocate(self, n * (sizeof(br_uint_16) + 1), BR_MEMORY_OBJECT_DATA);
        self->vita_order_groups = n;
    }
    self->vita_order_mj = !!C2VitaMJHooks;
    if (self->vita_order_mj) {
        if (!self->vita_order_inputs)
            self->vita_order_inputs = BrResAllocate(self, n * sizeof(mj_order_key), BR_MEMORY_OBJECT_DATA);
        mj_order_keys(self->vita_order_inputs, self->model, 1);
    }
    placed = (unsigned char*)(self->vita_order + n);
    memset(placed, 0, n);
    for (i = 0; i < n; i++) {
        const br_renderer_state_stored* first = self->model->groups[i].stored;
        if (placed[i]) {
            continue;
        }
        placed[i] = 1;
        self->vita_order[at++] = (br_uint_16)i;
        for (j = i + 1; j < n; j++) {
            if (!placed[j] && same_sort_state(first, self->model->groups[j].stored) && same_sort_state(self->model->groups[j].stored, first)) {
                placed[j] = 1;
                self->vita_order[at++] = (br_uint_16)j;
            }
        }
    }
    return self->vita_order;
}
#endif

#if defined(__vita__) && defined(BREND_DRIVER_GL)
/* MJ bridge: traversal owns the live renderer, the consumer owns this copy.
 * Only the driver fields used below the stored cut are shared with its clone.
 * Cache tables, temporaries, allocator bookkeeping, lists and scratch follow
 * GL ownership, with main-only access behind a drained barrier. */
/* Round up the object, not just its starting address: producer flags must
 * never share the worker renderer's final cache line. */
_Alignas(64) static union {
    br_renderer renderer;
    unsigned char lines[(sizeof(br_renderer) + 63u) & ~63u];
} mj_renderer_storage;
#define mj_renderer mj_renderer_storage.renderer
static br_renderer* mj_source;
/* Installed only by the consumer, never aliases the producer depth bias. */
br_scalar C2VitaMJWorkerDepthOffset;
static int mj_scene_open, mj_texrun, mj_texsort, mj_onedraw;
_Alignas(64) static struct { const char* name; unsigned char pad[64 - sizeof(const char*)]; } mj_worker_hot;
#define C2VitaMJWorkerModelName mj_worker_hot.name
static br_error V1Model_RenderStored(br_geometry_stored*, br_renderer*, br_renderer_state_stored*);
/* Immutable rare state table, reset only at a drained new activation. A zero
 * light revision is ineligible: it cannot prove that the light bytes are known.
 * Overflow/allocation failure falls back to a drained inline model. */
typedef struct {
    uint64_t revision;
    state_light light[MAX_STATE_LIGHTS];
    state_clip clip[MAX_STATE_CLIP_PLANES];
} mj_rare_state;
#define MJ_RARE_MAX 512
static mj_rare_state* mj_rare[MJ_RARE_MAX];
static unsigned mj_rare_count;
static void mj_rare_reset(void) {
    for (unsigned i = 0; i < mj_rare_count; ++i) free(mj_rare[i]);
    mj_rare_count = 0;
}
static int mj_rare_index(const state_stack* s) {
    mj_rare_state* r;
    if (!s->light_revision) return -1;
    for (unsigned i = mj_rare_count; i-- > 0;)
        if (mj_rare[i]->revision == s->light_revision
            && !memcmp(mj_rare[i]->clip, s->clip, sizeof(s->clip))) return (int)i;
    if (mj_rare_count == MJ_RARE_MAX || !(r = malloc(sizeof(*r)))) return -1;
    r->revision = s->light_revision;
    memcpy(r->light, s->light, sizeof(r->light));
    memcpy(r->clip, s->clip, sizeof(r->clip));
    mj_rare[mj_rare_count] = r;
    return (int)mj_rare_count++;
}
typedef struct {
    unsigned checksum, sample;
    char name[96];
    state_stack expected;
} mj_model_check;
typedef struct {
    state_matrix matrix;
    state_cull cull;
    state_surface surface;
    state_primitive prim;
    state_output output;
    state_hidden hidden;
    unsigned rare;
    /* Preserve the tail padding as well, so sampled full-state comparison is exact. */
    unsigned char tail[sizeof(state_stack) - offsetof(state_stack, valid)];
    br_geometry_stored* geometry; /* NULL for a prepared job */
    br_geometry_v1_model* factory;
    struct v11model* prepared;
    br_token type;
    unsigned copied_line;
    br_renderer_state_stored* default_state;
    mj_model_check* check;
} mj_model;
_Static_assert(sizeof(mj_model) <= 640, "MJ compact model payload grew");
/* Preserve modes 1/2/3 payload size/layout and their measured baseline. */
typedef struct { mj_model model; br_scalar depth_offset; float smoke_alpha; } mj_model4;
/* Main-only scope; the consumer reads only the copied job scalar. */
int C2VitaMJSmokeActive;
static float mj_smoke_alpha;
void C2VitaMJSmokeBegin(int opacity) {
    mj_smoke_alpha = (float)opacity * (1.0f / 65536.0f);
    C2VitaMJSmokeActive = 1;
}
void C2VitaMJSmokeEnd(void) { C2VitaMJSmokeActive = 0; }
/* The producer marks its temporary line prepared model with size == 0. Copy
 * every pointed-to geometry array before returning to traversal. The worker
 * then installs it into stable storage: caches never retain FIFO-slot pointers.
 * A zero stamp forces the geometry cache to compare the changing line bytes. */
typedef struct {
    struct v11model model;
    struct v11group group;
    fmt_vertex vertices[2];
    v11face face;
    br_colour colours[2], face_colour;
    br_uint_16 vertex_user[2], face_user;
} mj_line_copy;
_Static_assert(sizeof(mj_model4) + sizeof(mj_line_copy) <= 4096, "MJ line payload grew");
_Alignas(64) static mj_line_copy mj_line_worker;
static struct v11model* mj_copy_line(mj_line_copy* dst, const struct v11model* src) {
    const struct v11group* g = src->groups;
    memset(dst, 0, sizeof(*dst));
    dst->model.size = sizeof(*dst); dst->model.flags = src->flags;
    dst->model.ngroups = 1; dst->model.pivot = src->pivot;
    dst->model.groups = &dst->group;
    dst->group = *g;
    memcpy(dst->vertices, g->vertices, sizeof(dst->vertices));
    memcpy(dst->colours, g->vertex_colours, sizeof(dst->colours));
    dst->face = g->faces[0]; dst->face_colour = g->face_colours.colours[0];
    memcpy(dst->vertex_user, g->vertex_user, sizeof(dst->vertex_user));
    dst->face_user = g->face_user[0];
    dst->group.vertices = dst->vertices; dst->group.vertex_colours = dst->colours;
    dst->group.faces = &dst->face; dst->group.face_colours.colours = &dst->face_colour;
    dst->group.vertex_user = dst->vertex_user; dst->group.face_user = &dst->face_user;
    return &dst->model;
}

/* Contiguous geometry with a zero update stamp, like copied lines. Caches may
 * retain this stable owner but never a FIFO slot or caller's temporary arrays. */
typedef struct {
    struct v11model model;
    struct v11group group;
    fmt_vertex vertices[12];
    v11face faces[4];
    br_colour colours[12], face_colours[4];
    br_uint_16 vertex_user[12], face_user[4];
} mj_smoke_copy;
_Static_assert(sizeof(mj_model4) + sizeof(mj_smoke_copy) <= 4096, "MJ smoke payload grew");
_Alignas(64) static mj_smoke_copy mj_smoke_worker;
static br_renderer_state_stored mj_smoke_material;
static struct v11model* mj_copy_smoke(mj_smoke_copy* dst, const struct v11model* src) {
    const struct v11group* g = src->groups;
    unsigned nv = g->nvertices, nf = g->nfaces;
    memset(dst, 0, sizeof(*dst));
    dst->model.size = sizeof(*dst); dst->model.flags = src->flags;
    dst->model.ngroups = 1; dst->model.pivot = src->pivot;
    dst->model.groups = &dst->group; dst->group = *g;
    memcpy(dst->vertices, g->vertices, nv * sizeof(*g->vertices));
    memcpy(dst->colours, g->vertex_colours, nv * sizeof(*g->vertex_colours));
    memcpy(dst->faces, g->faces, nf * sizeof(*g->faces));
    memcpy(dst->face_colours, g->face_colours.colours, nf * sizeof(*g->face_colours.colours));
    memcpy(dst->vertex_user, g->vertex_user, nv * sizeof(*g->vertex_user));
    memcpy(dst->face_user, g->face_user, nf * sizeof(*g->face_user));
    dst->group.vertices = dst->vertices; dst->group.vertex_colours = dst->colours;
    dst->group.faces = dst->faces; dst->group.face_colours.colours = dst->face_colours;
    dst->group.vertex_user = dst->vertex_user; dst->group.face_user = dst->face_user;
    return &dst->model;
}
static struct v11model* mj_smoke_install(const struct v11model* src,
    const br_renderer_state_stored* def, float alpha) {
    struct v11model* model = mj_copy_smoke(&mj_smoke_worker, src);
    mj_smoke_material = *def;
    mj_smoke_material.state.prim.alpha_val = alpha;
    mj_smoke_material.state.prim.flags |= PRIMF_BLEND;
    model->groups[0].stored = &mj_smoke_material;
    return model;
}
/* Called only after the ordinary prepared fallback has acquired GL. Also used
 * when a smoke draw occurs outside a model-job scene. No stack data is cached. */
br_error C2VitaMJSmokeInline(br_geometry_v1_model* factory, br_renderer* renderer,
    struct v11model* model, br_renderer_state_stored* def, br_token type) {
    model = mj_smoke_install(model, def, mj_smoke_alpha);
    return C2VitaMJExecutePrepared(factory, renderer, model, &mj_smoke_material, type);
}

/* All copies occur while the FIFO is drained, or before release-publishing a job.
 * Never copy current back: the producer already applied the logical material writes. */
static void mj_transfer(int to_worker) {
    br_renderer* dst = to_worker ? &mj_renderer : mj_source;
    br_renderer* src = to_worker ? mj_source : &mj_renderer;
    dst->transparent_head = src->transparent_head;
    dst->transparent_vao = src->transparent_vao;
    dst->transparent_vbo = src->transparent_vbo;
    dst->transparent_ibo = src->transparent_ibo;
    dst->has_begun = src->has_begun;
    if (!to_worker) {
        dst->scene_stats.face_group_count += src->scene_stats.face_group_count;
        dst->scene_stats.triangles_drawn_count += src->scene_stats.triangles_drawn_count;
        dst->scene_stats.triangles_rendered_count += src->scene_stats.triangles_rendered_count;
        dst->scene_stats.vertices_rendered_count += src->scene_stats.vertices_rendered_count;
        dst->frame_stats.model_count += src->frame_stats.model_count;
        memset(&src->scene_stats, 0, sizeof(src->scene_stats));
        memset(&src->frame_stats, 0, sizeof(src->frame_stats));
    }
    /* Driver/UBO shadows follow ownership unchanged. Actual UBO writers
     * (transparent flush, scene setup, swap/reset) invalidate at their sites. */
}
/* Cache identity remains the real renderer across inline/worker stretches;
 * otherwise the clone would duplicate all warmed entries and uploads. */
br_renderer* C2VitaMJCacheRenderer(br_renderer* renderer) {
    return renderer == &mj_renderer ? mj_source : renderer;
}
/* Below the model cut nobody pushes traversal state. Copy the renderer header,
 * default state and cache/templates/tail, then only the live stack entry.
 * The other 63 traversal slots are private to main and are never read here. */
static void mj_clone(const br_renderer* r) {
    size_t before = offsetof(br_renderer, state.stack);
    size_t after = offsetof(br_renderer, state.top);
    memcpy(&mj_renderer, r, before);
    memcpy((char*)&mj_renderer + after, (const char*)r + after, sizeof(*r) - after);
    mj_renderer.state.current = &mj_renderer.state.stack[0];
    memcpy(mj_renderer.state.current, r->state.current, sizeof(state_stack));
    mj_renderer.state.top = 0;
    mj_renderer.state.cache.model_input_valid = BR_FALSE;
    memset(&mj_renderer.scene_stats, 0, sizeof(mj_renderer.scene_stats));
    memset(&mj_renderer.frame_stats, 0, sizeof(mj_renderer.frame_stats));
}
static void mj_finish(void) {
    mj_renderer.dispatch->_sceneEnd(&mj_renderer);
}
void (C2VitaMJSceneBegin)(void* renderer) {
    br_renderer* r = renderer;
    if (C2VitaModelJobsEnabled == 3 || !C2VitaMJWorldRequested()
        || C2VitaMJIsWorker() || C2VitaMJActive()) return;
    mj_rare_reset();
    {
        static int logged;
        if (!logged++) {
            extern void C2VitaLog(const char*, ...);
            C2VitaLog("VITA MJ PAYLOAD old_model=%u model=%u state=%u light=%u clip=%u\n",
                (unsigned)(sizeof(state_stack) + 120), (unsigned)sizeof(mj_model),
                (unsigned)sizeof(state_stack), (unsigned)sizeof(r->state.current->light),
                (unsigned)sizeof(r->state.current->clip));
        }
    }
    mj_source = r;
    /* Snapshot all scene inputs after sceneBegin built the scene cache/uploaded its UBO.
     * The worker gets private state, matrix cache, statistics and transparent list. */
    mj_clone(r);
    mj_texrun = C2VitaABFeature("texrun", 1);
    mj_texsort = C2VitaABFeature("texsort", 1);
    mj_onedraw = C2VitaABFeature("onedraw", 0);
    if (!C2VitaMJBegin(mj_transfer, mj_finish)) mj_source = NULL;
}
int (C2VitaMJSceneEnd)(void* renderer) {
    if (!C2VitaMJActive()) return 0;
    /* Nested scene ends inside an inline callback retain their normal direct path.
     * The primary world's end is the only end with enqueueing enabled. */
    if (renderer != mj_source || !C2VitaMJCanSubmit()) return 0;
    C2VitaMJEnd();
    mj_scene_open = 0;
    if (C2VitaModelJobsEnabled == 3) {
        ((br_renderer*)renderer)->has_begun = 0; /* traversal's logical state */
        C2VitaMJHUD();
    } else if (C2VitaModelJobsEnabled != 4) mj_source = NULL;
    /* Mode 4 retains mj_source until Take copies back Finish ownership/state. */
    return 1;
}

typedef struct {
    state_cache cache;
    unsigned fbo;
    int vp[4], wireframe;
} mj_scene;
static void mj_scene_execute(const void* payload) {
    mj_scene* job = *(mj_scene* const*)payload;
    mj_renderer.state.cache = job->cache;
    mj_renderer.state.cache.model_input_valid = BR_FALSE;
    C2VitaMJPipeSceneGL(&mj_renderer, job->fbo, job->vp, job->wireframe);
    free(job);
}
int C2VitaMJPipeSceneBegin(br_renderer* r) {
    mj_scene* job;
    br_device_pixelmap* target;
    br_device_pixelmap* root;
    extern int g_wireframe_mode;
    if (C2VitaModelJobsEnabled != 3 || C2VitaMJIsWorker()) return 0;
    if (C2VitaMJActive() && (mj_scene_open || r != mj_source || !C2VitaMJCanSubmit())) {
        C2VitaMJBarrierSite(C2MJ_SCENE_SETUP);
        C2VitaMJInlineRemainder();
        return 0; /* recursive scene/unknown renderer: keep the safe direct path */
    }
    if (!C2VitaMJActive()) {
        if (!C2VitaMJWorldRequested()) return 0;
        mj_rare_reset();
        mj_source = r;
        mj_clone(r);
        if (!C2VitaMJBegin(mj_transfer, mj_finish)) { mj_source = NULL; return 0; }
        mj_texrun = C2VitaABFeature("texrun", 1);
        mj_texsort = C2VitaABFeature("texsort", 1);
        mj_onedraw = C2VitaABFeature("onedraw", 0);
    }
    /* Scene lights make state_cache larger than a ring slot. The closure
     * owns this complete snapshot until it has installed it on the worker. */
    job = malloc(sizeof(*job));
    if (!job) {
        C2VitaMJBarrierSite(C2MJ_SCENE_SETUP);
        C2VitaMJInlineRemainder();
        return 0;
    }
    target = r->state.current->output.colour;
    root = target->root ? target->root : target;
    GLBackFlushOverlay(target); /* copies CPU pixels before publication */
    job->cache = r->state.cache;
    job->fbo = root->asBack.glFbo;
    GLBackViewport(target, &job->vp[0], &job->vp[1], &job->vp[2], &job->vp[3]);
    job->wireframe = g_wireframe_mode;
    C2VitaMJSceneOpen();
    mj_scene_open = 1;
    if (!C2VitaMJClosure(mj_scene_execute, &job, sizeof(job))) {
        free(job);
        C2VitaMJBarrierSite(C2MJ_SCENE_SETUP);
        C2VitaMJInlineRemainder();
        return 0;
    }
    r->has_begun = 1; /* reserve may have taken ownership on a full ring */
    return 1;
}

static unsigned mj_hash(unsigned h, const void* ptr, size_t n) {
    const unsigned char* p = ptr;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}
static unsigned mj_line_checksum(const struct v11model* model, br_renderer_state_stored* def) {
    const mj_line_copy* copy = (const mj_line_copy*)model;
    const br_renderer_state_stored* material = copy->group.stored;
    unsigned h = mj_hash(2166136261u, copy, sizeof(*copy));
    if (material) h = mj_hash(h, &material->state, sizeof(material->state));
    if (def) h = mj_hash(h, &def->state, sizeof(def->state));
    return h;
}
/* Hash the entire copied closure, including pivot, normals, edge IDs,
 * face/vertex colours and tags, plus the exact per-puff primitive opacity.
 * Checked before rebasing into stable consumer storage, as for copied lines. */
static unsigned mj_smoke_checksum(const struct v11model* model,
    const br_renderer_state_stored* def, float alpha) {
    unsigned h = mj_hash(2166136261u, model, sizeof(mj_smoke_copy));
    h = mj_hash(h, &alpha, sizeof(alpha));
    if (def) h = mj_hash(h, &def->state, sizeof(def->state));
    return h;
}
/* Material contents serve as a revision too: these stored states have no revision field.
 * Read only immutable geometry/material inputs, never groupinfo or other worker scratch. */
static unsigned mj_checksum(const struct v11model* model, br_renderer_state_stored* def) {
    unsigned h = 2166136261u;
    h = mj_hash(h, &model, sizeof(model));
    h = mj_hash(h, &model->ngroups, sizeof(model->ngroups));
    h = mj_hash(h, &def, sizeof(def));
    if (def) h = mj_hash(h, &def->state, sizeof(def->state));
    for (unsigned i = 0; i < model->ngroups; i++) {
        const struct v11group* g = model->groups + i;
        const br_renderer_state_stored* mat = g->stored;
        h = mj_hash(h, &g->vertices, sizeof(g->vertices));
        h = mj_hash(h, &g->faces, sizeof(g->faces));
        h = mj_hash(h, &g->nvertices, sizeof(g->nvertices));
        h = mj_hash(h, &g->nfaces, sizeof(g->nfaces));
        h = mj_hash(h, &mat, sizeof(mat));
        if (mat) h = mj_hash(h, &mat->state, sizeof(mat->state));
        for (unsigned v = 0; v < g->nvertices; v++) {
            h = mj_hash(h, &g->vertices[v].p, sizeof(g->vertices[v].p));
            h = mj_hash(h, &g->vertices[v].n, sizeof(g->vertices[v].n));
            h = mj_hash(h, &g->vertices[v].map, sizeof(g->vertices[v].map));
            h = mj_hash(h, &g->vertex_colours[v], sizeof(g->vertex_colours[v]));
        }
        for (unsigned f = 0; f < g->nfaces; f++)
            h = mj_hash(h, g->faces[f].vertices, sizeof(g->faces[f].vertices));
    }
    return h;
}
static void mj_execute(const void* payload) {
    const mj_model* job = payload; /* immutable until tail release */
    state_stack* dst = mj_renderer.state.current;
    const mj_rare_state* rare = mj_rare[job->rare];
    C2VitaMJPhaseSet(C2MJ_PHASE_INSTALL);
    if (job->check) {
        unsigned actual = job->copied_line == 1
            ? mj_line_checksum(job->prepared, job->default_state)
            : mj_checksum(job->prepared, job->default_state);
        if (job->copied_line == 2)
            actual = mj_smoke_checksum(job->prepared, job->default_state, ((const mj_model4*)job)->smoke_alpha);
        if (actual != job->check->checksum)
            C2VitaMJMismatch(job->check->name, job->check->checksum, actual);
    }
    /* These are logical inputs only. Keep model_input, scene/GL/UBO/geometry
     * caches intact; their own complete input keys determine reuse. */
#define MJ_INSTALL(part) memcpy(&dst->part, &job->part, sizeof(dst->part))
    MJ_INSTALL(matrix); MJ_INSTALL(surface); MJ_INSTALL(prim); MJ_INSTALL(cull);
    MJ_INSTALL(output); MJ_INSTALL(hidden);
#undef MJ_INSTALL
    if (memcmp(dst->clip, rare->clip, sizeof(dst->clip)))
        memcpy(dst->clip, rare->clip, sizeof(dst->clip));
    if (dst->light_revision != rare->revision) {
        memcpy(dst->light, rare->light, sizeof(dst->light));
        C2VitaPerfGLCount(C2VPC_MJ_LIGHT_COPIES);
    }
    memcpy((char*)dst + offsetof(state_stack, valid), job->tail, sizeof(job->tail));
    if (job->check && job->check->sample) {
        C2VitaPerfGLCount(C2VPC_MJ_STATE_SAMPLES);
        const state_stack* expected = &job->check->expected;
        if (memcmp(dst, expected, sizeof(*dst))) {
            const char* part = NULL;
#define MJ_VERIFY(member) do { if (!part && memcmp(&dst->member, &expected->member, sizeof(dst->member))) \
    part = #member; } while (0)
            MJ_VERIFY(matrix); MJ_VERIFY(surface); MJ_VERIFY(prim); MJ_VERIFY(cull);
            MJ_VERIFY(output); MJ_VERIFY(hidden); MJ_VERIFY(clip); MJ_VERIFY(light);
            MJ_VERIFY(valid); MJ_VERIFY(light_revision);
#undef MJ_VERIFY
            C2VitaMJStateMismatch(part ? part : "padding");
        }
    }
    if (C2VitaModelJobsEnabled == 4)
        C2VitaMJWorkerDepthOffset = ((const mj_model4*)job)->depth_offset;
    C2VitaMJWorkerModelName = job->check ? job->check->name : NULL;
    C2VitaMJPhaseSet(C2MJ_PHASE_LOOKUP);
    if (job->geometry)
        V1Model_RenderStored(job->geometry, &mj_renderer, job->default_state);
    else {
        struct v11model* prepared = job->copied_line == 1
            ? mj_copy_line(&mj_line_worker, job->prepared) : job->prepared;
        br_renderer_state_stored* def = job->default_state;
        if (job->copied_line == 2) {
            prepared = mj_smoke_install(prepared, def, ((const mj_model4*)job)->smoke_alpha);
            def = &mj_smoke_material;
        }
        C2VitaMJExecutePrepared(job->factory, &mj_renderer, prepared, def, job->type);
    }
    C2VitaMJWorkerModelName = NULL;
    if (job->check) free(job->check);
}
static int mj_material_ready(const br_renderer_state_stored* mat) {
    unsigned mask = MASK_STATE_SURFACE | MASK_STATE_PRIMITIVE | MASK_STATE_CULL;
    return mat && (mat->state.valid & mask) == mask;
}
/* Resolve the final logical material without touching worker-owned cached draw
 * order. All accepted states have complete surface/primitive/cull parts; the
 * texture-only shortcut has exactly the same final state as a full copy.
 * Repeat draw_order's greedy grouping over immutable material inputs only. */
static unsigned mj_last_group(const struct v11model* model) {
    /* Producer-private, bounded direct-mapped cache. Never reads geometry's
     * worker-owned order. Exact keys also cover address reuse and unstamped edits. */
    static struct { const struct v11model* model; unsigned n, last; mj_order_key* keys; } cache[512];
    unsigned n = model->ngroups, last = n - 1;
    unsigned slot = ((uintptr_t)model >> 4) & 511;
    unsigned char placed[(n + 7) / 8];
    if (!mj_texrun || !mj_texsort || n < 3)
        return last;
    if (cache[slot].model == model && cache[slot].n == n
        && mj_order_keys(cache[slot].keys, model, 0)) return cache[slot].last;
    memset(placed, 0, sizeof(placed));
    for (unsigned i = 0; i < n; i++) {
        const br_renderer_state_stored* first = model->groups[i].stored;
        if (placed[i >> 3] & (1u << (i & 7))) continue;
        placed[i >> 3] |= 1u << (i & 7);
        last = i;
        for (unsigned j = i + 1; j < n; j++) {
            const br_renderer_state_stored* next = model->groups[j].stored;
            if (!(placed[j >> 3] & (1u << (j & 7))) && same_sort_state(first, next)
                && same_sort_state(next, first)) {
                placed[j >> 3] |= 1u << (j & 7);
                last = j;
            }
        }
    }
    if (cache[slot].n != n) {
        mj_order_key* keys = realloc(cache[slot].keys, n * sizeof(*keys));
        if (!keys) { cache[slot].model = NULL; return last; }
        cache[slot].keys = keys; cache[slot].n = n;
    }
    mj_order_keys(cache[slot].keys, model, 1);
    cache[slot].model = model; cache[slot].last = last;
    return last;
}
static int mj_emit_model(br_geometry_stored* gs, br_geometry_v1_model* factory,
    struct v11model* model, br_renderer* renderer, br_renderer_state_stored* def, br_token type) {
    mj_model* job;
    unsigned n = model ? model->ngroups : 0, last;
    int rare;
    int copy_line = !gs && model && !model->size && type == BRT_LINE;
    int copy_smoke = C2VitaModelJobsEnabled == 4 && C2VitaMJSmokeActive
        && !gs && model && !model->size && type == BRT_TRIANGLE;
    mj_model_check* diagnostic = NULL;
    const br_renderer_state_stored* final_material;
    state_stack* state = renderer->state.current;
    extern const char* gDebug_render_model_name;
    /* No worker-owned geometry fields (order, pending refill, GL IDs) are read
     * by the producer. Initial upload/refill/palette conversion can run there. */
    if (renderer != mj_source) { C2VitaMJRefuse(0); return 0; }
    if (!n || (type != BRT_TRIANGLE && type != BRT_LINE)) { C2VitaMJRefuse(1); return 0; }
    if ((state->valid & (MASK_STATE_SURFACE | MASK_STATE_PRIMITIVE | MASK_STATE_CULL))
            != (MASK_STATE_SURFACE | MASK_STATE_PRIMITIVE | MASK_STATE_CULL)) { C2VitaMJRefuse(2); return 0; }
    if (want_defer(&state->hidden)) { C2VitaMJRefuse(3); return 0; }
    if (state->hidden.insert_fn) { C2VitaMJRefuse(4); return 0; }
    if (mj_onedraw) { C2VitaMJRefuse(5); return 0; }
    for (unsigned i = 0; i < n; i++) {
        const br_renderer_state_stored* mat = model->groups[i].stored;
        if (!mj_material_ready(mat ? mat : def)) { C2VitaMJRefuse(6); return 0; }
    }
    if (copy_line && (n != 1 || model->groups[0].nvertices != 2 || model->groups[0].nfaces != 1
        || !model->groups[0].vertex_user || !model->groups[0].face_user
        || !model->groups[0].face_colours.colours)) { C2VitaMJRefuse(1); return 0; }
    if (copy_smoke && (n != 1 || !model->groups[0].nvertices || model->groups[0].nvertices > 12
        || !model->groups[0].nfaces || model->groups[0].nfaces > 4
        || model->groups[0].stored || !model->groups[0].vertices || !model->groups[0].faces
        || !model->groups[0].vertex_colours || !model->groups[0].vertex_user
        || !model->groups[0].face_user || !model->groups[0].face_colours.colours)) return 0;
    last = mj_last_group(model);
    final_material = model->groups[last].stored;
    if (!final_material) final_material = def;
    rare = mj_rare_index(state);
    if (rare < 0) { C2VitaMJRefuse(7); return 0; }
    if (C2VitaMJCheck()) {
        static unsigned samples;
        diagnostic = malloc(sizeof(*diagnostic));
        if (!diagnostic) return 0;
        diagnostic->sample = (++samples & 15) == 0;
        if (diagnostic->sample) memcpy(&diagnostic->expected, state, sizeof(*state));
        snprintf(diagnostic->name, sizeof(diagnostic->name), "%.95s",
            gDebug_render_model_name ? gDebug_render_model_name : "?");
    }
    job = C2VitaMJReserve(mj_execute,
        (C2VitaModelJobsEnabled == 4 ? sizeof(mj_model4) : sizeof(*job))
        + (copy_line ? sizeof(mj_line_copy) : copy_smoke ? sizeof(mj_smoke_copy) : 0));
    if (!job) { free(diagnostic); return 0; }
    job->matrix = state->matrix; job->surface = state->surface; job->prim = state->prim;
    job->cull = state->cull; job->output = state->output; job->hidden = state->hidden;
    job->rare = (unsigned)rare;
    memcpy(job->tail, (char*)state + offsetof(state_stack, valid), sizeof(job->tail));
    job->check = diagnostic;
    job->geometry = gs; job->factory = factory; job->prepared = model; job->type = type;
    job->default_state = def; job->copied_line = copy_line;
    if (copy_line) job->prepared = mj_copy_line((mj_line_copy*)((char*)job
        + (C2VitaModelJobsEnabled == 4 ? sizeof(mj_model4) : sizeof(*job))), model);
    if (copy_smoke) {
        job->copied_line = 2;
        job->prepared = mj_copy_smoke((mj_smoke_copy*)((char*)job + sizeof(mj_model4)), model);
    }
    if (C2VitaModelJobsEnabled == 4) {
        ((mj_model4*)job)->depth_offset = gScreenZOffset;
        ((mj_model4*)job)->smoke_alpha = copy_smoke ? mj_smoke_alpha : 0.f;
    }
    if (diagnostic) {
        diagnostic->checksum = copy_line
            ? mj_line_checksum(job->prepared, job->default_state) : mj_checksum(job->prepared, def);
        if (copy_smoke) diagnostic->checksum = mj_smoke_checksum(job->prepared, def,
            ((mj_model4*)job)->smoke_alpha);
    }
    C2VitaMJCommit();
    /* Preserve main traversal's material inheritance, without copying back the
     * worker renderer or waiting for GL work. Material mutations have barriers. */
    BREND_FN(State, Copy)(state, (state_stack*)&final_material->state,
        MASK_STATE_SURFACE | MASK_STATE_PRIMITIVE | MASK_STATE_CULL);
    if (copy_smoke) {
        state->prim.alpha_val = mj_smoke_alpha;
        state->prim.flags |= PRIMF_BLEND;
    }
    return 1;
}
int C2VitaMJEmitPrepared(br_geometry_v1_model* factory, br_renderer* renderer,
    struct v11model* model, br_renderer_state_stored* def, br_token type) {
    unsigned long long start = C2VitaMJEmitClock();
    int r = mj_emit_model(NULL, factory, model, renderer, def, type);
    C2VitaMJEmitDone(start);
    return r;
}
static int mj_emit(br_geometry_stored* gs, br_renderer* renderer, br_renderer_state_stored* def) {
    return mj_emit_model(gs, NULL, gs->model, renderer, def, BRT_TRIANGLE);
}
#endif


static br_error V1Model_RenderStored(br_geometry_stored* self, br_renderer* renderer, struct br_renderer_state_stored* default_state) {
#if defined(BREND_DRIVER_GL)
    state_stack* state;
    br_primitive* prim;
    br_vector3 pos;
    br_boolean defer;
    br_scalar distance_from_zero;

    state = renderer->state.current;

    BrVector3Set(&pos, state->matrix.model_to_view.m[3][0], state->matrix.model_to_view.m[3][1],
        state->matrix.model_to_view.m[3][2]);
    distance_from_zero = BrVector3Length(&pos);

    defer = want_defer(&state->hidden);
#endif
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    {
        /* test (C2_TEST_AB=onedraw): the merged track drawn as one draw with its first material, the
         * draw count a texture atlas would give (wrong textures; for measuring only) */
        extern const char* gDebug_render_model_name;
        const char* name = C2VitaMJGLWorker ? C2VitaMJWorkerModelName : gDebug_render_model_name;
        extern int C2VitaABFeature(const char* pFeature, int pDefault);
        if (!defer && self->model->ngroups > 1 && name != NULL
                && strcmp(name, "C2 track batch") == 0 && C2VitaABFeature("onedraw", 0)) {
            gl_groupinfo one = self->groups[0];
            for (int i = 1; i < self->model->ngroups; ++i) {
                one.count += self->groups[i].count;
            }
            one.stored = (br_renderer_state_stored*)self->model->groups[0].stored;
            one.default_state = default_state;
            C2VitaPerfGLCount(C2VPC_MODELS);
            C2VitaPerfGLCount(C2VPC_STORED);
            StoredGLRenderGroup(self, renderer, &one);
            renderer->frame_stats.model_count++;
            return BRE_OK;
        }
    }
#endif

#if defined(__vita__) && defined(BREND_DRIVER_GL)
    /* test: C2_TEST_AB=texrun switches the texture-only draws off and on */
    int texrun = !defer && self->vita_items == NULL && C2VitaABFeature("texrun", 1);
    const br_renderer_state_stored* drawn = NULL; /* state of the previous group, if it was the last draw */
    /* test: C2_TEST_AB=texsort draws the groups in prepared order and in draw_order's */
    const br_uint_16* order = texrun && C2VitaABFeature("texsort", 1) ? draw_order(self) : NULL;
#endif

#if defined(__vita__) && defined(BREND_DRIVER_GL)
    C2VitaPerfGLCount(C2VPC_MODELS);
    C2VitaMJPhaseSet(C2MJ_PHASE_DRAW);
    if (!C2VitaMJGLWorker) C2VitaPhasePush(C2VP_GROUP_PASS);
    /* a merged track block: skip the groups whose bounding sphere is outside the view volume */
    const br_matrix4* cull_mvp = NULL;
    float cull_reach[4];
    if (self->vita_group_cull && !defer && self->vita_items == NULL) {
        static int cull_on = -1;
        if (cull_on < 0) cull_on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 8);
        if (cull_on) {
            if (self->vita_group_spheres == NULL) group_spheres(self);
            BREND_FN(State, UpdateModel)(&renderer->state.cache, &renderer->state.current->matrix);
            cull_mvp = &renderer->state.cache.model.mvp;
            for (int c = 0; c < 4; c++)
                cull_reach[c] = __builtin_sqrtf(cull_mvp->m[0][c] * cull_mvp->m[0][c] + cull_mvp->m[1][c] * cull_mvp->m[1][c]
                    + cull_mvp->m[2][c] * cull_mvp->m[2][c]);
        }
    }
#endif
    for (int k = 0; k < self->model->ngroups; ++k) {
#if defined(__vita__) && defined(BREND_DRIVER_GL)
        int i = order != NULL ? order[k] : k;
        if (cull_mvp != NULL) {
            const float* s = self->vita_group_spheres + 4 * i;
            float clip[4], w;
            for (int c = 0; c < 4; c++)
                clip[c] = s[0] * cull_mvp->m[0][c] + s[1] * cull_mvp->m[1][c] + s[2] * cull_mvp->m[2][c] + cull_mvp->m[3][c];
            w = clip[3] + s[3] * cull_reach[3];
            if (w <= 0.f || clip[0] - s[3] * cull_reach[0] > w || clip[0] + s[3] * cull_reach[0] < -w
                    || clip[1] - s[3] * cull_reach[1] > w || clip[1] + s[3] * cull_reach[1] < -w
                    || clip[2] - s[3] * cull_reach[2] > w) {
                continue;
            }
        }
        C2VitaPerfGLCount(C2VPC_STORED);
#else
        int i = k;
#endif
        struct v11group* group = self->model->groups + i;
#if defined(BREND_DRIVER_GL)
        gl_groupinfo* groupinfo = self->groups + i;
#else
        sdl3_groupinfo* groupinfo = self->sdl3_groups + i;
#endif
        br_renderer_state_stored* stored = (br_renderer_state_stored*)group->stored;

        groupinfo->stored = stored;
        groupinfo->default_state = default_state;

#if defined(BREND_DRIVER_GL)
        if (defer) {
            br_order_table* ot = state->hidden.order_table;
            br_uint_16 bucket;
            state_stack* tmpstate;

            tmpstate = BrPoolBlockAllocate(renderer->state_pool);

            prim = heapPrimitiveAdd(state->hidden.heap, BRT_GEOMETRY_STORED);
            prim->stored = stored;
            prim->v[0] = self;
            prim->v[1] = tmpstate;
            prim->v[2] = groupinfo;

            *tmpstate = *state;

            /*
             * If the user set a function defer to them.
             */
            if (state->hidden.insert_fn != NULL) {
                state->hidden.insert_fn(prim, state->hidden.insert_arg1, state->hidden.insert_arg2,
                    state->hidden.insert_arg3, ot, &distance_from_zero); /* 1.2 br_primitive has no depth */
                continue;
            }

            bucket = calculate_bucket(ot, stored ? &stored->state : state, &distance_from_zero);
            BrZsOrderTablePrimitiveInsert(ot, prim, bucket);
        } else {
#if defined(__vita__) && defined(BREND_DRIVER_GL)
            if (texrun && drawn != NULL && same_but_texture(drawn, stored)
                    && C2VitaGLFastTextureDraw(BufferStoredGLGetTexture(stored->state.prim.colour_map), groupinfo->count, groupinfo->offset)) {
                C2VitaDriverFastTexture(BufferStoredGLGetTexture(stored->state.prim.colour_map));
                renderer->state.current->prim.colour_map = stored->state.prim.colour_map;
                C2VitaPerfGLCount(C2VPC_GROUPS);
                C2VitaPerfGLCount(C2VPC_FAST);
                renderer->scene_stats.face_group_count++;
                renderer->scene_stats.triangles_rendered_count += group->nfaces;
                renderer->scene_stats.triangles_drawn_count += group->nfaces;
                renderer->scene_stats.vertices_rendered_count += group->nfaces * 3;
                drawn = stored;
                continue;
            }
#endif
            StoredGLRenderGroup(self, renderer, groupinfo);
#if defined(__vita__) && defined(BREND_DRIVER_GL)
            drawn = gGLGroupDrawnDirect ? stored : NULL;
#endif
        }
#else
        StoredSDL3GPURENDRenderGroup(self, renderer, groupinfo);
#endif
    }
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    if (!C2VitaMJGLWorker) C2VitaPhasePop();
#endif
    renderer->frame_stats.model_count++;
    return BRE_OK;
}

#if defined(__vita__) && defined(BREND_DRIVER_GL)
br_error C2VitaMJRenderStored(br_geometry_stored* self, br_renderer* renderer, br_renderer_state_stored* def) {
    return V1Model_RenderStored(self, renderer, def);
}
#endif

static br_error BREND_CMETHOD_DECL(BREND_CLASS(br_geometry_stored), render)(br_geometry_stored* self, br_renderer* renderer, struct br_renderer_state_stored* default_state) {
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    if (C2VitaMJCanSubmit() && mj_emit(self, renderer, default_state)) return BRE_OK;
    if (C2VitaMJActive()) {
        br_error result;
        C2VitaMJEnter(C2MJ_INELIGIBLE);
        result = V1Model_RenderStored(self, renderer, default_state);
        C2VitaMJLeave();
        return result;
    }
#endif
    return V1Model_RenderStored(self, renderer, default_state);
}

/*
 * Default dispatch table for geometry type
 */
static const struct br_geometry_stored_dispatch geometryStoredDispatch = {
    .__reserved0 = NULL,
    .__reserved1 = NULL,
    .__reserved2 = NULL,
    .__reserved3 = NULL,
    ._free = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), free),
    ._identifier = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), identifier),
    ._type = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), type),
    ._isType = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), isType),
    ._device = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), device),
    ._space = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), space),

    ._templateQuery = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), templateQuery),
    ._query = BR_CMETHOD_REF(br_object, query),
    ._queryBuffer = BR_CMETHOD_REF(br_object, queryBuffer),
    ._queryMany = BR_CMETHOD_REF(br_object, queryMany),
    ._queryManySize = BR_CMETHOD_REF(br_object, queryManySize),
    ._queryAll = BR_CMETHOD_REF(br_object, queryAll),
    ._queryAllSize = BR_CMETHOD_REF(br_object, queryAllSize),

    ._render = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), render),
    ._renderOnScreen = BREND_CMETHOD_REF(BREND_CLASS(br_geometry_stored), render),
};
