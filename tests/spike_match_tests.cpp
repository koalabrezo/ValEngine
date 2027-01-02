#include "game/team/spike_match.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cstdio>

namespace {
    int failures = 0;
    void check(bool ok, const char* name) {
        std::printf("%s %s\n", ok ? "ok" : "FAIL", name);
        failures += !ok;
    }

    struct Match {
        World map;
        Bots bots;
        Player human;
        std::shared_ptr<Ways> ways = std::make_shared<Ways>();
        SpikeMatch game;
        explicit Match(bool defend = false) : game(map, ways, bots, human, defend) {
            map.add(Box{{-2400, -1800, -50}, {2400, 1800, 0}});
            map.prepare();
            ways->find(map, {{}});
            std::vector<Vec3> spawns;
            for (float x : {-1500.f, 1500.f})
                for (int j = -2; j <= 2; ++j) spawns.push_back({x, 225.f * j, 1});
            check(!game.configure({}, {}), "rejects a map without spawn data");
            check(game.configure(spawns, {{"Room", "A", {-300, -300, -10}, {300, 300, 100}}}), "playable plant site");
            BotSkeleton sk;
            sk.names = {"Root"};
            sk.parents = {-1};
            const Bone root{{}, {}, {1, 1, 1}};
            for (auto& body : sk.base) body = {root};
            sk.boxes = {{0, Body, {0, 0, 90}, {0, 0, 132}, 18}};
            sk.add("Idle_LB", {0, 1, {0}, {{{root}}, {{root}}}});
            bots.init(sk, {});
            bots.pilot = &game;
            bots.agents.assign(12, 0);
            game.reset(7);
            begin();
        }
        void begin() {
            bots.reset(7);
            bots.rise();
            bots.rules = game.place().bots;
            human = {};
            human.pos = game.place().start;
            human.onGround = true;
            for (int n = 0; n < 20; ++n) bots.step(map, human, {});
            game.tick(3);
        }
        void dead(size_t k) {
            bots.list[k].alive = false;
            game.died(k);
        }
        void deadHuman() {
            game.playerDied();
            bots.fall(human, 0, 0, BotGun::Classic, Body, {1, 0, 0}, -1, 0);
        }
        void eliminate(bool ours) {
            if (ours) deadHuman();
            for (size_t i = 0; i < bots.list.size(); ++i)
                if (bots.list[i].ally == ours) dead(i);
        }
        void hold(int steps) {
            for (int j = 0; j < steps; ++j) {
                game.holdPlant(.7f);
                game.tick(kStep);
            }
        }
        void advance() {
            game.tick(7);
            if (game.over()) {
                game.playerBack();
                begin();
            }
        }
    };
}

