// How much of the textures of the game is kept: see Settings::textureQuality.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>

// The files have every size of each texture, from the largest to one point. What is left out never reaches the video card.
struct TextureDetail {
    static inline std::atomic<int> skips = 0;  // of the largest sizes; only for what is read from now on, in any thread

    static bool isCompressed(int format) { return format == 1 || format == 3 || format == 4 || format == 5 || format == 7; }

    // How many sizes of this one stay out. The small ones stay whole: they are gradients and noise, and take no memory.
    static size_t skipped(int format, int w, int h, size_t sizes, int asked) {
        constexpr int kSmallest = 256;
        if (!isCompressed(format)) return 0;
        size_t n = 0;
        // the video card only takes compressed ones whose largest size is made of whole blocks of 4 x 4
        const auto fits = [&](size_t k) {
            const int a = w >> k, b = h >> k;
            return k < sizes && std::max(a, b) >= kSmallest && a >= 4 && b >= 4 && a % 4 == 0 && b % 4 == 0;
        };
        while (n < size_t(std::max(asked, 0)) && fits(n + 1)) n++;
        return n;
    }
};
