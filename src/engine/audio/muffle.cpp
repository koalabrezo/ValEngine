#include "engine/audio/muffle.h"
#include <algorithm>
#include <cmath>
#include <emmintrin.h>

Muffler::Filter Muffler::Filter::lowPass(float hz, float rate) {
    const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), alpha = std::sin(w) * .70710678f, n = 1 / (1 + alpha);
    return {(1 - c) / 2 * n, (1 - c) * n, (1 - c) / 2 * n, -2 * c * n, (1 - alpha) * n};
}

Muffler::Filter Muffler::Filter::highShelf(float hz, float db, float rate) {
    const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), a = std::pow(10.f, db / 40),
        k = 2 * std::sqrt(a) * std::sin(w) * .70710678f, n = 1 / ((a + 1) - (a - 1) * c + k);
    return {a * ((a + 1) + (a - 1) * c + k) * n, -2 * a * ((a - 1) + (a + 1) * c) * n, a * ((a + 1) + (a - 1) * c - k) * n,
        2 * ((a - 1) - (a + 1) * c) * n, ((a + 1) - (a - 1) * c - k) * n};
}

Muffler::Muffler(const Muffle& m, int rate, int channels) : stereo_(channels > 1) {
    for (const float hz : {m.dull, m.low})
        if (hz < Muffle::kClear) filters_[count_++] = Filter::lowPass(hz, float(rate));
    if (m.high < Muffle::kClear && m.gain < 0) filters_[count_++] = Filter::highShelf(m.high, m.gain, float(rate));
}

// Each sample goes through all the filters before the next one, with both channels side by side.
template<size_t Count, bool Stereo> void Muffler::pass(const short* from, short* to, size_t samples) {
    struct Lane { __m128 b0, b1, b2, a1, a2, z1, z2; };
    Lane lanes[Count];
    for (size_t k = 0; k < Count; k++) {
        const Filter& f = filters_[k];
        lanes[k] = {_mm_set1_ps(f.b0), _mm_set1_ps(f.b1), _mm_set1_ps(f.b2), _mm_set1_ps(f.a1), _mm_set1_ps(f.a2), _mm_loadu_ps(f.z1.data()), _mm_loadu_ps(f.z2.data())};
    }
    const __m128 least = _mm_set1_ps(-32768), most = _mm_set1_ps(32767);
    for (size_t i = 0; i < samples; i += Stereo ? 2 : 1) {
        __m128 x = _mm_cvtepi32_ps(Stereo ? _mm_setr_epi32(from[i], from[i + 1], 0, 0) : _mm_cvtsi32_si128(from[i]));
        for (Lane& f : lanes) {
            const __m128 y = _mm_add_ps(_mm_mul_ps(f.b0, x), f.z1);
            f.z1 = _mm_add_ps(_mm_sub_ps(_mm_mul_ps(f.b1, x), _mm_mul_ps(f.a1, y)), f.z2);
            f.z2 = _mm_sub_ps(_mm_mul_ps(f.b2, x), _mm_mul_ps(f.a2, y));
            x = y;
        }
        const __m128i r = _mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(x, least), most));
        to[i] = short(_mm_cvtsi128_si32(r));
        if constexpr (Stereo) to[i + 1] = short(_mm_extract_epi16(r, 2));
    }
    for (size_t k = 0; k < Count; k++) {
        _mm_storeu_ps(filters_[k].z1.data(), lanes[k].z1);
        _mm_storeu_ps(filters_[k].z2.data(), lanes[k].z2);
    }
}

void Muffler::run(const short* from, short* to, size_t samples) {
    switch (count_) {
        case 0: std::copy(from, from + samples, to); return;
        case 1: return stereo_ ? pass<1, true>(from, to, samples) : pass<1, false>(from, to, samples);
        case 2: return stereo_ ? pass<2, true>(from, to, samples) : pass<2, false>(from, to, samples);
        default: return stereo_ ? pass<3, true>(from, to, samples) : pass<3, false>(from, to, samples);
    }
}
