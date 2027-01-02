#include "game/team/deathmatch.h"
#include "game/maps/arenas.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cstdio>
#include <set>

int main() {
    int errors = 0;
    auto check = [&](bool ok, const char* text) {
        std::printf("%s %s\n", ok ? "ok" : "FAIL", text);
        errors += !ok;
    };
    World world;
    world.add(Box{{-2400,-1800,-50}, {2400,1800,0}});
    world.prepare();
    auto ways = std::make_shared<Ways>();
    ways->find(world, {{}});
    for (bool team : {false,true}) {
        Bots bots;
        Player me;
        float life = 150;
        LocalDeathmatch game(world, ways, bots, me, life, team);
        BotSkeleton sk;
        sk.names = {"Root"};
        sk.parents = {-1};
        const Bone root{{}, {}, {1,1,1}};
        for (auto& body : sk.base) body = {root};
        sk.boxes = {{0, Body, {0,0,90}, {0,0,132}, 18}};
        sk.add("Idle_LB", {0,1,{0},{{{root}},{{root}}}});
        bots.init(sk, {});
        bots.pilot = &game;
        bots.agents.assign(14, 0);
        bots.rules = game.place().bots;
        game.reset(7);
        me.pos = game.place().start;
        for (int i=0; i<20; ++i) bots.step(world,me,{});
        std::set<int> ids;
        for (auto& b : bots.list) ids.insert(b.agent);
        check(bots.list.size() == (team ? 9 : 13) && ids.size() == bots.list.size(), "distinct combatants");
        check(std::count_if(bots.list.begin(),bots.list.end(),[](auto& b){return b.ally;}) == (team ? 4 : 0), "sides");
        game.frag(1);
        check(game.score()->second == 0 && game.score()->first == 0, "no points in countdown");
        game.tick(3);
        auto& victim = bots.list.back();
        victim.j.pos = {};
        victim.alive = false;
        life = 40;
        me.pos = {1000,0,0};
        game.died(bots.list.size()-1);
        game.frag(-1);
        game.tick(.1f);
        check(life == 40 && game.packs().size() == 1, "no automatic heal on kill");
        me.pos = {};
        game.tick(.1f);
        check(life == 150 && game.packs().empty() && game.healed() == 1, "picked up exactly once");
        game.died(bots.list.size()-1);
        game.tick(6.1f);
        check(game.packs().empty(), "expires after six seconds");
        game.playerDied();
        game.tick(1);
        check(!game.over(), "respawn delay");
        game.tick(.6f);
        check(game.over(), "player can return");
        game.playerBack();
        check(!game.over() && game.number() == 1 && game.seats()[0].deaths == 1, "respawn preserves score");
        for (int i=0; i<99; ++i) game.frag(i%2 && team ? 0 : -1);
        game.frag(6);
        check(game.finished() && game.news().good && game.score()->first == 100 && !game.score()->second, "win, score capped");
        game.reset(9);
        check(!game.finished() && game.packs().empty() && !game.number(), "full restart");
        game.tick(3);
        for (int i=0; i<99; ++i) game.frag(5);
        game.frag(6);
        check(game.finished() == team, "FFA does not pool enemy points");
        game.frag(5);
        check(game.finished() && !game.news().good && game.score()->second == 100, "opponent wins");
        game.reset(12);
        game.tick(3);
        applyRank(bots.rules, 8);
        bots.rise();
        bots.reset(7);
        for(int i=0;i<800;++i) bots.step(world,me,{});
        bool duel = false, friendly = false;
        for(auto& shot : bots.shots) if (shot.foe >= 0) {
            duel = true;
            friendly |= shot.who == shot.foe || (team && (shot.who < 4) == (shot.foe < 4));
        }
        check(duel && !friendly, "AI duels without self or friendly hits");
    }
    for (const auto& map:Arenas::maps) {
        World geometry;
        geometry.add(Box{{-map.half,-map.side,-80},{map.half,map.side,0}});
        Arenas::each(map,[&](Arenas::Cover r) {
            geometry.add(Box{{r.x-r.w/2,r.y-r.d/2,0},{r.x+r.w/2,r.y+r.d/2,r.h}});
        });
        geometry.prepare();
        auto nav=std::make_shared<Ways>();
        nav->find(geometry,{{-map.half+270,0,1}});
        Bots bots;
        Player me;
        float life=150;
        LocalDeathmatch one(geometry,nav,bots,me,life,false,true,map.half);
        one.reset(9);
        bool works=one.place().bots.living==1 && one.seats().size()==2;
        for(int i=0;i<19;++i) {
            auto mine=one.place().start;
            auto bot=one.appear(0,{},mine);
            if(!bot || one.appear(1,{},mine) || nav->walk(geometry,mine,*bot,8000).empty() ||
                mine.x*bot->x>=0 || ((mine.x>0)!=(i%2==1))) { works=false; break; }
            one.tick(3.1f);
            if(i%2) one.playerDied();
            one.frag(i%2 ? 0 : -1);
            one.frag(-1);
            if(i<18) {
                works &= one.between() && !one.over() && !one.finished();
                one.tick(1.3f);
                works &= one.over();
                one.playerBack();
            }
        }
        check(works && one.finished() && one.news().good && one.score()->first==10 &&
              one.score()->second==9 && one.packs().empty(), map.title);
    }
    return errors ? 1 : 0;
}
