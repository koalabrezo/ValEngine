#include "game/drills/peek.h"
#include "game/drills/instincts.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    const Vec3 kUp{0, 0, Peek::kEyes};
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    Vec3 flatWay(const Vec3& a, const Vec3& b) {
        const float d = std::max(1.f, flat(a, b));
        return {(b.x - a.x) / d, (b.y - a.y) / d, 0};
    }

    // Nothing in the way of a body, and floor all along.
    bool walks(const World& world, const Vec3& a, const Vec3& b) {
        constexpr float kBody = 38, kEach = 60, kDrop = 60;
        const Vec3 d = flatWay(a, b), side{-d.y * kBody, d.x * kBody, 0};
        for (const float tall : {50.f, 140.f})
            for (const float s : {-1.f, 0.f, 1.f})
                if (world.raycast(a + side * s + Vec3{0, 0, tall}, b + side * s + Vec3{0, 0, tall}, true).found) return false;
        const float length = flat(a, b);
        for (float t = kEach; t <= length; t += kEach) {
            const Vec3 p = a + (b - a) * (t / length);
            if (!world.raycast(p + Vec3{0, 0, 50}, p - Vec3{0, 0, kDrop}, true).found) return false;
        }
        return true;
    }

    // The worst ones run around almost every corner. Of the others, with nobody around the good ones come out fast with the aim ready;
    // when they know of somebody, they first make them shoot at nothing, or look.
    struct Share { Peek::Style style; float iron, radiant, ironKnows, radiantKnows; };
    constexpr Share kShares[]{{Peek::Runs, 880, 60, 700, 0}, {Peek::Tight, 60, 200, 120, 110}, {Peek::Wide, 10, 420, 30, 320}, {Peek::Crouch, 20, 40, 90, 110},
        {Peek::Pie, 20, 130, 40, 90}, {Peek::Jiggle, 5, 100, 10, 260}, {Peek::Jump, 5, 50, 10, 110}};
}

int Peek::shareOf(Style style, float skill, bool knows, bool sniper) {
    const Share& s = kShares[size_t(style)];
    const float iron = knows ? s.ironKnows : s.iron, radiant = knows ? s.radiantKnows : s.radiant;
    // a rifle that needs to stand still does not crouch or come out wide
    if (sniper && (style == Crouch || style == Wide)) return 0;
    float share = iron + (radiant - iron) * skill;
    if (sniper && style == Tight) share += shareOf(Crouch, skill, knows, false) + shareOf(Wide, skill, knows, false);
    return int(std::lround(share));
}

bool Peek::begin(const Bot& b, const World& world, std::span<const Vec3> path, size_t next, const std::optional<Vec3>& knows, std::mt19937& rng,
    const std::optional<Vec3>& watches) {
    const float skill = b.skill;
    constexpr float kNear = 420, kLeast = 110, kTurns = .5f, kFar = 2500, kOpens = 500, kEach = 20;  // cm; radians
    if (on() || !b.j.onGround || b.j.rope || next + (watches ? 0 : 1) >= path.size()) return false;
    const Vec3 &at = path[next], &after = next + 1 < path.size() ? path[next + 1] : at, &from = b.j.pos;
    const float before = flat(from, at);
    if (before > kNear || before < kLeast || flat(at, tried_) < 5) return false;
    tried_ = at;
    usable_ = false;
    if (std::fabs(at.z - from.z) > 90 || std::fabs(after.z - at.z) > 200) return false;
    const Vec3 in = flatWay(from, at), out = flatWay(at, after);
    const bool turns = flat(at, after) >= kLeast && std::fabs(std::remainder(std::atan2(out.y, out.x) - std::atan2(in.y, in.x), 6.2831853f)) >= kTurns;
    if (!turns && !watches) return false;
    // what is down the other side, and from where it is first seen
    if (watches) watched_ = *watches;
    else {
        const RayHit wall = world.raycast(at + kUp, at + kUp + out * kFar);
        const float open = (wall.found ? wall.t * kFar : kFar) - 40;
        if (open < kOpens) return false;
        const float yaw = std::atan2(out.y, out.x);
        watched_ = at + kUp + out * open;
        watched_.z += std::tan(headLevel(world, at + kUp, yaw)) * open;
    }
    if (world.isOpen(from + kUp, watched_)) return false;
    float seen = before;
    for (float d = kEach; d < before; d += kEach)
        if (world.isOpen(from + in * d + Vec3{0, 0, kEyes + (at.z - from.z) * d / before}, watched_)) { seen = d; break; }
    if (watches && seen >= before) return false;
    rng_.seed(unsigned(rng()));
    skill_ = skill;
    way_ = in;
    corner_ = next;
    turn_ = wide_ = at;
    edge_ = from + in * seen;
    edge_.z = from.z + (at.z - from.z) * seen / before;
    hidden_ = edge_ - in * 75;
    // away from the wall, as far as there is floor: who is farther from the corner sees the other one first
    if (const Vec3 away = in - out; turns && dot(away, away) > .01f) {
        const Vec3 aside = away * (1 / std::sqrt(dot(away, away)));
        for (const float far : {230.f, 170.f, 110.f})
            if (const Vec3 p = at + aside * far; walks(world, from, p) && walks(world, p, after)) { wide_ = p; break; }
    }
    int luck = int(rng() % 1000);
    const bool sniper = isSniper(b.gun);
    style_ = Runs;
    for (const Share& s : kShares)
        if ((luck -= shareOf(s.style, skill, knows.has_value(), sniper)) < 0) { style_ = s.style; break; }
    if (style_ == Runs) return false;
    if (knows && int(rng() % 1000) < int(1000 * skill)) {
        const float mine = flat(from, at), theirs = flat(*knows, at);
        if (style_ == Pie && mine < theirs) style_ = Tight;
        else if ((style_ == Tight || style_ == Wide || style_ == Crouch) && mine > theirs + 150) style_ = Pie;
    }
    saw_ = jumped_ = passed_ = retreats_ = false;
    was_ = from;
    usable_ = true;
    total_ = 0;
    if (style_ == Jiggle || style_ == Jump) {
        tries_ = style_ == Jiggle && between(0, 1) < .4f ? 2 : 1;
        go(Comes);
    } else comeOut();
    return true;
}

