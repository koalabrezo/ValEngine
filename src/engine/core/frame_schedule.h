// When each frame may start. Only the arithmetic, without clock or Windows, to be tested without a window.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// The frame rate limit. A frame that arrives late starts at once and the next ones count from it: the time lost is never made up for
// with frames closer together than the limit.
class FrameSchedule {
public:
    // now, in seconds: when the frame is ready to start. Returns when it may: now itself, if there is nothing to wait for.
    double next(double now, double fps) {
        const double period = fps < 1 ? 0 : 1 / fps;
        // never more than one period ahead, even if the clock went back
        return start_ = std::clamp(start_ + period, now, now + period);
    }

private:
    double start_ = -1e9;  // of the last frame
};

// The same limit, in the unit of NVIDIA Reflex. 0: none.
inline std::uint32_t frameIntervalUs(double fps) { return fps < 1 ? 0 : std::uint32_t(std::lround(1e6 / fps)); }

// How long to wait for the sign that the window took the last image. It comes once for each image, but may not come at all with the
// window hidden or covered, and then nothing may stop because of it.
class FrameSignal {
public:
    static constexpr unsigned kPatience = 100, kDebt = 34;  // ms
    static constexpr int kSilence = 3;  // waits in vain until it only looks, without waiting

    // wait(ms): whether the sign came within that time. Called once for each image.
    template <class Wait> bool take(Wait wait) {
        if (!wait(missed_ >= kSilence ? 0u : kPatience)) {
            missed_ = std::min(missed_ + 1, kSilence);
            owed_ = true;
            return false;
        }
        missed_ = 0;
        // An image went out without its sign, so there is one too many on the way: without this, there would be one from then on.
        if (owed_) {
            owed_ = false;
            wait(kDebt);
        }
        return true;
    }

private:
    int missed_ = 0;
    bool owed_ = false;
};
