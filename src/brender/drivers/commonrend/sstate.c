#if defined(__vita__) && defined(BREND_DRIVER_GL)
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#endif
/*
 * Stored renderer state
 */
#include "drv.h"
#include "commonrend.h"

/*
 * Default dispatch table for renderer type (defined at and of file)
 */
static const struct br_renderer_state_stored_dispatch rendererStateStoredDispatch;

/*
 * Geometry format info. template
 */
#define F(f) offsetof(struct br_renderer_state_stored, f)

static struct br_tv_template_entry rendererStateStoredTemplateEntries[] = {
    { BRT(IDENTIFIER_CSTR), F(identifier), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
    { BRT(RENDERER_O), F(renderer), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
    { BRT(PARTS_U32), F(state.valid), BRTV_QUERY | BRTV_ALL, BRTV_CONV_COPY },
};
#undef F

/*
 * Allocate a stored state
 */
#include <string.h>
#if defined(__vita__) && defined(BREND_DRIVER_GL)
static void hash_words(br_uint_32 h[2], const void* data, size_t bytes) {
    const unsigned char* p = data;
    br_uint_32 w;
    for (; bytes > 0; bytes -= sizeof(w), p += sizeof(w)) {
        w = 0;
        if (bytes < sizeof(w)) {
            memcpy(&w, p, bytes);
            bytes = sizeof(w);
        } else {
            memcpy(&w, p, sizeof(w));
        }
        h[0] = (h[0] ^ w) * 16777619u;
        h[0] ^= h[0] >> 15;
        h[1] = (h[1] + w) * 2654435761u;
        h[1] ^= h[1] >> 13;
    }
}
void C2StoredStateChanged(br_renderer_state_stored* stored) {
    state_primitive prim = stored->state.prim;
    br_uint_32 h[2] = { 2166136261u, 0x9e3779b9u };
    prim.colour_map = NULL;
    hash_words(h, &stored->state.valid, sizeof(stored->state.valid));
    hash_words(h, &stored->state.surface, sizeof(stored->state.surface));
    hash_words(h, &stored->state.cull, sizeof(stored->state.cull));
    hash_words(h, &prim, sizeof(prim));
    stored->sort_hash = (br_uint_64)h[0] << 32 | h[1];
}
#endif

br_renderer_state_stored* BREND_FN(RendererStateStored, Allocate)(br_renderer* renderer, state_stack* base_state,
    br_uint_32 m, br_token_value* tv) {
    br_renderer_state_stored* self;

    self = BrResAllocate(renderer, sizeof(*self), BR_MEMORY_OBJECT);
    self->dispatch = &rendererStateStoredDispatch;
    self->identifier = "Renderer-State-Stored";
    self->device = ObjectDevice(renderer);
    self->renderer = renderer;

    BREND_FN(State, Copy)(&self->state, base_state, m);
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    C2StoredStateChanged(self);
#endif
    ObjectContainerAddFront(renderer, (br_object*)self);
    return self;
}

static void BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), free)(br_object* _self) {
    br_renderer_state_stored* self = (br_renderer_state_stored*)_self;
#if defined(__vita__) && defined(BREND_DRIVER_GL)
    C2VitaMJBarrierSite(C2MJ_FREE);
#endif

    ObjectContainerRemove(self->renderer, (br_object*)self);

    /*
     * Any associated primitive state will have been attached as a resource
     */
    BrResFreeNoCallback(self);
}

static const char* BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), identifier)(br_object* self) {
    return ((br_renderer_state_stored*)self)->identifier;
}

static br_token BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), type)(br_object* self) {
    return BRT_RENDERER_STATE_STORED;
}

static br_boolean BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), isType)(br_object* self, br_token t) {
    return (t == BRT_RENDERER_STATE_STORED) || (t == BRT_OBJECT);
}

static br_device* BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), device)(br_object* self) {
    return ((br_renderer_state_stored*)self)->device;
}

static br_size_t BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), space)(br_object* self) {
    return sizeof(br_renderer_state_stored);
}

static struct br_tv_template* BREND_CMETHOD_DECL(BREND_CLASS(br_renderer_state_stored_), templateQuery)(br_object* _self) {
    br_renderer_state_stored* self = (br_renderer_state_stored*)_self;

    if (self->device->templates.rendererStateStoredTemplate == NULL) {
        self->device->templates.rendererStateStoredTemplate = BrTVTemplateAllocate(
            self->device, (br_tv_template_entry*)rendererStateStoredTemplateEntries,
            BR_ASIZE(rendererStateStoredTemplateEntries));
    }

    return self->device->templates.rendererStateStoredTemplate;
}

/*
 * Default dispatch table for renderer type (defined at and of file)
 */
static const struct br_renderer_state_stored_dispatch rendererStateStoredDispatch = {
    .__reserved0 = NULL,
    .__reserved1 = NULL,
    .__reserved2 = NULL,
    .__reserved3 = NULL,
    ._free = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), free),
    ._identifier = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), identifier),
    ._type = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), type),
    ._isType = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), isType),
    ._device = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), device),
    ._space = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), space),

    ._templateQuery = BREND_CMETHOD_REF(BREND_CLASS(br_renderer_state_stored_), templateQuery),
    ._query = BR_CMETHOD_REF(br_object, query),
    ._queryBuffer = BR_CMETHOD_REF(br_object, queryBuffer),
    ._queryMany = BR_CMETHOD_REF(br_object, queryMany),
    ._queryManySize = BR_CMETHOD_REF(br_object, queryManySize),
    ._queryAll = BR_CMETHOD_REF(br_object, queryAll),
    ._queryAllSize = BR_CMETHOD_REF(br_object, queryAllSize),
};