void Peek::comeOut() {
    const bool wide = style_ == Wide || style_ == Crouch;
    if (!wide) wide_ = turn_;
    carries_ = style_ == Wide ? between(.05f, .24f - .08f * skill_) : style_ == Crouch ? between(0, .06f) : 0;
    rests_ = 0;
    go(Swings);
}

bool Peek::fallBack(const Bot& b, const World& world) {
    constexpr float kFar = 330;
    const Vec3& p = b.j.pos;
    if (!usable_ || flat(p, hidden_) > kFar || std::fabs(p.z - hidden_.z) > 90) return false;
    // a step farther back when the nearest place does not hide it from this one
    const Vec3 start = hidden_;
    bool found = false;
    for (const float back : {0.f, 80.f, 160.f}) {
        hidden_ = start - way_ * back;
        if ((found = !world.sees(hidden_ + kUp, b.guess + kUp) && walks(world, p, hidden_))) break;
    }
    if (!found) {
        hidden_ = start;
        return false;
    }
    retreats_ = true;
    was_ = p;
    saw_ = true;
    tries_ = 1;
    total_ = 0;
    go(Back);
    return true;
}

Command Peek::move(const Bot& b, float dt) {
    constexpr float kLongest = 5;  // seconds: something holds it
    Command c;
    c.yaw = b.yaw;
    since_ += dt;
    total_ += dt;
    const Vec3& p = b.j.pos;
    const auto towards = [&](const Vec3& to) {
        c.to = to;  // what is in the way opens
        const float g = std::atan2(to.y - p.y, to.x - p.x) - b.yaw;
        c.forward = std::cos(g);
        c.side = std::sin(g);
    };
    const auto ahead = [&](float s) {
        const float g = std::atan2(way_.y, way_.x) - b.yaw;
        c.forward = s * std::cos(g);
        c.side = s * std::sin(g);
    };
    constexpr float kTaken = 300;  // cm: by a portal
    const bool taken = flat(std::exchange(was_, p), p) > kTaken;
    if (total_ > kLongest || taken) {
        passed_ = along(p) > 0;
        clear();
        return c;
    }
    const float past = along(p), speed = b.j.vel.x * way_.x + b.j.vel.y * way_.y;
    constexpr float kHides = -45, kShoulder = 14, kSlow = .8f;  // cm
    switch (stage_) {
    case Comes:
        towards(edge_);
        // a jump needs little speed, or it lands out there
        if (past > -75 && style_ == Jump) go(Waits), rests_ = between(.04f, .16f);
        else if (past > kHides || since_ > 2) go(Out);
        break;
    case Out:
        saw_ |= b.seesPlayer;
        if (style_ == Jump) {
            if (!jumped_) {
                ahead(1);
                if ((speed > 190 && past > -50) || since_ > .5f) c.jump = true, jumped_ = true, since_ = 0;
            } else {
                // in the air, already back to where it came from
                ahead(past > 10 || since_ > .2f ? -1.f : 1.f);
                if (since_ > .1f && b.j.onGround) go(Back);
            }
        } else {
            ahead(1);
            // turned around before it gets there: it still slides
            if (past + std::max(0.f, speed) * std::max(0.f, speed) / 16000 > kShoulder || (past > 0 && b.seesPlayer) || since_ > kSlow) go(Back), ahead(-1);
        }
        break;
    case Back:
        saw_ |= b.seesPlayer;
        if (retreats_) towards(hidden_);
        else ahead(-1);
        if (retreats_ ? flat(p, hidden_) < 30 || since_ > 2 * kSlow : past < kHides - 15 || since_ > kSlow) {
            retreats_ = false;
            go(Waits);
            rests_ = --tries_ > 0 ? between(.03f, .18f) : saw_ ? between(.06f, .4f) : between(.02f, .12f);
        }
        break;
    case Waits:
        if (past > kHides + 10 && style_ != Jump) ahead(-1);
        if (since_ < rests_ || (b.wait > .4f && since_ < 2.6f)) break;  // and reloads there
        if (style_ == Jump && !jumped_) go(Out);
        else if (tries_ > 0) go(Out);
        else {
            // not in the way it was seen
            const float luck = between(0, 1);
            style_ = isSniper(b.gun) ? Tight : luck < .2f ? Crouch : luck < .35f ? Tight : Wide;
            comeOut();
        }
        break;
    case Swings: {
        const bool slices = style_ == Pie && past > -140;
        towards(wide_);
        if (slices) {
            c.walk = true;
            // a slice, and a look
            if (std::fmod(total_, .4f) > .22f) c.forward = c.side = 0;
        }
        const Vec3 end{wide_.x - p.x, wide_.y - p.y, 0};
        if (flat(wide_, p) < 45 || end.x * way_.x + end.y * way_.y < -30) passed_ = true, stage_ = None;
        break;
    }
    case None: break;
    }
    return c;
}

float Peek::yaw(const Vec3& feet) const { return std::atan2(watched_.y - feet.y, watched_.x - feet.x); }
float Peek::pitch(const Vec3& feet) const { return std::atan2(watched_.z - feet.z - kEyes, std::max(100.f, flat(watched_, feet))); }
