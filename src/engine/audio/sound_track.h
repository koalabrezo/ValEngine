// The sound of a song in memory: what both speakers share and what sets them apart.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

struct SoundTrack {
    int rate = 0;  // samples per second
    std::vector<float> middle, side;  // half the sum and half the difference of left and right; voices are usually in the middle
};

// Seconds of a file that are read. The time of each piece is written in the file, and a broken one can say any: the memory follows it.
constexpr double kLongestSound = 2 * 3600;

// Puts a piece in its place, with about 24000 samples per second. False: it is past what is read, and the rest of the file is left.
inline bool addSound(SoundTrack& t, double start, const float* s, size_t count, size_t channels, unsigned rate) {
    if (!(start >= 0 && start < kLongestSound)) return false;
    const size_t together = std::max(1u, (rate + 12000) / 24000);
    t.rate = int(rate / together);
    const size_t first = size_t(std::llround(start * rate));
    if (const size_t end = (first + count) / together + 1; end > t.middle.size()) {
        t.middle.resize(end);
        t.side.resize(end);
    }
    for (size_t i = 0; i < count; i++) {
        const float left = s[i * channels], right = channels > 1 ? s[i * channels + 1] : left;
        t.middle[(first + i) / together] += (left + right) / float(2 * together);
        t.side[(first + i) / together] += (left - right) / float(2 * together);
    }
    return true;
}
