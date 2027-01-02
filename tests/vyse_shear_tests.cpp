#include "game/abilities/vyse.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
static int fails=0;
void check(const char* s,bool b){std::printf("%s %s\n",b?"ok":"FAIL",s);fails+=!b;}
struct Fixture{
 World w;Player p;Vyse kit;AbilityInput in;
 Fixture(bool opposite=true){w.add({{-3000,-3000,-50},{3000,3000,0}});w.add({{300,-1200,0},{340,1200,500}});if(opposite)w.add({{-500,-1200,0},{-460,1200,500}});w.prepare();p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}
 void run(float t){for(int i=0;i<int(std::lround(t/kStep));i++){kit.step(in,p,w,kStep);in.clicked={};}}
 void equip(){in.clicked[AbilityQ]=true;run(.85f);}
 void place(){in.fire=true;run(.025f);in.fire=false;run(2.25f);}
 bool event(const char* n){return std::any_of(kit.events.begin(),kit.events.end(),[&](const auto& e){return e.name==n;});}
 Vec3 middle(){auto w=kit.wires.front();Vec3 p=(w.from+w.to)*.5f;p.z=0;return p;}
};
int main(){
 {Fixture s;s.equip();check("Q valid wall preview exact footprint",!s.kit.wires.empty());if(s.kit.wires.empty())return 1;s.place();check("No wall before enemy enters, armed after two seconds",s.event("Q.arm")&&s.kit.solidWalls.empty());
  auto p=s.middle();s.kit.observeBots({p+Vec3{0,160,0}});s.run(.05);s.kit.observeBots({p+Vec3{0,50,0}});s.run(.05);check("Entry warning without materialized wall",s.event("Q.warning")&&!s.event("Q.trigger"));s.kit.observeBots({p+Vec3{0,65,0}});s.run(.05);check("Exit hysteresis retains target at 65uu",!s.event("Q.trigger"));s.kit.observeBots({p+Vec3{0,160,0}});s.run(.05);check("11.08 baited same-side exit fires trigger",s.event("Q.trigger")&&s.kit.solidWalls.empty());
  s.run(.35);check("No collision before native rise",s.kit.solidWalls.empty());s.run(.23);check("Native progressive collision",!s.kit.solidWalls.empty()&&s.kit.solidWalls[0].height>0&&s.kit.solidWalls[0].height<274);s.run(.35);
  check("Native fully risen wall height 274",s.kit.solidWalls.size()==1&&std::abs(s.kit.solidWalls[0].height-274)<1);
  if(!s.kit.solidWalls.empty()){const auto& wall=s.kit.solidWalls[0];auto t=std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto&t){return t.slot==AbilityQ;});check("Original endpoint pivot and local -Y scale align to collision",t!=s.kit.thrown.end()&&std::abs(dot(t->vel,wall.along))<.001&&std::abs(t->worldStretch.y*1198.52f-2*wall.halfLength)<1&&std::hypot(t->pos.x-wall.center.x,t->pos.y-wall.center.y)>wall.halfLength-1);}
  s.run(6.1);check("Collision and bullet blocking cleared",s.kit.solidWalls.empty()&&s.kit.bulletBarriers.empty());}
 {Fixture s;s.equip();s.place();auto p=s.middle();s.kit.observeBots({p+Vec3{0,180,0}});s.run(.05);s.kit.observeBots({p-Vec3{0,180,0}});s.run(kStep);check("Fast sweep across entire trigger zone registers",s.event("Q.trigger"));}
 {Fixture s(false);s.equip();check("Supported single vertical anchor extends to 12m without opposite wall",!s.kit.wires.empty());if(!s.kit.wires.empty()){auto w=s.kit.wires.front();check("Maximum placement length 1200",std::abs(std::hypot(w.to.x-w.from.x,w.to.y-w.from.y)-1200)<.1);}}
 return fails?1:0;}