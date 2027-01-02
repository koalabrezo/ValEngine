#include "game/abilities/tejo.h"
#include "game/abilities/map_target.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <limits>
int fail=0;
void check(bool b,const char* s){std::printf("%s %s\n",b?"PASS":"FAIL",s);fail+=!b;}
struct Session{World w; Player p; AbilityInput in; Tejo t; Session(){w.add({{-1000,-1000,-50},{1000,1000,0}});w.prepare();p.pos={0,0,0};p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}void run(float time){for(int i=0;i<int(std::lround(time/kStep));++i){t.step(in,p,w,kStep);in.clicked={};}}void choose(AbilityKey k){in.clicked[k]=true;run(.9f);}void tap(){in.fire=true;run(.03f);in.fire=false;run(.03f);}void alt(){in.burst=true;run(.03f);in.burst=false;run(.03f);}std::optional<Vec3> map(Vec3 cursor){auto raw=t.directionMapPoint(cursor);return raw?raw:mapFloor(w,cursor,p.pos.z);}};
int main(){
    const auto& projection=*mapProjection("Ascent");Vec3 origin=projection.unproject(projection.project({500,400,0})),voidPoint=projection.unproject(projection.project({5500,400,0}));
    check(std::abs(origin.x-500)<.02f&&std::abs(origin.y-400)<.02f,"map projection exact roundtrip valid origin");
    Session s;s.choose(AbilityX);check(!mapFloor(s.w,voidPoint,0),"map floor absent at virtual void cursor");
    check(!s.map(voidPoint),"first click still rejects void ground");s.in.mapTarget=s.map(origin);s.tap();
    check(s.t.strikeOrigin().has_value(),"first click selects valid ground");check(!s.t.mapTargetValid(),"coincident second click invalid");
    s.in.mapTarget=s.map(voidPoint);s.run(.02f);check(s.t.mapTargetValid()&&s.t.strikeDirection()&&s.t.strikeDirection()->x>.999f,"second cursor in void yields correct planar direction");
    check(s.in.mapTarget&&std::abs(s.in.mapTarget->z-s.t.strikeOrigin()->z)<.01f,"direction uses selected origin elevation");
    s.tap();check(!s.t.mapTargeting()&&s.t.ultimate.now==0,"second click casts from origin despite no floor");
    auto count=std::count_if(s.t.events.begin(),s.t.events.end(),[](const auto& e){return e.name=="X.warn";});check(count==16,"sixteen segments retained");
    auto first=std::find_if(s.t.events.begin(),s.t.events.end(),[](const auto& e){return e.name=="X.warn";});check(first!=s.t.events.end()&&std::abs(first->at.x-origin.x)<.02f,"wave begins at authored origin");
    Session e;e.choose(AbilityE);check(!e.map(voidPoint)&&!e.t.directionMapPoint(voidPoint),"Guided Salvo keeps floor placement");e.in.mapTarget=e.map(origin);e.tap();check(e.t.mapMarks().size()==1,"Guided Salvo valid mark unchanged");
    Session cancel;cancel.choose(AbilityX);cancel.in.mapTarget=cancel.map(origin);cancel.tap();cancel.alt();check(!cancel.t.strikeOrigin()&&!cancel.map(voidPoint),"alternate fire removes origin and restores floor validation");
    std::printf("%d failures\n",fail);return fail!=0;
}
