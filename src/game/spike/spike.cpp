#include "game/spike/spike.h"
#include <algorithm>
#include <cmath>

Spike::Spike(const SpikeSpot& s, bool ours) : pos_(s.pos), yaw_(s.yaw), left_(std::clamp(s.seconds, 1.f, kFuse)), ours_(ours) {}

bool Spike::reaches(const Vec3& feet) const {
    constexpr float kFloor = 100;  // on another floor
    return std::hypot(feet.x - pos_.x, feet.y - pos_.y) <= kReach && std::fabs(feet.z - pos_.z) <= kFloor;
}

int Spike::pace() const { return left_ > 20 ? 0 : left_ > 10 ? 1 : left_ > 5 ? 2 : 3; }

void Spike::hold(int who) {
    if (asked_ == kNobody || who == holder_) asked_ = who;
}

void Spike::step(float dt) {
    if (state_ != Planted) {
        since_ += dt;
        return;
    }
    const int before = holder_;
    holder_ = asked_;
    asked_ = kNobody;
    if (holder_ != before) progress_ = half() ? kHalf : 0;
    if (holder_ != kNobody) progress_ = quick ? kDefuse : progress_ + dt;
    left_ = std::max(0.f, left_ - dt);
    if (progress_ >= kDefuse) {
        progress_ = kDefuse;
        state_ = Defused;
        return;
    }
    if (left_ <= 0) {
        state_ = Exploded;
        holder_ = kNobody;
        return;
    }
    nextBeep_ -= dt;
    if (nextBeep_ <= 0 && left_ > kLongBeep) {
        beeps_++;
        nextBeep_ += kEvery[pace()];
    }
}

void Spike::follow(State state, float left, float progress, int holder, float dt) {
    if (state_ != state) state_ = state, since_ = 0;
    else if (state_ != Planted) since_ += dt;
    left_ = std::clamp(left, 0.f, kFuse);
    progress_ = std::clamp(progress, 0.f, kDefuse);
    holder_ = holder;
    if (state_ == Planted && (nextBeep_ -= dt) <= 0 && left_ > kLongBeep) {
        beeps_++;
        nextBeep_ = kEvery[pace()];
    }
}

float Spike::blast() const {
    constexpr float kGrows = 2800, kMost = 3500, kStays = 3.75f, kShrinks = 1500;
    if (state_ != Exploded) return 0;
    return since_ <= kStays ? std::min(kMost, kGrows * since_) : std::max(0.f, kMost - kShrinks * (since_ - kStays));
}