int main() {
    {
        Match m;
        auto& g = m.game;
        const auto firstRoster = m.bots.roster;
        check(g.attacks() && g.round() == 1 && g.remaining() == 5 && m.bots.list.size() == 9 &&
              std::count_if(m.bots.list.begin(), m.bots.list.end(), [](const Bot& b) { return b.alive && b.ally; }) == 4,
              "one human, four friendly bots, five opponents");
        check(firstRoster.size() == 9 && firstRoster.front() >= 0, "pins the nine agent slots");
        check(g.carrying() && !g.canPlant(), "cannot plant at spawn");
        check(g.knownSpike() && g.knownSpike()->x == m.human.pos.x, "map follows carrier, not planned site");
        m.human.pos = {};
        m.human.onGround = false;
        check(!g.canPlant(), "cannot plant in the air");
        m.human.onGround = true;
        m.hold(128);
        check(g.progress() == .25f && !g.spike(), "plant progress");
        g.tick(kStep);
        check(g.progress() == 0, "release cancels the plant");
        m.hold(512);
        check(g.spike() && g.spike()->ours() && !g.canPlant(), "four seconds to plant");
        m.eliminate(true);
        g.tick(1);
        check(!g.holds() && g.spike() && !g.spike()->half(), "killing all attackers does not defuse");
        g.tick(44);
        check(g.news().good && g.score()->first == 1, "detonation wins for attackers");
        m.advance();
        check(firstRoster == m.bots.roster, "bot roster persists between rounds");
        check(g.round() == 2 && !g.spike() && g.carrying() && g.remaining() == 5, "fresh round after blast");
        g.tick(100);
        check(g.score()->second == 1 && !g.news().good, "unplanted timeout wins for defense");
    }
    {
        Match m(true);
        auto& g = m.game;
        check(!g.attacks() && !g.carrying() && !g.canPlant(), "can start on defense");
        check(!g.knownSpike(), "defenders cannot track an enemy carrier");
        Bot& carrier = m.bots.list[4];
        carrier.j.pos = {};
        carrier.j.onGround = true;
        g.tick(4);
        check(g.spike() && !g.spike()->ours(), "enemy bot plants");
        check(g.knownSpike() && g.spike() && g.knownSpike()->y == g.spike()->pos().y, "planted objective visible on defense");
        m.eliminate(false);
        m.human.pos = {};
        if (g.spike()) {
            g.spike()->hold(Spike::kPlayer);
            g.tick(3.75f);
            g.tick(.1f);
            check(g.spike()->progress() == Spike::kHalf && g.score()->first == 0, "half defuse checkpoint");
            g.spike()->hold(Spike::kPlayer);
            g.tick(3.5f);
            check(g.score()->first == 1 && g.news().good, "human defuses after final enemy dies");
        }
    }
    {
        Match m;
        auto& g = m.game;
        check(!g.takeOver(0) && g.spectator(0, false) == -1, "cannot take over while alive");
        m.human.pos = {};
        m.deadHuman();
        auto& a = m.bots.list[0];
        a.j.pos = {};
        a.j.onGround = true;
        a.life = 37;
        a.magazine = 6;
        g.tick(kStep);
        check(!g.carrying() && !g.holds(), "death drops spike and match continues");
        check(g.spectator(-1, false) == 0 && g.spectator(0, true) == 1 && g.spectator(3, true) == 0, "cycle and wrap");
        m.dead(1);
        check(g.spectator(0, -1) == 3 && g.spectator(2, -1) == 0 && g.spectator(3, -1) == 2, "previous wraps and skips fallen allies");
        check(g.spectator(1, false) == 2 && !g.takeOver(1) && !g.takeOver(4) && !g.takeOver(-1), "skip dead and refuse enemy slots");
        check(g.takeOver(0) && g.carrying() && !a.alive && !a.exists && !m.bots.fallen && m.human.pos.x == 0 &&
              a.life == 37 && a.magazine == 6, "take over carrier without duplicating body or losing gear");
        m.human.pos.y = 25;
        check(g.knownSpike() && g.knownSpike()->y == 25, "map follows the controlled ally");
        check(!g.takeOver(2) && !g.appear(0, m.bots.list, {}), "no cloning or instant second takeover");
        m.hold(512);
        check(g.spike() && g.spike()->ours(), "controlled carrier completes plant");
        m.bots.list[5].j.pos = {};
        m.bots.list[5].j.onGround = true;
        g.tick(7);
        check(g.score()->second == 1, "opposing bot defuses");
        m.advance();
        check(g.round() == 2 && g.carrying() && m.bots.list[0].alive && g.spectator(0, false) == -1, "original player and allies restored");
    }
    {
        Match m(true);
        auto& g = m.game;
        m.bots.list[4].j.pos = {};
        m.bots.list[4].j.onGround = true;
        g.tick(4);
        m.deadHuman();
        m.bots.list[2].j.pos = {};
        m.bots.list[2].j.onGround = true;
        g.tick(2);
        check(g.spike() && g.spike()->holder() == 2, "ally defusing");
        if (g.spike()) {
            check(g.takeOver(2) && g.spike()->holder() == Spike::kPlayer, "defuser transfers to human");
            g.spike()->hold(Spike::kPlayer);
            g.tick(5);
            check(g.news().good, "continued hold retains partial defuse");
        }
    }
    {
        Match m;
        auto& g = m.game;
        for (int round = 1; round <= 25; ++round) {
            if (round == 12) check(g.attacks(), "attack through round 12");
            if (round == 13) check(!g.attacks() && g.place().start.x < 0 && !g.carrying(), "switch spawns and roles at half");
            if (round == 25) check(g.score() == std::pair{12, 12}, "12-12 deciding round");
            m.eliminate(round % 2 == 0);
            g.tick(kStep);
            m.advance();
        }
        check(g.finished() && g.holds() && !g.over() && g.round() == 25 && g.score() == std::pair{13, 12}, "13-12 final stays on screen");
        g.reset(5);
        check(!g.finished() && g.round() == 1 && g.attacks() && g.score() == std::pair{0, 0}, "restart clears match state");
        m.begin();
        for (int i = 0; i < 13; ++i) {
            m.eliminate(true);
            g.tick(kStep);
            m.advance();
        }
        check(g.finished() && g.score() == std::pair{0, 13} && g.round() == 13, "0-13 stops at the first possible clinch");
    }
    {
        Match m;
        auto& b = m.bots;
        const Vec3 from = b.list[0].j.pos + Vec3{100, 0, 105};
        check(!b.aimAt(from, {-1, 0, 0}, 200).found, "human cannot hit ally");
        m.deadHuman();
        for (int n = 0; n < 128 * 15; ++n) b.step(m.map, m.human, {});
        bool friendsFire = false, enemiesFire = false, clean = true, kill = false;
        for (const BotShot& shot : b.shots) {
            if (shot.foe < 0) { clean = false; continue; }
            const bool ally = b.list[size_t(shot.who)].ally;
            clean &= ally != b.list[size_t(shot.foe)].ally;
            friendsFire |= ally;
            enemiesFire |= !ally;
            if (shot.hits >= 0) clean &= ally != b.list[size_t(shot.hits)].ally;
            clean &= shot.damage == 0;
            kill |= shot.kills;
        }
        check(friendsFire && enemiesFire && clean && kill, "bots fight across teams, never shoot fallen player or allies");
        auto low = b.rules, high = b.rules;
        applyRank(low, 0);
        applyRank(high, 8);
        check(low.reaction > high.reaction && low.error > high.error, "difficulty affects reaction and accuracy");
    }
    return failures ? 1 : 0;
}
