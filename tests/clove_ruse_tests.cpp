#include "game/abilities/clove.h"
#include "game/abilities/map_target.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <string_view>
int fail=0;void check(bool b,const char* s){std::printf("%s %s\n",b?"PASS":"FAIL",s);fail+=!b;}
struct Session{World w;Player p;AbilityInput in;Clove c;Session(){w.add({{-12000,-12000,-50},{12000,12000,0}});w.prepare();p.pos={0,0,0};p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}void run(float t){for(int i=0;i<int(std::lround(t/kStep));++i){c.step(in,p,w,kStep);in.clicked={};}}void choose(AbilityKey k){in.clicked[k]=true;run(.7f);}void tap(){in.fire=true;run(.03f);in.fire=false;run(.03f);}void alt(){in.burst=true;run(.03f);in.burst=false;run(.03f);}int events(std::string_view n){return int(std::count_if(c.events.begin(),c.events.end(),[&](auto& e){return e.name==n;}));}};
int main(){
 Session s;s.choose(AbilityE);check(std::abs(s.c.mapWidgetScale()*1024-716.8f)<.01f,"alive input scale 716.8 design px");
 const auto& proj=*mapProjection("Ascent");auto nearValue=proj.unproject(proj.project({500,0,0}));auto farValue=proj.unproject(proj.project({5900,0,0}));
 s.in.mapTarget=mapFloor(s.w,farValue,0);s.tap();s.in.mapTarget=mapFloor(s.w,nearValue,0);s.tap();check(s.c.mapMarks().size()==2,"two legal ground marks");
 s.p.pos={-500,0,0};s.run(.02f);check(s.c.mapMarks().size()==1&&std::abs(s.c.mapMarks()[0].x-nearValue.x)<.01f,"walking away drops only stale mark");
 s.alt();check(s.c.slots[AbilityE].charges==1&&s.events("E.incoming")==1,"cast spends precisely one retained mark");s.run(1.05f);check(s.c.clouds.size()==1,"valid smoke opens after one second");
 Session reject;reject.choose(AbilityE);reject.in.mapTarget=farValue;reject.tap();reject.p.pos={-500,0,0};reject.run(.02f);reject.alt();check(reject.c.mapMarks().empty()&&reject.c.slots[AbilityE].charges==2&&reject.events("E.incoming")==0&&reject.c.mapTargeting(),"all stale marks cannot cast or spend charges");
 Session dead;dead.c.onDeath({0,0,0});dead.choose(AbilityE);check(std::abs(dead.c.mapWidgetScale()*1024-420.f)<.01f,"postdeath map and input same 420 px");check(dead.c.mapRange()==4250&&dead.c.slots[AbilityE].charges==1,"postdeath radius/charge intact");dead.p.pos={6000,0,0};dead.in.mapTarget={Vec3{4300,0,0}};dead.tap();check(!dead.c.mapTargetValid()&&dead.c.mapMarks().empty(),"postdeath target outside corpse range rejected");dead.in.mapTarget={Vec3{4000,0,0}};dead.tap();check(dead.c.mapMarks().size()==1,"postdeath mark nearValue corpse accepted independent of spectator position");dead.alt();dead.run(1.1f);check(dead.c.clouds.size()==1&&dead.events("E.deadOpen")==1,"postdeath smoke opens");dead.run(6.1f);check(dead.c.clouds.empty()&&dead.events("E.deadClose")==1,"postdeath smoke expires after six seconds");
 Session x;x.run(.02f);check(x.c.preventLethal()&&x.c.returnImmune(),"ultimate available after lethal hit");x.in.clicked[AbilityX]=true;x.run(.02f);check(x.c.ultimate.active&&x.c.ultimate.now==0,"revive consumes ultimate");x.run(1.55f);check(x.c.ghosting()&&x.c.takeRestoredArmor().has_value(),"1.5s revive grants ghost and clears armor");x.in.clicked[AbilityX]=true;x.run(.02f);check(!x.c.ghosting()&&!x.c.returnImmune()&&x.c.blocksWeapons(),"early reactivate begins vulnerable deactivation");x.run(.82f);check(x.c.timer.whole==10&&x.c.timer.left>9.9f&&!x.c.blocksWeapons(),"0.8s deactivation begins ten-second survival window");x.c.observeKill({300,0,0});check(!x.c.ultimate.active&&x.events("X.success")==1,"kill ends survival window");
 std::printf("%d failures\n",fail);return fail!=0;
}
