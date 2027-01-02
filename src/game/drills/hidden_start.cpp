#include "game/drills/hidden_start.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace {
    constexpr float kClosest = 500;  // cm from the player: no closer than this, unless its way already starts there

    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

    // The floor next to that height, where a body fits.
    std::optional<Vec3> standing(const World& world, Vec3 p) {
        const RayHit floor = world.raycast(p + Vec3{0, 0, 120}, p - Vec3{0, 0, 180}, true);
        if (!floor.found || floor.t <= 0) return {};
        p.z += 120 - 300 * floor.t + 3;
        if (world.deeper(p + Vec3{0, 0, 46}, 42, 150).background > 1) return {};
        return p;
    }

    // From one to the other in a straight line: floor all along, without big steps, and nothing in between.
    bool straight(const World& world, const Vec3& a, const Vec3& b) {
        constexpr float kEach = 40, kClimbs = 45;
        for (const float up : {60.f, 140.f})
            if (world.raycast(a + Vec3{0, 0, up}, b + Vec3{0, 0, up}, true).found) return false;
        const int pieces = int(flat(a, b) / kEach) + 1;
        float z = a.z;
        for (int k = 1; k < pieces; k++) {
            const auto p = standing(world, a + (b - a) * (float(k) / float(pieces)));
            if (!p || std::fabs(p->z - z) > kClimbs) return false;
            z = p->z;
        }
        return std::fabs(b.z - z) <= kClimbs;
    }

    // Further along the way, up to so many cm.
    bool along(const World& world, const Vec3& eye, float until, std::vector<FightStep>& way) {
        constexpr float kEach = 50, kLeft = 200;  // it still has to come out walking
        float all = 0, done = 0;
        for (size_t i = 1; i < way.size(); i++) all += flat(way[i - 1].at, way[i].at);
        for (size_t i = 1; i < way.size(); i++) {
            const Vec3 a = way[i - 1].at, d = way[i].at - a;
            const float length = flat(way[i - 1].at, way[i].at);
            for (float s = kEach; s < length; s += kEach) {
                if (done + s > std::min(until, all - kLeft)) return false;
                const auto p = standing(world, a + d * (s / length));
                if (!p || flat(*p, eye) < kClosest || showsBody(world, *p, eye)) continue;
                way.erase(way.begin(), way.begin() + std::ptrdiff_t(i));
                way.insert(way.begin(), {*p, 0});
                return true;
            }
            done += length;
        }
        return false;
    }
}

bool showsBody(const World& world, const Vec3& feet, const Vec3& eye) {
    constexpr float kWide = 45;
    const Vec3 d = feet - eye;
    const float away = std::hypot(d.x, d.y);
    if (away < 1) return true;
    const Vec3 side{-d.y / away * kWide, d.x / away * kWide, 0};
    for (const Vec3& p : {Vec3{0, 0, 185}, Vec3{0, 0, 110}, side + Vec3{0, 0, 140}, side * -1 + Vec3{0, 0, 140}, Vec3{0, 0, 15}})
        if (!world.raycast(eye, feet + p).found) return true;
    return false;
}

HiddenStart::Result HiddenStart::look(const World& world, const Vec3& eye, std::vector<FightStep>& way) {
    constexpr size_t kRings = 10, kSides = 12, kEachTime = 40;
    constexpr float kRing = 100, kShort = 800;
    if (!next_ && along(world, eye, kShort, way)) return Result::Found;
    const Vec3 from = way[0].at;
    // around the start, the closest ones first
    for (size_t k = 0; k < kEachTime && next_ < kRings * kSides; k++) {
        const size_t i = next_++;
        const float far = kRing * float(i / kSides + 1), angle = (float(i % kSides) + float(i / kSides % 2) * .5f) * 6.2831853f / float(kSides);
        const auto p = standing(world, from + Vec3{std::cos(angle) * far, std::sin(angle) * far, 0});
        if (!p || flat(*p, eye) < std::min(kClosest, flat(from, eye)) || showsBody(world, *p, eye)) continue;
        if (!straight(world, *p, from)) continue;
        way.insert(way.begin(), {*p, 0});
        return Result::Found;
    }
    if (next_ < kRings * kSides) return Result::Looking;
    return along(world, eye, 1e9f, way) ? Result::Found : Result::None;
}
