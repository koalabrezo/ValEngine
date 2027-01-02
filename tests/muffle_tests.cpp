// What the air and the walls take from a sound: in pieces it must be, sample by sample, the same as the whole sound filtered at once.
#include "engine/audio/muffle.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

static int failures = 0;
static void check(const char* what, bool ok) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

// The plain way: the whole sound through one filter after the other, a channel at a time.
namespace plain {
    struct Filter { float b0, b1, b2, a1, a2; };
    static Filter lowPass(float hz, float rate) {
        const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), alpha = std::sin(w) * .70710678f, n = 1 / (1 + alpha);
        return {(1 - c) / 2 * n, (1 - c) * n, (1 - c) / 2 * n, -2 * c * n, (1 - alpha) * n};
    }
    static Filter highShelf(float hz, float db, float rate) {
        const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), a = std::pow(10.f, db / 40),
            k = 2 * std::sqrt(a) * std::sin(w) * .70710678f, n = 1 / ((a + 1) - (a - 1) * c + k);
        return {a * ((a + 1) + (a - 1) * c + k) * n, -2 * a * ((a - 1) + (a + 1) * c) * n, a * ((a + 1) + (a - 1) * c - k) * n,
            2 * ((a - 1) - (a + 1) * c) * n, ((a + 1) - (a - 1) * c - k) * n};
    }
    static std::vector<short> muffled(const std::vector<short>& s, int rate, size_t channels, const Muffle& m) {
        std::vector<float> v(s.begin(), s.end());
        const auto run = [&](const Filter& f) {
            for (size_t ch = 0; ch < channels; ch++) {
                float z1 = 0, z2 = 0;
                for (size_t i = ch; i < v.size(); i += channels) {
                    const float x = v[i], y = f.b0 * x + z1;
                    z1 = f.b1 * x - f.a1 * y + z2;
                    z2 = f.b2 * x - f.a2 * y;
                    v[i] = y;
                }
            }
        };
        for (const float hz : {m.dull, m.low})
            if (hz < Muffle::kClear) run(lowPass(hz, float(rate)));
        if (m.high < Muffle::kClear && m.gain < 0) run(highShelf(m.high, m.gain, float(rate)));
        std::vector<short> r(v.size());
        std::transform(v.begin(), v.end(), r.begin(), [](float x) { return short(std::clamp(x, -32768.f, 32767.f)); });
        return r;
    }
}

// A shot: loud at first, past the limits of a sample once filtered, and then down to nothing.
static std::vector<short> shot(size_t frames, int channels, unsigned seed) {
    std::mt19937 rng(seed);
    std::vector<short> s(frames * size_t(channels));
    for (size_t i = 0; i < s.size(); i++) {
        const float loud = std::exp(-6 * float(i) / float(s.size()));
        s[i] = short((rng() % 8 ? float(int(rng() % 65536) - 32768) : rng() & 1 ? 32767.f : -32768.f) * loud);
    }
    return s;
}

int main() {
    constexpr float kClear = Muffle::kClear;
    const Muffle kinds[]{{9000}, {kClear, 2500}, {kClear, kClear, 3000, -9}, {9000, 2500}, {9000, kClear, 3000, -9}, {17, 400, 800, -24}, {14000, 2500, 3000, -3}};
    bool whole = true, pieces = true, silent = true;
    std::mt19937 rng(7);
    for (const int rate : {32000, 44100, 48000})
        for (const int channels : {1, 2})
            for (const Muffle& m : kinds) {
                const auto s = shot(size_t(rate) / 2 + 77, channels, rng());
                const auto want = plain::muffled(s, rate, size_t(channels), m);
                std::vector<short> got(s.size());
                Muffler(m, rate, channels).run(s.data(), got.data(), s.size());
                whole = whole && got == want;
                std::fill(got.begin(), got.end(), short(0));
                Muffler some(m, rate, channels);
                for (size_t done = 0; done < s.size();) {
                    const size_t n = std::min(s.size() - done, size_t(rng() % 5000) * size_t(channels));
                    some.run(s.data() + done, got.data() + done, n);
                    done += n;
                }
                pieces = pieces && got == want;
                const std::vector<short> nothing(2000, short(0));
                std::vector<short> still(nothing.size(), short(1));
                Muffler(m, rate, channels).run(nothing.data(), still.data(), nothing.size());
                silent = silent && still == nothing;
            }
    check("at once, the same samples as one filter after the other", whole);
    check("in pieces of any size, the same samples again", pieces);
    check("silence stays silence", silent);
    const auto s = shot(1000, 2, 1);
    std::vector<short> same(s.size());
    Muffler({}, 48000, 2).run(s.data(), same.data(), s.size());
    check("with nothing in between it is not touched", Muffle{}.clear() && same == s);

    const auto longest = shot(48000 * 3, 2, 3);
    std::vector<short> out(longest.size());
    const auto ms = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    const double a = ms();
    const auto before = plain::muffled(longest, 48000, 2, kinds[6]);
    const double b = ms();
    Muffler(kinds[6], 48000, 2).run(longest.data(), out.data(), out.size());
    const double c = ms();
    Muffler(kinds[6], 48000, 2).run(longest.data(), out.data(), 9600 * 2);
    std::printf("3 s in stereo: %.2f ms one filter after the other, %.2f at once, %.3f for the first fifth of a second\n", b - a, c - b, ms() - c);
    return failures;
}
