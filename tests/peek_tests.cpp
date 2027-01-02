// How the bots come out of a corner: a corridor that turns, and each way of doing it, many times.
#include "game/drills/peek.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

static int failures = 0;
static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-66s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

struct Went {
    bool began = false, passed = false;
    Peek::Style style = Peek::Runs;
    float took = 0, wide = 0, first = 0, aim = 0, crouched = 0;  // seconds; cm from the corner; first: seconds shown before it came out for good
    int shows = 0;  // times it came into sight
    bool jumped = false;
};

// From the south, along x, and then to the east. The inner corner is at 0, 0, and somebody waits down the other side.
static Went go(const World& world, unsigned seed, float skill, std::optional<Vec3> knows, BotGun gun) {
    const std::vector<Vec3> path{{-900, -90, 0}, {90, -90, 0}, {90, 1500, 0}};
    const Vec3 enemy{100, 1400, 165};
    std::mt19937 rng(seed);
    Bot b;
    b.gun = gun;
    b.skill = skill;
    b.j.pos = {-250, -90, 1};
    b.j.vel = {500, 0, 0};
    b.j.onGround = true;
    Peek peek;
    Went w;
    if (!peek.begin(b, world, path, 1, knows, rng)) return w;
    w.began = true;
    w.style = peek.style();
    MovementSettings mov;
    bool seen = false;
    float shown = 0;
    for (; w.took < 6 && peek.on(); w.took += kStep) {
        b.yaw = peek.yaw(b.j.pos);
        b.seesPlayer = world.sees(b.j.pos + Vec3{0, 0, 165}, enemy);
        if (b.seesPlayer && !seen) {
            w.shows++;
            if (w.shows == 1) w.aim = std::fabs(std::remainder(b.yaw - std::atan2(enemy.y - b.j.pos.y, enemy.x - b.j.pos.x), 6.2831853f)) * 57.3f;
        }
        if (seen && !b.seesPlayer && w.shows == 1) w.first = shown;
        seen = b.seesPlayer;
        if (seen && w.shows == 1) shown += kStep;
        const Command c = peek.move(b, kStep);
        w.jumped |= c.jump;
        stepMovement(b.j, c, mov, world, kStep);
    }
    w.passed = peek.takePassed();
    w.wide = std::hypot(b.j.pos.x, b.j.pos.y);
    return w;
}

