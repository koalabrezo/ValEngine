#include "game/drills/attack_drill.h"
#include "game/modes/ranks.h"
#include <cmath>
#include <cstdio>
#include <map>
static int failures = 0;
static float away(const Vec3& v) { return std::sqrt(dot(v, v)); }

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-58s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static BotSkeleton skeleton() {
    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
    return e;
}

// A floor, a wall with nothing past its ends, a low box and a tall one.
static void build(World& m) {
    m.add({{-4000, -4000, -50}, {4000, 4000, 0}});
    m.add({{1000, 0, 0}, {1050, 800, 400}});
    m.add({{500, -1040, 0}, {560, -960, 60}});
    m.add({{500, -2100, 0}, {560, -1500, 400}});
    m.prepare();
}

// The floor is the same for every match of these tests.
static std::shared_ptr<const Ways> waysOf(const DrillPlan& p, const World& world) {
    static const auto ways = waysFor(p, world, {});
    return ways;
}

struct Match {
    DefenseDrill drill;
    Bots bots;
    Player player;
    const World& m;
    MovementSettings mov;
    BotRules rules;
    Match(const DrillPlan& p, const World& world, unsigned seed, std::shared_ptr<const Ways> ways = {}) : drill(p, world, ways ? ways : waysOf(p, world)), m(world) {
        bots.pilot = &drill;
        bots.init(skeleton(), {});
        rules = DefenseDrill::place(p).bots;
        applyRank(rules, kGold);
        bots.reset(seed);
        drill.reset(seed);
        player.pos = p.start;
        player.onGround = true;
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds * 128); i++) {
            bots.rules = rules;
            drill.confine(player);
            bots.step(m, player, mov);
            shots += int(bots.shots.size());
            bots.shots.clear();
            int now = 0;
            for (const Bot& b : bots.list) {
                now += b.alive;
                if (b.alive) highest = std::max(highest, b.j.pos.z);
            }
            most = std::max(most, now);
        }
    }
    bool kill() {
        for (Bot& b : bots.list) {
            if (!b.alive) continue;
            const Vec3 at = b.j.pos + Vec3{0, 0, 115};
            for (int k = 0; k < 9 && b.alive; k++) bots.shoot(at - Vec3{200, 0, 0}, {1, 0, 0}, 20000);
            return true;
        }
        return false;
    }
    const Bot* first() const {
        for (const Bot& b : bots.list)
            if (b.alive) return &b;
        return nullptr;
    }
    int shots = 0, most = 0;
    float highest = 0;
};

