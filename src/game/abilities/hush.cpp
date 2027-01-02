#include "hush.h"
#include <algorithm>
#include <cmath>
namespace{
float len(Vec3 x){return std::sqrt(dot(x,x));}
Vec3 unit(Vec3 x){float n=len(x);return n>.001f?x*(1.f/n):Vec3{1,0,0};}
const char* equipNames[]={"C.equip","Q.equip","E.equip","X.equip"};
const char* cancelNames[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};
constexpr float pullRange=575,liftRange=700,liftTime=4,concussTime=1.5f;
// Same normalized local Global/Concuss curves as Bot::concussMove and Bot::concussFireRate.
float concussWeight(float left,float a,float b,float tangent){
    if(left<=0)return 1.f;const float t=1.f-std::clamp(left/concussTime,0.f,1.f);
    if(t<=.1f)return a;if(t>=1.f)return 1.f;
    if(t>.9f){float u=(t-.9f)/.1f;return b+(1.f-b)*u*u*(3.f-2.f*u);}
    float u=(t-.1f)/.8f;return (2*u*u*u-3*u*u+1)*a+(u*u*u-2*u*u+u)*.8f*tangent+(-2*u*u*u+3*u*u)*b;
}
}
const char* Hush::label(size_t k)const{static const char* n[]={"FLOW","FLASHBULB","DISPLACEMENT","SUSPENSION"};return k<4?n[k]:"";}
const char* Hush::timerLabel()const{return guidedUlt()?"SUSPENSION":flowWait_>0||flowMove_>0?"FLOW":"REDIRECT";}
std::string Hush::hint()const{return guidedUlt()?"FIRE AGAIN TO DETONATE":std::any_of(flights_.begin(),flights_.end(),[](const auto& f){return !f.redirected;})?"REACTIVATE TO REDIRECT":"";}
bool Hush::guidedUlt()const{return std::any_of(flights_.begin(),flights_.end(),[](const auto& f){return f.slot==AbilityX;});}
void Hush::hud(){
    for(int k=0;k<4;++k){int c=k==0?c_:k==1?q_:k==2?e_:0;int max=k==1?2:1;bool inFlight=std::any_of(flights_.begin(),flights_.end(),[k](const Flight& f){return f.slot==k&&!f.redirected;});slots[k]={c,max,c>0||inFlight||k==3&&(ultimate.now>=ultimate.most),selected_==k};}
    ultimate.active=guidedUlt();timer={};if(guidedUlt()){for(auto& f:flights_)if(f.slot==AbilityX)timer={std::max(0.f,2.f-f.age),2};}else if(flowWait_>0)timer={flowWait_,.35f};
}
void Hush::drop(){flights_.clear();pulls_.clear();lifts_.clear();thrown.clear();markers.clear();pulses.clear();events.push_back({"reset"});selected_=afterSlot_=-1;equip_=after_=flowWait_=flowMove_=selfFlash_=levitate_=pulled_=selfConcuss_=0;selfBonked_=false;hud();}
void Hush::refill(){drop();events.clear();c_=1;q_=2;e_=1;ultimate={7,7,false};recharge={0,2};nextId_=1;oldFire_=oldAlt_=false;hud();}
void Hush::killed(bool){if(ultimate.now<ultimate.most)++ultimate.now;if(e_<1&&++recharge.now>=2){e_=1;recharge.now=0;}hud();}
void Hush::cancel(){if(selected_>=0)events.push_back({cancelNames[selected_]});selected_=-1;equip_=0;}
void Hush::recover(int k,float t){selected_=-1;afterSlot_=k;after_=t;equip_=0;}
void Hush::select(int k){if(k==1&&!q_||k==2&&!e_||k==3&&ultimate.now<ultimate.most)return;cancel();selected_=k;equip_=k==3?0:.45f;events.push_back({equipNames[k]});}
void Hush::launch(int k,bool under,const AbilityInput& in){
    const int id=nextId_++;Vec3 dir=unit(in.look),at=in.eye+dir*30;float speed=k==3?2500.f:under?700.f:1800.f;
    flights_.push_back({id,k,at,at,dir*speed,0,0,false,false});auto& f=flights_.back();if(under&&k!=3){f.hover=true;f.prepared=true;f.vel={};}
    events.push_back({k==1?(under?"Q.under":"Q.cast"):k==2?(under?"E.under":"E.cast"):"X.cast",id,at});
    events.push_back({k==1?"Q.fly":k==2?"E.fly":"X.fly",id,at});if(k==3)events.push_back({"X.marker",10000+id,at});if(k==1){if(!endless)--q_;}else if(k==2){if(!endless)--e_;}else if(!endless)ultimate.now=0;
    recover(k,k==3?.15f:.4f);
}
void Hush::burst(const Flight& f,const Player& p,const AbilityInput& in,const World& w){
    if(f.slot==AbilityQ){
        events.push_back({"Q.burst",f.id,f.pos});pulses.push_back({PracticePulse::Flash,f.pos,{},12000,0,2.5f,"Hush:Q"});
        if(w.sees(f.pos,in.eye)){events.push_back({"Q.blinded"});float facing=dot(unit(in.look),unit(f.pos-in.eye));selfFlash_=std::max(selfFlash_,2.5f*std::clamp((facing+1)*.5f,.05f,1.f));}
    }else if(f.slot==AbilityE){
        events.push_back({"E.burst",f.id,f.pos});pulls_.push_back({f.id,f.pos,.5f});if(len(p.pos+Vec3{0,0,100}-f.pos)<=pullRange&&w.sees(f.pos,p.pos+Vec3{0,0,100})){pulled_=.5f;selfPull_=f.pos;selfBonked_=false;events.push_back({"E.pulled"});}
    }else{
        events.push_back({"X.markerEnd",10000+f.id,f.pos});events.push_back({"X.burst",f.id,f.pos});recover(AbilityX,.5f);lifts_.push_back({f.id,f.pos,liftTime});
        // Hush-tagged Area is handled as physical levitation in the shared runtime, not damage.
        PracticePulse x{PracticePulse::Area,f.pos,{},liftRange,0,liftTime,"Hush:X"};x.effectRadius=1200;pulses.push_back(x);
        if(len(p.pos+Vec3{0,0,100}-f.pos)<=liftRange&&w.sees(f.pos,p.pos+Vec3{0,0,100})){levitate_=liftTime;events.push_back({"X.victim"});}
    }
}
float Hush::weaponTimeFactor(bool reload,bool drawing)const{return reload||drawing?1.f:concussWeight(selfConcuss_,.3f,.7f,.6340665f);}
void Hush::push(Command& c,const Player& p,const World&,float dt)const{
    if(selfConcuss_>0){c.top*=concussWeight(selfConcuss_,.15f,.75f,1.4451169f);c.jump=false;}
    if(flowWait_>0&&!p.onGround){c.gravity=0;c.force=c.force-p.vel*(1.f/dt);c.forward=c.side=0;c.jump=false;}
    if(flowMove_>0){c.forward=c.side=0;c.jump=false;c.gravity=0;c.force=c.force+(flowDir_*1700.f-p.vel)*(1.f/dt);}
    if(pulled_>0){Vec3 dir=unit(selfPull_-(p.pos+Vec3{0,0,100}));c.force=c.force+dir*2500.f;}
    if(levitate_>0){c.gravity=0;c.jump=false;float z=std::clamp((levitate_-(liftTime-.4f))*1000.f,0.f,450.f);c.force.z+=(z-p.vel.z)/dt;}
}
void Hush::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);after_=std::max(0.f,after_-dt);selfFlash_=std::max(0.f,selfFlash_-dt);
    const float oldLift=levitate_,oldPull=pulled_;levitate_=std::max(0.f,levitate_-dt);pulled_=std::max(0.f,pulled_-dt);
    selfConcuss_=std::max(0.f,selfConcuss_-dt);
    // The player movement step just recorded actual collision velocity losses.
    if(oldPull>0&&!selfBonked_){
        Vec3 d=selfPull_-p.pos;d.z=0;const float n=len(d);
        if(n>20){d=d*(1.f/n);if(dot(p.wall,d)<-.01f||dot(p.bodyWall,d)<-.01f){selfConcuss_=concussTime;selfBonked_=true;}}
    }
    if(oldLift>0&&levitate_<=0)events.push_back({"X.victimEnd"});if(oldPull>0&&pulled_<=0)events.push_back({"E.pulledEnd"});
    if(flowWait_>0){flowWait_-=dt;if(flowWait_<=0){flowMove_=.4f;flowDir_=unit(flowAnchor_-(p.pos+Vec3{0,0,p.eye}));events.push_back({"C.activate"});events.push_back({"C.burst",flowId_,flowAnchor_});}}
    if(flowMove_>0)flowMove_=std::max(0.f,flowMove_-dt);
    bool fire=in.fire&&!oldFire_,alt=in.burst&&!oldAlt_;oldFire_=in.fire;oldAlt_=in.burst;
    for(auto& f:flights_){
        f.age+=dt;f.before=f.pos;f.phase+=dt;bool detonate=false;
        if(f.windup){f.windupLeft-=dt;if(f.windupLeft<=0){burst(f,p,in,w);f.age=100;}continue;}
        if(f.slot==3){f.vel=unit(in.look)*2500.f;if(fire||in.clicked[3]){if(f.age>.15f){detonate=true;fire=false;}}if(f.age>=2.f)detonate=true;}
        else if(in.clicked[f.slot]&&!f.redirected){f.redirected=true;f.hover=false;f.phase=0;f.vel=unit(in.look)*2250;events.push_back({f.slot==1?"Q.redirect":"E.redirect",f.id,f.pos});if(after_<=0)recover(f.slot,.35f);}
        if(!f.hover&&!detonate){Vec3 end=f.pos+f.vel*dt;auto h=w.raycast(f.pos,end,true);
            if(h.found){f.pos=f.pos+(end-f.pos)*h.t+h.n*3;detonate=true;}else f.pos=end;}
                // The authored redirected fuse is independent of the initial 3s / prepared 8s fuse.
        const float redirectFuse=f.slot==AbilityQ&&f.prepared?.3f:.5f;
        if(f.slot!=3&&!f.hover&&(f.redirected?f.phase>=redirectFuse:f.age>=3.f))detonate=true;
        if(f.hover&&f.age>=8.f){events.push_back({f.slot==1?"Q.fizzle":"E.fizzle",f.id,f.pos});f.age=100;}else if(detonate&&f.slot!=3){f.windup=true;f.windupLeft=f.slot==AbilityE?.8f:.5f;f.vel={};events.push_back({f.slot==1?"Q.windup":"E.windup",f.id,f.pos});}else if(detonate){burst(f,p,in,w);f.age=100;}
    }
    std::erase_if(flights_,[](const Flight& f){return f.age>=100;});
    for(auto& f:pulls_){f.left-=dt;PracticePulse pull{PracticePulse::AstraPull,f.at,{},pullRange,0,concussTime,"Hush:E"};pull.effectRadius=600;pulses.push_back(pull);}std::erase_if(pulls_,[](const Field& f){return f.left<=0;});
    for(auto& f:lifts_){f.left-=dt;if(f.left<=0)events.push_back({"X.end",f.id,f.at});}std::erase_if(lifts_,[](const Field& f){return f.left<=0;});
    if(in.leaves&&!guidedUlt())cancel();
    if(after_<=0&&!guidedUlt()){
        if(in.clicked[0]&&c_&&flowWait_<=0&&flowMove_<=0){
            cancel();flowId_=nextId_++;Vec3 dest=in.eye+unit(in.look)*1500.f;auto h=w.raycast(in.eye,dest,true);flowAnchor_=h.found?in.eye+(dest-in.eye)*h.t+h.n*60:dest;
            flowWait_=.35f;events.push_back({"C.cast",flowId_,flowAnchor_});events.push_back({"C.anchor",flowId_,flowAnchor_});if(!endless)--c_;recover(0,.35f);
        }
        for(int k=1;k<4;++k)if(in.clicked[k]&&selected_!=k&&std::none_of(flights_.begin(),flights_.end(),[k](const Flight& f){return f.slot==k;}))select(k);
        if(selected_>=1&&equip_<=0&&(fire||alt)&&(!(selected_==3)||fire))launch(selected_,alt,in);
    }
    thrown.clear();for(auto& f:flights_){Thrown b;b.id=f.id;b.pos=f.pos;b.before=f.before;b.vel=f.vel;b.age=f.age;b.slot=f.slot;thrown.push_back(b);
        if(f.slot==AbilityX){auto hit=w.raycast(f.pos,f.pos-Vec3{0,0,20000},true);if(hit.found){Thrown marker;marker.id=10000+f.id;marker.pos=marker.before=f.pos-Vec3{0,0,20000*hit.t}+Vec3{0,0,3};marker.vel={1,0,0};marker.age=f.age;thrown.push_back(marker);}}
    }hud();
}



