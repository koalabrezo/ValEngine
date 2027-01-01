#include "game/drills/angles.h"
#include "game/maps/ways.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kEyes = 165, kCrouchedEyes = 115;
    constexpr float kPi = 3.1415927f;

    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    float turn(float from, float to) { return std::remainder(to - from, 2 * kPi); }
    float way(const Vec3& a, const Vec3& b) { return std::atan2(b.y - a.y, b.x - a.x); }

    // Whether the path turns there around something: a little before it, what is a little after it cannot be seen.
    bool hides(const World& world, const Vec3& a, const Vec3& c, const Vec3& b) {
        constexpr float kTurns = .35f, kAround = 350;  // radians; cm
        const float in = flat(a, c), out = flat(c, b);
        if (in < 1 || out < 1 || std::fabs(turn(way(a, c), way(c, b))) < kTurns) return false;
        const Vec3 up{0, 0, kEyes}, before = c + (a - c) * std::min(1.f, kAround / in), after = c + (b - c) * std::min(1.f, kAround / out);
        return world.raycast(before + up, after + up).found;
    }

    bool stands(const World& world, const Vec3& feet) { return world.deeper(feet + Vec3{0, 0, 46}, 42, 150).background <= 1; }

    std::optional<Vec3> onFloor(const World& world, const Vec3& p) {
        constexpr float kHigh = 60, kLow = 60;
        const RayHit c = world.raycast(p + Vec3{0, 0, kHigh}, p - Vec3{0, 0, kLow}, true);
        if (!c.found || c.n.z < .7f) return {};
        const Vec3 at = p + Vec3{0, 0, kHigh - (kHigh + kLow) * c.t + 1};
        return stands(world, at) ? std::optional(at) : std::nullopt;
    }
}

std::vector<Corner> cornersOf(const World& world, const Vec3& from, const std::vector<Vec3>& path) {
    std::vector<Corner> r;
    for (size_t i = 0; i + 1 < path.size(); i++)
        if (hides(world, i ? path[i - 1] : from, path[i], path[i + 1])) r.push_back({i, way(path[i], path[i + 1])});
    return r;
}

std::optional<float> cornerYaw(const std::vector<Corner>& corners, const std::vector<Vec3>& path, size_t next, const Vec3& pos) {
    constexpr float kPrepares = 320;  // cm before the corner: until then it just runs
    const auto c = std::find_if(corners.begin(), corners.end(), [&](const Corner& q) { return q.at == next; });
    if (c == corners.end() || next >= path.size() || flat(path[next], pos) > kPrepares) return {};
    if (flat(path[next], pos) < 1) return c->yaw;
    const float ahead = way(pos, path[next]);
    return ahead + std::clamp(turn(ahead, c->yaw), -kPi / 2, kPi / 2);
}

std::vector<Vec3> swingWide(const World& world, const Vec3& from, std::vector<Vec3> path) {
    constexpr float kLeastLeg = 120;  // cm
    for (size_t i = 0; i + 1 < path.size(); i++) {
        const Vec3 a = i ? path[i - 1] : from, c = path[i], b = path[i + 1];
        const float in = flat(a, c), out = flat(c, b);
        if (in < kLeastLeg || out < kLeastLeg || !hides(world, a, c, b)) continue;
        // what hides is on the inside of the turn
        Vec3 outwards = (c - a) * (1 / in) + (c - b) * (1 / out);
        outwards.z = 0;
        const float n = std::sqrt(dot(outwards, outwards));
        if (n < .1f) continue;
        for (const float wide : {150.f, 110.f, 70.f}) {
            const auto p = onFloor(world, c + outwards * (wide / n));
            if (!p || !walksStraight(world, a, *p) || !walksStraight(world, *p, b)) continue;
            path[i] = *p;
            break;
        }
    }
    return path;
}

DrillSpot peekWide(const World& world, const DrillSpot& spot) {
    constexpr float kAway = 320, kMostBack = 220, kEach = 40;  // cm: from what hides it, how far back it may go for that, and between tries
    constexpr float kSees = 3000, kLeastStep = 110, kFar = 420;  // kFar: of where it was marked
    // a jump was marked to land where it lands
    if (!spot.opens || spot.way == OpenWay::Jump) return spot;
    const Vec3 ahead{std::cos(spot.yaw), std::sin(spot.yaw), 0}, right{-ahead.y, ahead.x, 0}, up{0, 0, kEyes}, chest{0, 0, 100};
    const Vec3 low{0, 0, spot.crouched ? kCrouchedEyes : kEyes}, &out = *spot.opens;

    // what it watches from there: the middle has to be seen, and what its place hid has to stay hidden
    std::vector<Vec3> watched, hidden;
    for (const float side : {0.f, -.3f, .3f}) {
        const Vec3 d{std::cos(spot.yaw + side), std::sin(spot.yaw + side), 0}, eyes = out + up;
        const RayHit wall = world.raycast(eyes, eyes + d * kSees);
        const float reach = wall.found ? kSees * wall.t - 20 : kSees;
        if (reach < 200) continue;
        for (const float part : {.5f, 1.f}) {
            const Vec3 p = eyes + d * (reach * part);
            if (side == 0) watched.push_back(p);
            if (world.raycast(spot.pos + low, p).found) hidden.push_back(p);
        }
    }
    if (watched.empty() || hidden.empty()) return spot;  // nothing hides it: there is no corner to take

    const Vec3 d = spot.pos - out;
    const float across = d.x * right.x + d.y * right.y;
    const RayHit cover = world.raycast(spot.pos + chest, spot.pos + chest + ahead * kAway);
    const float back = cover.found ? std::min(kMostBack, kAway * (1 - cover.t)) : 0;
    std::vector<float> steps;  // to the side, from where it comes out to where it hides
    if (std::fabs(across) >= kLeastStep) steps.push_back(across);
    for (const float far : {130.f, 190.f, 250.f, 310.f})
        for (const float side : {across < 0 ? -1.f : 1.f, across < 0 ? 1.f : -1.f})
            if (far > std::fabs(across) || side * across < 0) steps.push_back(side * far);

    for (float pulls = back; pulls > -kEach; pulls -= kEach)
        for (const float step : steps)
            // from farther back it has to come out a little more to see the same
            for (const float more : {0.f, 50.f, 100.f}) {
                const Vec3 line = out - ahead * std::max(0.f, pulls);
                const auto hides = onFloor(world, line + right * step), shows = onFloor(world, line - right * std::copysign(more, step));
                if (!hides || !shows || flat(*hides, spot.pos) > kFar) continue;
                if (std::any_of(watched.begin(), watched.end(), [&](const Vec3& p) { return world.raycast(*shows + up, p).found; })) continue;
                if (std::any_of(hidden.begin(), hidden.end(), [&](const Vec3& p) { return !world.raycast(*hides + low, p).found; })) continue;
                if (!walksStraight(world, *hides, *shows) || world.raycast(spot.pos + chest, *hides + chest, true).found) continue;
                DrillSpot s = spot;
                s.pos = *hides;
                s.opens = *shows;
                return s;
            }
    return spot;
}
