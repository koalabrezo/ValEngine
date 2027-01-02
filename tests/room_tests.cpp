// A match of a server: people in the places of the bots, and what they may not do.
#include "game/online/room.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-62s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static std::vector<FreeStart> starts() {
    std::vector<FreeStart> r;
    for (int x = 0; x < 7; x++)
        for (int y = 0; y < 5; y++) r.push_back({{-2700.f + 900 * float(x), -1800.f + 900 * float(y), 0}, {0, 1.5f, 3}, (x + y) % 2 == 0});
    return r;
}

static void build(World& m) {
    m.add({{-3500, -2600, -50}, {3500, 2600, 0}});
    m.add({{-200, -2600, 0}, {-140, -900, 400}});
    m.prepare();
}

static float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Somebody at the keys, who sends one input for each step.
struct Keys {
    Room& room;
    int place;
    RoomInput i;
    void send() {
        i.number++;
        i.life = room.person(place).life;
        room.take(place, i);
    }
    const Bot& bot() const { return room.bots.list[size_t(place)]; }
};

static void run(Room& r, float seconds, std::initializer_list<Keys*> who = {}) {
    for (int k = 0; k < int(seconds * 128); k++) {
        for (Keys* q : who) q->send();
        r.step();
    }
}

int main() {
    World world;
    build(world);
    auto ways = std::make_shared<Ways>();
    ways->find(world, {starts()[0].feet});
    RoomSettings alone;
    alone.bots = false;

    std::printf("== only headshots, and only snipers ==\n");
    for (const char* mode : {"headshots", "snipers", "pistols"}) {
        RoomSettings s;
        s.rank = 7;
        verifies(mode, float(setMode(s, mode) && std::string(modeOf(s)) == mode && !setMode(s, "other")), 1, 1);
        Room r(starts(), world, ways, s, 5);
        Keys k{r, r.join(), {}};
        k.i.buys = int(BotGun::Vandal);
        int kills = 0, body = 0, other = 0, hurt = 0, hits = 0;
        float stares[Room::kMostPlaces]{}, longest = 0;  // seconds seeing somebody, without a shot
        for (int n = 0; n < 60 * 128; n++) {
            k.send(), r.step();
            for (const BotShot& q : std::exchange(r.bots.shots, {})) {
                if (q.hits < 0) continue;
                hits++;
                hurt += q.took > 0, body += q.took > 0 && q.regionHit != Head;
            }
            for (const auto& q : std::exchange(r.bots.kills, {})) kills++, body += s.headshots && !q.head;
            for (size_t b = 0; b < r.bots.list.size(); b++) {
                const Bot& q = r.bots.list[b];
                other += q.alive && !(s.pistols ? isPistol(q.gun) : isSniper(q.gun));
                if (r.person(int(b)).here || !q.alive || !q.fights() || q.reloads() || q.tFlash < .1f) stares[b] = 0;
                else longest = std::max(longest, stares[b] += kStep);
            }
        }
        verifies("   there are kills", float(kills), 5, 1000);
        verifies("   and nobody dances in front of another without shooting", longest, 0, 3.5f);
        if (s.headshots) verifies("   none of them, and no damage, without the head", float(body), 0, 0), verifies("   some shots in the body came, and did nothing", float(hits - hurt), 1, 1e6f);
        else verifies("   nobody has another weapon, not even who buys it", float(other), 0, 0);
    }

    std::printf("== places ==\n");
    {
        RoomSettings s;
        Room r(starts(), world, ways, s, 3);
        run(r, 2);
        const auto living = [&] { return float(std::count_if(r.bots.list.begin(), r.bots.list.end(), [](const Bot& b) { return b.alive; })); };
        verifies("with nobody, the bots have them all", living(), 10, 10);
        Keys a{r, r.join()};
        run(r, 1, {&a});
        verifies("somebody takes the place of one", float(a.place >= 0 && a.bot().alive && r.people() == 1), 1, 1);
        verifies("   and there are as many as before", living(), 10, 10);
        for (int k = 0; k < 9; k++) r.join();
        verifies("no place for one more", float(r.join()), -1, -1);
        r.leave(a.place);
        run(r, 2);
        verifies("who leaves gives it back to a bot", float(!r.person(a.place).here && r.bots.list[size_t(a.place)].alive), 1, 1);
        r.take(a.place, a.i);
        r.take(99, a.i);
        r.take(-1, a.i);
        verifies("   and the keys of nobody do nothing", float(r.people()), 9, 9);
    }

    std::printf("== moving ==\n");
    {
        Room r(starts(), world, ways, alone, 5);
        Keys a{r, r.join()}, b{r, r.join()};
        run(r, 6, {&a, &b});
        const Vec3 at = a.bot().j.pos;
        a.i.yaw = std::atan2(-at.y, 400 - at.x);
        a.i.forward = 1;
        run(r, 1, {&a, &b});
        const float went = flat(a.bot().j.pos, at);
        verifies("walks where it looks", went, 380, 560);
        verifies("   and the last input is told back", float(a.i.number - r.person(a.place).done), 0, 1);
        // the same second, with ten times the inputs
        Keys& c = b;
        const Vec3 from = c.bot().j.pos;
        c.i.yaw = std::atan2(-from.y, 400 - from.x);
        c.i.forward = 1;
        for (int k = 0; k < 128; k++) {
            for (int n = 0; n < 10; n++) c.send();
            r.step();
        }
        verifies("who sends ten times as much is not faster", flat(c.bot().j.pos, from), 380, 560);
        const Vec3 held = c.bot().j.pos;
        for (int k = 0; k < 64; k++) r.step();
        const float slid = flat(c.bot().j.pos, held);
        run(r, 1);
        verifies("who stops sending lets go of the keys", flat(c.bot().j.pos, held) - slid, 0, 60);
        RoomInput bad;
        bad.forward = std::numeric_limits<float>::quiet_NaN();
        verifies("what is not a number is refused", float(Room::clean(bad)), 0, 0);
        bad = {};
        bad.forward = 50;
        bad.pitch = 3;
        bad.buys = 77;
        verifies("   and what is too much is cut", float(Room::clean(bad) && bad.forward == 1 && bad.pitch < 1.56f && bad.buys == -1), 1, 1);
        const uint32_t done = r.person(a.place).done;
        RoomInput old = a.i;
        old.number = 3;
        r.take(a.place, old);
        r.step();
        verifies("an old input is not played again", float(r.person(a.place).done - done), 0, 0);
    }

    std::printf("== shooting ==\n");
    {
        Room r(starts(), world, ways, alone, 9);
        Keys a{r, r.join()}, b{r, r.join()};
        run(r, 11, {&a, &b});  // past the countdown and the protection
        Bot &x = r.bots.list[size_t(a.place)], &y = r.bots.list[size_t(b.place)];
        const auto put = [&](Bot& q, const Vec3& at) { q.j.pos = at, q.j.vel = {}, q.safe = 0, q.life = 150; };
        put(x, {500, 0, 0});
        put(y, {1500, 0, 0});
        run(r, .6f, {&a, &b});
        const int full = r.person(a.place).bullets;
        a.i.yaw = 0;
        a.i.pitch = std::atan2(y.j.eye - x.j.eye, 1000.f);
        a.i.sawTick = r.tick();
        a.i.fire = true;
        float until = 0;
        while (y.alive && until < 2) a.i.sawTick = r.tick(), run(r, 1 / 128.f + 1e-5f, {&a, &b}), until += kStep;
        verifies("kills who is in front", float(!y.alive), 1, 1);
        verifies("   and it counts", float(r.match().fighter(a.place + 1).kills * 10 + r.match().fighter(b.place + 1).deaths), 11, 11);
        verifies("   filling the magazine", float(r.person(a.place).bullets), float(full), float(full));
        a.i.fire = false;
        run(r, 7.5f, {&a, &b});
        verifies("who died comes back, in another life", float(y.alive && r.person(b.place).life >= 2), 1, 1);

        // behind a wall
        put(x, {-800, -1500, 0});
        put(y, {400, -1500, 0});
        run(r, .6f, {&a, &b});
        y.safe = 0;
        a.i.fire = true;
        run(r, 1, {&a, &b});
        verifies("nobody is hit through a wall that stops bullets", y.life, 150, 150);
        a.i.fire = false;
        run(r, 1, {&a, &b});

        // the one it saw: on the screen of who shoots, the others are late
        const auto shootsAt = [&](uint32_t late) {
            run(r, 3, {&a, &b});  // whoever died is back
            verifies("   (the two of them are there)", float(x.alive && y.alive), 1, 1);
            put(x, {500, 1000, 0});
            put(y, {1500, 1000, 0});
            run(r, .6f, {&a, &b});
            const uint32_t saw = r.tick();
            for (int k = 0; k < 16; k++) {
                y.j.pos = {1500, 1000 + 15.f * float(k + 1), 0};
                run(r, 1 / 128.f + 1e-5f, {&a, &b});
            }
            y.safe = 0;
            y.life = 150;
            a.i.yaw = 0;
            a.i.sawTick = late ? saw : r.tick();
            a.i.fire = true;
            run(r, 1 / 128.f + 1e-5f, {&a, &b});
            a.i.fire = false;
            const float life = y.life;
            run(r, .2f, {&a, &b});
            return life;
        };
        verifies("hits where the other one was on its screen", shootsAt(16), -200, 149);
        verifies("   and not there when it says it saw it now", shootsAt(0), 150, 150);
        run(r, 3, {&a, &b});
        verifies("   (the two of them are there)", float(x.alive && y.alive), 1, 1);
        put(x, {500, 1000, 0});
        put(y, {1500, 1000, 0});
        run(r, .6f, {&a, &b});
        for (int k = 0; k < 60; k++) y.j.pos = {1500, 2000, 0}, run(r, 1 / 128.f + 1e-5f, {&a, &b});
        y.safe = 0, y.life = 150;
        a.i.sawTick = 1;
        a.i.fire = true;
        run(r, 1 / 128.f + 1e-5f, {&a, &b});
        verifies("nobody goes back farther than the server lets", y.life, 150, 150);
        a.i.fire = true;
        const int had = r.person(a.place).bullets;
        run(r, 1, {&a, &b});
        verifies("nor shoots faster than the weapon", float(had - r.person(a.place).bullets), 7, 12);
    }

    std::printf("== a whole match ==\n");
    {
        RoomSettings s;
        s.goal = 8;
        Room r(starts(), world, ways, s, 21);
        Keys a{r, r.join()};
        a.i.forward = 1;
        int ends = 0;
        bool was = false;
        for (int k = 0; k < 128 * 150; k++) {
            a.i.yaw += .01f;
            a.i.fire = k % 40 < 20;
            a.send();
            r.step();
            r.bots.shots.clear(), r.bots.steps.clear(), r.bots.kills.clear();
            ends += r.match().ended() && !was;
            was = r.match().ended();
        }
        verifies("matches end and begin again by themselves", float(ends), 2, 20);
        verifies("   with the person still there", float(r.person(a.place).here && r.person(a.place).life > 1), 1, 1);
    }
    std::printf("== a retake ==\n");
    {
        // one site in the middle, and the ways into it from both ends
        std::vector<DrillPlan> plans;
        DrillPlan keep;
        keep.site = "A", keep.defense = true, keep.start = {2900, 2000, 0};
        keep.spike = SpikeSpot{{300, 1200, 0}, 0, 45};
        for (const Vec3& p : {Vec3{900, 1700, 0}, {-500, 1500, 0}, {1000, 600, 0}, {100, 2100, 0}, {-400, 700, 0}, {700, 2200, 0}, {600, 300, 0}}) {
            DrillSpot s;
            s.pos = p, s.yaw = std::atan2(p.y - 1200, p.x - 300);
            keep.spots.push_back(s);
        }
        plans.push_back(keep);
        for (const Vec3& p : {Vec3{-2800, 1900, 0}, {-2800, -1500, 0}, {2900, -1800, 0}, {2900, 500, 0}, {-2800, 300, 0}, {1500, -2200, 0}}) {
            DrillPlan q;
            q.site = "A", q.start = p;
            q.spots = keep.spots;
            plans.push_back(q);
        }
        RoomSettings s;
        s.retake = true;
        {
            Room r(starts(), world, ways, s, 5, &plans);
            verifies("a map with retakes plays them", float(r.retake() != nullptr), 1, 1);
            r.step();
            int there = 0;
            bool mates = true, kept = true;
            for (size_t i = 0; i < r.bots.list.size(); i++) there += r.bots.list[i].alive;
            for (size_t i = 0; i < 10; i++)
                if (RetakeMatch::sideOf(i) == r.retake()->attackers()) kept &= flat(r.bots.list[i].j.pos, r.retake()->planted().pos()) < 3300;
            verifies("five on each side, and nobody more", float(there), 10, 10);
            verifies("   the attackers in the site, or near it", float(kept), 1, 1);
            int rounds = 0, defused = 0, exploded = 0, killed = 0, last = 0, back = 0, most = 0;
            bool follows = true, ends = false, spent = false, full = true;
            std::array<bool, 13> dead{};
            int winner = -1;
            for (int k = 0; k < 128 * 60 * 40 && !r.over(); k++) {
                r.step();
                for (const BotKill& q : r.bots.kills) mates &= RetakeMatch::sideOf(size_t(q.by)) != RetakeMatch::sideOf(size_t(q.who));
                r.bots.shots.clear(), r.bots.steps.clear(), r.bots.kills.clear();
                const RetakeMatch& m = *r.retake();
                if (m.round() != last) {
                    last = m.round(), rounds++, dead = {}, spent = false;
                    if (winner >= 0) follows &= m.attackers() == winner;
                }
                if (m.wait() > .2f && m.wait() < .3f)
                    for (size_t i = 0; i < 10; i++) full &= r.bots.list[i].alive;
                for (size_t i = 0; i < 10; i++) {
                    const bool on = r.bots.list[i].alive;
                    if (m.wait() <= 0 && !on) dead[i] = true;
                    else if (m.wait() <= 0 && on && dead[i]) back++;
                }
                if (m.end() && !std::exchange(spent, true)) {
                    winner = m.winner();
                    (m.end() == RetakeMatch::Defused ? defused : m.end() == RetakeMatch::Exploded ? exploded : killed)++;
                }
                most = std::max(m.won(0), m.won(1));
                ends = m.ended();
            }
            std::printf("     %d rounds: %d defused, %d exploded, %d with everybody of a side dead; %d to %d\n", rounds, defused, exploded, killed, r.retake()->won(0), r.retake()->won(1));
            verifies("the match ends, with thirteen or more", float(ends) * float(most), 13, 40);
            verifies("   and two ahead", float(std::abs(r.retake()->won(0) - r.retake()->won(1))), 2, 13);
            verifies("   the bots defuse", float(defused), 1, 60);
            verifies("   and both sides win rounds", float(std::min(defused, exploded + killed)), 1, 60);
            verifies("   who wins attacks next", float(follows), 1, 1);
            verifies("   and everybody is back in each one", float(full), 1, 1);
            verifies("nobody hits their own side", float(mates), 1, 1);
            verifies("nobody comes back in the same round", float(back), 0, 0);
        }
        {
            s.bots = false;
            Room r(starts(), world, ways, s, 6, &plans);
            Keys a{r, r.join()};
            run(r, 20, {&a});
            verifies("alone, the round waits for the other side", float(r.retake()->wait() > 0 && r.retake()->round() == 1), 1, 1);
            Keys b{r, r.join()};
            verifies("who comes goes to the side with fewer people", float(r.friends(size_t(a.place), size_t(b.place))), 0, 0);
            Keys c{r, r.join()}, d{r, r.join()};
            verifies("   the next two, one to each", float(r.friends(size_t(c.place), size_t(d.place))), 0, 0);
            r.leave(c.place), r.leave(d.place);
            run(r, 3, {&a, &b});
            verifies("nobody fires before the round begins", float(r.retake()->wait() > 0), 1, 1);
            while (r.retake()->wait() > 0) run(r, 1 / 128.f + 1e-5f, {&a, &b});
            Keys& takes = RetakeMatch::sideOf(size_t(a.place)) == r.retake()->attackers() ? b : a;
            Keys& keeps = &takes == &a ? b : a;
            Bot &t = r.bots.list[size_t(takes.place)], &q = r.bots.list[size_t(keeps.place)];
            const Vec3 spike = r.retake()->planted().pos();
            // far from the spike, and with the spike of its own side, the key does nothing
            takes.i.use = keeps.i.use = true;
            q.j.pos = spike + Vec3{80, 0, 0};
            run(r, 1, {&a, &b});
            verifies("who is far does not defuse, nor who planted", r.retake()->planted().progress(), 0, 0);
            t.j.pos = spike + Vec3{-80, 0, 0}, t.j.vel = {};
            takes.i.forward = 1;
            takes.i.fire = true;
            const int had = r.person(takes.place).bullets;
            run(r, 2, {&a, &b});
            verifies("who holds the key beside it defuses", r.retake()->planted().progress(), 1.5f, 2.1f);
            verifies("   without walking or firing", flat(t.j.pos, spike) + float(had - r.person(takes.place).bullets) * 100, 0, 130);
            takes.i.use = takes.i.fire = false, takes.i.forward = 0;
            run(r, .2f, {&a, &b});
            verifies("   and letting go loses it before the half", r.retake()->planted().progress(), 0, 0);
            // the other one dead: one touch
            Hit h;
            h.found = true, h.damage = 1000;
            r.bots.hitBy(takes.place, size_t(keeps.place), h, {1, 0, 0}, false);
            t.j.pos = spike + Vec3{-80, 0, 0}, t.j.vel = {};
            takes.i.use = true;
            run(r, .1f, {&a, &b});
            verifies("with the other side dead, one touch is enough", float(r.retake()->end() == RetakeMatch::Defused), 1, 1);
            verifies("   and the round is theirs", float(r.retake()->won(RetakeMatch::sideOf(size_t(takes.place)))), 1, 1);
            const uint8_t life = r.person(keeps.place).life;
            run(r, 6, {&a, &b});
            verifies("everybody is there for the next one", float(q.alive && t.alive && r.person(keeps.place).life != life && r.retake()->round() == 2), 1, 1);
            verifies("   and who won attacks", float(r.retake()->attackers() == RetakeMatch::sideOf(size_t(takes.place))), 1, 1);
            while (r.retake()->wait() > 0) run(r, 1 / 128.f + 1e-5f, {&a, &b});
            a.i.use = b.i.use = false;
            run(r, 46, {&a, &b});
            verifies("with nobody on it, it explodes", float(r.retake()->end() == RetakeMatch::Exploded), 1, 1);
            r.leave(takes.place);
            run(r, 10, {&keeps});
            verifies("with one side gone, it waits again", float(r.retake()->wait() > 0), 1, 1);
        }
        {
            s.bots = true;
            const std::vector<DrillPlan> none;
            verifies("a map without them plays a deathmatch", float(Room(starts(), world, ways, s, 7, &none).retake() == nullptr), 1, 1);
        }
    }
    std::printf("%s\n", failures ? "FAILED" : "all good");
    return failures != 0;
}
