#ifndef C2_EDGE_APART_H
#define C2_EDGE_APART_H

/* port: which of four pairs of a still edge and a moving edge stay clear of each other during a whole step.
 * The moving edge sweeps the hull of its four end points. Seen from the still edge's line, the direction to the
 * middle of that hull (n) separates the two when the hull's nearest point along n is still over the margin away
 * from the line. Unlike the boxes this also works for the long, slanting edges of the ground's big triangles.
 * (Nearly) parallel edges never count as apart: the original's answer for them is rounding noise.
 * p, d: start and direction of the still edge; c: middle of the hull (start + along / 2 + move / 2 + turn / 4);
 * a, m, t: along, move and turn of the moving edge; a bit for each pair that is apart. NaN: not apart. */
#ifdef __ARM_NEON
#include <arm_neon.h>
/* a > b for four pairs. Not vcgtq_f32 and the like: without -funsafe-math-optimizations GCC 15 takes the vectors apart
 * and compares number by number, some 400 clock cycles instead of 2. */
static inline uint32x4_t C2Greater4(float32x4_t a, float32x4_t b) {
    uint32x4_t result;
    __asm__("vcgt.f32 %q0, %q1, %q2" : "=w"(result) : "w"(a), "w"(b));
    return result;
}
static inline uint32x4_t C2EdgeDot4(const float32x4_t* a, const float32x4_t* b) {
    return vreinterpretq_u32_f32(vmlaq_f32(vmlaq_f32(vmulq_f32(a[0], b[0]), a[1], b[1]), a[2], b[2]));
}
#define C2_DOT4(a, b) vreinterpretq_f32_u32(C2EdgeDot4(a, b))
static inline uint32x4_t C2EdgesApart4(const float32x4_t* p, const float32x4_t* d, const float32x4_t* c,
    const float32x4_t* a, const float32x4_t* m, const float32x4_t* t, float32x4_t parallel, float margin) {
    float32x4_t w[3], n[3], x[3], d2, wd, s;
    int k;
    for (k = 0; k < 3; k++) w[k] = vsubq_f32(c[k], p[k]);
    d2 = C2_DOT4(d, d);
    wd = C2_DOT4(w, d);
    for (k = 0; k < 3; k++) n[k] = vmlsq_f32(vmulq_f32(d2, w[k]), wd, d[k]);
    s = vmulq_n_f32(vaddq_f32(vabsq_f32(C2_DOT4(a, n)), vabsq_f32(C2_DOT4(m, n))), 0.5f);
    s = vmlaq_n_f32(s, vabsq_f32(C2_DOT4(t, n)), 0.75f);
    s = vsubq_f32(C2_DOT4(n, w), s);
    x[0] = vmlsq_f32(vmulq_f32(a[1], d[2]), a[2], d[1]);
    x[1] = vmlsq_f32(vmulq_f32(a[2], d[0]), a[0], d[2]);
    x[2] = vmlsq_f32(vmulq_f32(a[0], d[1]), a[1], d[0]);
    return vandq_u32(vandq_u32(C2Greater4(s, vdupq_n_f32(0.f)),
        C2Greater4(vmulq_f32(s, s), vmulq_n_f32(C2_DOT4(n, n), margin * margin))),
        C2Greater4(C2_DOT4(x, x), vmulq_f32(d2, parallel)));
}
/* Whether C2EdgesApart4 would say so of all four, for one moving edge and four still ones: the ball round the moving
 * edge's middle (pReach: its radius squared, margin included) stays off the still edges' lines (pU: directions of length
 * 1, NaN: no), and none is (nearly) parallel to it (pAcross: length squared less .parallel). The factor is for the
 * rounding of the squares. */
static inline int C2EdgesFar4(const float* pX, const float* pY, const float* pZ, const float* pUx, const float* pUy, const float* pUz,
    const float* pMiddle, const float* pAlong, float pReach, float pAcross) {
    float32x4_t ux = vld1q_f32(pUx), uy = vld1q_f32(pUy), uz = vld1q_f32(pUz);
    float32x4_t x = vsubq_f32(vdupq_n_f32(pMiddle[0]), vld1q_f32(pX));
    float32x4_t y = vsubq_f32(vdupq_n_f32(pMiddle[1]), vld1q_f32(pY));
    float32x4_t z = vsubq_f32(vdupq_n_f32(pMiddle[2]), vld1q_f32(pZ));
    float32x4_t along = vmlaq_f32(vmlaq_f32(vmulq_f32(x, ux), y, uy), z, uz);
    float32x4_t far = vmlaq_f32(vmlaq_f32(vmulq_f32(x, x), y, y), z, z);
    float32x4_t turn = vmlaq_n_f32(vmlaq_n_f32(vmulq_n_f32(ux, pAlong[0]), uy, pAlong[1]), uz, pAlong[2]);
    uint32x4_t apart = C2Greater4(vsubq_f32(vmulq_n_f32(far, 0.999998f), vdupq_n_f32(pReach)), vmulq_f32(along, along));
    uint32x2_t both;
    apart = vandq_u32(apart, C2Greater4(vdupq_n_f32(pAcross), vmulq_f32(turn, turn)));
    both = vand_u32(vget_low_u32(apart), vget_high_u32(apart));
    return vget_lane_u32(vpmin_u32(both, both), 0) != 0;
}
static inline unsigned C2EdgeBits4(uint32x4_t apart) {
    static const uint32_t lanes[4] = { 1, 2, 4, 8 };
    uint32x2_t bits;
    apart = vandq_u32(apart, vld1q_u32(lanes));
    bits = vorr_u32(vget_low_u32(apart), vget_high_u32(apart));
    return vget_lane_u32(vpadd_u32(bits, bits), 0);
}
#endif
#endif
