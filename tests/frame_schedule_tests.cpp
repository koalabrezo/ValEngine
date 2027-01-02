// The frame rate limit, after hitches and changes, and the wait for the window.
#include "engine/core/frame_schedule.h"
#include <cstdio>
#include <vector>
static int failures = 0;

static void verifies(const char* n, bool ok) {
    std::printf("%s %s\n", ok ? "ok   " : "FAIL", n);
    failures += !ok;
}

static bool nearby(double a, double b) { return std::fabs(a - b) < 1e-9; }

// When each frame starts, if each one takes the given time to be made.
static std::vector<double> starts(const std::vector<double>& work, double fps) {
    FrameSchedule s;
    std::vector<double> r;
    double t = 1000;
    for (const double w : work) {
        t = s.next(t, fps);
        r.push_back(t);
        t += w;
    }
    return r;
}

static double shortest(const std::vector<double>& t) {
    double r = 1e9;
    for (size_t i = 1; i < t.size(); i++) r = std::min(r, t[i] - t[i - 1]);
    return r;
}

int main() {
    FrameSchedule first;
    verifies("the first frame does not wait", first.next(5, 100) == 5);

    const auto steady = starts(std::vector<double>(101, .002), 100);
    verifies("keeps the limit", nearby(steady.back() - steady.front(), 1) && nearby(shortest(steady), .01));

    // 50 ms, less than the 100 ms that used to be made up for in a rush
    std::vector<double> work(20, .002);
    work[5] = .05;
    const auto hitch = starts(work, 100);
    verifies("the frame after a hitch starts at once", nearby(hitch[6] - hitch[5], .05));
    verifies("no rush after a hitch", nearby(shortest(hitch), .01));
    verifies("the limit goes on after a hitch", nearby(hitch[19] - hitch[6], .13));

    work.assign(50, .012);  // always a little slower than the limit
    work.resize(100, .002);
    const auto slow = starts(work, 100);
    verifies("slow frames leave no debt", nearby(slow[50] - slow[0], .6) && nearby(slow[51] - slow[50], .01) && nearby(slow[99] - slow[50], .49));

    FrameSchedule s;
    s.next(1, 100);
    verifies("no limit, no wait", s.next(1.001, 0) == 1.001 && s.next(1.002, 0) == 1.002);
    verifies("the limit comes back from the last frame", nearby(s.next(1.003, 100), 1.012));
    verifies("another limit applies at once", nearby(s.next(1.013, 50), 1.032) && nearby(s.next(1.033, 500), 1.034));
    verifies("a clock that goes back does not stop it", s.next(.5, 100) <= .51 + 1e-9);

    verifies("interval of Reflex", frameIntervalUs(240) == 4167 && frameIntervalUs(60) == 16667 && frameIntervalUs(500) == 2000 && frameIntervalUs(0) == 0);

    std::vector<unsigned> asked;
    bool comes = true;
    const auto wait = [&](unsigned ms) {
        asked.push_back(ms);
        return comes;
    };
    FrameSignal g;
    verifies("one wait for each image", g.take(wait) && g.take(wait) && asked.size() == 2 && asked[0] == FrameSignal::kPatience);
    asked.clear();
    comes = false;
    for (int i = 0; i < 100; i++) g.take(wait);
    unsigned whole = 0;
    for (const unsigned ms : asked) whole += ms;
    verifies("a hidden window does not stop it", asked.size() == 100 && whole == FrameSignal::kSilence * FrameSignal::kPatience);
    asked.clear();
    comes = true;
    verifies("the sign comes back, and the extra image is waited for once", g.take(wait) && asked == std::vector<unsigned>{0, FrameSignal::kDebt});
    asked.clear();
    verifies("then as before", g.take(wait) && asked == std::vector<unsigned>{FrameSignal::kPatience});
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
