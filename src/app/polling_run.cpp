#include "app/polling_run.h"
#include "app/frame_clock.h"
#include "engine/core/frame_stats.h"
#include <cstdio>
#include <iterator>

namespace {
    constexpr int kRates[]{0, 1000, 4000, 8000};
    constexpr int kRuns = 2 * int(std::size(kRates));  // off and on
    constexpr double kPatience = 15, kSettles = .5;  // seconds: to come to the front; at the start of each run, not measured
    constexpr int kCounts = 8000;  // per second at any rate, for the view to turn the same, always to one side: back and forth would cancel out in a frame
}

bool PollingRun::step(const Frame& f) {
    const double t = now();
    if (!asked_) asked_ = t;
    const bool inFront = GetForegroundWindow() == window_;
    if (!moving()) {
        if (!inFront) {
            if (t - asked_ < kPatience) return true;
            results_ = "ERROR the window is not in front: click on it in the first 15 seconds\n";
            return false;
        }
        RECT r;
        GetClientRect(window_, &r);
        POINT middle{r.right / 2, r.bottom / 2};
        ClientToScreen(window_, &middle);
        SetCursorPos(middle.x, middle.y);
        start();
        return true;
    }
    if (!inFront) {
        stop();
        results_ += "STOPPED the window lost the focus\n";
        return false;
    }
    received_ += f.counts;
    if (t - from_ < kSettles) return true;
    gaps_.push_back(f.gap);
    pumps_.push_back(f.pump);
    keys_.push_back(f.keys);
    if (t - from_ < kSettles + seconds_) return true;
    stop();
    tell();
    if (run_ + 1 == kRuns) return false;
    start();
    return true;
}

void PollingRun::start() {
    run_++;
    for (auto* v : {&gaps_, &pumps_, &keys_}) {
        v->clear();
        v->reserve(size_t(seconds_ * 2000));
    }
    sent_ = received_ = 0;
    stops_ = false;
    from_ = now();
    if (const int rate = kRates[run_ / 2]) sender_ = std::thread([this, rate] { send(rate); });
}

void PollingRun::stop() {
    stops_ = true;
    if (sender_.joinable()) sender_.join();
}

// Only moves, and only while the window is in front: nothing goes to another program.
void PollingRun::send(int rate) {
    const double begin = now(), end = begin + kSettles + seconds_ + 1;
    long events = 0;
    for (double next = begin; next < end; next = begin + double(events) / rate) {
        while (now() < next && !stops_) YieldProcessor();
        if (stops_ || GetForegroundWindow() != window_) return;
        INPUT i{};
        i.type = INPUT_MOUSE;
        i.mi.dwFlags = MOUSEEVENTF_MOVE;
        i.mi.dx = kCounts / rate;
        if (SendInput(1, &i, sizeof i) == 1) sent_ += kCounts / rate;
        events++;
    }
}

void PollingRun::tell() {
    const FrameStats gap = FrameStats::of(gaps_), pump = FrameStats::of(pumps_), keys = FrameStats::of(keys_);
    const double took = now() - from_;
    char b[512];
    std::snprintf(b, sizeof b, "%4d Hz  buffer %-3s  fps %6.1f  low1%% %6.1f  low0.1%% %6.1f  longest_ms %6.2f  | input_ms mean %.4f 99%% %.4f longest %.4f"
        "  | keys_ms mean %.4f 99%% %.4f longest %.4f  | counts per second sent %.0f received %.0f  frames %zu\n", kRates[run_ / 2], buffered() ? "on" : "off",
        1000 / gap.mean, 1000 / gap.low1, 1000 / gap.low01, gap.longest, pump.mean, pump.p99, pump.longest, keys.mean, keys.p99, keys.longest,
        double(sent_) / took, double(received_) / took, gaps_.size());
    results_ += b;
}