int main() {
    World m;
    build(m);
    constexpr float kHalf = 3.1415927f;
    DrillPlan p;
    p.title = "Hold B main";
    p.map = "Ascent";
    p.defense = true;
    p.atOnce = 3;
    p.gap = 1;
    p.start = {-1500, 400, 1};
    // from behind the wall, around its end, to near the player
    for (int i = 0; i < 4; i++) {
        DrillSpot s;
        s.pos = {1300.f + i * 250, 500, 1};
        s.path = {{1300, -200, 1}, {600, -200, 1}, {0, 300, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        p.spots.push_back(s);
    }

    const auto file = std::filesystem::temp_directory_path() / "val_defense_drill_test.drill";
    DrillPlan q;
    p.spots[1].way = OpenWay::Walk;
    verifies("saved and read again", float(savePlan(p, file) && loadPlan(q, file)), 1, 1);
    std::filesystem::remove(file);
    verifies("   a defense, at the same pace", float(q.defense && q.atOnce == 3 && q.gap == 1), 1, 1);
    verifies("   with its paths", float(q.spots.size() == 4 && q.spots[2].path.size() == 3 && std::fabs(q.spots[2].path[1].x - 600) < .1f), 1, 1);
    verifies("   and how they come", float(q.spots[1].way == OpenWay::Walk && q.spots[0].way == OpenWay::Run), 1, 1);
    p.spots[1].way = OpenWay::Run;

    // nobody dies: they fill up to the most there may be, and no more
    {
        Match g(p, m, 3);
        g.run(2.9f);
        verifies("nobody during the countdown", float(g.drill.living()), 0, 0);
        Command c;
        c.forward = 1;
        verifies("   and the player waits", g.drill.steer(c).forward, 0, 0);
        g.run(8);
        verifies("as many at once as told to", float(g.most), 3, 3);
        verifies("   and they shoot", float(g.shots), 3, 400);
        g.drill.playerDied();
        const int shots = g.shots;
        g.run(1);
        verifies("nobody shoots a dead player", float(g.shots - shots), 0, 0);
        verifies("shown for a moment", float(g.drill.over()), 0, 0);
        verifies("   with the words", float(g.drill.news().text == "YOU DIED"), 1, 1);
        g.run(1.2f);
        verifies("   and then it starts again", float(g.drill.over()), 1, 1);
        g.bots.list.clear();
        g.drill.playerBack();
        verifies("   from the countdown", g.drill.wait(), 3, 3);
        g.run(4);
        verifies("   with new bots", float(g.drill.living()), 1, 3);
    }

    // With one at a time, nearby paths must not bring a second bot along early.
    {
        DrillPlan one = p;
        one.atOnce = 1;
        one.gap = 4;  // even the shortest normal gap is 2.4 s, a pair takes at most .5 s
        one.spots.resize(2);
        constexpr int kTrials = 16;
        int killed = 0, early = 0, next = 0;
        for (int seed = 0; seed < kTrials; seed++) {
            Match g(one, m, seed);
            g.run(Drill::kCountdown + .25f);
            killed += g.kill();
            g.run(1);
            early += g.drill.living();
            g.run(5);
            next += g.drill.living();
        }
        verifies("the first bot can be killed right away", float(killed), kTrials, kTrials);
        verifies("the next one waits even on a nearby path", float(early), 0, 0);
        verifies("   and comes after the gap", float(next), kTrials, kTrials);
    }

    // without end, always at the same pace
    {
        DrillPlan one = p;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(3);
        int minute[3]{};
        for (int part = 0; part < 3; part++)
            for (int i = 0; i < 120; i++) {
                g.run(.5f);
                minute[part] += g.kill();
            }
        std::printf("     kills in each minute: %d %d %d\n", minute[0], minute[1], minute[2]);
        verifies("they keep coming", float(minute[0]), 45, 100);
        verifies("   no faster later on", float(minute[2] - minute[0]), -12, 12);
        verifies("every kill counts for the streak", float(g.drill.number()), float(minute[0] + minute[1] + minute[2]), float(minute[0] + minute[1] + minute[2]));
        g.drill.playerDied();
        g.run(2);
        g.drill.playerBack();
        verifies("the streak ends with the player", float(g.drill.number()), 0, 0);
        verifies("   and the best one stays", float(g.drill.bestStreak()), 100, 400);
    }

    // one alone, all along the path
    {
        DrillPlan one = p;
        one.spots.resize(1);
        one.atOnce = 1;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(8);
        verifies("on the ground all the way", g.highest, 0, 20);
        const Bot* b = g.first();
        verifies("gets to the end of the path", b ? away(b->j.pos - one.spots[0].path[2]) : 1e9f, 0, 30);
        verifies("   and looks where told to", b ? std::fabs(std::remainder(b->yaw - kHalf, 2 * kHalf)) : 9, 0, .05f);
        verifies("   still there while the player sees it", float(g.drill.gotIn()), 0, 0);
        g.player.pos = {1500, 780, 1};
        g.run(7);
        verifies("nobody in sight for a while: it got in", float(g.drill.gotIn()), 1, 1);
    }
    {
        DrillPlan one = p;
        one.spots.resize(1);
        one.atOnce = 1;
        Match g(one, m, 5);
        g.run(9);
        const Bot* b = g.first();
        verifies("stops to shoot when it sees the player", b ? away(b->j.pos - one.spots[0].path[2]) : 0, 200, 2000);
        verifies("   and does shoot", float(g.shots), 3, 400);
        g.player.pos = {1500, 780, -3000};
        g.run(6);
        b = g.first();
        verifies("   going on once the player hides", b ? away(b->j.pos - one.spots[0].path[2]) : 1e9f, 0, 30);
    }

    // coming out from behind the wall, across, with the aim on where the player holds and not on the way it walks
    {
        DrillPlan one = p;
        one.start = {-1500, -400, 1};
        one.atOnce = 1;
        DrillSpot s;
        s.pos = {3600, 500, 1};
        s.path = {{1300, 500, 1}, {1300, -400, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        one.spots = {s};
        Match g(one, m, 5);
        const auto off = [&](const Bot& b, const Vec3& to) { return std::fabs(std::remainder(b.yaw - std::atan2(to.y - b.j.pos.y, to.x - b.j.pos.x), 2 * kHalf)); };
        float ahead = 0, aims = 0, shown = 1e9f;
        bool noticed = false;
        int far = 0;
        for (int i = 0; i < 128 * 12; i++) {
            g.run(1 / 128.f);
            const Bot* b = g.first();
            if (!b || b->j.pos.y < -390) continue;
            if (b->j.pos.x > 2300) ahead = std::max(ahead, off(*b, {1300, 500, 0})), far++;
            if (b->j.pos.y < 200 && !b->aware) aims = std::max(aims, off(*b, one.start));
            if (b->aware && !noticed) noticed = true, shown = b->j.pos.y;
        }
        verifies("far from coming out, looks ahead", far > 100 ? ahead : 9, 0, .05f);
        verifies("before coming out, already aims at the place", aims, 0, .12f);
        verifies("   and sees the player as soon as it comes out", shown, -200, 60);
        verifies("   and shoots", float(g.shots), 3, 400);
        // the player went somewhere else: it does not know
        Match h(one, m, 5);
        h.player.pos = {1200, -3500, -1500};
        float knows = 0;
        for (int i = 0; i < 128 * 9; i++) {
            h.run(1 / 128.f);
            if (const Bot* b = h.first(); b && b->j.pos.y < 200) knows = std::max(knows, off(*b, one.start));
        }
        verifies("never where the player really is", knows, 0, .12f);
    }

    // on the way it reacts to what happens, instead of walking on to the end
    {
        World open;
        open.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        open.add({{1400, -700, 0}, {3800, -650, 400}});  // the player is behind it
        open.prepare();
        const auto floor = waysFor(p, open, {});
        DrillPlan one = p;
        one.start = {-1500, -400, 1};
        one.atOnce = 1;
        DrillSpot s;
        s.pos = {3600, 1500, 1};
        s.path = {{1300, 1500, 1}, {-3000, 1500, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        one.spots = {s};
        int looks = 0, stops = 0, without = 0;
        constexpr int kTimes = 40;
        for (unsigned k = 1; k <= kTimes; k++)
            for (const bool shoots : {true, false}) {
                Match g(one, open, k, floor);
                g.player.pos = {1600, -900, 1};
                while (!g.first() || g.first()->j.pos.x > 2600) g.run(1 / 128.f);
                const Vec3 from{1600, -900, 165};
                if (shoots) g.bots.pilot->heard(from);
                float slowest = 1e9f, nearest = 9;
                for (int i = 0; i < 128 * 3 / 2; i++) {
                    g.run(1 / 128.f);
                    const Bot& b = *g.first();
                    slowest = std::min(slowest, horizontalSpeed(b.j));
                    // the end of the wall is where they would come out
                    nearest = std::min(nearest, std::fabs(std::remainder(b.yaw - std::atan2(-700 - b.j.pos.y, 1350 - b.j.pos.x), 2 * kHalf)));
                }
                if (shoots) looks += nearest < .3f;
                (shoots ? stops : without) += slowest < 60;
            }
        std::printf("     %d of %d look at the shot, %d stop\n", looks, kTimes, stops);
        verifies("a shot on the way: turns to it", float(looks) / kTimes, .6f, 1);
        verifies("   and some stop", float(stops) / kTimes, .2f, .8f);
        verifies("   which nobody does for nothing", float(without), 0, 0);
    }

    // what is in the way
    DrillSpot s;
    s.pos = {900, -1000, 1};
    s.path = {{0, -1000, 1}};
    verifies("jumps over a low box", float(blockedAt(s, m).has_value()), 0, 0);
    s.pos = {900, -1800, 1};
    s.path = {{800, -1800, 1}, {0, -1800, 1}};
    verifies("a tall one is no way", float(blockedAt(s, m).value_or(99)), 1, 1);
    s.pos = {900, 500, 1};
    s.path = {{300, 500, 1}, {0, 0, 1}};
    for (const OpenWay way : {OpenWay::Run, OpenWay::Walk, OpenWay::Jump}) {
        s.way = way;
        verifies("an open way, in every way of coming", float(blockedAt(s, m).has_value()), 0, 0);
    }
    {
        DrillPlan one = p;
        one.spots = {s};
        one.spots[0].way = OpenWay::Jump;
        one.atOnce = 1;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(8);
        const Bot* b = g.first();
        verifies("jumps at the end when told to", g.highest, 60, 200);
        verifies("   and lands there", b ? away(b->j.pos - s.path[1]) : 1e9f, 0, 80);
    }

    // A balanced 1v5 selects three or four core marks and one or two
    // nearby supports, regardless of whether supports are hidden from the player.
    {
        DrillPlan balanced = p;
        balanced.atOnce = balanced.enemies = 5;
        balanced.gap = 0;
        balanced.spike = SpikeSpot{{-1500, 900, 0}, 0, 45};
        balanced.balancedRetake = true;
        balanced.spots.clear();
        for (int i = 0; i < 16; ++i) {
            DrillSpot s;
            s.support = i >= 8;
            s.perch = i == 0;
            s.pos = {s.support ? 2100.f + (i % 4) * 300.f : -1300.f + (i % 4) * 250.f,
                     200.f + ((i % 8) / 4) * 350.f, 1};
            s.yaw = kHalf;
            balanced.spots.push_back(s);
        }
        DefenseDrill drill(balanced, m, waysOf(p, m));
        int mixed = 0, one = 0, two = 0, perched = 0;
        for (unsigned seed = 1; seed <= 40; ++seed) {
            drill.reset(seed);
            drill.tick(4);
            std::vector<Bot> list;
            int supports = 0;
            for (size_t i = 0; i < 5; ++i) {
                const auto pos = drill.appear(i, list, {-1500, 400, 166});
                if (!pos) break;
                Bot b; b.alive = true; b.j.pos = *pos; list.push_back(b);
                supports += pos->x > 1900;
                perched += pos->x == -1300.f && pos->y == 200.f;
            }
            mixed += list.size() == 5 && supports >= 1 && supports <= 2;
            one += supports == 1; two += supports == 2;
        }
        verifies("every balanced retake draws three or four core and one or two supports", float(mixed), 40, 40);
        verifies("some rounds draw one support", float(one > 0), 1, 1);
        verifies("some rounds draw two supports", float(two > 0), 1, 1);
        verifies("most retakes include a marked structure angle", float(perched), 25, 40);
    }
    // A protected player entrance changes on a new round but is deterministic on same-seed retry.
    {
        World covered;
        covered.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        covered.add({{-50, -2500, 0}, {50, 2500, 500}});
        covered.prepare();
        DrillPlan varied = p;
        varied.start = {-1800, -900, 0};
        varied.yaw = 0;
        varied.alternateStarts = {{{-1800, 0, 0}, .1f}, {{-1800, 900, 0}, -.1f}};
        varied.defense = varied.balancedRetake = true;
        varied.atOnce = varied.enemies = 5;
        varied.gap = 0;
        varied.spike = SpikeSpot{{1700, 0, 0}, 0, 45};
        varied.spots.clear();
        for (int i = 0; i < 12; ++i) {
            DrillSpot s;
            s.pos = {900.f + 350.f * (i % 4), -850.f + 450.f * (i / 4), 1};
            s.support = i >= 8;
            varied.spots.push_back(s);
        }
        DefenseDrill drill(varied, covered, waysOf(p, m));
        auto drawRound = [&] {
            drill.tick(4);
            std::vector<Bot> list;
            std::vector<Vec3> picked;
            for (size_t i = 0; i < 5; ++i) {
                const auto q = drill.appear(i, list, {});
                if (!q) break;
                Bot b; b.alive = true; b.j.pos = *q; list.push_back(b);
                picked.push_back(*q);
            }
            return picked;
        };
        drill.reset(7);
        const auto first = drill.roundStart();
        const auto picked = drawRound();
        drill.prepareRetry(std::nullopt);
        drill.playerBack();
        const auto repeated = drill.roundStart();
        const auto same = drawRound();
        bool equal = picked.size() == 5 && same.size() == 5;
        for (size_t i = 0; equal && i < picked.size(); ++i) equal = away(picked[i] - same[i]) < .01f;
        verifies("same seed reproduces player and all five enemy starts", float(first && repeated && away(first->first - repeated->first) < .01f && equal), 1, 1);
        drill.prepareRetry(99);
        drill.playerBack();
        const auto next = drill.roundStart();
        verifies("new seed changes the protected player entrance", float(first && next && away(first->first - next->first) > 400), 1, 1);
        auto last = next;
        int variedRounds = 0;
        for (int i = 0; i < 12; ++i) {
            drill.playerBack();
            const auto q = drill.roundStart();
            variedRounds += q && last && away(q->first - last->first) > 400;
            last = q;
        }
        verifies("ordinary rounds do not repeat the last entrance", float(variedRounds), 12, 12);
    }
    // Ordinary 1v1 through 1v4 clutches must receive the same protected entrances.
    {
        World covered;
        covered.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        covered.add({{-50, -2500, 0}, {50, 2500, 500}});
        covered.prepare();
        for (int count = 1; count <= 4; ++count) {
            DrillPlan varied = p;
            varied.start = {-1800, -900, 0};
            varied.yaw = 0;
            varied.alternateStarts = {{{-1800, 0, 0}, .1f}, {{-1800, 900, 0}, -.1f}};
            varied.defense = true; varied.balancedRetake = false;
            varied.atOnce = varied.enemies = count;
            varied.gap = 0;
            varied.spike = SpikeSpot{{1700, 0, 0}, 0, 45};
            varied.spots.clear();
            for (int i = 0; i < 12; ++i) {
                DrillSpot s;
                s.pos = {900.f + 350.f * (i % 4), -850.f + 450.f * (i / 4), 1};
                s.crouched = i % 3 == 0;
                varied.spots.push_back(s);
            }
            DrillSpot exposed; exposed.pos = {-700, 0, 0};
            varied.spots.push_back(exposed);
            verifies("small retake keeps alternate entrances", float(varied.settle() && varied.alternateStarts.size() == 2), 1, 1);
            DefenseDrill drill(varied, covered, waysOf(p, m));
            auto drawRound = [&] {
                drill.tick(4);
                std::vector<Bot> list;
                for (int i = 0; i <= count; ++i) {
                    const auto pos = drill.appear(size_t(i), list, {});
                    if (!pos) break;
                    Bot b; b.alive = true; b.j.pos = *pos; list.push_back(b);
                }
                return list;
            };
            drill.reset(7);
            auto previous = drill.roundStart();
            bool valid = true;
            for (int round = 0; round < 8; ++round) {
                const auto list = drawRound();
                valid &= int(list.size()) == count && std::all_of(list.begin(), list.end(), [](const Bot& b) { return b.j.pos.x > 0; });
                drill.playerBack();
                const auto next = drill.roundStart();
                valid &= previous && next && away(previous->first - next->first) > 400;
                previous = next;
            }
            verifies("small retake never repeats spawn, draws exactly N and excludes exposed bot", float(valid), 1, 1);
        }
    }
    // A real 1v5 retake: five enemies hold their randomized spots, with
    // the spike already planted and no replenishment after an enemy dies.
    {
        DrillPlan clutch = p;
        clutch.title = "1v5 retake";
        clutch.atOnce = clutch.enemies = 5;
        clutch.gap = 0;
        clutch.spike = SpikeSpot{{-1500, 900, 0}, 0, 45};
        clutch.spots.clear();
        for (int i = 0; i < 8; ++i) {
            DrillSpot s;
            s.pos = {1400.f + (i % 4) * 250.f, 180.f + (i / 4) * 300.f, 1};
            s.yaw = kHalf;
            clutch.spots.push_back(s);
        }
        Match g(clutch, m, 9);
        g.rules.shootBack = false;
        g.run(3.25f);
        verifies("clutch starts with exactly five enemies", float(g.drill.living()), 5, 5);
        verifies("clutch has five enemies remaining", float(g.drill.remaining()), 5, 5);
        bool holding = true;
        for (const Bot& b : g.bots.list) if (b.alive)
            holding &= std::any_of(clutch.spots.begin(), clutch.spots.end(), [&](const DrillSpot& s) { return away(b.j.pos - s.pos) < 40; });
        verifies("clutch enemies hold their spawn marks", float(holding), 1, 1);
        verifies("clutch enemy can be eliminated", float(g.kill()), 1, 1);
        g.run(1);
        verifies("clutch does not respawn the eliminated enemy", float(g.drill.living()), 4, 4);
        verifies("clutch has four enemies remaining", float(g.drill.remaining()), 4, 4);
    }
    // a spike planted by them: only the player defusing it wins
    {
        DrillPlan one = p;
        one.spike = SpikeSpot{{-1500, 900, 0}, 0, 40};
        one.enemies = 2;
        one.atOnce = 2;
        // they hold behind the wall, out of the sight of the player
        for (DrillSpot& s : one.spots) s.path = {{1300, 600, 1}}, s.pos.y = 300;
        DrillPlan again;
        verifies("the spike is saved too", float(savePlan(one, file) && loadPlan(again, file) && again.spike && again.enemies == 2), 1, 1);
        verifies("   with its place and time", again.spike ? again.spike->seconds + again.spike->pos.x : 0, -1460, -1460);
        std::filesystem::remove(file);
        const auto defuse = [](Match& g, float seconds) {
            for (int i = 0; i < int(seconds * 128); i++) {
                g.drill.spike()->hold(Spike::kPlayer);
                g.run(1.01f / 128);
            }
        };
        const auto nearest = [&](const Match& g) {
            float r = 1e9f;
            for (const Bot& b : g.bots.list)
                if (b.alive) r = std::min(r, away(b.j.pos - one.spike->pos));
            return r;
        };
        Match g(one, m, 7);
        g.rules.shootBack = false;
        g.run(16);
        verifies("they hold the end of their paths", nearest(g), 2500, 3500);
        verifies("   nobody defuses it for them", float(!g.drill.spike()->ours() && g.drill.spike()->holder() == Spike::kNobody), 1, 1);
        defuse(g, 4);
        verifies("   and they come when they hear the defuse", nearest(g), 0, 2300);
        g.run(5);
        const float stopped = nearest(g);
        g.run(1);
        verifies("   only while they hear it", nearest(g) - stopped, -5, 5);
        verifies("   and nobody gets onto the spike", stopped, 250, 2300);
        for (int i = 0; i < 4; i++) g.kill();
        g.run(.2f);
        verifies("killing them all does not end it", float(g.drill.end() == DefenseDrill::End::None && g.drill.remaining() == 0), 1, 1);
        defuse(g, 7.1f);
        verifies("   defusing does", float(g.drill.end() == DefenseDrill::End::Defused && g.drill.score()->first == 1), 1, 1);

        one.spike->seconds = 8;
        Match k(one, m, 7);
        k.rules.shootBack = false;
        k.run(3 + 8.5f);
        verifies("without defusing it explodes, and that is lost", float(k.drill.end() == DefenseDrill::End::Exploded && k.drill.score()->second == 1), 1, 1);
        const int before = int(k.bots.blast(k.drill.spike()->pos(), 1).size());
        const int dead = int(k.bots.blast(k.drill.spike()->pos(), 3500).size());
        verifies("   the explosion only reaches so far", float(before), 0, 0);
        verifies("   and kills whoever is in it", float(dead), 1, 2);
        verifies("   without changing the end", float(k.drill.end() == DefenseDrill::End::Exploded), 1, 1);
    }

    // the rehearsal of the editor
    {
        Rehearsal r(p.spots, true);
        Bots b;
        b.pilot = &r;
        b.init(skeleton(), {});
        b.reset(1);
        Player nobody;
        nobody.pos = {0, 0, -2000};
        const MovementSettings mov;
        const auto run = [&](float seconds) {
            float nearest = 1e9f;
            for (int i = 0; i < int(seconds * 128); i++) {
                b.rules = r.rules();
                b.step(m, nobody, mov);
                nearest = std::min(nearest, away(b.list[0].j.pos - p.spots[0].path[2]));
            }
            return nearest;
        };
        run(1);
        verifies("in the editor, each one where it comes from", away(b.list[0].j.pos - p.spots[0].pos), 0, 5);
        r.playing = true;
        verifies("   playing, walks its path", run(9), 0, 30);
        r.playing = false;
        run(.2f);
        verifies("   and goes back", away(b.list[0].j.pos - p.spots[0].pos), 0, 5);
    }

    std::printf("%s\n", failures ? "FAILURES" : "all good");
    return failures ? 1 : 0;
}