int main() {
    World world;
    world.add({{-1200, -700, -50}, {900, 2000, 0}});
    world.add({{-1200, 0, 0}, {0, 2000, 400}});  // the inner corner
    world.prepare();
    const Vec3 somebody{100, 1400, 0};

    constexpr const char* kNames[]{"runs", "tight", "wide", "crouch", "pie", "jiggle", "jump"};
    struct Sum { int n = 0, passed = 0, jumped = 0, back = 0; float took = 0, wide = 0, first = 0, aim = 0, longest = 0; } sums[Peek::kStyles];
    for (unsigned seed = 1; seed <= 1500; seed++) {
        const Went w = go(world, seed, 1, seed % 2 ? std::optional(somebody) : std::nullopt, BotGun::Vandal);
        if (!w.began) continue;
        Sum& s = sums[w.style];
        s.n++, s.passed += w.passed, s.jumped += w.jumped, s.back += w.shows > 1;
        s.took += w.took, s.wide += w.wide, s.first += w.first, s.aim += w.aim, s.longest = std::max(s.longest, w.took);
    }
    for (int k = 1; k < Peek::kStyles; k++) {
        const Sum& s = sums[k];
        const float n = float(std::max(1, s.n));
        std::printf("== %s: %d, %.2f s (most %.2f), %.0f cm from the corner, first shown %.3f s, aim %.1f degrees off, back %d ==\n", kNames[k], s.n, s.took / n, s.longest, s.wide / n,
            s.first / n, s.aim / n, s.back);
        verifies("   some of each", float(s.n), 20, 1500);
        verifies("   all of them get around the corner", float(s.n - s.passed), 0, 0);
        verifies("   with the aim already there, in degrees", s.aim / n, 0, 6);
    }
    const auto mean = [&](Peek::Style k, float Sum::*what) { return sums[k].*what / float(std::max(1, sums[k].n)); };
    verifies("wide is farther from the corner than tight, in cm", mean(Peek::Wide, &Sum::wide) - mean(Peek::Tight, &Sum::wide), 60, 400);
    verifies("a slice after the other takes longer, in seconds", mean(Peek::Pie, &Sum::took) - mean(Peek::Tight, &Sum::took), .3f, 3);
    verifies("a shoulder is shown for a moment, in seconds", mean(Peek::Jiggle, &Sum::first), .04f, .35f);
    verifies("   and always goes back first", float(sums[Peek::Jiggle].n - sums[Peek::Jiggle].back), 0, 0);
    verifies("a jump shows it for a moment too, in seconds", mean(Peek::Jump, &Sum::first), .1f, .8f);
    verifies("   and always goes back first", float(sums[Peek::Jump].n - sums[Peek::Jump].back), 0, 0);
    verifies("only the jump jumps", float(sums[Peek::Jump].jumped - sums[Peek::Jump].n + sums[Peek::Tight].jumped + sums[Peek::Jiggle].jumped), 0, 0);

    // in a fight, back to where who it fights does not see it; from too far past the corner it does not try
    {
        std::mt19937 rng(5);
        MovementSettings mov;
        const Vec3 enemy{100, 1400, 0};
        int hid = 0, tried = 0, late = 0;
        for (int k = 0; k < 60; k++) {
            Bot b;
            b.skill = 1;
            b.j.pos = {-250, -90, 1};
            b.j.onGround = true;
            Peek peek;
            const std::vector<Vec3> path{{-900, -90, 0}, {90, -90, 0}, {90, 1500, 0}};
            if (!peek.begin(b, world, path, 1, enemy, rng)) continue;
            peek.settle();
            b.guess = enemy;
            b.seesPlayer = true;
            b.j.pos = {90, k % 2 ? 250.f : -60.f, 1};
            if (!peek.fallBack(b, world)) { late += k % 2; continue; }
            tried++;
            for (float t = 0; t < 1.2f && peek.hides(); t += kStep) stepMovement(b.j, peek.move(b, kStep), mov, world, kStep);
            hid += !world.sees(b.j.pos + Vec3{0, 0, 165}, enemy + Vec3{0, 0, 165});
        }
        verifies("falls back behind the corner", float(tried), 25, 30);
        verifies("   always out of sight", float(tried - hid), 0, 0);
        verifies("   and not from far past it", float(late), 25, 30);
    }

    std::printf("== by rank ==\n");
    for (const bool knows : {false, true})
        for (const bool sniper : {false, true})
            for (const float skill : {0.f, .5f, 1.f}) {
                int sum = 0;
                for (int k = 0; k < Peek::kStyles; k++) sum += Peek::shareOf(Peek::Style(k), skill, knows, sniper);
                verifies("the shares are everything", float(sum), 996, 1004);
            }
    const auto comesOut = [&](float skill) {
        int n = 0;
        for (unsigned seed = 1; seed <= 400; seed++) n += go(world, seed, skill, somebody, BotGun::Vandal).began;
        return float(n) / 400;
    };
    verifies("Radiant never runs around a corner with somebody there", comesOut(1), 1, 1);
    verifies("   and Iron most of the time does", comesOut(0), .2f, .4f);
    int crouch = 0;
    for (unsigned seed = 1; seed <= 400; seed++)
        if (const Went w = go(world, seed, 1, somebody, BotGun::Operator); w.began) crouch += w.style == Peek::Crouch || w.style == Peek::Wide;
    verifies("with an Operator it does not swing wide", float(crouch), 0, 0);
    std::printf("\n%d failures\n", failures);
    return failures;
}
