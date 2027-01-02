// What the air and the walls take from a sound: two low passes and a high shelf. Hz and dB; from kClear up nothing is taken.
#pragma once
#include <array>
#include <cstddef>

struct Muffle {
    static constexpr float kClear = 18000;
    float dull = kClear, low = kClear, high = kClear, gain = 0;
    bool clear() const { return dull >= kClear && low >= kClear && (high >= kClear || gain > -.1f); }
};

// The filters of one sound, which go on where they stopped: in pieces of any size it gives the same samples as all at once.
class Muffler {
public:
    Muffler(const Muffle& m, int rate, int channels);  // one or two channels
    void run(const short* from, short* to, size_t samples);  // samples: of all the channels together
private:
    // Second order, in the usual forms (Audio EQ Cookbook).
    struct Filter {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        std::array<float, 4> z1{}, z2{};  // what is left of the last samples, of each channel
        static Filter lowPass(float hz, float rate);
        static Filter highShelf(float hz, float db, float rate);
    };
    template<size_t Count, bool Stereo> void pass(const short* from, short* to, size_t samples);
    std::array<Filter, 3> filters_;
    size_t count_ = 0;
    bool stereo_;
};
