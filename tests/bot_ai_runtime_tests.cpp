#include "game/drills/custom_duel.h"
#include "game/deathmatch/deathmatch.h"
#include "game/modes/ranks.h"
#include "game/maps/ways.h"
#include <cstdio>
#include <cmath>
#include <map>
#include <algorithm>
static BotSkeleton skeleton(){BotSkeleton e;e.names={"Root"};e.parents={-1};e.boxes={{0,Body,{0,0,100},{0,0,130},20},{0,Head,{0,0,165},{0,0,165},12}};const Bone o{{},{},{1,1,1}};for(auto& body:e.base)body={o};e.add("Idle_LB",{0,1,{0},{{{o}},{{o}}}});return e;}
struct Metrics{float distance=0,moving=0,crouch=0,fighting=0,unknown=0,firstSight=-1,firstShot=-1;int shots=0,kills=0,changes=0;Vec3 start{};bool started=false;};
void bag(Metrics& a,const Bots& b,float t,std::map<size_t,std::pair<Vec3,bool>>& previous){
 for(size_t i=0;i<b.list.size();i++){const auto& x=b.list[i];auto prior=previous.find(i);if(x.alive&&x.exists){if(!a.started){a.started=true;a.start=x.j.pos;}if(prior!=previous.end()&&prior->second.second){Vec3 delta=x.j.pos-prior->second.first;float dist=std::hypot(delta.x,delta.y);if(dist<60)a.distance+=dist;}
 if(horizontalSpeed(x.j)>35)a.moving+=kStep;if(x.j.height<175)a.crouch+=kStep;if(x.fights())a.fighting+=kStep;if(!x.seesPlayer&&x.aware)a.unknown+=kStep;if(a.firstSight<0&&x.seesPlayer&&x.aware)a.firstSight=t;}
 previous[i]={x.j.pos,x.alive&&x.exists};}
 if(a.firstShot<0&&!b.shots.empty())a.firstShot=t;a.shots+=int(b.shots.size());a.kills+=int(b.kills.size());
}
Metrics duel(int rank,bool moves,bool detour){
 World w;w.add({{-1800,-1800,-50},{1800,1800,0}});if(detour)w.add({{-20,-450,0},{20,450,400}});w.prepare();
 DuelConfig c{{-600,0,0},{600,0,0},0,3.1415926f,true,rank,moves};
 auto nav=std::make_shared<Ways>();if(detour)nav->find(w,{c.playerStart,c.botStart},720);
 CustomDuel mode(c,w,detour?nav:nullptr);Bots bots;bots.init(skeleton(),{});bots.pilot=&mode;bots.rules=CustomDuel::place(c).bots;applyRank(bots.rules,rank);bots.reset(17);mode.reset(17);Player player;player.pos=c.playerStart+Vec3{0,0,1};player.onGround=true;MovementSettings mov;Metrics a;std::map<size_t,std::pair<Vec3,bool>> prev;
 for(int n=0;n<int(10/kStep);n++){mode.confine(player);bots.rules.shootBack=!mode.holds();bots.step(w,player,mov);bag(a,bots,float(n)*kStep,prev);bots.shots.clear();bots.kills.clear();bots.steps.clear();}
 return a;
}
std::vector<FreeStart> starts(){std::vector<FreeStart> r;for(int x=0;x<7;x++)for(int y=0;y<5;y++)r.push_back({{-2700.f+900*x,-1800.f+900*y,0},{0,1.5f,3},(x+y)%2==0});return r;}
void build(World& w){w.add({{-3500,-2600,-50},{3500,2600,0}});for(int x=0;x<3;x++)for(int y=0;y<3;y++){float px=-2000+1800*x,py=-1400+1300*y;w.add({{px,py,0},{px+600,py+60,400}});w.add({{px,py,0},{px+60,py+500,400}});}w.prepare();}
Metrics dm(int rank,const World& w,const std::shared_ptr<const Ways>& nav){Deathmatch game(starts(),w,nav,40);Bots bots;bots.pilot=&game;bots.init(skeleton(),{});bots.rules=Deathmatch::place().bots;applyRank(bots.rules,rank);bots.rules.playerOut=true;game.setRank(rank);bots.reset(17);game.reset(17);Player p;p.pos={0,0,-5000};MovementSettings mov;Metrics a;std::map<size_t,std::pair<Vec3,bool>> previous;
 for(int i=0;i<int(24/kStep);i++){bots.step(w,p,mov);bag(a,bots,float(i)*kStep,previous);bots.kills.clear();bots.shots.clear();bots.steps.clear();}return a;}
void show(const char* mode,int rank,bool moves,const Metrics&a){std::printf("%s,%d,%d,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%d,%.1f,%.1f\n",mode,rank,moves,a.distance,a.moving,a.crouch,a.fighting,a.unknown,a.firstSight,a.firstShot,a.shots,a.kills,a.start.x,a.start.y);}
int main(){std::printf("mode,rank,moves,cm,moving_s,crouch_s,fight_s,aware_unseen_s,first_sight_s,first_shot_s,shots,kills,start_x,start_y\n");Metrics a[3],s[3],o[3],d[3];int ranks[]={0,5,8};World map;build(map);auto nav=std::make_shared<Ways>();nav->find(map,{starts()[0].feet});for(int i=0;i<3;i++){int rank=ranks[i];a[i]=duel(rank,true,false);show("duel-open",rank,true,a[i]);s[i]=duel(rank,false,false);show("duel-static",rank,false,s[i]);o[i]=duel(rank,true,true);show("duel-detour",rank,true,o[i]);d[i]=dm(rank,map,nav);show("deathmatch",rank,true,d[i]);}
 int failed=0;auto check=[&](bool b,const char*n){std::printf("%s %s\n",b?"PASS":"FAIL",n);failed+=!b;};
 check(a[0].started&&a[1].started&&a[2].started&&a[0].start.x==a[1].start.x&&a[1].start.x==a[2].start.x,"same seeded selected 1v1 spawn across ranks");
 check(a[0].firstShot>0&&a[1].firstShot>0&&a[2].firstShot>0&&a[0].firstShot>a[2].firstShot,"actual native first shot reaction differs from Iron to Radiant");
 check(std::abs(a[0].distance-a[1].distance)>20&&std::abs(a[1].distance-a[2].distance)>20,"observed native 0/5/8 movement distance differs");
 check(s[0].distance<2&&s[1].distance<2&&s[2].distance<2&&s[0].shots>0&&s[1].shots>0&&s[2].shots>0,"movement disabled remains stationary and still fires at all ranks");
 check(o[0].distance>100&&o[1].distance>100&&o[2].distance>100&&o[0].firstSight>0&&o[1].firstSight>0&&o[2].firstSight>0,"actual obstacle detour navigated before sight and valid fight");
 check(d[0].started&&d[1].started&&d[2].started&&d[0].shots>0&&d[1].shots>0&&d[2].shots>0&&d[0].distance>100&&d[1].distance>100&&d[2].distance>100,"actual Deathmatch 13 bots roam and fight at each selected rank");
 check(std::abs(d[0].distance-d[1].distance)>50&&std::abs(d[1].distance-d[2].distance)>50,"same seeded Deathmatch total path distance differs across ranks");
 std::printf("%d failures\n",failed);return failed!=0;}

