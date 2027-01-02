#include "game/drills/custom_duel.h"
#include <cstdio>
#include <cmath>
static int failures=0;
static void ck(const char* s,bool ok){printf("%s %s\n",ok?"OK":"FAIL",s);failures+=!ok;}
static BotSkeleton skeleton(){
 BotSkeleton e;e.names={"Root"};e.parents={-1};e.boxes={{0,Body,{0,0,100},{0,0,130},20},{0,Head,{0,0,165},{0,0,165},12}};
 const Bone o{{},{},{1,1,1}};for(auto& body:e.base)body={o};e.add("Idle_LB",{0,1,{0},{{{o}},{{o}}}});return e;
}
int main(){
 World w;w.add({{-2000,-2000,-50},{2000,2000,0}});w.add({{900,700,0},{1100,900,250}});w.add({{0,900,110},{200,1100,150}});w.prepare();
 DuelConfig c{{-600,0,0},{600,0,0},.1f,3.12f,true};
 ck("valid open map points",validateDuelConfig(c,w,{}).empty());
 auto bad=c;bad.playerStart={4000,0,0};ck("floorless point refused",!validateDuelConfig(bad,w,{}).empty());
 bad=c;bad.playerStart={1000,800,0};ck("inside box refused",!validateDuelConfig(bad,w,{}).empty());
 bad=c;bad.playerStart={100,1000,0};ck("ceiling clearance refused",!validateDuelConfig(bad,w,{}).empty());
 World slab;slab.add({{-900,-900,-50},{900,900,0}});slab.add({{-300,-300,360},{300,300,400}});slab.prepare();ck("thin slab underside refused",!validateDuelSpawn({0,0,363},slab,{}).empty());ck("thin slab top accepted",validateDuelSpawn({0,0,403},slab,{}).empty());
 bad=c;bad.playerStart={1000,800,250};ck("elevated structure accepted",validateDuelConfig(bad,w,{}).empty());
 bad=c;bad.playerStart={650,0,0};ck("overlapping spawns refused",!validateDuelConfig(bad,w,{}).empty());
 std::vector<FallZone> zones{FallZone::fromBox({{-650,-75,-20},{-550,75,210}})};
 ck("death volume refused",!validateDuelConfig(c,w,zones).empty());
 ck("visible valid points duel without nav",canDuelNavigate(c,w,nullptr));
 World split;split.add({{-1000,-1000,-50},{1000,1000,0}});split.add({{-20,-1100,-10},{20,1100,400}});split.prepare();
 auto navSplit=std::make_shared<Ways>();navSplit->find(split,{c.playerStart,c.botStart},100);
 ck("closed partition cannot duel",!canDuelNavigate(c,split,navSplit.get()));
 World detour;detour.add({{-1200,-1200,-50},{1200,1200,0}});detour.add({{-20,-450,0},{20,450,400}});detour.prepare();
 auto nav=std::make_shared<Ways>();nav->find(detour,{c.playerStart,c.botStart},750);
 ck("occluded positions with route accepted",canDuelNavigate(c,detour,nav.get()));
 CustomDuel duel(c,w);Bots bots;bots.init(skeleton(),{});bots.pilot=&duel;bots.rules=CustomDuel::place(c).bots;bots.reset(3);duel.reset(3);
 Player p;p.pos=c.playerStart+Vec3{0,0,1};p.onGround=true;MovementSettings mov;
 auto run=[&](float secs){for(int n=0;n<int(std::lround(secs/kStep));n++){duel.confine(p);bots.rules.shootBack=!duel.holds();bots.step(w,p,mov);}};
 run(.2);ck("single bot at exact selected location",bots.list.size()==1&&bots.list[0].alive&&std::hypot(bots.list[0].j.pos.x-c.botStart.x,bots.list[0].j.pos.y-c.botStart.y)<2);
 ck("selected bot facing honoured",bots.list.size()==1&&fabs(bots.list[0].yaw-c.botYaw)<.02f);
 ck("countdown starts after bot spawns",duel.holds());run(1.1);ck("duel becomes live",!duel.holds());
 ck("native bot rules shoot and move",bots.rules.living==1&&bots.rules.shootBack&&bots.rules.mode==Blended);
 bots.abilityDamage(0,500.f,p.pos);ck("real native damage marks bot dead",!bots.list[0].alive);duel.died(0);ck("one win only",duel.score()->first==1&&duel.score()->second==0);duel.playerDied();ck("late lethal cannot double-count result",duel.score()->second==0);
 std::vector<Bot> empty;ck("no independent bot respawn",!duel.appear(1,empty,{}).has_value()&&!duel.appear(0,empty,{}).has_value());
 run(1.1);ck("win resets after between interval",duel.over());
 bots.reset(4);duel.playerBack();run(.2);ck("round keeps score and exact bot spawn",duel.score()->first==1&&bots.list.size()==1&&bots.list[0].alive&&fabs(bots.list[0].j.pos.x-c.botStart.x)<2);
 run(1.1);duel.playerDied();run(1.1);ck("player death scores loss and ends",duel.over()&&duel.score()->second==1);
 auto next=c;next.botStart={-100,500,0};next.skillsEnabled=false;
 CustomDuel changed(next,w);ck("reconfiguration preserves requested config",changed.config().botStart.y==500&&!changed.config().skillsEnabled);
 ck("new round start exact player feet and yaw",changed.roundStart()->first.x==next.playerStart.x&&changed.roundStart()->second==next.playerYaw);
 ck("spawn guard rejects slot >0",!changed.appear(1,empty,{}));
 ck("spawn accepts slot 0 exactly once",changed.appear(0,empty,{}).has_value()&&!changed.appear(0,empty,{}).has_value());
 return failures;
}
