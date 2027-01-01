// How the bots come around a corner: wide of it, and with A and D instead of W.
#include "game/drills/attack_drill.h"
#include "game/maps/ways.h"
#include <cmath>
#include <cstdio>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-58s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// From who would be in the open to the edge of the wall, and how sideways it walks: 0 is all W (or S), 1 is all A or D.
struct Peek {
    float gap = 1e9f, side = 0, forward = 0;
    void step(const Command& c, float away) {
        gap = std::min(gap, away);
        side += std::fabs(c.side);
        forward += std::fabs(c.forward);
    }
    float sideways() const { return side / std::max(.001f, side + forward); }
};

int main() {
    constexpr float kPi = 3.1415927f;
    // a corridor that goes north and turns east, around the block at the south-east
    World m;
    m.add({{-3000, -3000, -50}, {3000, 3000, 0}});
    m.add({{0, -2500, 0}, {2500, 0, 400}});
    m.add({{-650, -2500, 0}, {-600, 2000, 400}});
    m.add({{-600, 600, 0}, {2500, 650, 400}});
    m.prepare();
    const Vec3 edge{0, 0, 0}, from{-60, -1500, 1};
    const std::vector<Vec3> tight{{-60, 60, 1}, {1500, 60, 1}};

    const std::vector<Vec3> wide = swingWide(m, from, tight);
    std::printf("     the corner, from %.0f cm of the edge to %.0f\n", flat(tight[0], edge), flat(wide[0], edge));
    verifies("a blind corner is taken wide", flat(wide[0], edge), 200, 260);
    verifies("   and the path still ends in the same place", flat(wide[1], tight[1]), 0, .1f);
    verifies("   it can be walked", float(walksStraight(m, from, wide[0]) && walksStraight(m, wide[0], wide[1])), 1, 1);
    verifies("with nothing to hide it, nothing changes", flat(swingWide(m, {1000, 300, 1}, {{1500, 200, 1}, {2000, 300, 1}})[0], {1500, 200, 1}), 0, .1f);

    // along it: runs ahead while far, and crosses in front of the corridor sideways
    {
        SpikeRun run;
        run.begin(m, {from, tight[0], tight[1]}, 0);
        Bot b;
        b.j.pos = from;
        b.yaw = kPi / 2;
        const MovementSettings mov;
        Peek peek;
        float early = 9, last = 0;
        for (int i = 0; i < 128 * 9 && !run.there(); i++) {
            b.yaw += std::remainder(run.faces(b.j.pos) - b.yaw, 2 * kPi) * (1 - std::exp(-kStep * 14));
            const Command c = run.move(b, kStep);
            if (b.j.pos.y < -900) early = std::min(early, c.forward);
            if (b.j.pos.y > -60 && b.j.pos.x < 0 && b.j.pos.y < 60) peek.step(c, flat(b.j.pos, edge));
            stepMovement(b.j, c, mov, m, kStep);
            last = b.j.pos.x;
        }
        verifies("far from the corner it just runs", early, .95f, 1);
        verifies("around it, A and D and not W", peek.sideways(), .8f, 1);
        verifies("   away from the edge", peek.gap, 150, 400);
        verifies("   and it gets there", last, 1400, 1600);
    }

    // a place to hide marked against the corner, that came out ahead
    {
        DrillSpot s;
        s.pos = {60, 60, 1};
        s.opens = Vec3{-60, 60, 1};
        s.yaw = -kPi / 2;  // down the corridor
        const DrillSpot w = peekWide(m, s);
        std::printf("     from %.0f %.0f to %.0f %.0f\n", w.pos.x, w.pos.y, w.opens->x, w.opens->y);
        verifies("comes out farther from the corner", flat(*w.opens, edge), 190, 420);
        verifies("   straight to the side of where it looks", std::fabs(w.opens->y - w.pos.y), 0, 1);
        verifies("   seeing what it was told to", float(!m.raycast(*w.opens + Vec3{0, 0, 165}, {-60, -2000, 165}).found), 1, 1);
        verifies("   and hidden until then", float(m.raycast(w.pos + Vec3{0, 0, 165}, {-60, -2000, 165}).found), 1, 1);

        // marked to come out running ahead
        DrillSpot ahead = s;
        ahead.pos = {200, 300, 1};
        ahead.opens = Vec3{-100, 50, 1};
        const DrillSpot a = peekWide(m, ahead);
        const Vec3 d = *a.opens - a.pos;
        verifies("one marked to come out ahead does it sideways", std::fabs(d.x) / std::max(1.f, flat(*a.opens, a.pos)), .99f, 1);

        DrillSpot jump = s;
        jump.way = OpenWay::Jump;
        verifies("a jump lands where it was marked to", flat(*peekWide(m, jump).opens, *s.opens), 0, .1f);

        // walks it, as in a round
        Opener o;
        o.go(Opener::Opening);
        Bot b;
        b.j.pos = w.pos;
        b.j.onGround = true;
        b.yaw = w.yaw;
        Peek peek;
        for (int i = 0; i < 128 * 3 && o.state == Opener::Opening; i++) {
            const Command c = o.move(w, b, kStep);
            peek.step(c, flat(b.j.pos, edge));
            stepMovement(b.j, c, {}, m, kStep);
        }
        verifies("comes out with A or D", peek.sideways(), .95f, 1);
        verifies("   until where it opens", flat(b.j.pos, *w.opens), 0, 45);
    }
    std::printf(failures ? "%d failures\n" : "all good\n", failures);
    return failures != 0;
}
