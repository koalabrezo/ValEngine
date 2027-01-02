#include "game/drills/fight_drill.h"
#include "game/modes/ranks.h"
#include "game/settings/settings.h"
#include "own_temp.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
static int failures = 0;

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

static FightBot holder(const Vec3& at) {
    FightBot b;
    b.held = true;
    b.ways = {{{at, 0}}};
    return b;
}

static FightBot runner(const std::vector<FightStep>& way, float from = 0) {
    FightBot b;
    b.from = b.until = from;
    b.ways = {way};
    return b;
}

static Fight fight(const char* name, int group, std::vector<FightBot> bots) {
    Fight f;
    f.name = name;
    f.group = group;
    f.gap = .5f;
    f.start = {-1500, 400.f * group, 1};
    f.bots = std::move(bots);
    return f;
}

static FightChanges with(FightRule r, float v) {
    FightChanges c;
    c[r] = v;
    return c;
}

struct Match {
    FightDrill drill;
    Bots bots;
    Player player;
    const World& m;
    BotRules rules;
    Match(const FightPlan& p, const World& world, unsigned seed = 7) : drill(p, world), m(world) {
        bots.pilot = &drill;
        bots.init(skeleton(), {});
        rules = FightDrill::place(p).bots;
        applyRank(rules, kGold);
        bots.reset(seed);
        drill.reset(seed);
        stand();
    }
    void stand() {
        player = {};
        player.pos = drill.startsAt()->pos;
        player.onGround = true;
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds * 128); i++) {
            if (drill.over()) {
                stand();
                bots.list.clear();
                drill.playerBack();
                rounds++;
            }
            bots.rules = rules;
            drill.confine(player);
            bots.step(m, player, {});
            shots += int(bots.shots.size());
            bots.shots.clear();
            if (drill.caught()) caught++;
        }
    }
    int alive() const {
        int n = 0;
        for (const Bot& b : bots.list) n += b.alive;
        return n;
    }
    Vec3 first() const {
        for (const Bot& b : bots.list)
            if (b.alive) return b.j.pos;
        return {};
    }
    void kill() {
        for (Bot& b : bots.list) {
            if (!b.alive) continue;
            const Vec3 at = b.j.pos + Vec3{0, 0, 115};
            for (int k = 0; k < 9 && b.alive; k++) bots.shoot(at - Vec3{200, 0, 0}, {1, 0, 0}, 20000);
            return;
        }
    }
    int shots = 0, rounds = 0, caught = 0;
};

