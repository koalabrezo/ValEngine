#include "net/motion_buffer.h"
#include <algorithm>
#include <cmath>

namespace net {
namespace {
constexpr double kShortest = .008, kLongest = .12;  // of the delay
constexpr double kGuess = .1;  // seconds a movement goes on without news
constexpr double kHurries = .08, kLost = .15;  // most it goes faster or slower; seconds behind from which it jumps
constexpr float kTeleport = 150;  // beyond what the speed explains: a portal or a new life, which is not a movement

float between(float a, float b, float k) { return a + (b - a) * k; }
float turned(float a, float b, float k) { return a + std::remainder(b - a, 6.2831853f) * k; }
}  // namespace

void MotionBuffer::push(const PlayerStatePkt& state, double now) {
    const double at = state.stamp * kStampUnit;
    if (states_.empty()) offset_ = now - at;
    else {
        const auto place = std::find_if(states_.rbegin(), states_.rend(), [&](const Sample& s) { return s.state.seq <= state.seq; });
        if (place != states_.rend() && place->state.seq == state.seq) return;  // repeated
        if (place == states_.rend()) return;  // older than everything kept
        if (place != states_.rbegin()) {  // late, but it still fills a hole
            states_.insert(place.base(), {at, state});
            return;
        }
        const Sample& last = states_.back();
        const double each = (at - last.at) / (state.seq - last.state.seq);
        if (each > 0 && each < .2) interval_ += (each - interval_) * .05;
    }
    states_.push_back({at, state});
    while (states_.size() > 128) states_.pop_front();

    // The fastest packet says how far the clocks are. It is forgotten slowly, because clocks drift and routes change.
    const double off = now - at;
    offset_ = off < offset_ ? off : offset_ + (off - offset_) * .002;
    const double late = std::min(off - offset_, .25);
    uneven_ += (std::fabs(late - late_) - uneven_) * .04;
    late_ += (late - late_) * .04;
    const double wanted = std::clamp(interval_ + late_ + 3 * uneven_, kShortest, kLongest);
    delay_ += (wanted - delay_) * (wanted > delay_ ? .1 : .01);  // grows at once, shrinks without being noticed
}

bool MotionBuffer::sample(double now, PlayerStatePkt& out) {
    if (states_.empty()) return false;
    // What is shown runs by our clock. It reaches the wanted moment by going a little faster or slower, never by jumping.
    const double wanted = now - offset_ - delay_, passed = std::max(0., now - asked_), wrong = wanted - (shown_ + passed);
    if (asked_ < 0 || wrong > kLost) shown_ = std::max(shown_, wanted);
    else shown_ += passed * (1 + std::clamp(wrong * 8, -kHurries, kHurries));
    asked_ = now;
    while (states_.size() > 2 && states_[1].at <= shown_) states_.pop_front();
    const Sample& a = states_.front();
    const PlayerStatePkt& last = states_.back().state;
    if (states_.size() == 1 || shown_ <= a.at || shown_ >= states_.back().at) {
        const bool after = shown_ > a.at;
        out = after ? last : a.state;
        if (after && (out.flags & kFlagAlive)) {
            const float t = float(std::min(shown_ - states_.back().at, kGuess));
            out.px += out.vx * t;
            out.py += out.vy * t;
            if (!(out.flags & kFlagGround)) out.pz += out.vz * t;
        }
        return true;
    }
    const Sample& b = states_[1];
    const float k = float(std::clamp((shown_ - a.at) / std::max(1e-6, b.at - a.at), 0., 1.));
    const PlayerStatePkt &p = a.state, &q = b.state;
    const float dx = q.px - p.px, dy = q.py - p.py, dz = q.pz - p.pz,
        speed = std::max(std::hypot(p.vx, p.vy, p.vz), std::hypot(q.vx, q.vy, q.vz));
    const bool jumped = std::hypot(dx, dy, dz) > kTeleport + speed * 1.5f * float(b.at - a.at)
        || ((p.flags ^ q.flags) & kFlagAlive);
    if (jumped) {
        out = k < 1 ? p : q;
        return true;
    }
    out = k < .5f ? p : q;  // what is not a number that moves
    out.px = p.px + dx * k;
    out.py = p.py + dy * k;
    out.pz = p.pz + dz * k;
    out.vx = between(p.vx, q.vx, k);
    out.vy = between(p.vy, q.vy, k);
    out.vz = between(p.vz, q.vz, k);
    out.yaw = turned(p.yaw, q.yaw, k);
    out.pitch = between(p.pitch, q.pitch, k);
    out.height = between(p.height, q.height, k);
    return true;
}

}  // namespace net
