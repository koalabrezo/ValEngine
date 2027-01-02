// The packed sound of Microsoft (ADPCM), one block at a time: each block starts again by itself.
#pragma once
#include <algorithm>
#include <cstdint>

namespace adpcm {
    inline constexpr int kMostSamples = 128;

    // A block of `bytes` for all its channels. Writes `samples` of each channel, one beside the other.
    inline void unpack(const unsigned char* block, int channels, int samples, short* to) {
        static constexpr int kPairs[7][2]{{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}};
        static constexpr int kSteps[16]{230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
        int pair[2]{}, step[2]{}, last[2]{}, before[2]{};
        const unsigned char* p = block;
        const auto word = [&] {
            const int v = std::int16_t(p[0] | p[1] << 8);
            p += 2;
            return v;
        };
        for (int c = 0; c < channels; c++) pair[c] = std::min<int>(*p++, 6);
        for (int c = 0; c < channels; c++) step[c] = word();
        for (int c = 0; c < channels; c++) last[c] = word();
        for (int c = 0; c < channels; c++) before[c] = word();
        for (int c = 0; c < channels; c++) to[c] = short(before[c]), to[channels + c] = short(last[c]);
        for (int i = 2 * channels; i < samples * channels; i++) {
            const int c = i % channels, half = i % 2 ? *p++ & 15 : *p >> 4;
            const int guess = (last[c] * kPairs[pair[c]][0] + before[c] * kPairs[pair[c]][1]) / 256;
            const int now = std::clamp(guess + (half >= 8 ? half - 16 : half) * step[c], -32768, 32767);
            before[c] = last[c];
            last[c] = now;
            step[c] = std::max(16, kSteps[half] * step[c] / 256);
            to[i] = short(now);
        }
    }
}
