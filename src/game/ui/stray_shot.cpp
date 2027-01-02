#include "game/ui/stray_shot.h"
#include <algorithm>
#include <cmath>

namespace {
    bool finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
}

// Slow at both ends: the mark does not blink out.
float StrayShot::opacity() const {
    const float x = std::clamp((age - StrayShotMark::kHold) / StrayShotMark::kFade, 0.f, 1.f);
    return 1 - x * x * (3 - 2 * x);
}

void StrayShotMark::fired(float movement, const Vec3& aim, bool firstOfBurst) {
    movement_ = 0;
    if (!firstOfBurst || !std::isfinite(movement) || !finite(aim)) return;
    if (movement <= kLeast) return shot_.reset();
    movement_ = movement;
    aim_ = aim;
}

void StrayShotMark::landed(const Vec3& from, const Vec3& at, const Vec3& normal) {
    if (!(movement_ > 0) || !finite(from) || !finite(at) || !finite(normal)) return;
    const Vec3 d = at - from;
    shot_ = StrayShot{from + aim_ * std::sqrt(dot(d, d)), at, from, normal, movement_, 0};
    movement_ = 0;
}

void StrayShotMark::missed() {
    if (movement_ > 0) clear();
}

void StrayShotMark::advance(float dt) {
    if (!shot_ || !(dt > 0) || !std::isfinite(dt)) return;
    shot_->age += dt;
    if (shot_->age >= kLasts) shot_.reset();
}
