#include "game/abilities/deadlock.h"
#include "game/abilities/practice_effects.h"
#include "game/bots/bots.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
static int failures=0;
void check(const char* name,bool value){std::printf("%s %s\n",value?"ok":"FAIL",name);failures+=!value;}
template<class Kit>struct Session{
    World w;Player p;Kit kit;AbilityInput in;
    Session(){w.add({{-15000,-15000,-50},{15000,15000,0}});w.prepare();p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}
    void run(float t){for(int i=0;i<int(std::lround(t/kStep));++i){kit.step(in,p,w,kStep);in.clicked={};}}
    void click(int k){in.clicked[k]=true;run(.55f);}
    void tap(){in.fire=true;run(.025f);in.fire=false;run(.025f);}
};
int main(){
    {
        Session<Deadlock> s; s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.4f);s.tap();
        auto burst=[&]{return std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.burst";});};
        auto pulse=[&]{return std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableNet&&p.range==650&&p.reveal==1;});};
        for(int i=0;i<180&&!burst();++i)s.run(kStep);
        check("GravNet lands, but native catch delay has not elapsed",burst()&&!pulse());
        s.run(.05f);check("GravNet does not catch during first .05s after landing",!pulse());
        s.run(.12f);check("GravNet catches once at original 650 horizontal radius",pulse()&&s.kit.slots[AbilityC].charges==0);
        s.run(3.2f);check("GravNet landing effect does not refresh or autoclear an already applied status",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::CableNet;})==1);
        Bots bots;Bot b;b.alive=b.exists=true;b.life=100;b.j.pos={640,0,0};bots.list.push_back(b);b.j.pos={660,0,0};bots.list.push_back(b);b.j.pos={100,0,185};bots.list.push_back(b);
        PracticePulse p{PracticePulse::CableNet,{0,0,0},{},650,0,1,"Deadlock:C"};resolvePracticePulse(bots,s.w,p,1);
        auto& trapped=bots.list[0];check("GravNet applies to 640uu on floor but not 660uu or >180uu airborne",trapped.cableNet>0&&bots.list[1].cableNet==0&&bots.list[2].cableNet==0&&trapped.life==100);
        Command movement;movement.jump=true;float factor=1;trapped.applyCableNetMotion(movement,factor);
        check("Native GravNet forces crouch, prevents jump and applies .3 movement slow",movement.crouch&&!movement.jump&&std::abs(factor-.3f)<.0001f);
        trapped.advanceCableNetRemoval(30.f,true);check("GravNet is infinite while bot is threatened, not a three-second debuff",trapped.cableNet>0&&trapped.cableNetRemove==0);
        trapped.advanceCableNetRemoval(1.49f,false);check("Net remains before 1.5s uninterrupted removal",trapped.cableNet>0);
        trapped.advanceCableNetRemoval(.01f,true);check("Threat interrupts removal progress",trapped.cableNet>0&&trapped.cableNetRemove==0);
        trapped.advanceCableNetRemoval(1.5f,false);check("Net clears after 1.5 seconds safe removal",trapped.cableNet==0&&trapped.cableNetRemove==0);
        movement={};movement.jump=true;factor=1;trapped.applyCableNetMotion(movement,factor);check("Movement restored after removal",!movement.crouch&&movement.jump&&factor==1.f);
        s.kit.events.clear();s.kit.observeCableNetted({{7,{200,0,0},1}});s.run(kStep);
        check("Native attached net FX and audio use stable bot id 900007",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.snared"&&e.id==900007;})&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.id==900007&&t.pos.x==200;}));
        s.kit.events.clear();s.kit.observeCableNetted({{7,{250,0,0},1}});s.run(kStep);
        check("Attached net follows target without restarting effect",s.kit.events.empty()&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.id==900007&&t.pos.x==250;}));
        s.kit.events.clear();s.kit.observeCableNetted({});s.run(kStep);check("Removal stops exact attached net FX/audio id",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.snaredEnd"&&e.id==900007;}));
    }
    {
        Session<Deadlock> s;s.w.add({{700,-500,0},{750,500,600}});s.w.prepare();s.click(AbilityQ);s.run(.4f);
        check("Sonic Sensor shows a valid wall-placement preview",std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.slot==AbilityQ&&t.worldAnim=="world.preview";}));
        s.tap();s.run(1.2f);check("Sonic Sensor is placed and consumes only one of two charges",s.kit.slots[AbilityQ].charges==1&&s.kit.utilityTargets().size()==1);
        s.kit.observeBots({{500,0,0}});s.kit.observeNoisyBots({});s.run(.3f);check("Quiet targets do not trigger Sonic Sensor",s.kit.pulses.empty());
        s.kit.observeNoisyBots({{500,0,0}});s.run(.65f);check("Noisy virtual target activates a real 2.5-second concussion",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::Concuss&&q.reveal==2.5f;}));
    }
    {
        Session<Deadlock> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.4f);s.tap();s.run(1);check("Barrier Mesh deploys four real movement-only wall segments",s.kit.solidWalls.size()==4&&std::all_of(s.kit.solidWalls.begin(),s.kit.solidWalls.end(),[](const auto& w){return !w.bullets&&w.height==300;}));
        if(!s.kit.solidWalls.empty()){World w;w.prepare();w.solidWalls=s.kit.solidWalls;auto v=w.solidWalls[0];Vec3 across{-v.along.y,v.along.x,0},c=v.center+Vec3{0,0,100};check("Barrier blocks player but not virtual bullets",w.raycast(c-across*100,c+across*100,true).found&&!w.raycast(c-across*100,c+across*100).found&&w.through(c-across*100,c+across*100).empty());}
        s.run(31);check("Barrier Mesh disappears after original 30 seconds",s.kit.solidWalls.empty());
    }
    {
        Session<Deadlock> s;s.kit.observeBots({{1100,0,50}});s.click(AbilityX);s.run(.7f);s.tap();s.run(.35f);check("Annihilation physically propagates and captures an intersected virtual bot",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableCapture;})&&s.kit.ultimate.active);
        auto cap=std::find_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableCapture;});if(cap!=s.kit.pulses.end()){Bots b;Bot x;x.alive=x.exists=true;x.j.pos=cap->at-Vec3{0,0,110};b.list.push_back(x);x.j.pos.x+=40;b.list.push_back(x);resolvePracticePulse(b,s.w,*cap,1);check("Annihilation captures exactly one nearest bot",b.list[0].cableCaptured>0&&b.list[1].cableCaptured==0);}
        s.run(3);check("Annihilation resolves at the pull destination",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableExecute;})&&!s.kit.ultimate.active);
    }
    {
        Session<Deadlock> s;s.click(AbilityX);s.run(.7f);s.in.fire=true;s.run(kStep);s.in.fire=false;
        auto fly=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.fly";});int id=fly==s.kit.events.end()?-1:fly->id;
        check("X flying audio has live travel carrier and original cast id",id>0&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[&](const auto& t){return t.id==id&&t.slot==-1&&t.worldAnim=="cable.flightX";}));
        s.run(1);check("X miss stops flight by world id, not generic self cancel",!s.kit.ultimate.active&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[&](const auto& e){return e.name=="X.miss"&&e.id==id;}));
    }
    {
        Session<Deadlock> s;s.w.add({{600,-500,0},{640,500,700}});s.w.prepare();s.kit.observeBots({{-700,0,50}});s.click(AbilityX);s.run(.7f);s.tap();s.run(.5f);
        auto bounce=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.bounce";});auto devices=s.kit.utilityTargets();
        check("Native single ricochet event then captures reflected target",bounce!=s.kit.events.end()&&std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.bounce";})==1&&!devices.empty()&&s.kit.ultimate.active);
        if(!devices.empty()){int id=devices.back().id;s.kit.hurtUtility(id,600);s.run(kStep);check("Breaking 600hp cocoon stops matching world fx id and releases bot",!s.kit.ultimate.active&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[&](const auto& e){return e.name=="X.break"&&e.id==id;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::CableRelease;}));}
    }

return failures?1:0;}
