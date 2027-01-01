// Ropes: what is one, climbing it until the floor above, coming down, letting go.
#include "game/player/ropes.h"
#include "game/settings/keys.h"
#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static std::vector<Vec3> corners(const Vec3& a, const Vec3& b) {
    std::vector<Vec3> r;
    for (int k = 0; k <= 20; k++)
        for (const float s : {-5.f, 5.f}) {
            const Vec3 p = a + (b - a) * (float(k) / 20);
            r.push_back({p.x + s, p.y - s, p.z});
        }
    return r;
}

static void ropes() {
    // a ledge at 600, and the rope in front of it, which ends below
    World w;
    w.add(Box{{-1000, -1000, -50}, {1000, 1000, 0}});
    w.add(Box{{40, -1000, 0}, {1000, 1000, 600}});
    w.prepare();
    const std::vector<Rope> all{ropeThrough(corners({0, 0, 100}, {0, 0, 580}))};
    check(all[0].upright && std::fabs(all[0].length() - 480) < 2, "a rope goes from one end of its drawing to the other");
    check(ropeThrough(corners({0, 0, 0}, {0, 0, 90})).path.empty(), "what is short is not a rope");

    MovementSettings s;
    Command c;
    Player p;
    p.pos = {-100, 0, 1};
    for (int k = 0; k < 64; k++) stepMovement(p, c, s, w);
    check(RopeRide::atHand(all, p, w) == 0, "it is within reach on the ground");
    Player away = p;
    away.pos.x = -400;
    check(RopeRide::atHand(all, away, w) < 0, "and not from afar");

    RopeRide r;
    r.grab(all, 0, p, w);
    c.forward = 1;
    for (int k = 0; k < 128 * 3; k++) r.step(all, p, c, .5f, s, w);
    check(r.holds() && p.pos.z > 600, "it takes the feet over the floor above");
    Player down = p;
    RopeRide back = r;
    bool held = true;
    for (int k = 0; k < 128 * 3 && held; k++) held = back.step(all, down, c, -1.2f, s, w);
    check(!held && down.pos.z < 20, "looking down it goes down, and ends on the ground");
    c.jump = true;
    r.step(all, p, c, 0, s, w);
    c.jump = false;
    for (int k = 0; k < 128; k++) stepMovement(p, c, s, w);
    check(!r.holds() && p.onGround && std::fabs(p.pos.z - 600) < 3, "jumping leaves it on that floor");
}

static void keys() {
    Keys k;
    const auto has = [&](int action, int key) { return k.t[size_t(action)][0] == key || k.t[size_t(action)][1] == key; };
    k.bind(ActSpike, 0, 'E');
    k.bind(ActUse, 0, 'E');
    check(has(ActUse, 'E') && has(ActSpike, 'E'), "the same key uses objects and defuses");
    k.bind(ActJump, 0, 'E');
    check(!has(ActUse, 'E') && !has(ActSpike, 'E'), "any other action takes it from both");
}

int main() {
    ropes();
    keys();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
