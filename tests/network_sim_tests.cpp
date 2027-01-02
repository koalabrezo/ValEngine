#include "game/modes/network_sim.h"
#include "game/settings/settings.h"
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace {
    int failures = 0;

    void check(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }

    void near(float actual, float expected, float eps, const char* what) {
        if (!std::isfinite(actual) || std::fabs(actual - expected) > eps) {
            std::printf("FAIL %s: got %.4f, expected %.4f\n", what, actual, expected);
            failures++;
        }
    }

    BotSkeleton simpleSkeleton() {
        BotSkeleton e;
        e.names = {"Root"};
        e.parents = {-1};
        e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
        const Bone o{{}, {}, {1, 1, 1}};
        for (auto& body : e.base) body = {o};
        e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
        return e;
    }
}

int main() {
    // 1. PlayerHistory rewinds by RTT/2 with linear interpolation
    PlayerHistory history;
    Player p;
    for (int i = 0; i <= 20; i++) {
        p.pos = {float(i) * 10.f, 0, 0};
        p.eye = 175.f;
        history.record(p, i * 0.01);  // 0.00 .. 0.20s (10 units per 10ms)
    }
    const Player zero = history.rewind(0.20, 0.0, p);
    near(zero.pos.x, 200.f, 1e-4f, "0ms RTT returns current position");

    // 40ms RTT -> rewind by 20ms -> at t = 0.18 -> x = 180
    const Player rewound40 = history.rewind(0.20, 0.040, p);
    near(rewound40.pos.x, 180.f, 1e-3f, "40ms RTT rewinds player by 20ms");

    // 15ms RTT -> rewind by 7.5ms -> at t = 0.1925 -> x = 192.5
    const Player rewound15 = history.rewind(0.20, 0.015, p);
    near(rewound15.pos.x, 192.5f, 1e-3f, "15ms RTT interpolates player 7.5ms ago");

    history.clear();
    check(history.size() == 0, "clear empties history");

    // 2. PendingShotQueue delivers shots only at deliverAt = t + RTT
    PendingShotQueue q;
    q.push({1.015, "Vandal", false, {}});
    q.push({1.040, "Vandal", false, {}});
    check(q.takeReady(1.010).empty(), "no shot delivered before RTT elapses");
    const auto first = q.takeReady(1.015);
    check(first.size() == 1 && q.size() == 1, "first shot delivered at 15ms");
    const auto second = q.takeReady(1.050);
    check(second.size() == 1 && q.empty(), "second shot delivered at 40ms");

    // 3. Deferred Bots::checkShot + Bots::applyShot prevents double-kill during RTT window
    World world;
    world.add({{-1000, -1000, -50}, {1000, 1000, 0}});
    world.prepare();
    Bots bots;
    bots.init(simpleSkeleton(), {{500, 0, 0}});
    bots.fixedSpots = {{500, 0, 0}};
    bots.rules.living = 1;
    bots.rules.mode = StandStill;
    bots.rules.shootBack = false;
    bots.rules.armor = true;
    Player shooter;
    shooter.pos = {0, 0, 0};
    shooter.eye = 175.f;
    MovementSettings mov;
    bots.reset(1);
    for (int i = 0; i < 40; i++) bots.step(world, shooter, mov);
    check(!bots.list.empty() && bots.list[0].alive, "bot spawned");

    const Vec3 eye = shooter.pos + Vec3{0, 0, shooter.eye};
    const Vec3 targetHead = bots.list[0].j.pos + Vec3{0, 0, 165.f};
    Vec3 dir = targetHead - eye;
    dir = dir * (1.f / std::sqrt(dot(dir, dir)));

    // Two fatal headshots fired while bot is still visually alive during RTT window
    Tag t1 = Tag::Bullet, t2 = Tag::Bullet;
    const Hit p1 = bots.checkShot(eye, dir, 5000.f, {}, 1.f, nullptr, false, &t1);
    const Hit p2 = bots.checkShot(eye, dir, 5000.f, {}, 1.f, nullptr, false, &t2);
    check(p1.found && p1.region == Head && bots.list[0].alive, "checkShot detects headshot without killing yet");
    check(p2.found && bots.list[0].alive, "second shot during RTT window also sees standing bot");

    const Hit a1 = bots.applyShot(p1, dir, t1);
    check(a1.found && a1.killed && !bots.list[0].alive, "first confirmed shot kills bot at t + RTT");
    const Hit a2 = bots.applyShot(p2, dir, t2);
    check(!a2.found && !a2.killed, "second shot arriving after death is cleanly ignored (no double kill)");

    // 4. Settings persistence
    const std::filesystem::path ini = L"network_sim_tests.ini";
    Settings s;
    near(s.simulatedPing, 0.f, 1e-4f, "simulatedPing defaults to 0");
    s.simulatedPing = 15.f;
    check(saveSettings(s, ini), "save simulated_ping");
    Settings loaded;
    check(loadSettings(loaded, ini), "load simulated_ping");
    near(loaded.simulatedPing, 15.f, 1e-4f, "simulated_ping persists at 15ms");
    std::error_code ec;
    std::filesystem::remove(ini, ec);

    std::printf("%d failures\n", failures);
    return failures != 0;
}
