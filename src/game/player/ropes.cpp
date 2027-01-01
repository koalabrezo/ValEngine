#include "game/player/ropes.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kShortest = 200, kReach = 160, kReachUp = 260;  // cm, from the eyes; kReachUp: of the ropes one hangs from
    constexpr float kHand = 150, kHangs = 205;  // height of the hand over the feet; of the rope over whoever hangs from it
    constexpr float kAway = 30;  // from the rope to the middle of the body
    constexpr float kOut = 150;  // and until where it may land when it lets go
    // As fast as running with an Operator, and at once, with no acceleration (what Riot said of the ascenders)
    constexpr float kSpeed = 513;
    constexpr float kComes = 900;  // uu/s, until the body is in its place
    constexpr float kUpwards = .35f;  // looking ahead also goes up

    float sizeOf(const Vec3& v) { return std::sqrt(dot(v, v)); }
}

float Rope::length() const {
    float r = 0;
    for (size_t k = 1; k < path.size(); k++) r += sizeOf(path[k] - path[k - 1]);
    return r;
}

Vec3 Rope::at(float along) const {
    for (size_t k = 1; k < path.size(); k++) {
        const Vec3 d = path[k] - path[k - 1];
        const float size = sizeOf(d);
        if (along <= size || k + 1 == path.size()) return path[k - 1] + d * std::clamp(along / size, 0.f, 1.f);
        along -= size;
    }
    return {};
}

Vec3 Rope::way(float along) const {
    along = std::min(along, length());
    const Vec3 d = at(std::min(length(), along + 5)) - at(std::max(0.f, along - 5));
    return d * (1 / std::max(1e-3f, sizeOf(d)));
}

float Rope::nearest(const Vec3& p) const {
    float best = 0, least = 1e30f, before = 0;
    for (size_t k = 1; k < path.size(); k++) {
        const Vec3 d = path[k] - path[k - 1];
        const float t = std::clamp(dot(p - path[k - 1], d) / dot(d, d), 0.f, 1.f), size = sizeOf(d);
        const Vec3 off = path[k - 1] + d * t - p;
        if (dot(off, off) < least) {
            least = dot(off, off);
            best = before + t * size;
        }
        before += size;
    }
    return best;
}

Rope ropeThrough(const std::vector<Vec3>& corners) {
    Rope r;
    if (corners.empty()) return r;
    struct Around {
        Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
        void add(const Vec3& p) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
    };
    Around all;
    for (const Vec3& p : corners) all.add(p);
    const Vec3 size = all.hi - all.lo;
    const float longest = std::max({size.x, size.y, size.z});
    if (longest < kShortest) return r;
    float Vec3::*const axis = longest == size.z ? &Vec3::z : longest == size.x ? &Vec3::x : &Vec3::y;
    r.upright = longest == size.z;
    // one point for each slice of it that has corners
    constexpr size_t kSlices = 64;
    std::vector<Around> slices(kSlices);
    for (const Vec3& p : corners) slices[std::min(kSlices - 1, size_t((p.*axis - all.lo.*axis) / longest * kSlices))].add(p);
    for (const Around& s : slices) {
        if (s.lo.x > s.hi.x) continue;
        Vec3 p = (s.lo + s.hi) * .5f;
        if (!r.upright) p.z = s.hi.z;  // the ends of a zipline also hang down
        r.path.push_back(p);
    }
    if (r.path.size() < 2) return {};
    r.path.front().*axis = all.lo.*axis;
    r.path.back().*axis = all.hi.*axis;
    return r;
}

int RopeRide::atHand(const std::vector<Rope>& ropes, const Player& j, const World& world) {
    const Vec3 eye = j.pos + Vec3{0, 0, j.eye};
    int best = -1;
    float least = 1e30f;
    for (size_t k = 0; k < ropes.size(); k++) {
        const Vec3 p = ropes[k].at(ropes[k].nearest(eye)), d = p - eye;
        const float away = sizeOf(d);
        if (away > (ropes[k].upright ? kReach : kReachUp) || away >= least) continue;
        const RayHit wall = world.raycast(eye, p);
        if (wall.found && (1 - wall.t) * away > 15) continue;  // the rope itself may be solid
        best = int(k);
        least = away;
    }
    return best;
}

void RopeRide::grab(const std::vector<Rope>& ropes, int which, const Player& j, const World& world) {
    const Rope& r = ropes[size_t(which)];
    on_ = which;
    drops_ = false;
    along_ = r.nearest(j.pos + Vec3{0, 0, r.upright ? kHand + 2 : kHangs});
    const Vec3 p = r.at(along_);
    side_ = std::atan2(j.pos.y - p.y, j.pos.x - p.x);
    most_ = r.length();
    if (r.upright) {
        // many end below the floor they lead to: the climb goes on until the feet are over it
        const Vec3 top = r.path.back();
        float floor = -1e30f;
        for (int k = 0; k < 32; k++) {
            const Vec3 out{std::cos(k % 16 * .3926991f) * (k < 16 ? 90.f : 140.f), std::sin(k % 16 * .3926991f) * (k < 16 ? 90.f : 140.f), 0};
            const Vec3 from = top + out + Vec3{0, 0, 90}, to = top + out - Vec3{0, 0, kHand};
            const RayHit f = world.raycast(from, to, true);
            if (!f.found || f.t <= 0 || f.n.z < .7f) continue;
            const Vec3 over = from + (to - from) * f.t + Vec3{0, 0, 60};
            if (!world.raycast({top.x, top.y, over.z}, over, true).found) floor = std::max(floor, over.z - 60);
        }
        most_ += std::max(0.f, floor + 5 - (top.z - kHand));
        along_ = std::clamp(along_ + std::max(0.f, j.pos.z + kHand - top.z), 0.f, most_);
    }
    left_ = j.pos;
}

