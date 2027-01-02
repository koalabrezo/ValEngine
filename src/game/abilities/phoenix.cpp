#include "game/abilities/phoenix.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float mag(Vec3 a){return std::sqrt(dot(a,a));}
Vec3 unit(Vec3 a){return mag(a)>.001f?a*(1.f/mag(a)):Vec3{1,0,0};}
Vec3 flat(Vec3 a){a.z=0;return unit(a);}
constexpr float kWallHeight=350.f,kWallSection=125.f,kWallDuration=8.f,kFireTime=4.2f,kFireRadius=375.f;
}
const char* Phoenix::label(size_t k)const{static const char* n[]={"BLAZE","CURVEBALL","HOT HANDS","RUN IT BACK"};return k<4?n[k]:"";}
void Phoenix::refill(){selected_=afterSlot_=-1;c_=1;q_=2;e_=1;kills_=0;equip_=after_=ult_=returnTime_=heal_=flash_=0;wasFire_=wasAlt_=returnDeath_=false;ultimate={6,6,false};flying_.clear();burns_.clear();wallSounds_.clear();walls.clear();thrown.clear();events.clear();pulses.clear();teleport_.reset();restore_.reset();show();}
void Phoenix::drop(){refill();events.push_back({"reset"});}
void Phoenix::push(Command& c,const Player&,const World&,float)const{if(returnTime_>0){c.forward=c.side=0;c.jump=false;}}
void Phoenix::cancel(){if(selected_>=0&&selected_!=AbilityX){static const char* n[]={"C.cancel","Q.cancel","E.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;}
void Phoenix::after(int slot,float time){afterSlot_=slot;after_=time;selected_=-1;}
void Phoenix::select(int k,const Player& p){
    if(after_>0||returnTime_>0||(k==AbilityC&&!c_)||(k==AbilityQ&&!q_)||(k==AbilityE&&!e_)||(k==AbilityX&&(ultimate.now<ultimate.most||ult_>0)))return;
    cancel();if(k==AbilityX){anchor_=p.pos;oldArmor_=armor_;anchorId_=nextId_++;ultimate.now=endless?ultimate.most:0;ultimate.active=true;ult_=10;
        events.push_back({"X.equip"});events.push_back({"X.marker",anchorId_,anchor_});events.push_back({"X.active"});after(AbilityX,1.f);return;}
    selected_=k;equip_=.8f;static const char* n[]={"C.equip","Q.equip","E.equip"};events.push_back({n[k]});
}
void Phoenix::ignite(Vec3 at,Vec3 dir,bool wall){const int id=nextId_++;burns_.push_back({id,at,dir,wall?kWallDuration:kFireTime,0,wall});events.push_back({wall?"C.segment":"E.open",id,at});}
void Phoenix::beginReturn(bool death){if(ult_<=0)return;ult_=0;ultimate.active=false;returnDeath_=death;returnTime_=1.f;events.push_back({death?"X.death":"X.timeout"});cancel();after(AbilityX,1.f);}
bool Phoenix::preventLethal(){if(ult_<=0)return returnTime_>0;beginReturn(true);return true;}
float Phoenix::takeHealing(){return std::exchange(heal_,0.f);}
std::optional<float> Phoenix::takeRestoredArmor(){return std::exchange(restore_,{});}
std::optional<Vec3> Phoenix::takeTeleport(){return std::exchange(teleport_,{});}
void Phoenix::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);if(e_==0&&++kills_>=2){e_=1;kills_=0;}show();}
void Phoenix::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);after_=std::max(0.f,after_-dt);flash_=std::max(0.f,flash_-dt);
    if(ult_>0){if(ult_<=dt)beginReturn(false);else ult_-=dt;}
    if(returnTime_>0){returnTime_-=dt;if(returnTime_<=0){teleport_=anchor_;restore_=oldArmor_;events.push_back({"X.reform",anchorId_,anchor_});events.push_back({"X.return"});after(AbilityX,1.4f);}}
    else{
        if(in.leaves&&after_<=0)cancel();
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]&&k!=selected_)select(k,p);
        const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
        if(selected_>=0&&equip_<=0&&(left||right)){
            const auto d=unit(in.look);const int id=nextId_++;const auto start=in.eye+d*25.f;
            if(selected_==AbilityC&&left){
                auto f=flat(d);flying_.push_back({id,Lead,start,start,f*6000.f,f,0,0,false,false});events.push_back({"C.fire"});events.push_back({"C.lead",id,start});if(!endless)--c_;after(AbilityC,.5f);
            }else if(selected_==AbilityQ){
                auto f=flat(d);Vec3 v=d*1400.f;v.z+=145.f;flying_.push_back({id,Curve,start,start,v,f,0,0,right,false});events.push_back({right?"Q.right":"Q.left"});events.push_back({"Q.fly",id,start});if(!endless)--q_;after(AbilityQ,.48f);
            }else if(selected_==AbilityE){
                Vec3 v=d*(right?900.f:1800.f);v.z+=right?80.f:180.f;flying_.push_back({id,Fireball,start,start,v,d,0,0,right,false});events.push_back({right?"E.under":"E.throw"});events.push_back({"E.fly",id,start});if(!endless){--e_;kills_=0;}after(AbilityE,.7f);
            }
        }
    }
    for(auto& f:flying_){
        f.before=f.pos;f.age+=dt;
        if(f.kind==Lead){
            if(in.fire)f.dir=flat(f.dir*.7f+flat(in.look)*.3f);f.vel=f.dir*6000.f;
            const float step=mag(f.vel)*dt;f.pos=f.pos+f.vel*dt;f.last+=step;
            if(f.last>=kWallSection){f.last-=kWallSection;auto raw=f.pos-f.dir*f.last;auto floor=w.raycast(raw+Vec3{0,0,300},raw-Vec3{0,0,500},true);if(floor.found)ignite(raw+Vec3{0,0,300-800*floor.t},f.dir,true);}
            if(f.age>.5f){f.age=99;events.push_back({"C.wall",f.id,f.pos});wallSounds_.push_back({f.id,f.pos,kWallDuration});}
        }else if(f.kind==Curve){
            const float yaw=(f.right?1.f:-1.f)*dt*3.14159265f/.6f;const float c=std::cos(yaw),s=std::sin(yaw);f.vel={f.vel.x*c-f.vel.y*s,f.vel.x*s+f.vel.y*c,f.vel.z};
            const Vec3 next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);if(hit.found){f.pos=f.pos+(next-f.pos)*std::max(0.f,hit.t-.01f);f.vel=f.vel-hit.n*(2*dot(f.vel,hit.n));}else f.pos=next;
            if(f.age>=.3f&&!f.warned){events.push_back({"Q.pre",f.id,f.pos});f.warned=true;}
            if(f.age>=.6f){events.push_back({"Q.flash",f.id,f.pos});pulses.push_back({PracticePulse::Flash,f.pos,{},2500,0,1.5f,"Phoenix:Q"});
                const auto delta=f.pos-in.eye;if(mag(delta)<2500&&w.sees(in.eye,f.pos)){flash_=std::max(flash_,1.5f*(.2f+.8f*std::clamp((dot(unit(delta),unit(in.look))+.15f)/1.15f,0.f,1.f)));events.push_back({"Q.blinded"});}f.age=99;}
        }else{
            f.vel.z-=980.f*dt;auto next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);
            if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*5.f;if(hit.n.z>.45f){events.push_back({"E.impact",f.id,f.pos});ignite(f.pos,{},false);f.age=99;}else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.53f;}
            else f.pos=next;
            if(f.age>3&&f.age<99){auto floor=w.raycast(f.pos,f.pos-Vec3{0,0,1000},true);if(floor.found)ignite(f.pos-Vec3{0,0,1000*floor.t}, {},false);f.age=99;events.push_back({"E.impact",f.id,f.pos});}
        }
    }
    std::erase_if(flying_,[](auto& f){return f.age>=99;});
    for(auto& s:wallSounds_){s.time-=dt;if(s.time<=0)events.push_back({"C.close",s.id,s.at});}
    std::erase_if(wallSounds_,[](auto& s){return s.time<=0;});
    bool healing=false;
    for(auto& b:burns_){
        b.time-=dt;b.elapsed+=dt;
        const auto delta=p.pos-b.pos;const float distance=std::hypot(delta.x,delta.y);
        const float radius=b.wall?150.f:kFireRadius;
        if(distance<=radius&&std::abs(delta.z)<250)healing=true;
        if(b.elapsed>=(b.wall?.033333f:.016667f)){const int ticks=int(b.elapsed/(b.wall?.033333f:.016667f));b.elapsed-=ticks*(b.wall?.033333f:.016667f);
            PracticePulse pulse{PracticePulse::Fire,b.pos,b.wall?b.dir:Vec3{},b.wall?kWallSection:kFireRadius,float(ticks),0,b.wall?"Phoenix:C":"Phoenix:E"};pulse.effectRadius=b.wall?350.f:200.f;pulse.innerRange=b.wall?75.f:-1.f;pulses.push_back(pulse);}
        if(b.time<=0)events.push_back({b.wall?"C.segmentEnd":"E.close",b.id,b.pos});
    }
    if(healing)heal_+=dt/.163f; // inherited one point every .163s; no runtime override in the local asset
    std::erase_if(burns_,[](auto& b){return b.time<=0;});
    wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Phoenix::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0,selected_==AbilityQ};slots[AbilityE]={e_,1,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,ultimate.active};recharge={kills_,2};
    timer=ult_>0?Timer{ult_,10.f}:Timer{};
    walls.clear();thrown.clear();
    for(const auto& b:burns_)if(b.wall){walls.push_back({b.pos,b.pos+b.dir*kWallSection,kWallHeight});Thrown t{b.id,b.pos,b.pos,b.dir,kWallDuration-b.time};t.slot=AbilityC;t.worldAnim="wall";thrown.push_back(t);}
    for(const auto& f:flying_)thrown.push_back({f.id,f.pos,f.before,f.vel,f.age});
}
