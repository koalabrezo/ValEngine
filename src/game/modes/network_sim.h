// Simulated online network RTT (ping): rewinds player position by RTT/2 for bot vision/aim
// and delays hit/kill confirmation by RTT while keeping client hit detection lag-compensated.
// Pure rules, independent of window and video.
#pragma once
#include "game/bots/bots.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

class PlayerHistory {
public:
    static constexpr double kKeep = 0.5;  // seconds of history retained (supports up to 1000 ms RTT)

    void record(const Player& state, double simTime) {
        if (!std::isfinite(simTime)) return;
        if (!frames_.empty() && simTime < frames_.back().at) frames_.clear();
        frames_.push_back({state, simTime});
        const auto keep = std::find_if(frames_.begin(), frames_.end(), [&](const Frame& f) {
            return simTime - f.at <= kKeep;
        });
        if (keep != frames_.begin()) frames_.erase(frames_.begin(), keep);
    }

    // Returns the interpolated player state from (simTime - rttSec / 2) seconds ago.
    Player rewind(double simTime, double rttSec, const Player& fallback) const {
        if (rttSec <= 0 || frames_.empty()) return fallback;
        const double target = simTime - rttSec * 0.5;
        if (target <= frames_.front().at) return frames_.front().state;
        if (target >= frames_.back().at) return frames_.back().state;
        for (size_t i = frames_.size() - 1; i > 0; i--) {
            const Frame& a = frames_[i - 1];
            const Frame& b = frames_[i];
            if (target >= a.at && target <= b.at) {
                const double span = b.at - a.at;
                const float t = span > 1e-9 ? float(std::clamp((target - a.at) / span, 0.0, 1.0)) : 1.f;
                Player out = t < .5f ? a.state : b.state;
                out.pos = a.state.pos + (b.state.pos - a.state.pos) * t;
                out.vel = a.state.vel + (b.state.vel - a.state.vel) * t;
                out.height = a.state.height + (b.state.height - a.state.height) * t;
                out.eye = a.state.eye + (b.state.eye - a.state.eye) * t;
                return out;
            }
        }
        return fallback;
    }

    void clear() { frames_.clear(); }
    size_t size() const { return frames_.size(); }

private:
    struct Frame {
        Player state;
        double at = 0;
    };
    std::vector<Frame> frames_;
};

struct PendingBullet {
    Hit hit;
    Vec3 at, dir;
    float falloff = 1;
    bool wall = false;
    bool isNew = false;
    Tag tag = Tag::Bullet;
};

struct PendingShot {
    double deliverAt = 0;
    std::string weaponName;
    bool ability = false;
    std::vector<PendingBullet> bullets;
};

class PendingShotQueue {
public:
    void push(PendingShot shot) { queue_.push_back(std::move(shot)); }

    std::vector<PendingShot> takeReady(double now) {
        std::vector<PendingShot> ready;
        std::vector<PendingShot> rest;
        for (PendingShot& s : queue_) {
            if (s.deliverAt <= now) ready.push_back(std::move(s));
            else rest.push_back(std::move(s));
        }
        queue_ = std::move(rest);
        return ready;
    }

    void clear() { queue_.clear(); }
    size_t size() const { return queue_.size(); }
    bool empty() const { return queue_.empty(); }

private:
    std::vector<PendingShot> queue_;
};