// Where the feet are at this place of the rope. Many pass so close to the edge of a floor that there is no room for the whole body next to
// them: what counts is that no wall is between the eyes and the rope.
Vec3 RopeRide::place(const Rope& r, float along, const Player& j, const World& world) {
    const Vec3 p = r.at(along) + Vec3{0, 0, std::max(0.f, along - r.length())};
    if (!r.upright) return p - Vec3{0, 0, kHangs};
    const Vec3 middle = p + Vec3{0, 0, j.eye - kHand};
    constexpr int kTurns = 32;
    for (int k = 0; k <= kTurns; k++) {
        const float turned = side_ + float((k + 1) / 2) * (k % 2 ? 1.f : -1.f) * 6.2831853f / kTurns;
        const Vec3 out{std::cos(turned), std::sin(turned), 0};
        if (world.raycast(middle + out * 5, middle + out * (kAway + 20), true).found) continue;
        side_ = turned;
        return p + out * kAway - Vec3{0, 0, kHand};
    }
    return p - Vec3{0, 0, kHand};
}

// Takes the body to the nearest place where all of it fits, if there is one.
bool RopeRide::leave(const Rope& r, Player& j, const MovementSettings& a, const World& world) {
    const auto fits = [&](const Vec3& p) { return world.deeper(p, a.radius, j.height).background <= .04f; };
    if (!fits(j.pos)) {
        const Vec3 p = r.at(along_), from{p.x, p.y, j.pos.z + j.height * .6f};
        float least = 1e30f;
        Vec3 best;
        for (float away = 0; away <= kOut; away += 10)
            for (int k = 0; k < (away > 0 ? 24 : 1); k++)
                for (const float up : {0.f, 30.f, -30.f, 60.f, -60.f}) {
                    const Vec3 to{p.x + std::cos(k * .2617994f) * away, p.y + std::sin(k * .2617994f) * away, j.pos.z + up}, d = to - j.pos;
                    if (dot(d, d) >= least || !fits(to) || world.raycast(from, to + Vec3{0, 0, j.height * .6f}, true).found) continue;
                    least = dot(d, d);
                    best = to;
                }
        if (least > 1e29f) return false;
        const Vec3 d = best - j.pos;
        j.smooth = std::clamp(j.smooth - d.z, -a.stair, a.stair);
        j.pos = best;
    }
    letGo();
    return true;
}

bool RopeRide::step(const std::vector<Rope>& ropes, Player& j, const Command& c, float pitch, const MovementSettings& a, const World& world, float dt) {
    if (on_ < 0) return false;
    const Vec3 moved = j.pos - left_;
    if (size_t(on_) >= ropes.size() || dot(moved, moved) > 1 || dot(c.force, c.force) > 1) {
        letGo();
        return false;
    }
    const Rope& r = ropes[size_t(on_)];
    const float s = std::sin(c.yaw), k = std::cos(c.yaw), keys = std::hypot(c.forward, c.side), asked = std::min(1.f, keys);
    if ((c.jump || drops_) && leave(r, j, a, world)) {
        if (!c.jump) {
            j.vel = {};
            return false;
        }
        const float push = keys > 0 ? kSpeed * asked / keys : 0;
        j.vel = {(k * c.forward - s * c.side) * push, (s * c.forward + k * c.side) * push, 4 * a.jumpHeight / a.jumpTime};
        return false;
    }
    // the way one looks is the way one goes
    const Vec3 wish{std::cos(pitch) * k * c.forward - s * c.side, std::cos(pitch) * s * c.forward + k * c.side, (std::sin(pitch) + kUpwards) * c.forward};
    const float along = dot(wish, r.way(along_));
    const float speed = std::fabs(along) < .1f ? 0 : std::copysign(kSpeed * asked * (c.walk ? a.walkFactor : 1), along);

    // standing, as it is not possible to crouch there
    const float taller = std::min(a.height, j.height + (a.height - a.crouchedHeight) / std::max(.01f, a.crouchTime) * dt);
    if (world.deeper(j.pos, a.radius, taller).background <= .04f) j.height = taller;
    j.eye = a.crouchedEye + (a.standingEye - a.crouchedEye) * std::clamp((j.height - a.crouchedHeight) / std::max(1.f, a.height - a.crouchedHeight), 0.f, 1.f);

    if (r.upright && speed < 0 && world.raycast(j.pos + Vec3{0, 0, 30}, j.pos - Vec3{0, 0, 6}, true).found) {
        j.vel = {};  // back on the ground
        if (leave(r, j, a, world)) return false;
    }
    const float next = std::clamp(along_ + speed * dt, 0.f, most_);
    const bool goes = next != along_;
    along_ = next;
    const Vec3 feet = place(r, along_, j, world);
    const Vec3 rest = feet - j.pos;
    const float far = sizeOf(rest), most = (kComes + std::fabs(speed)) * dt;
    j.pos = far > most ? j.pos + rest * (most / far) : feet;
    j.vel = goes ? r.way(along_) * speed : Vec3{};
    j.onGround = false;
    j.groundZ = j.peakFeet = j.pos.z;
    j.output = j.apex = j.pos.z + j.height * .5f;  // letting go of it is not a fall from where it was grabbed
    j.tLanded = 9;
    j.wall = {};
    j.smooth *= std::max(0.f, 1 - 20 * dt);
    j.smoothSpeed = j.climb = 0;
    left_ = j.pos;
    return true;
}
