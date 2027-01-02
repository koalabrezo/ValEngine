#include "game/abilities/waylay.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <string_view>
int failed=0;void check(bool b,const char* n){std::printf("%s %s\n",b?"PASS":"FAIL",n);failed+=!b;}
struct Session{World w;Player p;Waylay k;AbilityInput in;Session(){w.add({{-15000,-15000,-50},{15000,15000,0}});w.prepare();p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}void run(float t){for(int i=0;i<int(std::lround(t/kStep));i++){k.step(in,p,w,kStep);in.clicked={};}}void click(int x,float t=.9f){in.clicked[x]=true;run(t);}void tap(bool alt=false){(alt?in.burst:in.fire)=true;run(.025);in.fire=in.burst=false;run(.025);}bool event(std::string_view n){return std::any_of(k.events.begin(),k.events.end(),[&](auto& e){return e.name==n;});}};
Bot target(Vec3 pos){Bot b;b.exists=b.alive=true;b.life=150;b.j.pos=pos;return b;}
int main(){
 Session c;c.click(AbilityC);c.in.look={1,0,-.45f};c.tap();c.run(2);auto p=std::find_if(c.k.pulses.begin(),c.k.pulses.end(),[](auto& p){return p.source&&std::string_view(p.source)=="Waylay:C";});check(p!=c.k.pulses.end()&&p->range==600&&p->reveal==3,"Saturate live radius 6m and 3s duration");
 if(p!=c.k.pulses.end()){Bots b;b.list.push_back(target(p->at+Vec3{0,575,-90}));b.list.push_back(target(p->at+Vec3{0,625,-90}));auto ids=c.k.hinderTargets(b,c.w,*p);check(ids.size()==1&&ids[0]==0,"Saturate affects 5.75m not 6.25m");}
 Session x;x.click(AbilityX);check(x.event("X.preview"),"X preview before casting");x.tap();x.run(.7);check(x.event("X.warning")&&!x.event("X.fire"),"X preserves channel/warning phase");x.run(1.6);check(x.k.pulses.size()==4&&x.k.pulses.back().range==675&&x.k.pulses.back().reveal==6,"X expands to 6.75m half width and six-second Hinder");check(x.k.hasHaste(),"X movement haste remains active");
 if(!x.k.pulses.empty()){auto q=x.k.pulses.back();Bots b;b.list.push_back(target(q.at+Vec3{1000,674,-90}));b.list.push_back(target(q.at+Vec3{1000,676,-90}));b.list.push_back(target(q.at+Vec3{3601,0,-90}));b.list.push_back(target(q.at+Vec3{3599,-674,-90}));auto ids=x.k.hinderTargets(b,x.w,q);check(ids.size()==2&&ids[0]==0&&ids[1]==3,"X exact lateral and longitudinal boundary");check(std::none_of(b.list.begin(),b.list.end(),[](auto& bot){return bot.revealed>0;}),"target selection never grants visibility reveal");}
 Session e;e.click(AbilityE,1.1);e.p.pos={500,0,0};e.run(.2);e.p.pos={1000,0,0};e.in.clicked[AbilityE]=true;e.run(.02);check(!e.k.returnImmune()&&e.k.blocksWeapons(),"Refract vulnerable during initial delay");e.run(.05);check(e.k.returnImmune()&&e.k.cloaked()&&e.k.hidesEnemies(),"Refract invulnerability during actual return");e.run(2);auto at=e.k.takeTeleport();check(at&&std::abs(at->x)<1&&!e.k.returnImmune()&&!e.k.cloaked(),"Refract arrival restores anchor and immunity ends");
 Session q;q.click(AbilityQ);q.in.look={.8f,0,.6f};q.tap();Command a;q.k.push(a,q.p,q.w,kStep);check(q.k.dashesRemaining()==2&&a.force.z>0,"double dash first may rise");q.run(.52f);Command b;q.k.push(b,q.p,q.w,kStep);check(q.k.dashesRemaining()==1&&b.force.z<=0,"second dash cannot rise");Session alt;alt.click(AbilityQ);alt.tap(true);check(alt.k.dashesRemaining()==1,"alternate one dash only");alt.run(.7);check(!alt.event("Q.second")&&!alt.k.blocksWeapons(),"alternate does not launch second dash");
 std::printf("%d failures\n",failed);return failed!=0;
}
