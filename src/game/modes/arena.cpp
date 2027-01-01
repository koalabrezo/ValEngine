#include "game/modes/arena.h"
#include <algorithm>
#include <cmath>

void Arena::reset(unsigned seed) {
    rng_.seed(seed);
    runners_.clear();
    reached = streak = best = 0;
}

std::optional<Vec3> Arena::appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) {
    if (runners_.size() <= which) runners_.resize(which + 1);
    for (int n = 0; n < 12; n++) {
        const float turn = chance() * 6.2831853f, away = kNearest + (std::max(farthest, kNearest + 100) - kNearest) * chance();
        const Vec3 p{std::cos(turn) * away, std::sin(turn) * away, 1};
        const auto near = [&](const Vec3& o, float most) { return std::hypot(o.x - p.x, o.y - p.y) < most; };
        if (near(eye, 700) || world_->deeper(p, 60, 196).background > 2) continue;
        if (std::any_of(list.begin(), list.end(), [&](const Bot& o) { return o.exists && near(o.j.pos, 250); })) continue;
        Runner& r = runners_[which] = {};
        r.home = away;
        r.was = p;
        return p;
    }
    return {};
}

void Arena::decide(Runner& r, float away) {
    const float luck = chance(), way = chance() < .5f ? -1.f : 1.f;
    // away from the center only when it is not there that it goes
    const float in = comes ? 1.f : away > r.home + 250 ? 1.f : away < r.home - 250 ? -1.f : chance() < .5f ? 1.f : -1.f;
    r.crouches = r.walks = r.jumps = false;
    r.side = way;
    r.ahead = 0;
    r.lasts = .3f + .8f * chance();
    if (luck < .38f) r.jumps = tricks && chance() < .22f;
    else if (luck < .68f) {
        r.ahead = in;
        r.jumps = tricks && chance() < .2f;
    } else if (luck < .82f) {
        r.side = .25f * way;
        r.ahead = in;
        r.lasts += .4f;
        r.jumps = tricks && chance() < .15f;
    } else if (luck < .94f) {
        // stops, as whoever is going to shoot
        r.crouches = tricks && chance() < .6f;
        r.side = r.crouches && chance() < .4f ? way : 0;
        r.lasts = .35f + .5f * chance();
    } else r.walks = true;
}

Command Arena::drive(size_t which, const Bot& b, float dt) {
    Command c;
    c.yaw = b.yaw;
    if (which >= runners_.size()) return c;
    Runner& r = runners_[which];
    const Vec3& p = b.j.pos;
    const float away = std::max(1.f, std::hypot(p.x, p.y));
    if ((r.lasts -= dt) <= 0) decide(r, away);
    const Vec3 in{-p.x / away, -p.y / away, 0}, across{-in.y, in.x, 0};
    Vec3 way = in * r.ahead + across * r.side;
    const float size = std::hypot(way.x, way.y);
    if (size > .01f) way = way * (1 / std::max(1.f, size));
    if (size > .01f && (step_ + which) % 8 == 0) {
        // over what is low, around what is high
        const Vec3 ahead = way * (130 / std::hypot(way.x, way.y));
        const auto blocked = [&](float up) { return world_->raycast(p + Vec3{0, 0, up}, p + ahead + Vec3{0, 0, up}, true).found; };
        if (b.j.onGround && blocked(55)) {
            if (tricks && !blocked(125) && !blocked(230)) c.jump = true;
            else {
                const bool straight = std::fabs(r.side) < .5f;
                r.side = straight ? (chance() < .5f ? -1.f : 1.f) : -r.side;
                r.ahead = straight ? 0 : r.ahead;
                r.lasts = .5f + .5f * chance();
            }
        }
    }
    if ((r.checks += dt) > .5f) {
        // held by something that it did not see
        if (size > .5f && !r.crouches && std::hypot(p.x - r.was.x, p.y - r.was.y) < 30) r.lasts = 0;
        r.checks = 0;
        r.was = p;
    }
    if (b.shooting) return c;  // stands still to shoot
    c.crouch = r.crouches;
    c.walk = r.walks;
    c.jump |= std::exchange(r.jumps, false);
    const float s = std::sin(c.yaw), k = std::cos(c.yaw);
    c.forward = way.x * k + way.y * s;
    c.side = way.y * k - way.x * s;
    return c;
}

bool Arena::arrived(size_t, const Bot& b) {
    if (!comes || std::hypot(b.j.pos.x, b.j.pos.y) > kCenter) return false;
    reached++;
    streak = 0;
    return true;
}
