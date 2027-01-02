// Rolling history of per-shot firing and movement error (in degrees) for the VALORANT-style Shooting Error Graph.
// Pure rules, independent of window and video.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

class ShootingErrorLog {
public:
    static constexpr double kWindow = 5.0;      // seconds visible across the horizontal axis
    static constexpr float kMaxDegrees = 3.0f;  // total inaccuracy (deg) that fills 100% of bar height
    static constexpr size_t kMaxSamples = 128;

    struct Sample {
        float firing = 0;    // spread from weapon base + burst/recoil (degrees)
        float movement = 0;  // spread from movement / jump / landing (degrees)
        double at = 0;       // timestamp in seconds
    };

    // Normalized bar coordinates in [0, 1]: x = 0 (oldest edge) to 1 (now), stacked firing (bottom) + movement (top).
    struct Bar {
        float x = 0;
        float firing = 0;
        float movement = 0;
    };

    void record(float firingDeg, float movementDeg, double now) {
        if (!std::isfinite(firingDeg) || !std::isfinite(movementDeg) || !std::isfinite(now)) return;
        prune(now);
        if (samples_.size() >= kMaxSamples) samples_.erase(samples_.begin());
        samples_.push_back({std::max(0.f, firingDeg), std::max(0.f, movementDeg), now});
    }

    std::vector<Bar> bars(double now) const {
        std::vector<Bar> out;
        out.reserve(samples_.size());
        for (const Sample& s : samples_) {
            const double age = now - s.at;
            if (age < 0 || age > kWindow) continue;
            const float x = float(1.0 - age / kWindow);
            const float firing = std::clamp(s.firing / kMaxDegrees, 0.f, 1.f);
            const float movement = std::clamp(s.movement / kMaxDegrees, 0.f, std::max(0.f, 1.f - firing));
            out.push_back({x, firing, movement});
        }
        return out;
    }

    void clear() { samples_.clear(); }
    size_t size() const { return samples_.size(); }

private:
    void prune(double now) {
        const auto keep = std::find_if(samples_.begin(), samples_.end(), [&](const Sample& s) {
            return now - s.at <= kWindow && now >= s.at;
        });
        if (keep != samples_.begin()) samples_.erase(samples_.begin(), keep);
    }

    std::vector<Sample> samples_;
};
