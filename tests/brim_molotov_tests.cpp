#include "game/abilities/brimstone.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
static int failed=0;static void check(bool ok,const char* msg){std::printf("%s %s\n",ok?"OK":"FAIL",msg);failed+=!ok;}
void run(bool wall){World world;world.add({{-30000,-30000,-100},{30000,30000,0}});if(wall)world.add({{1000,-1500,0},{1100,1500,1500}});world.prepare();Player p;p.pos={0,0,1};p.onGround=true;Brimstone b;AbilityInput in;in.eye={0,0,165};in.look={1,0,0};
 auto step=[&](float sec){for(int i=0;i<int(std::lround(sec/kStep));i++){b.step(in,p,world,kStep);in.clicked={};}};
 in.clicked[AbilityQ]=true;step(1.2f);in.fire=true;step(.05f);in.fire=false;int bounces=0,impact=0;float firstX=0,lastX=0;bool firstStillFlying=false;size_t read=0;for(int i=0;i<1000;i++){b.step(in,p,world,kStep);for(;read<b.events.size();++read){const auto& e=b.events[read];if(e.name=="Q.bounce"){++bounces;if(bounces==1){firstX=e.at.x;firstStillFlying=std::any_of(b.thrown.begin(),b.thrown.end(),[](const auto& t){return t.slot==AbilityQ;});}}if(e.name=="Q.impact"){++impact;lastX=e.at.x;}}if(impact)break;}
 check(bounces>=2,wall?"wall then floor rebounds before detonation":"multiple horizontal rebounds before detonation");check(firstStillFlying,"first bounce preserves projectile and effect");check(impact==1,"one eventual impact");check(std::any_of(b.events.begin(),b.events.end(),[](const auto& e){return e.name=="Q.open";}),"fire opens at final stop");check(wall?lastX<firstX: lastX>firstX+100,"lineup does not end at first collision");}
int main(){run(false);run(true);return failed;}