#include "game/abilities/killjoy.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 d){return std::sqrt(dot(d,d));}float xy(Vec3 d){return std::hypot(d.x,d.y);}Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,len(d)));}
Vec3 flat(Vec3 d){return unit({d.x,d.y,0});}
constexpr float ownerRange=4000,swarmRadius=460,swarmDelay=1.f,swarmDuration=4.5f,lockRadius=3200,lockWait=13,lockDetain=8;
}
const char* Killjoy::label(size_t k)const{static const char* names[]={"NANOSWARM","ALARMBOT","TURRET","LOCKDOWN"};return k<4?names[k]:"";}
std::string Killjoy::hint()const{if(selected_==AbilityE)return preview_?"FIRE TO PLACE  |  REACTIVATE TO FLIP  |  HOLD ALT FIRE TO ROTATE":"INVALID TURRET LOCATION";if(selected_==AbilityQ)return preview_?"FIRE TO PLACE":"INVALID ALARMBOT LOCATION";if(selected_==AbilityX)return preview_?"FIRE TO DEPLOY LOCKDOWN":"INVALID LOCKDOWN LOCATION";if(selected_==AbilityC)return "FIRE TO THROW  |  ALT FIRE TO LOB";return {};}
void Killjoy::refill(){selected_=castSlot_=-1;c_=2;equip_=cast_=qCooldown_=eCooldown_=selfDamage_=holdQ_=holdE_=0;wasFire_=wasAlt_=reverse_=recallQ_=recallE_=false;preview_.reset();previewFxSlot_=-1;previewYaw_=altRotate_=0;eCooldownTotal_=20;qSpent_=false;lockNotice_=0;lockCount_=-2;ultimate={9,9,false};flying_.clear();devices_.clear();enemies_.clear();events.clear();pulses.clear();show();}
void Killjoy::drop(){refill();events.push_back({"reset"});}
void Killjoy::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.now+1,ultimate.most);show();}
float Killjoy::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
Killjoy::Device* Killjoy::find(int slot){for(auto& d:devices_)if(d.slot==slot&&d.hp>0&&!d.detonated)return &d;return nullptr;}
const Killjoy::Device* Killjoy::find(int slot)const{for(const auto& d:devices_)if(d.slot==slot&&d.hp>0&&!d.detonated)return &d;return nullptr;}
void Killjoy::endPreview(){if(previewFxSlot_>=0){events.push_back({previewFxSlot_==AbilityQ?"Q.previewEnd":"E.previewEnd",900001});previewFxSlot_=-1;}}
void Killjoy::syncPreview(){int now=preview_&&(selected_==AbilityQ||selected_==AbilityE)?selected_:-1;if(now==previewFxSlot_)return;endPreview();if(now>=0){previewFxSlot_=now;events.push_back({now==AbilityQ?"Q.preview":"E.preview",900001,*preview_});}}
void Killjoy::cancel(){endPreview();if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;preview_.reset();}
void Killjoy::after(int slot,float t){endPreview();selected_=-1;castSlot_=slot;cast_=t;preview_.reset();}
void Killjoy::select(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&(qCooldown_>0||find(k)||(qSpent_&&!endless)))||(k==AbilityE&&(eCooldown_>0||find(k)))||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;cancel();selected_=k;equip_=k==AbilityC?.74f:k==AbilityE?1.1f:k==AbilityX?.52f:.8f;reverse_=false;previewYaw_=altRotate_=0;static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});}
std::optional<Vec3> Killjoy::placement(int k,const AbilityInput& in,const Player& p,const World& w)const{
    const float range=k==AbilityE?450.f:k==AbilityQ?1000.f:50.f;
    const Vec3 dir=unit(in.look),horizontal=flat(in.look);if(xy(horizontal)<.01f)return {};
    const float buffer=k==AbilityE?42.f:k==AbilityQ?50.f:5.f;
    Vec3 at=k==AbilityX?p.pos+horizontal*50.f:in.eye+dir*range;
    if(k!=AbilityX){const auto hit=w.raycast(in.eye,at,true);if(hit.found)at=in.eye+(at-in.eye)*hit.t+hit.n*(hit.n.z>.5f?4.f:buffer);}
    const auto floor=w.raycast(at+Vec3{0,0,35},at-Vec3{0,0,600},true);if(!floor.found||floor.n.z<.7f)return {};
    const Vec3 q=at+Vec3{0,0,35-635*floor.t};if(xy(q-p.pos)>range+6||std::abs(q.z-p.pos.z)>400)return {};
    const float radius=k==AbilityE?35.f:k==AbilityQ?20.f:18.f;
    if(k!=AbilityX&&w.raycast(in.eye,q+Vec3{0,0,12},true).found)return {};
    // Validate device support. The Alarmbot natively permits ledge placement; other devices need a stable base.
    if(k!=AbilityQ)for(const auto d:{Vec3{radius*.6f,0,0},Vec3{-radius*.6f,0,0},Vec3{0,radius*.6f,0},Vec3{0,-radius*.6f,0}}){auto support=w.raycast(q+d+Vec3{0,0,12},q+d-Vec3{0,0,24},true);if(!support.found||support.n.z<.65f)return {};}
    if(w.deeper(q+Vec3{0,0,8},radius,k==AbilityE?100.f:60.f).background>12)return {};
    if(std::any_of(devices_.begin(),devices_.end(),[&](const Device& d){return d.hp>0&&xy(d.pos-q)<radius+25&&std::abs(d.pos.z-q.z)<90;}))return {};
    return q;
}
Killjoy::Device* Killjoy::aimedSwarm(const AbilityInput& in){Device* chosen=nullptr;float score=.96f;for(auto& d:devices_)if(d.slot==AbilityC&&d.armed&&!d.active&&d.hp>0){const auto v=d.pos+Vec3{0,0,10}-in.eye;float s=dot(unit(v),unit(in.look));if(s>score){chosen=&d;score=s;}}return chosen;}
void Killjoy::deploy(int id,int k,Vec3 at,Vec3 dir){float hp=k==AbilityX?200.f:k==AbilityE?100.f:20.f;Device d{id,k,at,at,dir,dir,hp};d.activation=k==AbilityQ?1.5f:k==AbilityE?2.5f:k==AbilityC?0.f:1.f;if(k==AbilityQ&&!endless)qSpent_=true;devices_.push_back(d);static const char* n[]={"C.land","Q.land","E.land","X.land"};events.push_back({n[k],id,at});if(k==AbilityX){ultimate.active=true;if(!endless)ultimate.now=0;}}
void Killjoy::activateSwarm(Device& d){if(d.active||!d.armed||d.hp<=0)return;d.active=true;d.until=swarmDelay+swarmDuration;d.tick=0;events.push_back({"C.open",d.id,d.pos});}
void Killjoy::destroy(Device& d,bool recall){if(d.hp<=0)return;static const char* destroyed[]={"C.destroy","Q.destroy","E.destroy","X.destroy"};const char* e=recall?(d.slot==AbilityQ?"Q.recall":"E.recall"):destroyed[d.slot];events.push_back({e,d.id,d.pos});d.hp=0;if(d.slot==AbilityQ){qCooldown_=recall?20:0;if(recall)qSpent_=false;}if(d.slot==AbilityE)eCooldown_=eCooldownTotal_=recall?20:60;if(d.slot==AbilityX){ultimate.active=false;lockNotice_=2.5f;lockCount_=-1;}}
std::vector<UtilityTargetInfo> Killjoy::utilityTargets()const{std::vector<UtilityTargetInfo> v;for(const auto& d:devices_)if(d.hp>0&&!d.detonated&&!(d.slot==AbilityC&&d.active)){const float radius=d.slot==AbilityC?20:d.slot==AbilityQ?30:d.slot==AbilityE?45:50;const float reveal=d.slot==AbilityC&&d.armed?525:d.slot==AbilityQ&&d.armed&&!d.chasing&&!d.disabled&&d.reactivate<=0?700:1e9f;v.push_back({d.id,d.pos+Vec3{0,0,radius},radius,reveal});}return v;}
std::optional<Vec3> Killjoy::utilityTarget()const{auto v=utilityTargets();if(v.empty())return {};return v.front().pos;}
int Killjoy::utilityId()const{auto v=utilityTargets();return v.empty()?-1:v.front().id;}
float Killjoy::utilityRadius()const{auto v=utilityTargets();return v.empty()?0:v.front().radius;}
void Killjoy::hurtUtility(int id,float n){if(n<=0)return;for(auto& d:devices_)if(d.id==id&&d.hp>0){if(n>=d.hp){destroy(d,false);break;}d.hp-=n;}std::erase_if(devices_,[](const Device& d){return d.hp<=0;});show();}
std::vector<Killjoy::MapDevice> Killjoy::mapDevices()const{std::vector<MapDevice> out;for(const auto& d:devices_)if(d.hp>0&&!d.detonated)out.push_back({d.slot,d.pos,d.forward,d.disabled||d.reactivate>0,d.active});return out;}
void Killjoy::step(const AbilityInput& in,const Player& p,const World& w,float dt){lockNotice_=std::max(0.f,lockNotice_-dt);
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);qCooldown_=std::max(0.f,qCooldown_-dt);eCooldown_=std::max(0.f,eCooldown_-dt);
    if(in.leaves)cancel();const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
    if(in.useClicked)if(auto* d=aimedSwarm(in))activateSwarm(*d);
    auto recall=[&](int k,float& held,bool& fired){if(auto* d=find(k)){if(in.down[k]){held+=dt;if(held>=.35f&&!fired){fired=true;destroy(*d,true);if(k==AbilityE){events.push_back({"E.recallHands"});after(AbilityE,.55f);}}}else{held=0;fired=false;}}else{held=0;fired=false;}};
    recall(AbilityQ,holdQ_,recallQ_);recall(AbilityE,holdE_,recallE_);
    if(cast_<=0){for(int k=0;k<kAbilities;k++)if(in.clicked[k]){if(k==AbilityC&&c_<=0){if(auto* d=aimedSwarm(in))activateSwarm(*d);}else if(k==AbilityE&&selected_==AbilityE)previewYaw_+=3.14159265f;else select(k);}
        if(selected_==AbilityE&&in.burst){if(right)altRotate_=0;altRotate_+=dt;if(altRotate_>.15f)previewYaw_+=dt*1.8f;}else if(selected_==AbilityE&&wasAlt_){if(altRotate_<=.15f)previewYaw_+=3.14159265f;altRotate_=0;}
        if(selected_==AbilityQ||selected_==AbilityE||selected_==AbilityX){preview_=placement(selected_,in,p,w);Vec3 face=flat(in.look);float cosYaw=std::cos(previewYaw_),sinYaw=std::sin(previewYaw_);previewDir_={face.x*cosYaw-face.y*sinYaw,face.x*sinYaw+face.y*cosYaw,0};syncPreview();}
        if(selected_>=0&&equip_<=0){int k=selected_;
            if(k==AbilityC&&(left||right)){const Vec3 d=unit(in.look);Vec3 at=in.eye+d*45,vel=d*(right?650.f:1500.f);vel.z+=right?180.f:110.f;int id=nextId_++;flying_.push_back({id,at,at,vel});events.push_back({right?"C.under":"C.throw"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.65f);}
            else if(k!=AbilityC&&left&&preview_){static const char* n[]={"","Q.cast","E.cast","X.cast"};const int id=nextId_++;const auto pos=*preview_;events.push_back({n[k]});deploy(id,k,pos,previewDir_);after(k,k==AbilityX?.8f:.65f);}
        }
    }
    for(auto& f:flying_){f.before=f.pos;f.age+=dt;f.vel.z-=980*dt;const Vec3 to=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,to,true);if(hit.found){f.pos=f.pos+(to-f.pos)*hit.t+hit.n*4;if(hit.n.z>.45f){deploy(f.id,AbilityC,f.pos,{1,0,0});f.age=99;}else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.5f;}else f.pos=to;if(f.age>10&&f.age<99){events.push_back({"C.destroy",f.id,f.pos});f.age=99;}}
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    for(auto& d:devices_){if(d.hp<=0)continue;d.age+=dt;d.before=d.pos;d.shotPose=std::max(0.f,d.shotPose-dt);if(!d.armed&&d.age>=d.activation){d.armed=true;if(d.slot==AbilityC||d.slot==AbilityQ)events.push_back({d.slot==AbilityC?"C.arm":"Q.arm",d.id,d.pos});if(d.slot==AbilityX){d.active=true;events.push_back({"X.active",d.id,d.pos});}}
        if(d.slot==AbilityC){if(!d.active)continue;d.until-=dt;if(d.until<=swarmDuration)d.tick+=dt;if(d.until<=swarmDuration&&d.tick>=.0222f){int n=int(d.tick/.0222f);d.tick-=n*.0222f;PracticePulse a{PracticePulse::Fire,d.pos,{},swarmRadius,float(n),0,"Killjoy:C"};a.effectRadius=135;pulses.push_back(a);if(xy(p.pos-d.pos)<=swarmRadius&&std::abs(p.pos.z+85-d.pos.z)<135)selfDamage_+=n*.5f;}if(d.until<=0){events.push_back({"C.close",d.id,d.pos});d.hp=0;}continue;}
        if(d.slot==AbilityX){if(!d.detonated&&d.age>=lockWait){d.detonated=true;d.until=1.5f;events.push_back({"X.burst",d.id,d.pos});PracticePulse a{PracticePulse::Detain,d.pos,{},lockRadius,0,lockDetain,"Killjoy:X"};pulses.push_back(a);ultimate.active=false;lockNotice_=2.5f;lockCount_=0;for(auto e:enemies_){Vec3 delta=e+Vec3{0,0,110}-d.pos;if(dot(delta,delta)<=lockRadius*lockRadius)++lockCount_;}}else if(d.detonated){d.until-=dt;if(d.until<=0)d.hp=0;}continue;}
        if(!d.armed)continue;
        const bool disabled=len(d.pos-p.pos)>ownerRange&&!d.chasing;if(disabled!=d.disabled){d.disabled=disabled;if(disabled){d.reactivate=0;events.push_back({d.slot==AbilityQ?"Q.disable":"E.disable",d.id,d.pos});d.active=false;d.burst=0;}else{d.reactivate=2.f;events.push_back({d.slot==AbilityQ?"Q.windup":"E.windup",d.id,d.pos});d.shotClock=.5f;}}if(disabled)continue;if(d.reactivate>0){d.reactivate=std::max(0.f,d.reactivate-dt);if(d.reactivate<=0)events.push_back({d.slot==AbilityQ?"Q.enable":"E.enable",d.id,d.pos});else continue;}
        if(d.slot==AbilityQ){
            if(d.detonated){d.until-=dt;if(d.until<=0){events.push_back({"Q.explode",d.id,d.pos});PracticePulse a{PracticePulse::Vulnerable,d.pos+Vec3{0,0,30},{},700,0,4,"Killjoy:Q"};pulses.push_back(a);d.hp=0;qCooldown_=0;}continue;}
            const Vec3* b=nullptr;float best=d.chasing?2000.f:550.f;for(const auto& at:enemies_){float dist=xy(at-d.pos);if(dist<best&&(d.chasing||w.sees(d.pos+Vec3{0,0,35},at+Vec3{0,0,50}))){b=&at;best=dist;}}
            if(b){if(!d.chasing){d.chasing=true;d.age=0;events.push_back({"Q.detect",d.id,d.pos});}d.aim=flat(*b-d.pos);if(best<=250){d.detonated=true;d.until=.65f;d.shotPose=.65f;continue;}const Vec3 options[]={d.aim,flat({d.aim.x-d.aim.y,d.aim.y+d.aim.x,0}),flat({d.aim.x+d.aim.y,d.aim.y-d.aim.x,0})};for(Vec3 v:options){Vec3 to=d.pos+v*2250*dt;if(w.raycast(d.pos+Vec3{0,0,35},to+Vec3{0,0,35},true).found)continue;auto floor=w.raycast(to+Vec3{0,0,80},to-Vec3{0,0,150},true);if(floor.found&&floor.n.z>.5f){d.pos=to+Vec3{0,0,80-230*floor.t};d.forward=v;break;}}}
            else if(d.chasing&&d.age>=4){d.detonated=true;d.until=.65f;d.shotPose=.65f;}
        }else{
            d.shotClock=std::max(0.f,d.shotClock-dt);const Vec3 muzzle=d.pos+Vec3{0,0,85};const Vec3* target=nullptr;float best=20000.f;
            for(const auto& at:enemies_){Vec3 towards=at+Vec3{0,0,110}-muzzle;float dist=len(towards);if(dist<best&&dot(flat(towards),d.forward)>=.6427876f&&w.sees(muzzle,at+Vec3{0,0,110})){target=&at;best=dist;}}
            if(!target){d.burst=0;d.active=false;d.aim=d.forward;continue;}
            d.aim=flat(*target-d.pos);if(!d.active){d.active=true;d.shotClock=std::max(d.shotClock,.5f);}
            if(d.shotClock<=0){Vec3 origin=muzzle+Vec3{d.aim.x*35,d.aim.y*35,0};Vec3 aiming=unit(*target+Vec3{0,0,110}-origin);float damage=best<=2000?8.f:best<=3500?6.f:4.f;PracticePulse shot{PracticePulse::DeviceShot,origin,aiming,best+200,damage,0,"Killjoy:E"};pulses.push_back(shot);events.push_back({"E.fire",d.id,origin});d.shotPose=.15f;if(++d.burst>=3){d.burst=0;d.shotClock=1.f;}else d.shotClock=1.f/12.f;}
        }
    }
    std::erase_if(devices_,[](const Device& d){return d.hp<=0;});wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Killjoy::show(){
    const auto* q=find(AbilityQ);const auto* e=find(AbilityE);const auto* x=find(AbilityX);slots[AbilityC]={c_,2,c_>0||find(AbilityC),selected_==AbilityC};slots[AbilityQ]={q||(!qSpent_&&qCooldown_<=0)||endless?1:0,1,q?!q->disabled&&q->reactivate<=0:(!qSpent_||endless)&&qCooldown_<=0,selected_==AbilityQ||q!=nullptr};slots[AbilityE]={e||eCooldown_<=0?1:0,1,e?!e->disabled&&e->reactivate<=0:eCooldown_<=0,selected_==AbilityE||e!=nullptr};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX||ultimate.active};timer=x?Timer{std::max(0.f,lockWait-x->age),lockWait}:qCooldown_>0||eCooldown_>0?Timer{std::max(qCooldown_,eCooldown_),eCooldown_>=qCooldown_?eCooldownTotal_:20.f}:Timer{};
    thrown.clear();for(const auto& f:flying_){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=AbilityC;thrown.push_back(t);}
    if(preview_&&selected_!=AbilityX){Thrown t{900001,*preview_,*preview_,previewDir_,equip_};t.slot=selected_;t.worldAnim="world.preview";thrown.push_back(t);}
    for(const auto& d:devices_)if(d.hp>0){Vec3 dir=d.slot==AbilityE?d.aim:d.forward;float age=d.age;std::string anim;
        if(d.slot==AbilityC){anim=d.active?"world.active":d.armed?"world.idle":"world.deploy";if(d.active)age=swarmDelay+swarmDuration-d.until;}
        else if(d.slot==AbilityQ){anim=d.detonated?"world.explode":d.chasing?"world.run":d.armed?"world.idle":"world.deploy";if(d.reactivate>0)anim="world.idle";if(d.detonated)age=.65f-d.until;}
        else if(d.slot==AbilityE){anim=d.disabled?"world.disabled":d.reactivate>0?"world.reactivate":d.shotPose>0?"world.fire":!d.armed?"world.deploy":d.active?"world.alert":"world.idle";if(d.reactivate>0)age=2.f-d.reactivate;else if(d.shotPose>0)age=.15f-d.shotPose;}
        else{anim=d.detonated?"world.activate":d.age>=10?"world.windup":d.armed?"world.idle":"world.deploy";if(d.reactivate>0)anim="world.idle";if(d.detonated)age=1.5f-d.until;else if(d.age>=10)age=d.age-10;}
        Thrown t{d.id,d.pos,d.before,dir,age};t.slot=d.slot;t.worldAnim=anim;thrown.push_back(t);
    }
}