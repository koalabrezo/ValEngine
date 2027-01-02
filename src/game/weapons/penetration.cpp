#include "game/weapons/penetration.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kEnergy = 100;  // of every bullet: the curve of the game ends there
    constexpr float kTogether = 1;  // solids closer than this are one wall
    // A sheet has no thickness in the model. Our choice: over a solid it is just its covering; alone, glass, leaves and the like
    // let the bullet through, and any other is the face of something thick.
    constexpr float kCovers = 5, kThin = .25f, kFloor = .7f;

    float leftAfter(const WallRules& rules, float spent) {
        const auto& c = rules.left;
        if (spent <= c.front().first) return c.front().second;
        for (size_t i = 1; i < c.size(); i++)
            if (spent < c[i].first)
                return c[i - 1].second + (c[i].second - c[i - 1].second) * (spent - c[i - 1].first) / (c[i].first - c[i - 1].first);
        return c.back().second;
    }
}

float BulletPath::left(float dist) const {
    float k = 1;
    for (const auto& [from, part] : after)
        if (dist >= from) k = part;
    return k;
}

static BulletPath cross(const World& world, const Vec3& from, const Vec3& dir, float range, const WallRules& rules, const BulletForce& force) {
    BulletPath r;
    r.until = range;
    const std::vector<Stretch> solids = world.through(from, from + dir * range);
    const auto resists = [&](const Stretch& s) {
        return size_t(s.surface) < rules.resists.size() ? rules.resists[size_t(s.surface)] : 1.f;
    };
    const auto endless = [&](size_t i) {
        const Stretch& s = solids[i];
        if (!s.sheet || resists(s) <= 0) return false;
        for (size_t k = i; k-- > 0;)
            if (!solids[k].sheet && (solids[k].out - s.in) * range > -kCovers) return false;
        for (size_t k = i + 1; k < solids.size() && (solids[k].in - s.in) * range < kCovers; k++)
            if (!solids[k].sheet) return false;
        return resists(s) > kThin || std::fabs(s.nIn.z) > kFloor;
    };
    float spent = 0;
    for (size_t i = 0; i < solids.size();) {
        const Stretch& face = solids[i];
        const bool isFirst = r.touches.empty();
        const float in = face.in * range;
        // the wall: every solid that touches the previous one
        float out = face.out * range;
        const Stretch* last = &face;
        size_t end = i + 1;
        for (; end < solids.size() && solids[end].in * range <= out + kTogether; end++)
            if (solids[end].out * range >= out) {
                out = solids[end].out * range;
                last = &solids[end];
            }
        // inside it, where two solids share the place the hardest one counts
        std::vector<float> cuts;
        for (size_t k = i; k < end; k++) {
            cuts.push_back(solids[k].in * range);
            cuts.push_back(solids[k].out * range);
        }
        std::sort(cuts.begin(), cuts.end());
        bool stops = false;
        for (size_t k = i; k < end; k++) stops |= endless(k);
        for (size_t k = 0; k + 1 < cuts.size() && !stops; k++) {
            const float a = cuts[k], b = cuts[k + 1], middle = (a + b) / 2;
            float hard = 0;
            for (size_t s = i; s < end; s++)
                if (solids[s].in * range <= middle && solids[s].out * range >= middle) hard = std::max(hard, resists(solids[s]));
            spent += (b - a) * hard / std::max(force.range, .01f);
            stops = spent >= kEnergy;
        }
        const auto kind = isFirst ? stops ? Touch::FirstStops : Touch::First : stops ? Touch::NextStops : Touch::Next;
        // a sheet seen from behind also shows the mark on the side of the bullet
        r.touches.push_back({kind, in, dot(face.nIn, dir) > 0 ? face.nIn * -1 : face.nIn, face.surface, face.part});
        if (stops) {
            r.until = in;
            return r;
        }
        if (out - in > kTogether) r.touches.push_back({Touch::Exit, out, last->nOut, last->surface, last->part});
        r.after.push_back({in, std::clamp(leftAfter(rules, spent) * force.strength, 0.f, 1.f)});
        i = end;
    }
    return r;
}

BulletPath crossWalls(const World& world, const Vec3& from, const Vec3& dir, float range, const WallRules& rules, const BulletForce& force) {
    const auto shield=world.shieldHit(from,from+dir*range);
    if(shield.found){float at=shield.t*range;auto path=crossWalls(world,from,dir,std::max(.001f,at-.01f),rules,force);if(path.until>=at-.02f){path.until=at;path.touches.push_back({path.touches.empty()?Touch::FirstStops:Touch::NextStops,at,shield.n,shield.surface,shield.part});}return path;}
    const RayHit first = world.raycast(from, from + dir * range);
    BulletPath r;
    r.until = range;
    if (!first.found) return r;
    const float at = first.t * range;
    if (rules.left.empty() || rules.resists.empty()) {
        r.until = at;
        r.touches.push_back({Touch::FirstStops, at, first.n, first.surface, first.part});
        return r;
    }
    // Almost every bullet stops in the first wall, and to know it a short look is enough: nothing that spends energy is so thick.
    constexpr float kThickest = 1000;
    if (at + kThickest < range) {
        r = cross(world, from, dir, at + kThickest, rules, force);
        if (!r.touches.empty() && r.touches[0].kind == Touch::FirstStops) return r;
    }
    return cross(world, from, dir, range, rules, force);
}
