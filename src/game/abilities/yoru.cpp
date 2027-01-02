#include "yoru.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace {
float len(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){float n=len(v);return n>.001f?v*(1/n):Vec3{1,0,0};}
Vec3 horizontal(Vec3 v){return unit({v.x,v.y,0});}
float angle(Vec3 v){return std::atan2(v.y,v.x);}
constexpr float beaconLife=20,cloneLife=10,blindSpeed=2900,blindWindup=.6f; // native SyncedTimer, not unused FlashDelay .7
constexpr float blindGravityBefore=.45f,blindGravityAfter=-.1f,blindInherit=.1f,blindRestitution=.3f,blindFriction=.7f;
constexpr float flashRange=12000,cloneWindup=.6f,xLife=10;
// Original separate CloakStateMachine: StartCloak (.75), CastDelay (.2), FullCloak (10), Uncloak (1).
// PostCloak (2) is the parallel equipment-state tail, not additional immunity.
constexpr float xStart=.75f,xDelay=.2f,xUncloak=1.f,xPost=2.f;
const char* equipNames[]={"C.equip","Q.equip","E.equip","X.equip"};
const char* cancelNames[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};
}
const char* Yoru::label(size_t i)const{static const char* n[]={"FAKEOUT","BLINDSIDE","GATECRASH","DIMENSIONAL DRIFT"};return i<4?n[i]:"";}
const char* Yoru::timerLabel()const{return drift_>0||enter_>0?"DIMENSIONAL DRIFT":!beacons_.empty()?"GATECRASH":"FAKEOUT";}
std::string Yoru::hint()const{if(aimed_)return "USE TO ACTIVATE / FAKE";return {};}
void Yoru::hud(){
    slots[0]={c_,1,c_>0,selected_==0};slots[1]={q_,1,q_>0&&!cloaked(),selected_==1};
    slots[2]={e_,2,e_>0||!beacons_.empty(),selected_==2};slots[3]={0,1,ultimate.now>=ultimate.most||cloaked(),selected_==3||cloaked()};
    ultimate.active=drift_>0||enter_>0;timer={};
    if(drift_>0)timer={drift_,xLife};else if(!beacons_.empty())timer={std::max(0.f,beaconLife-beacons_.back().age),beaconLife};
    else if(!clones_.empty()&&clones_.back().active)timer={std::max(0.f,cloneLife-clones_.back().age),cloneLife};
}
void Yoru::refill(){drop();events.clear();pulses.clear();c_=q_=1;e_=2;ultimate={8,8,false};recharge={0,2};nextId_=1;oldFire_=oldAlt_=false;hud();}
void Yoru::drop(){
    clones_.clear();beacons_.clear();flashes_.clear();driftSeen_.clear();driftNear_=targeter_=false;driftBlend_=driftBlur_=0;placement_.reset();thrown.clear();markers.clear();pulses.clear();bots_.clear();
    events.push_back({"reset"});selected_=recoverSlot_=-1;equip_=recovery_=enter_=drift_=tpWait_=selfFlash_=uncloak_=postCloak_=0;aimed_=tpId_=0;teleport_.reset();hud();
}
void Yoru::killed(bool){if(ultimate.now<ultimate.most)++ultimate.now;if(e_<2&&++recharge.now>=2){++e_;recharge.now=0;}hud();}
void Yoru::cancel(){if(targeter_){events.push_back({"E.untarget",99013});targeter_=false;}placement_.reset();if(selected_>=0)events.push_back({cancelNames[selected_]});selected_=-1;equip_=0;}
void Yoru::recover(int k,float t){if(targeter_){events.push_back({"E.untarget",99013});targeter_=false;}placement_.reset();selected_=-1;equip_=0;recoverSlot_=k;recovery_=t;}
void Yoru::select(int k){if(k==0&&(!c_||cloaked())||k==1&&(!q_||cloaked())||k==2&&!e_||k==3&&(cloaked()||ultimate.now<ultimate.most))return;
    cancel();selected_=k;equip_=.8f;events.push_back({equipNames[k]});}
