// The few SSE instructions the project uses, with the same results on the processors of the Mac.
#pragma once
#if defined(__ARM_NEON)
#include <arm_neon.h>

using __m128 = float32x4_t;
inline __m128 _mm_set1_ps(float v) { return vdupq_n_f32(v); }
inline __m128 _mm_setr_ps(float a, float b, float c, float d) { return __m128{a, b, c, d}; }
inline __m128 _mm_loadu_ps(const float* p) { return vld1q_f32(p); }
inline void _mm_storeu_ps(float* p, __m128 v) { vst1q_f32(p, v); }
inline __m128 _mm_add_ps(__m128 a, __m128 b) { return vaddq_f32(a, b); }
inline __m128 _mm_mul_ps(__m128 a, __m128 b) { return vmulq_f32(a, b); }
// not vminq and vmaxq: with something that is not a number, SSE gives the second
inline __m128 _mm_min_ps(__m128 a, __m128 b) { return vbslq_f32(vcltq_f32(a, b), a, b); }
inline __m128 _mm_max_ps(__m128 a, __m128 b) { return vbslq_f32(vcgtq_f32(a, b), a, b); }
inline __m128 _mm_cmplt_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vcltq_f32(a, b)); }
inline int _mm_movemask_ps(__m128 v) {
    const uint32x4_t signs = vshrq_n_u32(vreinterpretq_u32_f32(v), 31);
    return int(vaddvq_u32(vshlq_u32(signs, int32x4_t{0, 1, 2, 3})));
}
#else
#include <emmintrin.h>
#endif
