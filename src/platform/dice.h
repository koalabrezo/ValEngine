// std::mt19937 gives the same numbers everywhere, but each standard library turns them into other ones in its own way. Outside Windows
// they are turned here as Microsoft's does it, so that the same seed gives the same drill, the same bots and the same recoil.
// The methods are those of https://github.com/microsoft/STL (Apache 2.0 with the LLVM exception), for engines of 32 bits.
#pragma once
#include <algorithm>
#include <cstdint>
#include <random>

namespace dice {
#ifdef _WIN32
    using std::shuffle;
    using std::uniform_int_distribution;
    using std::uniform_real_distribution;
#else
    // From 0 to below n, without favoring any: Lemire, "Fast Random Integer Generation in an Interval", 2019.
    inline uint64_t below(std::mt19937& rng, uint64_t n) {
        uint64_t mask = 0xFFFFFFFF;
        int draws = 1, bits = 32;
        if (mask < n - 1) mask = ~uint64_t(0), draws = 2, bits = 64;
        const auto product = [&] {
            uint64_t x = rng();
            if (draws == 2) x = x << 32 | uint64_t(rng());
            return static_cast<unsigned __int128>(x) * n;
        };
        auto m = product();
        if ((uint64_t(m) & mask) < n) {
            const uint64_t least = (mask - n + 1) % n;
            while ((uint64_t(m) & mask) < least) m = product();
        }
        return uint64_t(m >> bits);
    }

    template <class T> class uniform_int_distribution {
    public:
        uniform_int_distribution(T least, T most) : least_(least), most_(most) {}
        T operator()(std::mt19937& rng) const { return T(least_ + T(below(rng, uint64_t(most_ - least_) + 1))); }
    private:
        T least_, most_;
    };

    template <class T> class uniform_real_distribution;
    template <> class uniform_real_distribution<float> {
    public:
        uniform_real_distribution(float least, float most) : least_(least), most_(most) {}
        float operator()(std::mt19937& rng) const { return float(uint32_t(rng()) >> 8) * 0x1p-24f * (most_ - least_) + least_; }
    private:
        float least_, most_;
    };

    template <class It> void shuffle(It from, It until, std::mt19937& rng) {
        for (auto i = from; i != until; ++i)
            if (const auto at = i - from; at > 0)
                if (const auto other = decltype(at)(below(rng, uint64_t(at) + 1)); other != at) std::iter_swap(i, from + other);
    }
#endif
}
