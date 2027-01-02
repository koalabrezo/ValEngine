#include "waylay.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace {
float length(Vec3 p){return std::sqrt(dot(p,p));}
Vec3 unit(Vec3 p){float n=length(p);return n>.001f?p*(1.f/n):Vec3{1,0,0};}
Vec3 flat(Vec3 p){return unit({p.x,p.y,0});}
float tick(float t,float dt){return std::max(0.f,t-dt);}
constexpr float dashDuration=.4f,dashSpeed=2000.f;
// Riot 11.00 + 11.08 live balance supersedes older cooked blueprint defaults.
constexpr float saturateRadius=600.f,convergentHalfWidth=675.f;
constexpr float anchorLife=8.f,hasteLife=7.f; float hinderCurve(float left,float a,float b,float c){if(left<=0)return 1.f;float x=std::clamp(1.f-left/3.f,0.f,1.f);return x<.6f?a+(b-a)*x/.6f:x<.85f?b+(c-b)*(x-.6f)/.25f:c;}
}
const char* Waylay::label(size_t k)const{static const char* n[]={"SATURATE","LIGHTSPEED","REFRACT","CONVERGENT PATHS"};return k<4?n[k]:"";}
const char* Waylay::timerLabel()const{return rewind_>0||record_>0||arm_>0?"REFRACT":haste_>0?"HASTE":"LIGHTSPEED";}
std::string Waylay::hint()const{
    if(rewind_>0)return "REFRACT: RETURNING";
    if(record_>0)return "PRESS E TO REFRACT";
    if(arm_>0)return "REFRACT: CHARGING";
    if(selected_==AbilityQ)return "FIRE: TWO DASHES | ALT FIRE: ONE DASH";
    if(selected_==AbilityX)return "FIRE: CONVERGENT PATHS";
    return {};
}
void Waylay::refill(){
    c_=q_=e_=1;kills_=0;selected_=castSlot_=-1;dashCount_=0;previewId_=0;
    equip_=cast_=dash_=dashGap_=record_=arm_=rewind_=rewindTotal_=rewindDelay_=haste_=hinder_=arrivalFlash_=aimLock_=0;
    fire_=alt_=fallImmune_=rewindStarted_=false;ultimate={8,8,false}; grenades_.clear();beams_.clear();trail_.clear();trailDistances_.clear();hit_.clear();
    teleport_.reset();viewRestore_.reset();events.clear();pulses.clear();show();
}
void Waylay::drop(){refill();events.push_back({"reset"});}
void Waylay::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);if(e_==0&&++kills_>=2){e_=1;kills_=0;}show();}
void Waylay::cancel(){if((selected_==AbilityX||aimLock_>0)&&previewId_){events.push_back({"X.previewEnd",previewId_,previewFrom_});previewId_=0;}if(selected_>=0){static const char* names[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({names[selected_]});}selected_=-1;equip_=0;}
void Waylay::select(int k){
    if(selected_==k||cast_>0||dash_>0||dashGap_>0||rewind_>0||k==AbilityE||(k==AbilityC&&c_<=0)||(k==AbilityQ&&q_<=0)||(k==AbilityX&&ultimate.now<ultimate.most))return;
    cancel();selected_=k;equip_=k==AbilityQ?.8f:k==AbilityX?.7f:.6f;static const char* names[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({names[k]});if(k==AbilityX){previewId_=next_++;events.push_back({"X.preview",previewId_,previewFrom_});}
}
void Waylay::after(int k,float t){selected_=-1;equip_=0;castSlot_=k;cast_=t;}
void Waylay::startDash(Vec3 dir,bool second){
    if(second)dir.z=std::min(0.f,dir.z);
    dashDir_=unit(dir);dash_=dashDuration;fallImmune_=true;events.push_back({second?"Q.second":dashCount_==1?"Q.single":"Q.first"});
}
float Waylay::weaponTimeFactor(bool reloading,bool drawing)const{return reloading||drawing?1.f/hinderCurve(hinder_,3.f,1.5f,1.2f):hinderCurve(hinder_,.3f,.4f,.7f);} void Waylay::push(Command& c,const Player& p,const World&,float dt)const{
    if(haste_>0)c.top*=1.1f;
    if(hinder_>0){float f=hinderCurve(hinder_,.1f,.4f,.7f);c.top*=f;if(p.vel.z<0)c.gravity*=f;}

    if(dash_>0){
        c.forward=c.side=0;c.jump=false;c.gravity=0;
        c.force=c.force+(dashDir_*dashSpeed*(hinder_>0?.5f:1.f)-p.vel)*(1.f/std::max(.001f,dt));
    }else if(dashGap_>0){c.forward=c.side=0;c.jump=false;c.gravity=0;c.force=c.force-p.vel*(1.f/std::max(.001f,dt));}else if(rewind_>0){
        c.forward=c.side=0;c.jump=false;c.gravity=0;
        Vec3 desired=rewindStarted_?(rewindTarget_-p.pos)*(1.f/std::max(.001f,dt)):Vec3{};
        float n=length(desired);if(n>14000)desired=desired*(14000.f/n);
        c.force=c.force+(desired-p.vel)*(1.f/std::max(.001f,dt));
    }
}
void Waylay::beginAnchor(const Player& p,const World& w){
    if(e_<=0)return;Vec3 at=p.pos;
    if(!p.onGround){auto h=w.raycast(p.pos+Vec3{0,0,5},p.pos-Vec3{0,0,500},true);if(!h.found||h.n.z<.4f)return;at.z+=5.f-505.f*h.t;}
    if(!endless)--e_;anchor_=at;anchorId_=next_++;trail_={anchor_};if(length(p.pos-anchor_)>1)trail_.push_back(p.pos);
    arm_=1.f;record_=0;events.push_back({"E.record"});events.push_back({"E.marker",anchorId_,anchor_});
}
void Waylay::beginRewind(const Player& p,const World&,Vec3 look){
    if(record_<=0||arm_>0)return;record_=0;arm_=0;cancel();dash_=dashGap_=0;dashCount_=0;cast_=0;returnLook_=look;
    if(trail_.empty()||length(trail_.back()-p.pos)>1)trail_.push_back(p.pos);
    std::reverse(trail_.begin(),trail_.end());trailDistances_.assign(trail_.size(),0.f);
    for(size_t k=1;k<trail_.size();k++)trailDistances_[k]=trailDistances_[k-1]+length(trail_[k]-trail_[k-1]);
    float d=trailDistances_.back();rewindTotal_=std::clamp(.35f+(std::max(0.f,d-250.f)/4750.f)*1.65f,.35f,2.f);
    rewind_=rewindTotal_;rewindDelay_=.05f;rewindStarted_=false;rewindTarget_=p.pos;events.push_back({"E.begin"});
}
void Waylay::advanceRewind(const Player& p,float dt){
    if(rewind_<=0)return;
    if(rewindDelay_>0){rewindDelay_=tick(rewindDelay_,dt);if(rewindDelay_<=0){rewindStarted_=true;events.push_back({"E.rewind"});}return;}
    rewind_=tick(rewind_,dt);
    float d=trailDistances_.back()*(1.f-rewind_/rewindTotal_);
    auto it=std::lower_bound(trailDistances_.begin(),trailDistances_.end(),d);
    size_t i=std::min(size_t(it-trailDistances_.begin()),trail_.size()-1);
    if(i==0)rewindTarget_=trail_.front();else{float a=trailDistances_[i-1],b=trailDistances_[i];rewindTarget_=trail_[i-1]+(trail_[i]-trail_[i-1])*((d-a)/std::max(.001f,b-a));}
    if(rewind_<=0){
        teleport_=anchor_;viewRestore_=returnLook_;arrivalFlash_=.2f;rewindStarted_=false;fallImmune_=false;events.push_back({"E.arrive"});events.push_back({"E.markerEnd",anchorId_,anchor_});after(AbilityE,.8f);trail_.clear();trailDistances_.clear();
    }
}
std::optional<Vec3> Waylay::takeTeleport(){return std::exchange(teleport_,{});}
std::optional<Vec3> Waylay::takeViewRestore(){return std::exchange(viewRestore_,{});}
std::vector<size_t> Waylay::hinderTargets(Bots& bots,const World& w,const PracticePulse& pulse){
    std::vector<size_t> targets;if(!pulse.source)return targets;std::string source=pulse.source;
    if(source!="Waylay:C"&&source!="Waylay:X")return targets;auto& seen=hit_[int(pulse.innerRange)];
    for(size_t i=0;i<bots.list.size();++i){auto& b=bots.list[i];if(!b.exists||!b.alive||seen.count(i))continue;
        Vec3 pos=b.j.pos+Vec3{0,0,90},delta=pos-pulse.at;bool inside=false;
        if(source=="Waylay:C"){inside=length(delta)<=pulse.range&&!w.raycast(pulse.at,pos,true).found;}
        else{Vec3 dir=flat(pulse.direction),side{-dir.y,dir.x,0};float f=dot(delta,dir),s=std::abs(dot(delta,side));inside=f>=0&&f<=3600&&s<=pulse.range&&std::abs(delta.z)<=1250;}
        if(inside){seen.insert(i);targets.push_back(i);}
    }
    return targets;
}
void Waylay::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=tick(equip_,dt);cast_=tick(cast_,dt);float oldHaste=haste_;haste_=tick(haste_,dt);if(oldHaste>0&&haste_<=0)events.push_back({"X.hasteEnd"});hinder_=tick(hinder_,dt);arrivalFlash_=tick(arrivalFlash_,dt);aimLock_=tick(aimLock_,dt);
    if(arm_>0){arm_=tick(arm_,dt);if(arm_<=0){record_=anchorLife;events.push_back({"E.ready"});}}
    if(record_>0){record_=tick(record_,dt);if(record_<=0){events.push_back({"E.expire"});events.push_back({"E.markerEnd",anchorId_,anchor_});trail_.clear();}}
    if((arm_>0||record_>0)&&(trail_.empty()||length(p.pos-trail_.back())>65))trail_.push_back(p.pos);
    bool justStopped=false;if(dash_>0){dash_=tick(dash_,dt);if(dash_<=0){justStopped=true;if(--dashCount_>0)dashGap_=.05f;else{events.push_back({"Q.end"});after(AbilityQ,.2f); }}}
    if(!justStopped&&dashGap_>0&&dash_<=0){dashGap_=tick(dashGap_,dt);if(dashGap_<=0&&dashCount_>0)startDash(in.look,true);}
    if(fallImmune_&&dash_<=0&&dashGap_<=0&&p.onGround&&p.tLanded>.12f)fallImmune_=false;
    if(in.leaves)cancel();
    if(in.clicked[AbilityE]&&rewind_<=0){if(record_>0)beginRewind(p,w,in.look);else if(arm_<=0)beginAnchor(p,w);}
    if(rewind_<=0&&dash_<=0&&dashGap_<=0&&cast_<=0){
        for(int k=0;k<4;k++)if(k!=AbilityE&&in.clicked[k])select(k);
        const bool fire=in.fire&&!fire_,alt=in.burst&&!alt_;
        if(selected_>=0&&equip_<=0&&(fire||(alt&&selected_==AbilityQ))){
            int k=selected_;
            if(k==AbilityC){Vec3 d=unit(in.look),at=in.eye+d*35;int id=next_++;grenades_.push_back({id,at,at,d*2900.f});events.push_back({"C.cast"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.3f);}
            if(k==AbilityQ){dashCount_=alt&&!fire?1:2;if(!endless)--q_;startDash(in.look,false);after(k,0);}
            if(k==AbilityX){if(!endless)ultimate.now=0;ultimate.active=true;int id=next_++;Vec3 d=flat(in.look),at=p.pos+d*300.f;beams_.push_back({id,at,d});aimLock_=.6f;lastAim_=unit(in.look);events.push_back({"X.cast"});after(k,1.05f);}
        }
    }
    for(auto& a:grenades_){
        if(a.grounded){a.windup+=dt;if(a.windup>=.6f){
            Vec3 at=a.pos+Vec3{0,0,20};PracticePulse pulse{PracticePulse::HarborSlow,at,{},saturateRadius,0,3,"Waylay:C"};pulse.innerRange=float(a.id);pulses.push_back(pulse);
            if(length(p.pos+Vec3{0,0,90}-at)<=saturateRadius&&!w.raycast(at,p.pos+Vec3{0,0,90},true).found&&!returnImmune())hinder_=3;
            events.push_back({"C.burst",a.id,a.pos});a.age=99;}
            continue;}
        a.age+=dt;a.before=a.pos;if(a.age>=1&&!a.dropping){a.dropping=true;a.vel={0,0,std::min(0.f,a.vel.z)};events.push_back({"C.drop",a.id,a.pos});}a.vel.z-=980.f*(a.dropping?2.5f:.45f)*dt;
        Vec3 to=a.pos+a.vel*dt;auto h=w.raycast(a.pos,to,true);
        if(h.found){a.pos=a.pos+(to-a.pos)*h.t+h.n*4.f;if(h.n.z>.45f){a.grounded=true;events.push_back({"C.land",a.id,a.pos});}else{a.vel=(a.vel-h.n*(2.f*dot(a.vel,h.n)))*.6f;events.push_back({"C.bounce",a.id,a.pos});}}
        else a.pos=to;
        if(a.age>5){events.push_back({"C.expire",a.id,a.pos});a.age=99;}
    }
    std::erase_if(grenades_,[](const Grenade& a){return a.age>=99;});
    for(auto& a:beams_){a.age+=dt;if(!a.warned){Vec3 desired=unit(in.look);float angle=std::acos(std::clamp(dot(unit(lastAim_),desired),-1.f,1.f));float f=angle>0.001f?std::min(1.f,3.14159265f*dt/angle):1.f;lastAim_=unit(lastAim_*(1-f)+desired*f);viewRestore_=lastAim_;a.dir=flat(lastAim_);a.origin=p.pos+a.dir*300.f;previewDir_=a.dir;previewFrom_=a.origin;if(a.age>=.6f){a.warned=true;if(previewId_){events.push_back({"X.previewEnd",previewId_,previewFrom_});previewId_=0;}events.push_back({"X.handFire"});events.push_back({"X.warning",a.id,a.origin});}}
        if(a.tick==0&&a.age>=1.6f){haste_=hasteLife;events.push_back({"X.fire",a.id,a.origin});events.push_back({"X.haste"});}
        while(a.tick<4&&a.age>=1.6f+float(a.tick)*(.2f/1.5f)){
            ++a.tick;PracticePulse pulse{PracticePulse::HarborSlow,a.origin,a.dir,(convergentHalfWidth/4.f)*float(a.tick),0,6,"Waylay:X"};pulse.innerRange=float(a.id);pulses.push_back(pulse);
        }
        if(a.age>=2.15f){events.push_back({"X.end",a.id,a.origin});ultimate.active=false;}
    }
    std::erase_if(beams_,[](const Beam& a){return a.age>=2.15f;});
    if(hit_.size()>256&&grenades_.empty()&&beams_.empty())hit_.clear();
    advanceRewind(p,dt);if(aimLock_<=0){previewFrom_=p.pos+flat(in.look)*300;previewDir_=flat(in.look);}fire_=in.fire;alt_=in.burst;show();
}
std::vector<Waylay::WarningFootprint> Waylay::xWarningFootprints()const{
    std::vector<WarningFootprint> out;
    // Original GameObject_Terra_X_DelayedBeam_Beam has two 36m minimap warning rectangles.
    // Keep their footprint consistent with the live-width warning and the already processed inner bands.
    for(const auto& a:beams_)if(a.warned&&a.tick<4){
        const float inner=(convergentHalfWidth/4.f)*float(a.tick);
        const float remaining=convergentHalfWidth-inner;if(remaining<=0)continue;
        const Vec3 side{-a.dir.y,a.dir.x,0},middle=a.origin+a.dir*1800.f;
        const float centerOffset=inner+remaining*.5f;
        out.push_back({middle+side*centerOffset,a.dir,1800.f,remaining*.5f});
        out.push_back({middle-side*centerOffset,a.dir,1800.f,remaining*.5f});
    }
    return out;
}
void Waylay::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,1,q_>0||dash_>0,selected_==AbilityQ||dash_>0};slots[AbilityE]={e_,1,e_>0||record_>0,record_>0||arm_>0||rewind_>0};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX};
    recharge={kills_,2};timer=rewind_>0?Timer{rewind_,rewindTotal_}:record_>0?Timer{record_,anchorLife}:arm_>0?Timer{1-arm_,1}:haste_>0?Timer{haste_,hasteLife}:Timer{};
    thrown.clear();markers.clear();for(const auto& a:grenades_){if(!a.grounded)thrown.push_back({a.id,a.pos,a.before,a.vel,a.age});}
    // Native marker particles carry original anchor; do not duplicate with generic circle.
    if((selected_==AbilityX||aimLock_>0)&&previewId_)thrown.push_back({previewId_,previewFrom_,previewFrom_,previewDir_,0});
    for(const auto& a:beams_)thrown.push_back({a.id,a.origin,a.origin,a.dir,a.age});
}