void Yoru::push(Command& c,const Player&,const World&,float)const{if(drift_>0)c.top*=1.39f;if(tpWait_>0){c.forward=c.side=0;c.jump=false;}}
std::optional<Vec3> Yoru::takeTeleport(){return std::exchange(teleport_,{});}
void Yoru::endDrift(){if(drift_<=0)return;drift_=0;driftSeen_.clear();if(driftNear_)events.push_back({"X.nearEnd"});driftNear_=false;cancel();events.push_back({"X.exit"});uncloak_=xUncloak;postCloak_=xPost;recover(AbilityX,.8f);}
std::vector<UtilityTargetInfo> Yoru::utilityTargets()const{
    std::vector<UtilityTargetInfo> out;
    for(const auto& c:clones_)if(c.active&&c.flash<0)out.push_back({c.id,c.body.pos+Vec3{0,0,100},70});
    for(const auto& e:beacons_)out.push_back({e.id,e.body.pos+Vec3{0,0,25},35,e.moving?400.f:800.f});return out;
}
void Yoru::hurtUtility(int id,float damage){
    for(const auto& c:clones_)if(c.id==id){Vec3 closest=c.body.pos+c.dir*100;float best=1e20f;for(auto b:bots_){float d=len(b-c.body.pos);if(d<best){best=d;closest=b;}}hurtUtilityFrom(id,damage,closest);return;}
    hurtUtilityFrom(id,damage,{});
}
void Yoru::hurtUtilityFrom(int id,float dmg,Vec3 who){
    if(dmg<=0)return;
    for(auto& c:clones_)if(c.id==id&&c.active&&c.flash<0){c.flash=cloneWindup;c.dir=horizontal(who-c.body.pos);c.moving=false;events.push_back({"C.hit",id,c.body.pos});return;}
    for(auto& e:beacons_)if(e.id==id){e.health-=dmg;if(e.health<=0){events.push_back({"E.destroy",id,e.body.pos});if(tpId_==id){tpId_=0;tpWait_=0;}std::erase_if(beacons_,[=](const Device& d){return d.id==id;});}return;}
}
void Yoru::flash(Vec3 at,Vec3 dir,bool directional,const AbilityInput& in,const World& w){
    float duration=directional?2.f:1.5f;
    PracticePulse p{PracticePulse::Flash,at,dir,flashRange,0,duration,directional?"Yoru:C":"Yoru:Q"};
    pulses.push_back(p);
    Vec3 delta=in.eye-at;float distance=len(delta);
    if(!cloaked()&&distance<flashRange&&w.sees(at,in.eye)&&(!directional||dot(unit(delta),dir)>.8660254f)){
        float facing=dot(unit(in.look),unit(at-in.eye));float scale=.2f+.8f*std::clamp((facing+.15f)/1.15f,0.f,1.f);
        selfFlash_=std::max(selfFlash_,duration*scale);
    }
}
std::vector<Yoru::CloneVisual> Yoru::cloneVisuals()const{std::vector<CloneVisual> out;for(const auto& c:clones_)if(c.active&&c.flash<0)out.push_back({c.id,c.body.pos,c.dir,c.weapon});return out;}
void Yoru::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);recovery_=std::max(0.f,recovery_-dt);selfFlash_=std::max(0.f,selfFlash_-dt);
    // Native start cloak and cast delay block firing but are NOT invulnerable. Full cloak is 10 s.
    uncloak_=std::max(0.f,uncloak_-dt);postCloak_=std::max(0.f,postCloak_-dt);
    float activeStep=dt;
    if(enter_>0){enter_-=dt;if(enter_<=0){activeStep=-enter_;enter_=0;drift_=xLife;selfFlash_=0;events.push_back({"X.cloak"});}else activeStep=0;}
    if(drift_>0){if(drift_<=activeStep){const float remainder=activeStep-drift_;endDrift();uncloak_=std::max(0.f,uncloak_-remainder);postCloak_=std::max(0.f,postCloak_-remainder);}else drift_-=activeStep;} driftBlend_=std::clamp(driftBlend_+((cloaked()||enter_>0)?dt/.35f:-dt/.6f),0.f,1.f);// Native Stealth_BlurCurve, sampled from full velocity magnitude.
    if(cloaked()){const float speed=std::sqrt(dot(p.vel,p.vel));const float t=std::clamp((speed-100.f)/600.f,0.f,1.f),u=1.f-t;driftBlur_=u*u*(1+2*t)*.4f+t*t*(3-2*t)-t*t*u*600.f*.0027882447f;}else driftBlur_=0;
    driftSeen_.clear();bool nearby=false;if(cloaked())for(Vec3 bot:bots_){if(len(bot-p.pos)<=1500)nearby=true;if(w.sees(in.eye,bot+Vec3{0,0,120}))driftSeen_.push_back(bot);}if(nearby!=driftNear_){driftNear_=nearby;events.push_back({nearby?"X.near":"X.nearEnd"});}
    auto move=[&](Device& d,float speed){if(!d.moving)return;Command c;c.forward=1;c.yaw=angle(d.dir);MovementSettings m;m.maxSpeed=speed;m.weaponFactor=1;stepMovement(d.body,c,m,w,dt);};
    for(auto& c:clones_)if(c.active){c.age+=dt;if(c.flash>=0){c.flash-=dt;if(c.flash<=0){events.push_back({"C.flash",c.id,c.body.pos+Vec3{0,0,135}});flash(c.body.pos+Vec3{0,0,135},c.dir,true,in,w);c.age=cloneLife+1;c.flash=-1;}}else{move(c,630);if(horizontalSpeed(c.body)>110){c.stepTimer+=dt;if(c.stepTimer>=.28f){c.stepTimer-=.28f;events.push_back({"C.step",c.id,c.body.pos});}}else c.stepTimer=0;if(c.age>=cloneLife)events.push_back({"C.expire",c.id,c.body.pos});}}
    std::erase_if(clones_,[](const Device& c){return c.age>=cloneLife&&c.flash<0;});
    for(auto& e:beacons_){e.age+=dt;if(e.age>.2f)move(e,810);if(e.age>=beaconLife)events.push_back({"E.expire",e.id,e.body.pos});}
    std::erase_if(beacons_,[](const Device& e){return e.age>=beaconLife;});
    for(auto& f:flashes_){f.age+=dt;f.before=f.pos;
        // Native FiniteSpeedMovement and ProjectileBounce: pre-impact gravity .45, post-impact -.1.
        // Native component implementation is unavailable; use standard normal restitution/tangent friction.
        float left=dt,elapsed=0;const bool previouslyBounced=f.bounce>=0;float firstImpact=-1.f;
        for(int hitCount=0;left>1e-6f&&hitCount<3;++hitCount){
            const Vec3 a{0,0,-980.f*(f.bounce<0?blindGravityBefore:blindGravityAfter)};
            const Vec3 end=f.pos+f.vel*left+a*(.5f*left*left);auto hit=w.raycast(f.pos,end,true);
            if(!hit.found){f.pos=end;f.vel=f.vel+a*left;elapsed+=left;left=0;break;}
            const float spent=std::clamp(hit.t,0.f,1.f)*left;
            f.pos=f.pos+(end-f.pos)*hit.t+hit.n*2.f;f.vel=f.vel+a*spent;elapsed+=spent;left-=spent;
            const float vn=dot(f.vel,hit.n);const Vec3 tangent=f.vel-hit.n*vn;
            f.vel=tangent*(1.f-blindFriction)-hit.n*(vn*blindRestitution);
            events.push_back({"Q.bounce",f.id,f.pos});
            if(f.bounce<0){f.bounce=blindWindup;firstImpact=elapsed;events.push_back({"Q.windup",f.id,f.pos});}
            if(spent<1e-6f){left=0;break;}
        }
        if(f.bounce>=0){f.bounce-=previouslyBounced?dt:std::max(0.f,dt-firstImpact);if(f.bounce<=0){events.push_back({"Q.flash",f.id,f.pos});flash(f.pos,{},false,in,w);f.age=20;}}
        else if(f.age>=2){events.push_back({"Q.fizzle",f.id,f.pos});f.age=20;}
    }
    std::erase_if(flashes_,[](const Flash& f){return f.age>=20;});
    if(tpWait_>0){tpWait_-=dt;if(tpWait_<=0){auto it=std::find_if(beacons_.begin(),beacons_.end(),[&](const Device& e){return e.id==tpId_;});
        if(it!=beacons_.end()){Vec3 pos=it->body.pos;if(w.deeper(pos,42,196).background<=1){teleport_=pos;events.push_back({"E.arrive",it->id,pos});}else events.push_back({"E.destroy",it->id,pos});beacons_.erase(it);}
        tpId_=0;if(!cloaked())recover(AbilityE,.7f); /* native post-teleport PreventUsing state */}}
    aimed_=0;float best=.96f;auto aim=[&](const Device& d){Vec3 delta=d.body.pos+Vec3{0,0,35}-in.eye;float score=dot(unit(delta),unit(in.look));if(score>best&&len(delta)<12000){best=score;aimed_=d.id;}};
    for(auto& e:beacons_)aim(e);for(auto& c:clones_)if(!c.active)aim(c);
    bool fire=in.fire&&!oldFire_,alt=in.burst&&!oldAlt_;oldFire_=in.fire;oldAlt_=in.burst;
    if(in.useClicked&&aimed_&&enter_<=0&&tpWait_<=0){
        for(auto& c:clones_)if(c.id==aimed_&&!c.active){c.active=c.moving=true;c.age=0;events.push_back({"C.activate",c.id,c.body.pos});events.push_back({"C.spawn",c.id,c.body.pos});break;}
        for(auto it=beacons_.begin();it!=beacons_.end();++it)if(it->id==aimed_){events.push_back({"E.fakeSelf",nextId_++,p.pos});events.push_back({"E.fake",it->id,it->body.pos});beacons_.erase(it);break;}
    }
    if(enter_<=0&&tpWait_<=0&&recovery_<=0){
        if(in.leaves&&!cloaked())cancel();
        for(int k=0;k<4;++k)if(in.clicked[k]){
            if(k==AbilityX&&cloaked()){endDrift();break;}
            if(k==AbilityE&&!beacons_.empty()&&selected_!=AbilityE){
                auto it=std::find_if(beacons_.begin(),beacons_.end(),[&](const Device&e){return e.id==aimed_;});if(it==beacons_.end())it=std::prev(beacons_.end());
                cancel();tpId_=it->id;tpWait_=.5f;it->moving=false;events.push_back({"E.teleport",nextId_++,p.pos});break;
            }
            if(k!=selected_)select(k);
        }
        if(selected_==AbilityE){placement_.reset();Vec3 dest=in.eye+unit(in.look)*300.f;auto wall=w.raycast(in.eye,dest,true);if(wall.found)dest=in.eye+(dest-in.eye)*wall.t+wall.n*5.f;auto floor=w.raycast(dest+Vec3{0,0,45},dest-Vec3{0,0,350},true);if(floor.found&&floor.n.z>.65f){Vec3 at=dest+Vec3{0,0,45-395*floor.t+2};if(std::hypot(at.x-p.pos.x,at.y-p.pos.y)<=302&&w.deeper(at,35,100).background<=1&&w.sees(in.eye,at+Vec3{0,0,25}))placement_=at;}if(placement_&&!targeter_){targeter_=true;events.push_back({"E.target",99013,*placement_});}if(!placement_&&targeter_){targeter_=false;events.push_back({"E.untarget",99013});}} if(selected_>=0&&equip_<=0&&(fire||alt)){
            const int k=selected_;int id=nextId_++;
            if(k==AbilityC){Device c;c.id=id;c.weapon=lastWeapon_;c.dir=horizontal(in.look);c.body=p;c.body.vel={};
                Vec3 start=p.pos+c.dir*80;if(w.deeper(start,42,196).background<=1)c.body.pos=start;
                c.active=c.moving=!alt;clones_.push_back(c);events.push_back({alt?"C.drop":"C.cast",id,c.body.pos});events.push_back({alt?"C.puddle":"C.spawn",id,c.body.pos});
                if(!endless)--c_;recover(k,.5f);}
            else if(k==AbilityQ&&fire){Vec3 dir=unit(in.look),at=in.eye+dir*12;flashes_.push_back({id,at,at,dir*blindSpeed+p.vel*blindInherit});events.push_back({"Q.cast",id,at});events.push_back({"Q.fly",id,at});if(!endless)--q_;recover(k,.5f);}
            else if(k==AbilityE&&(!alt||placement_)){Device e;e.id=id;e.body=p;e.body.vel={};e.dir=horizontal(in.look);Vec3 start=p.pos+e.dir*70;if(w.deeper(start,42,196).background<=1)e.body.pos=start;if(alt&&placement_)e.body.pos=*placement_;e.active=true;e.moving=!alt;beacons_.push_back(e);events.push_back({alt?"E.drop":"E.cast",id,e.body.pos});events.push_back({"E.beacon",id,e.body.pos});if(!endless)--e_;recover(k,.5f);}
            else if(k==AbilityX&&fire){if(!endless)ultimate.now=0;events.push_back({"X.cast"});selected_=-1;equip_=0;enter_=xStart+xDelay;uncloak_=postCloak_=0;}
        }
    }
    thrown.clear(); if(targeter_&&placement_){Thrown t;t.id=99013;t.pos=t.before=*placement_;t.vel=horizontal(in.look);t.slot=AbilityE;thrown.push_back(t);} for(auto& c:clones_)if(c.active){Thrown f;f.id=c.id;f.pos=f.before=c.body.pos;f.vel=c.dir;f.age=c.age;f.slot=AbilityC;f.worldAnim=c.moving&&horizontalSpeed(c.body)>110?"world.run":"world.idle";thrown.push_back(f);}
    for(auto& e:beacons_){Thrown f;f.id=e.id;f.pos=f.before=e.body.pos;f.vel=e.dir;f.age=e.age;f.slot=AbilityE;thrown.push_back(f);}
    for(auto& q:flashes_){Thrown f;f.id=q.id;f.pos=q.pos;f.before=q.before;f.vel=q.vel;f.age=q.age;f.slot=AbilityQ;thrown.push_back(f);}
    hud();
}





