#include "game/abilities/hush.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <string_view>
int fail=0;void check(bool b,const char* s){std::printf("%s %s\n",b?"PASS":"FAIL",s);fail+=!b;}
struct Session{World w;Player p;AbilityInput in;Hush h;Session(){w.add({{-20000,-20000,-50},{20000,20000,0}});w.prepare();p.pos={0,0,0};p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}void run(float t){for(int i=0;i<int(std::lround(t/kStep));++i){h.step(in,p,w,kStep);in.clicked={};}}void choose(AbilityKey k){in.clicked[k]=true;run(.6f);}void cast(bool alt=false){in.fire=!alt;in.burst=alt;run(.02f);in.fire=in.burst=false;run(.02f);}void redirect(AbilityKey k){in.clicked[k]=true;run(.02f);}int events(std::string_view n){return int(std::count_if(h.events.begin(),h.events.end(),[&](auto& e){return e.name==n;}));}float pos(){return h.thrown.empty()?0:h.thrown.front().pos.x;}};
int main(){
Session e;e.choose(AbilityE);e.cast(true);e.run(5.f);check(e.events("E.windup")==0&&!e.h.thrown.empty(),"prepared E waits beyond three seconds");const float prior=e.pos();e.redirect(AbilityE);e.run(.25f);check(e.events("E.windup")==0&&e.pos()>prior+450,"late prepared E moves for full independent fuse");e.run(.28f);check(e.events("E.windup")==1&&e.events("E.burst")==0,"E windup starts after half-second redirect fuse");e.run(.51f);check(e.events("E.burst")==0,"E does not burst prematurely at old half-second windup");e.run(.32f);check(e.events("E.burst")==1&&e.events("E.redirect")==1,"E bursts once after authored .8s windup");check(std::any_of(e.h.pulses.begin(),e.h.pulses.end(),[](auto& p){return p.kind==PracticePulse::AstraPull&&p.range==575&&p.reveal==1.5;}),"E preserves pull radius/bonk timer");
Session q;q.choose(AbilityQ);q.cast(true);q.run(6.f);check(q.events("Q.windup")==0,"prepared Q remains idle six seconds");q.redirect(AbilityQ);q.run(.20f);check(q.events("Q.windup")==0,"prepared Q travels during separate .3s fuse");q.run(.13f);check(q.events("Q.windup")==1&&q.events("Q.burst")==0,"prepared Q begins windup after .3s not .5s");q.run(.52f);check(q.events("Q.burst")==1,"Q .5s windup retained");
Session no;no.choose(AbilityE);no.cast(true);no.run(8.1f);check(no.events("E.fizzle")==1&&no.events("E.burst")==0,"prepared E fizzle after 8s without redirect");
Session n;n.choose(AbilityE);n.cast();n.run(2.7f);check(n.events("E.windup")==0,"normal E has 3s initial fuse");n.redirect(AbilityE);n.run(.35f);check(n.events("E.windup")==0,"last-second redirect ignores expired initial fuse");n.run(.18f);check(n.events("E.windup")==1,"normal redirect keeps .5s fuse");
Session x;x.choose(AbilityX);x.cast();x.run(.25f);check(x.h.guidedUlt(),"X guides while active");x.in.look={0,1,0};x.run(.20f);check(!x.h.thrown.empty()&&x.h.thrown.front().vel.y>2400,"X steers toward crosshair");x.cast();check(x.events("X.burst")==1&&!x.h.guidedUlt(),"X second fire detonates and leaves guidance");
std::printf("%d failures\n",fail);return fail!=0;
}
