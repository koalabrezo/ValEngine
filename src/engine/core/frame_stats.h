// What a list of times says: how fast, and how even.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

struct FrameStats {
    double mean = 0, p99 = 0, longest = 0;  // in the unit of the times
    double low1 = 0, low01 = 0;  // mean of the slowest 1% and .1%, at least one: 1000 / low1 is the "1% low" of a list in ms

    static FrameStats of(std::vector<double> times) {
        FrameStats r;
        if (times.empty()) return r;
        std::sort(times.begin(), times.end(), std::greater<>());
        const size_t n = times.size();
        const auto slowest = [&](double part) {
            const size_t k = std::clamp<size_t>(size_t(std::ceil(double(n) * part)), 1, n);
            double sum = 0;
            for (size_t i = 0; i < k; i++) sum += times[i];
            return sum / double(k);
        };
        r.mean = slowest(1);
        r.low1 = slowest(.01);
        r.low01 = slowest(.001);
        r.p99 = times[n / 100];
        r.longest = times[0];
        return r;
    }
};
