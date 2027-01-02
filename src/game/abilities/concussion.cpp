#include "game/abilities/concussion.h"
#include "game/abilities/ability_kit.h"
#include <algorithm>
#include <cmath>

void Concussion::add(float seconds) {
    if (!(seconds > 0)) return;  // ApplyConcuss: Duration > 0
    if (requests_.empty()) began_ = now_;
    requests_.push_back({now_, seconds});
}

// HasConcussRequestExpired: start + duration < now.
void Concussion::step(float dt) {
    now_ += dt;
    std::erase_if(requests_, [&](const Request& r) { return r.start + r.seconds < now_; });
}

// Tick Concuss Array: of the requests left, the one with the lowest (now - start) / duration sets ConcussStartTime and
// ConcussEndTime; GetConcussLevel is FClamp((now - start) / (end - start), 0, 1), and 1 when there is none.
float Concussion::level() const {
    float least = 1;
    bool any = false;
    for (const Request& r : requests_) {
        const float l = (now_ - r.start) / r.seconds;
        if (!any || l < least) least = l;
        any = true;
    }
    return any ? std::clamp(least, 0.f, 1.f) : 1.f;
}

float Concussion::sinceStart() const { return on() ? now_ - began_ : 0; }

float Concussion::left() const {
    float most = 0;
    for (const Request& r : requests_) most = std::max(most, r.start + r.seconds - now_);
    return most;
}

namespace concussion {
    // Keys of each curve: time, value and the tangents that leave and arrive (RCIM_Cubic); RCCE_Constant before and after.
    float movementSlow(float l) {
        if (l <= .1f) return -.85f;
        if (l < .9f) return curvePiece(l, .1f, -.85f, 1.4451169f, .9f, -.25f, 0);
        return curvePiece(l, .9f, -.25f, 0, 1, 0, 0);
    }

    float fireRate(float l) {
        if (l <= .1f) return .3f;
        if (l < .9f) return curvePiece(l, .1f, .3f, .6340665f, .9f, .7f, 0);
        return curvePiece(l, .9f, .7f, 0, 1, 1, 0);
    }

    // its last key is linear, but the piece before it is cubic, and the arrive tangent of a linear key is 0
    float spreadRecovery(float l) {
        if (l <= .1f) return .3f;
        if (l < .9f) return curvePiece(l, .1f, .3f, .7038169f, .9f, .65f, 0);
        return curvePiece(l, .9f, .65f, 0, 1, 1, 0);
    }

    float speed(float l) { return std::max(0.f, 1 + movementSlow(l)); }

    float fullscreen(float l) { return curvePiece(l, .8f, 1, 0, .95f, 0, -19.882229f); }
    float border(float l) { return curvePiece(l, .9f, 1, -25.211672f, 1, 0, -7.3432145f); }
    float blind(float l) { return curvePiece(l, 0, 1, -1.633231f, .15f, 0, -1.0547001f); }

    Shake shake(float level, float seconds) {
        constexpr float kBase = 1.2f;  // BasePitchAmplitude, BaseYawAmplitude, BaseRollAmplitude
        constexpr float kPitch = 1.2f, kYaw = .8f, kRoll = 1;  // RotOscillation: the frequency of each axis
        constexpr float kPeak = 1.57079633f;
        const float a = kBase * std::max(0.f, 1 - level);
        return {a * std::sin(kPeak + seconds * kPitch), a * std::sin(seconds * kYaw), a * std::sin(kPeak + seconds * kRoll)};
    }
}