int main() {
    World m;
    build(m);
    {
        // who aims with a sniper rifle has to stand still to shoot: nobody may go on stepping from side to side instead
        FightPlan q;
        q.title = "Snipers";
        q.map = "Ascent";
        q.fights = {fight("One", 1, {holder({0, 400, 1})})};
        float slowest = 0;
        for (unsigned seed = 1; seed <= 20; seed++) {
            Match t(q, m, seed);
            t.drill.gun = int(BotGun::Operator);
            t.run(Drill::kCountdown);
            float waited = 0;
            for (; waited < 8 && !t.shots; waited += 1.f / 128) t.run(1.f / 128);
            slowest = std::max(slowest, waited);
        }
        verifies("everybody with a sniper rifle shoots at once", slowest, 0, 1.2f);
    }
    FightPlan p;
    p.title = "Test";
    p.map = "Ascent";
    p.first = 1;
    p.freeze = true;
    FightBot second = holder({-500, 700, 1});
    second.with = 0;
    p.fights = {fight("one", 1, {holder({-500, 400, 1}), second}), fight("two", 2, {runner({{{1500, 700, 1}, 0}, {{1500, 500, 1}, .5f}, {{1500, 300, 1}, 0}}, .4f)})};
    p.settle();
    {
        Match t(p, m);
        t.run(1);
        verifies("who holds is there during the countdown", float(t.alive()), 2, 2);
        verifies("nobody shoots during the countdown", float(t.shots), 0, 0);
        Command c;
        c.forward = 1;
        t.run(2.5f);
        verifies("the player stands still before the fight", t.drill.steer(c).forward, 0, 0);
        t.run(1);
        verifies("and then moves", t.drill.steer(c).forward, 1, 1);
        verifies("who holds shoots at the player", float(t.shots), 1, 99);
        t.kill();
        t.run(.1f);
        verifies("one left", float(t.drill.remaining()), 1, 1);
        t.kill();
        t.run(.3f);
        verifies("the fight waits for its gap", float(t.rounds), 0, 0);
        t.run(.3f);
        verifies("then comes the next one", float(t.drill.current()), 1, 1);
        verifies("from its own start", t.player.pos.y, 790, 810);
        verifies("nobody comes before its time", float(t.alive()), 0, 0);
        t.run(1.5f);
        verifies("then it comes", float(t.alive()), 1, 1);
        t.run(8);
        verifies("to the end of its way", t.first().y, 280, 320);
        t.drill.playerDied();
        t.run(2);
        verifies("dying plays the same one again", float(t.drill.current()), 1, 1);
        verifies("and counts as lost", float(t.drill.score()->second), 1, 1);
        verifies("the kills in a row start again", float(t.drill.number()), 0, 0);
    }
    {
        FightPlan q = p;
        FightBot trade = holder({-500, 700, 1});
        trade.held = false;
        trade.after = 0;
        trade.delayLeast = trade.delayMost = .3f;
        q.fights = {fight("trade", 1, {holder({-500, 400, 1}), trade})};
        q.settle();
        Match t(q, m);
        t.drill.change(with(FightRule::Hidden, 0));
        t.run(5);
        verifies("a trade does not come by itself", float(t.alive()), 1, 1);
        t.kill();
        t.run(.1f);
        verifies("nor at once", float(t.alive()), 0, 0);
        t.run(.5f);
        verifies("but after the one before it", float(t.alive()), 1, 1);
        q.fights[0].bots[0].chance = 0;
        Match n(q, m);
        n.run(4.2f);
        verifies("with nobody to trade, the fight is over", float(n.drill.cleared()), 1, 1);
        q.fights[0].bots = {holder({-500, 400, 1}), holder({-500, 400, 1})};
        q.fights[0].bots[1].with = 0;
        Match s(q, m);
        s.run(3);
        verifies("two never stand in the same place", float(s.alive()), 1, 1);
        verifies("and the one without a place is not waited for", float(s.drill.remaining()), 1, 1);
    }
    {
        FightPlan q = p;
        q.reach = 120;
        FightBot r = runner({{{800, -400, 1}, 0}, {{-1000, 0, 1}, 0}});
        r.hurry = 1;
        r.times = 2;
        r.againLeast = r.againMost = .3f;
        q.fights = {fight("wave 1", 1, {r}), fight("wave 2", 1, {r})};
        q.settle();
        Match t(q, m);
        t.drill.change(with(FightRule::Hidden, 0));
        t.run(5);
        t.kill();
        t.run(1);
        verifies("a runner comes again", float(t.alive()), 1, 1);
        t.kill();
        t.run(.3f);
        verifies("the wave is cleared", float(t.drill.cleared()), 1, 1);
        t.run(1);
        verifies("the next wave comes without going back to the start", float(t.drill.current() * 10 + size_t(t.rounds)), 10, 10);
        t.run(8);
        verifies("a runner gets to the player", float(t.caught), 1, 9999);
        verifies("runners do not shoot", float(t.shots), 0, 0);
    }
    {
        // behind the wall, in the open with the wall next to it, and in the open along a way that goes behind it
        const Vec3 eye{-1500, 400, 165};
        verifies("a body behind a wall is not seen", float(showsBody(m, {1300, 400, 1}, eye)), 0, 0);
        verifies("one at its edge is", float(showsBody(m, {1300, -40, 1}, eye)), 1, 1);
        FightPlan q = p;
        q.first = 0;
        q.fights = {fight("seen", 1, {runner({{{1300, -300, 1}, 0}, {{700, -300, 1}, 0}})}), fight("along", 1, {runner({{{1300, -300, 1}, 0}, {{1300, 700, 1}, 0}, {{1300, 1200, 1}, 0}})})};
        q.settle();
        int seen = 0, came = 0;
        for (unsigned seed = 1; seed < 9; seed++) {
            Match t(q, m, seed);
            bool there = false;
            for (int i = 0; i < 128 * 14; i++) {
                t.run(1.f / 128);
                const bool now = t.alive() > 0;
                if (now && !there) came++, seen += showsBody(m, t.first(), t.player.pos + Vec3{0, 0, t.player.eye});
                there = now;
                if (i == 128 * 8) t.kill();
            }
        }
        verifies("nobody appears in sight", float(seen), 0, 0);
        verifies("and they still come", float(came), 16, 16);
        Match off(q, m);
        off.drill.change(with(FightRule::Hidden, 0));
        for (int i = 0; i < 128 * 5 && !off.alive(); i++) off.run(1.f / 128);  // the first moment it is there: it walks at once
        verifies("without it, they start where the file says", off.first().x, 1250, 1301);
        World open;
        open.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        open.prepare();
        q.fights.resize(1);
        Match t(q, open);
        t.run(7);
        verifies("with no place to hide, it does not come", float(t.alive()), 0, 0);
        t.run(4);
        verifies("and the fight does not wait for it forever", float(t.drill.score()->first), 1, 2);
    }
    {
        // what whoever plays changes of a mode
        FightPlan q = p;
        q.fights = {fight("one", 1, {holder({-500, 400, 1})}), fight("one b", 1, {holder({-500, 400, 1})}), fight("two", 2, {holder({-500, 700, 1})}),
            fight("two", 3, {holder({-500, 1000, 1}), holder({-500, 1100, 1})}), fight("three", 4, {holder({-500, 1300, 1})})};
        q.learn = true;
        q.settle();
        const auto all = q.choices();
        verifies("the same name is a single choice", float(all.size()), 3, 3);
        verifies("which says what it has", float(all[0].waves * 100 + all[1].groups * 10 + all[1].bots), 222, 222);
        // which fights come in so many wins, as bits; dies: once before each
        const auto played = [](Match& t, int wins, bool dies) {
            int came = 0;
            for (int k = 0; k < wins; k++) {
                for (int i = 0; i < 40 && !t.alive(); i++) t.run(.1f);
                if (dies) t.drill.playerDied(), t.run(1.7f);
                for (int i = 0; i < 40 && !t.alive(); i++) t.run(.1f);
                came |= 1 << t.drill.current();
                for (int i = 0; i < 4 && !t.drill.cleared(); i++) t.kill(), t.run(.02f);
            }
            return came;
        };
        for (const bool shuffled : {false, true}) {
            q.shuffle = shuffled;
            Match t(q, m);
            t.drill.pick({"two"});
            t.drill.reset(5);
            t.stand();
            verifies("what is left out never comes", float(played(t, 9, true)), 0b10011, 0b10011);
            t.drill.pick({"two"}, "two");
            played(t, 1, false);
            verifies("only one comes again and again, in all its fights", float(played(t, 6, true)), 0b01100, 0b01100);
            t.drill.pick({});
            played(t, 1, false);
            verifies("and then all of them again", float(played(t, 12, false)), 0b11111, 0b11111);
            t.drill.pick({"one", "two", "three"});
            played(t, 1, false);
            verifies("with none picked, all of them come", float(played(t, 12, false)), 0b11111, 0b11111);
        }
        Match t(q, m);
        t.drill.pick({}, "three");
        t.drill.reset(2);
        verifies("the only one is the first after starting again", float(t.drill.current()), 4, 4);
        t.run(3.5f);
        t.drill.playerDied();
        t.drill.pick({"three"});
        t.run(2);
        verifies("leaving out the one being played goes on after dying", float(t.drill.current() != 4), 1, 1);
    }
    {
        FightPlan q = p;
        q.fights = {fight("one", 1, {holder({-500, 400, 1})}), fight("two", 2, {holder({-500, 700, 1})}), fight("three", 3, {holder({-500, 1000, 1})})};
        q.fights[1].gap = 2;
        q.settle();
        Match t(q, m);
        verifies("the delay of most fights is the one of the mode", t.drill.made(FightRule::Gap), .5f, .5f);
        t.run(3.2f);
        t.kill();
        t.run(1);
        verifies("each fight has its own delay before it", float(t.rounds), 0, 0);
        t.run(1.2f);
        verifies("and comes after it", float(t.drill.current()), 1, 1);
        t.drill.change(with(FightRule::Gap, 0));
        t.run(.1f);
        t.kill();
        t.run(.1f);
        verifies("a changed delay is the one of all", float(t.drill.current()), 2, 2);
        FightChanges c = with(FightRule::NextAfterDeath, 1);
        c[FightRule::Ready] = 0.f;
        t.drill.change(c);
        t.drill.playerDied();
        t.run(2);
        verifies("dying can go on to the next fight", float(t.drill.current()), 0, 0);
        Command go;
        go.forward = 1;
        verifies("with no time to get ready, nobody stands still", t.drill.steer(go).forward, 1, 1);
        // shuffled, every fight still comes once before any comes again
        t.drill.change(with(FightRule::InOrder, 0));
        t.drill.reset(3);
        t.stand();
        t.bots.list.clear();
        int came = 0;
        t.run(3.2f);
        for (int k = 0; k < 3; k++) {
            came |= 1 << t.drill.current();
            t.kill();
            t.run(2.3f);
        }
        verifies("shuffled, all of them come", float(came), 7, 7);
        t.drill.change({});
        const size_t here = t.drill.current();
        t.kill();
        t.run(2.3f);
        verifies("back in order, it goes on from where it is", float(t.drill.current()), float((here + 1) % 3), float((here + 1) % 3));

        q.fights[1].group = q.fights[0].group;
        Match w(q, m);
        w.drill.change(with(FightRule::NextAfterDeath, 1));
        w.run(3.2f);
        w.drill.playerDied();
        w.run(2);
        verifies("and leaves the rest of its waves", float(w.drill.current()), 2, 2);
        Match g(q, m);
        g.drill.gun = int(BotGun::Operator);
        g.drill.reset(1);
        g.run(1);
        verifies("the bots carry the weapon that was chosen", float(int(g.bots.list[0].gun)), float(int(BotGun::Operator)), float(int(BotGun::Operator)));
    }
    {
        const std::string file = ownTemp("val_fight_settings.ini").string();
        Settings a, b;
        a.modes["Angle Trainer"][FightRule::Pace] = 140.f;
        a.modes["Waves"][FightRule::Learn] = 1.f;
        a.leftOut[leftOutKey("Duels", "Haven")] = {"A Site = B vs C.1", "Mid"};
        const bool saved = saveSettings(a, file);
        std::ofstream(file, std::ios::app) << "mode.Waves.gap=900\nmode.Waves.other=1\nmode.=1\nmode.pace=1\n";
        const bool read = loadSettings(b, file);
        verifies("what was changed of each mode is kept", float(saved && read && b.modes.size() == 2 && b.modes["Angle Trainer"][FightRule::Pace] == 140.f && b.modes["Angle Trainer"].count() == 1), 1, 1);
        verifies("and the fights left out", float(a.leftOut == b.leftOut), 1, 1);
        verifies("within its limits", b.modes["Waves"][FightRule::Gap].value_or(-1), 5, 5);
        std::filesystem::remove(file);
    }
    {
        const auto file = ownTemp("val_fight_test.drill");
        std::ofstream(file) << "fights 1\ntitle T\nmap Ascent\nside defense\ncount 1\norder shuffle\nfirst 1.5\nspacing .2\nlearn\nreach 120\nfight 1.2 10 20 30 1.5 1\nname A Main\n"
                               "trail 1 2 3 4 5 6\nbot 0 .3 .9 .5 -1 0 0 2 .3 1.2 -1 1\nway 1 2 3 0 4 5 6 3.5 7 8 9 0\nway 1 1 1 0\n";
        FightPlan q;
        verifies("a file is read", float(isFightPlan(file) && loadFights(q, file)), 1, 1);
        const bool all = q.defense && q.shuffle && q.learn && q.fights.size() == 1 && q.fights[0].name == "A Main" && q.fights[0].trail.size() == 2
            && q.fights[0].bots.size() == 1 && q.fights[0].bots[0].ways.size() == 2 && q.fights[0].bots[0].ways[0][1].wait == 3.5f && q.fights[0].bots[0].times == 2;
        verifies("with everything in it", float(all), 1, 1);
        std::filesystem::remove(file);
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall ok\n", failures);
    return failures != 0;
}
