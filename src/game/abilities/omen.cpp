#include "game/abilities/omen.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr float kSmokeLife=15.f,kSmokeRadius=415.f,kSmokeRecharge=30.f;
float length(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){float n=length(v);return n>.001f?v*(1/n):Vec3{1,0,0};}
}
const char* Omen::label(size_t k)const{static const char* names[]={"SHROUDED","PARANOIA","DARK COVER","SHADOWS"};return k<4?names[k]:"";}
const char* Omen::timerLabel()const{return selected_==AbilityX?"FROM THE SHADOWS":"SHROUDED STEP";}
std::string Omen::hint()const{
    if(cast_>0)return selected_==AbilityX?"FROM THE SHADOWS | ALT FIRE to cancel":"SHROUDED STEP | Channeling";
    if(selected_==AbilityC)return aim_?"SHROUDED STEP | FIRE to teleport":"SHROUDED STEP | aim at a valid floor";
    if(selected_==AbilityQ)return "PARANOIA | FIRE to cast";
    if(selected_==AbilityE)return "DARK COVER | hold FIRE to move farther, ALT FIRE closer | E to cast";
    if(selected_==AbilityX)return aim_?"FROM THE SHADOWS | FIRE to teleport | ALT FIRE cancels":"FROM THE SHADOWS | aim at a valid distant floor";
    return {};
}
void Omen::refill(){
    c_=2;q_=1;e_=2;cloudId_=0;smokeWait_=0;oldFire_=oldAlt_=false;
    ultimate={7,7,false};recharge={};clouds.clear();flashes_.clear();markers.clear();pulses.clear();events.clear();teleport_.reset();
    cancel();updateHud();
}
void Omen::cancel(){selected_=-1;equip_=cast_=0;aim_.reset();destination_.reset();ultimate.active=false;}
void Omen::drop(){cancel();clouds.clear();markers.clear();flashes_.clear();teleport_.reset();updateHud();}
void Omen::hurtPlayer(){if(selected_==AbilityX&&cast_>0)cancel();}
std::optional<Vec3> Omen::takeTeleport(){return std::exchange(teleport_,{});}
void Omen::push(Command& c,const Player&,const World&,float)const{if(cast_>0){c.forward=c.side=0;c.jump=false;}}
void Omen::select(int k){
    if((k==AbilityC&&c_==0)||(k==AbilityQ&&q_==0)||(k==AbilityE&&e_==0)||(k==AbilityX&&ultimate.now<ultimate.most))return;
    cancel();selected_=k;equip_=.35f;distance_=1200;
}
std::optional<Vec3> Omen::target(const AbilityInput& in,const Player& p,const World& w)const{
    const float reach=selected_==AbilityC?1500.f:10000.f;
    Vec3 raw=in.eye+unit(in.look)*reach;
    auto wall=w.raycast(in.eye,raw,true);
    if(wall.found)raw=in.eye+(raw-in.eye)*wall.t+wall.n*8.f;
    if(wall.found&&wall.n.z<.65f)raw=raw-unit({in.look.x,in.look.y,0})*55.f;
    auto floor=w.raycast(raw+Vec3{0,0,55},raw-Vec3{0,0,650},true);
    if(!floor.found||floor.n.z<.65f)return {};
    Vec3 feet=raw+Vec3{0,0,55-705*floor.t+3};
    if(length(feet-p.pos)>reach+5||length(feet-p.pos)<60||w.deeper(feet,42,196).background>1.f)return {};
    if(selected_==AbilityC&&!w.sees(in.eye,feet+Vec3{0,0,100})){
        // An existing floor behind the edge of a visible crate is a valid shrouded destination.
        if(!w.sees(in.eye,feet+Vec3{0,0,175}))return {};
    }
    return feet;
}
void Omen::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);
    if(smokeWait_>0){smokeWait_-=dt;if(smokeWait_<=0){e_=std::min(2,e_+1);if(e_<2)smokeWait_=kSmokeRecharge;}}
    for(auto& c:clouds)c.age+=dt;
    std::erase_if(clouds,[](const auto& c){return c.gone();});
    for(auto& m:flashes_)m.left-=dt;
    std::erase_if(flashes_,[](const auto&m){return m.left<=0;});
    if(cast_>0){
        if(selected_==AbilityX&&in.burst&&!oldAlt_)cancel();
        else if((cast_-=dt)<=0){if(destination_&&w.deeper(*destination_,42,196).background<=1)teleport_=destination_;cancel();}
    }else{
        if(in.leaves)cancel();
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
            if(k==AbilityE&&selected_==AbilityE&&equip_<=0&&aim_){
                clouds.push_back({++cloudId_,*aim_,0,kSmokeRadius,kSmokeLife});
                if(!endless){--e_;if(smokeWait_<=0)smokeWait_=kSmokeRecharge;}cancel();
            }else if(k!=selected_)select(k);
        }
        if(selected_==AbilityC||selected_==AbilityX){
            aim_=target(in,p,w);
            if(selected_==AbilityX&&in.burst&&!oldAlt_)cancel();
            else if(aim_&&equip_<=0&&in.fire&&!oldFire_){
                destination_=aim_;
                if(selected_==AbilityC){if(!endless)--c_;cast_=.7f;}
                else{ultimate.now=endless?ultimate.most:0;ultimate.active=true;cast_=2.5f;}
                flashes_.push_back({PracticeMarker::Shadow,*destination_+Vec3{0,0,60},{},65,cast_});
            }
        }else if(selected_==AbilityE){
            distance_=std::clamp(distance_+((in.fire?1.f:0.f)-(in.burst?1.f:0.f))*1700*dt,300.f,8000.f);
            aim_=in.eye+unit(in.look)*distance_;
        }else if(selected_==AbilityQ&&equip_<=0&&in.fire&&!oldFire_){
            const auto d=unit(in.look);
            pulses.push_back({PracticePulse::Nearsight,in.eye,d,3500,0,2.2f});
            flashes_.push_back({PracticeMarker::Shadow,in.eye+d*100,in.eye+d*3500,320,.45f});
            if(!endless)--q_;cancel();
        }
    }
    oldFire_=in.fire;oldAlt_=in.burst;updateHud();
}
void Omen::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);updateHud();}
void Omen::updateHud(){
    slots[AbilityC]={c_,2,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};
    slots[AbilityE]={e_,2,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||selected_==AbilityX,selected_==AbilityX};
    timer=cast_>0?Timer{cast_,selected_==AbilityX?2.5f:.7f}:Timer{};
    markers=flashes_;if(aim_&&cast_<=0)markers.push_back({PracticeMarker::Target,*aim_,{},selected_==AbilityE?kSmokeRadius:65,1});
}
