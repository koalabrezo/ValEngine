// The arena: where its bots appear and go.
#include "game/modes/arena.h"
#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static void arena() {
    World w;
    w.add(Box{{-3000, -3000, -50}, {3000, 3000, 0}});
    w.add(Box{{1400, -200, 0}, {1600, 200, 300}});
    w.prepare();
    Arena a(w);
    a.reset(7);
    Bots b;
    b.init({}, {});
    b.agents = {-1};
    b.pilot = &a;
    b.rules.living = 6;
    b.rules.shootBack = false;
    b.rules.corpse = b.rules.respawn = .2f;
    b.reset(7);
    Player p;
    MovementSettings s;
    bool near = false, inside = false;
    std::vector<char> alive(6);
    for (int k = 0; k < 128 * 60; k++) {
        b.step(w, p, s);
        for (size_t i = 0; i < b.list.size(); i++) {
            const Bot& q = b.list[i];
            const float d = std::hypot(q.j.pos.x, q.j.pos.y);
            near |= q.alive && !alive[i] && (d < Arena::kNearest - 20 || d > a.farthest + 20);
            inside |= q.alive && w.deeper(q.j.pos, 40, q.j.height).background > 3;
            alive[i] = q.alive;
        }
    }
    check(!near, "the bots appear between the nearest and the farthest place");
    check(!inside, "and never go into what is in the way");
    check(a.reached > 10 && a.streak == 0, "nobody shoots them: they get to the center");
    a.died(0);
    a.died(1);
    check(a.streak == 2 && a.best == 2, "the kills make a streak");
    a.playerDied();
    check(a.streak == 0 && a.best == 2, "which ends when the player dies");
}

int main() {
    arena();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
