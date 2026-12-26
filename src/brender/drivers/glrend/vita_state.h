/* Producer-side driver shadow. All GL-driver translation units include this
 * through drv.h, so overlays, movies, texture uploads and transparent replay
 * participate in the same state stream. Forward through GLAD only on change;
 * its target may be the GL-call queue. That queue's worker never translates
 * driver state. Model jobs instead transfer this shared shadow, unchanged,
 * with exclusive GL/cache ownership; only that owner may access it. */
#ifndef GL_VITA_STATE_H
#define GL_VITA_STATE_H
#include <string.h>
#include <stdint.h>
#include "../../../carma2/platform/sdl3/vita_perf.h"
enum { VS_DEPTH, VS_BLEND, VS_CULL, VS_OFFSET, VS_SCISSOR, VS_DEPTH_FUNC,
    VS_DEPTH_MASK, VS_CULL_FACE, VS_FRONT_FACE, VS_COLOUR_MASK, VS_BLEND_FUNC,
    VS_COUNT };
#define VS_TEXTURES 1024
typedef struct { unsigned valid; GLint value[4]; } vita_state_value;
typedef struct { GLuint name; unsigned valid; GLint value[5]; } vita_texture_value;
typedef struct {
    vita_state_value value[VS_COUNT];
    unsigned active_valid, active, selected_valid;
    GLuint selected;
    unsigned bound_valid[4];
    GLuint bound[4];
    vita_texture_value texture[VS_TEXTURES];
} vita_driver_state;
extern vita_driver_state C2VitaDriverState;
void C2VitaDriverStateInvalidate(void);
void C2VitaDriverStateFrameReset(void);
void C2VitaDriverTextureInvalidate(void);
static inline void C2VitaDriverFastTexture(GLuint texture) {
    /* Native/queued texture-only draws change binding 0 and just min/mag.
     * Forget those two parameters on the destination, retain everything else. */
    vita_texture_value* t = &C2VitaDriverState.texture[texture & (VS_TEXTURES - 1)];
    if (t->name == texture) t->valid &= ~3u;
    C2VitaDriverState.active_valid = 1; C2VitaDriverState.active = 0;
    C2VitaDriverState.bound_valid[0] = 1; C2VitaDriverState.bound[0] = texture;
    C2VitaDriverState.selected_valid = 1; C2VitaDriverState.selected = texture;
}
static inline int vs_same(unsigned slot, GLint a, GLint b, GLint c, GLint d) {
    vita_state_value* v = &C2VitaDriverState.value[slot];
    int same = v->valid && v->value[0] == a && v->value[1] == b && v->value[2] == c && v->value[3] == d;
    if (same) return C2VitaOptEnabled(1);
    v->valid = 1; v->value[0] = a; v->value[1] = b; v->value[2] = c; v->value[3] = d;
    return 0;
}
static inline int vs_cap(GLenum cap) {
    switch (cap) {
    case GL_DEPTH_TEST: return VS_DEPTH;
    case GL_BLEND: return VS_BLEND;
    case GL_CULL_FACE: return VS_CULL;
    case GL_POLYGON_OFFSET_FILL: return VS_OFFSET;
    case GL_SCISSOR_TEST: return VS_SCISSOR;
    default: return -1;
    }
}
static inline void vs_Enable(GLenum cap) {
    int s = vs_cap(cap);
    if (s >= 0 && vs_same((unsigned)s, 1, 0, 0, 0)) return;
    glad_glEnable(cap);
}
static inline void vs_Disable(GLenum cap) {
    int s = vs_cap(cap);
    if (s >= 0 && vs_same((unsigned)s, 0, 0, 0, 0)) return;
    glad_glDisable(cap);
}
static inline void vs_DepthFunc(GLenum func) {
    if (!vs_same(VS_DEPTH_FUNC, func, 0, 0, 0)) glad_glDepthFunc(func);
}
static inline void vs_DepthMask(GLboolean flag) {
    if (!vs_same(VS_DEPTH_MASK, flag != 0, 0, 0, 0)) glad_glDepthMask(flag);
}
static inline void vs_CullFace(GLenum mode) {
    if (!vs_same(VS_CULL_FACE, mode, 0, 0, 0)) glad_glCullFace(mode);
}
static inline void vs_FrontFace(GLenum mode) {
    if (!vs_same(VS_FRONT_FACE, mode, 0, 0, 0)) glad_glFrontFace(mode);
}
static inline void vs_ColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    if (!vs_same(VS_COLOUR_MASK, r != 0, g != 0, b != 0, a != 0)) glad_glColorMask(r, g, b, a);
}
static inline void vs_BlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d) {
    if (!vs_same(VS_BLEND_FUNC, a, b, c, d)) glad_glBlendFuncSeparate(a, b, c, d);
}
static inline void vs_BlendFunc(GLenum a, GLenum b) { vs_BlendFuncSeparate(a, b, a, b); }
static inline void vs_ActiveTexture(GLenum unit) {
    unsigned u = unit - GL_TEXTURE0;
    int same = C2VitaDriverState.active_valid && C2VitaDriverState.active == u;
    C2VitaDriverState.active_valid = u < 4;
    C2VitaDriverState.active = u;
    C2VitaDriverState.selected_valid = u < 4 && C2VitaDriverState.bound_valid[u];
    if (C2VitaDriverState.selected_valid) C2VitaDriverState.selected = C2VitaDriverState.bound[u];
    if (!same || !C2VitaOptEnabled(1)) glad_glActiveTexture(unit);
}
static inline void vs_BindTexture(GLenum target, GLuint name) {
    if (target == GL_TEXTURE_2D) {
        C2VitaDriverState.selected_valid = 1; C2VitaDriverState.selected = name;
    }
    if (target == GL_TEXTURE_2D && C2VitaDriverState.active_valid) {
        unsigned u = C2VitaDriverState.active;
        int same = C2VitaDriverState.bound_valid[u] && C2VitaDriverState.bound[u] == name;
        C2VitaDriverState.bound_valid[u] = 1; C2VitaDriverState.bound[u] = name;
        if (same && C2VitaOptEnabled(1)) return;
    } else if (target == GL_TEXTURE_2D) {
        memset(C2VitaDriverState.bound_valid, 0, sizeof(C2VitaDriverState.bound_valid));
    }
    glad_glBindTexture(target, name);
}
static inline int vs_parameter(GLenum target, GLenum param, GLint value) {
    unsigned p;
    GLuint name;
    vita_texture_value* t;
    switch (param) {
    case GL_TEXTURE_MIN_FILTER: p = 0; break;
    case GL_TEXTURE_MAG_FILTER: p = 1; break;
    case GL_TEXTURE_WRAP_S: p = 2; break;
    case GL_TEXTURE_WRAP_T: p = 3; break;
    case GL_TEXTURE_MAX_ANISOTROPY_EXT: p = 4; break;
    default: return 0;
    }
    if (target != GL_TEXTURE_2D) return 0;
    if (!C2VitaDriverState.selected_valid) {
        /* An unknown binding may name any cached texture. */
        memset(C2VitaDriverState.texture, 0, sizeof(C2VitaDriverState.texture));
        return 0;
    }
    name = C2VitaDriverState.selected;
    t = &C2VitaDriverState.texture[name & (VS_TEXTURES - 1)];
    if (t->name != name) { t->name = name; t->valid = 0; }
    int same = (t->valid & (1u << p)) && t->value[p] == value;
    if (same) return C2VitaOptEnabled(1);
    t->valid |= 1u << p; t->value[p] = value;
    return 0;
}
static inline GLint vs_float_bits(GLfloat value) {
    GLint bits;
    _Static_assert(sizeof(bits) == sizeof(value), "GL parameter size");
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}
static inline void vs_TexParameteri(GLenum target, GLenum param, GLint value) {
    GLint key = param == GL_TEXTURE_MAX_ANISOTROPY_EXT ? vs_float_bits((GLfloat)value) : value;
    if (!vs_parameter(target, param, key)) glad_glTexParameteri(target, param, value);
}
static inline void vs_TexParameterf(GLenum target, GLenum param, GLfloat value) {
    GLint key = param == GL_TEXTURE_MAX_ANISOTROPY_EXT ? vs_float_bits(value) : (GLint)value;
    if (!vs_parameter(target, param, key)) glad_glTexParameterf(target, param, value);
}
static inline void vs_DeleteTextures(GLsizei count, const GLuint* names) {
    /* Deleted names can be reused, and deleting a bound object unbinds it. */
    C2VitaDriverTextureInvalidate();
    glad_glDeleteTextures(count, names);
}
#undef glEnable
#define glEnable vs_Enable
#undef glDisable
#define glDisable vs_Disable
#undef glDepthFunc
#define glDepthFunc vs_DepthFunc
#undef glDepthMask
#define glDepthMask vs_DepthMask
#undef glCullFace
#define glCullFace vs_CullFace
#undef glFrontFace
#define glFrontFace vs_FrontFace
#undef glColorMask
#define glColorMask vs_ColorMask
#undef glBlendFuncSeparate
#define glBlendFuncSeparate vs_BlendFuncSeparate
#undef glBlendFunc
#define glBlendFunc vs_BlendFunc
#undef glActiveTexture
#define glActiveTexture vs_ActiveTexture
#undef glBindTexture
#define glBindTexture vs_BindTexture
#undef glTexParameteri
#define glTexParameteri vs_TexParameteri
#undef glTexParameterf
#define glTexParameterf vs_TexParameterf
#undef glDeleteTextures
#define glDeleteTextures vs_DeleteTextures
#endif
