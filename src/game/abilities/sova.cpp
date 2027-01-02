#include "game/abilities/sova.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {
    constexpr float kEquip = .8f, kReconRadius = 3000, kReconDelay = 50, kShockRadius = 400;
    constexpr float kDroneLife = 7, kDroneCooldown = 5, kDroneRange = 3500, kFuryLife = 6, kFuryRange = 6600;
    float length(Vec3 p) { return std::sqrt(dot(p, p)); }
    Vec3 unit(Vec3 p) { const float n = length(p); return n > .001f ? p * (1 / n) : Vec3{1,0,0}; }
    float nonnegative(float x) { return std::max(0.f, x); }
}

const char* Sova::label(size_t k) const {
    static const char* labels[] = {"OWL DRONE","SHOCK BOLT","RECON BOLT","HUNTER'S FURY"};
    return k < 4 ? labels[k] : "";
}
const char* Sova::timerLabel() const {
    if (droneActive_) return "OWL DRONE";
    if (selected_ == AbilityX) return "HUNTER'S FURY";
    return "";
}
std::string Sova::hint() const {return {}; /* Native ability HUD. */}
void Sova::refill() {
    selected_ = -1;
    bounces_ = 0; droneCharges_ = 1; shockCharges_ = 2; reconCharges_ = 1; furyAmmo_ = 0;
    equip_ = charge_ = reconWait_ = droneDeploy_ = droneLeft_ = droneDart_ = furyLeft_ = furyWind_ = furyCooldown_ = 0;
    charging_ = previousFire_ = previousAlt_ = suppressFire_ = droneActive_ = false;
    droneHealth_=100;recover_=droneHit_=furyKick_=0;recoverSlot_=-1;restoreView_.reset();droneVel_={};
    ultimate = {8,8,false}; recharge = {};
    arrows_.clear();impacts_.clear();beacons_.clear();waves_.clear();fleeting_.clear();beams_.clear();furyVisualId_=0; pulses.clear(); markers.clear(); events.clear(); shots.clear();
    show();
}
void Sova::cancel(bool emit) {
    if(furyWind_>0&&furyVisualId_)events.push_back({"X.stopwarn",furyVisualId_});
    furyVisualId_=0;
    if(droneActive_){restoreView_=ownerView_;if(droneHealth_>0)events.push_back({"C.destroy",0,drone_});events.push_back({"C.end",0,drone_});events.push_back({"C.exit"});recoverSlot_=AbilityC;recover_=.7f;}else if(droneDeploy_>0){events.push_back({"C.end",0,drone_});events.push_back({"C.exit"});recoverSlot_=AbilityC;recover_=.7f;}
    else if(emit&&selected_==AbilityX){events.push_back({"X.cancel"});recoverSlot_=AbilityX;recover_=1.f;}else if(emit&&(selected_==AbilityQ||selected_==AbilityE))events.push_back({selected_==AbilityQ?"Q.cancel":"E.cancel"});
    selected_ = -1; charging_ = false; charge_ = 0; equip_ = 0;
    droneActive_ = false; droneDeploy_=0; droneLeft_ = 0;
    furyLeft_ = furyWind_ = furyCooldown_ = 0; furyAmmo_ = 0; ultimate.active = false;
}
void Sova::drop() { cancel(); show(); }
void Sova::hurtPlayer() { if (droneActive_||droneDeploy_>0) { cancel(); show(); } }
void Sova::hurtUtility(int id,float damage){
    if(damage<=0)return;
    if(id==0&&(droneActive_||droneDeploy_>0)){droneHealth_=std::max(0.f,droneHealth_-damage);
        if(droneHealth_<=0){events.push_back({"C.destroy",0,drone_});cancel();show();}return;}
    if(id<=0)return;
    for(auto& b:beacons_)if(b.id==id){b.health-=damage;if(b.health<=0)events.push_back({"E.destroy",b.id,b.pos});}
    std::erase_if(beacons_,[](const Beacon& b){return b.health<=0;});show();
}

void Sova::choose(AbilityKey key) {
    if (recover_>0)return; if (droneActive_) {
        if (key == AbilityC) cancel();
        return;
    }
    if (selected_ == key && (key == AbilityE || key == AbilityQ)) {
        charging_ = false; charge_ = 0; suppressFire_ = true;events.push_back({key==AbilityE?"E.cancel":"Q.cancel"}); return;
    }
    if ((key == AbilityC && droneCharges_ <= 0) || (key == AbilityQ && shockCharges_ <= 0)
        || (key == AbilityE && reconCharges_ <= 0) || (key == AbilityX && ultimate.now < ultimate.most)) return;
    if(selected_==AbilityX&&key==AbilityX){cancel();return;}if (selected_ == AbilityX && furyWind_ > 0) return;
    cancel();if(recover_>0)return; selected_ = key; equip_ = key == AbilityC ? .9f : kEquip; bounces_ = 0;
    static constexpr const char* names[]={"C.equip","Q.equip","E.equip","X.equip"};
    events.push_back({names[key]});
    if (key == AbilityX) {
        ultimate.now = endless ? ultimate.most : 0; ultimate.active = true;
        furyAmmo_ = 3; furyLeft_ = kFuryLife + equip_;
    }
}
void Sova::push(Command& c, const Player& p, const World&, float dt) const {
    if (droneActive_ || droneDeploy_>0 || furyWind_ > 0) {
        c.forward = c.side = 0; c.jump = false;
    } if(furyWind_>0&&!p.onGround){c.gravity=.05f;c.force.z-=p.vel.z/std::max(dt,.001f);} if(furyKick_>0){c.force=c.force+(furyDir_*(-650.f)-Vec3{p.vel.x,p.vel.y,0})*(1.f/std::max(dt,.001f));}}
void Sova::launch(const AbilityInput& in) {
    const bool recon = selected_ == AbilityE;
    if (!endless) {
        if (recon) { --reconCharges_; reconWait_ = kReconDelay; }
        else --shockCharges_;
    }
    const float power=std::floor(std::clamp(charge_,0.f,1.f)*3.f+.0001f)/3.f;
    Arrow a; a.id=nextVisualId_++;a.before=a.pos=in.eye+unit(in.look)*25.f;
    // Game assets: Projectile_BaseLineMissile and the five CurveFloat_Hunter_*ByCharge curves.
    const auto aim=unit(in.look);const float pitch=std::asin(std::clamp(aim.z,-1.f,1.f))*57.2957795f;
    const float pitchScale=pitch<=0?1.f:pitch<=89.5f?1.f-.5f*pitch/89.5f:.5f+.25f*(pitch-89.5f)/.5f;
    const float arc=(3.f-2.5f*power)*.01745329252f;
    const Vec3 horizontal=unit({aim.x,aim.y,0});
    const float angle=std::asin(std::clamp(aim.z,-1.f,1.f))+arc;
    const Vec3 direction=horizontal*std::cos(angle)+Vec3{0,0,std::sin(angle)};
    a.pos.z+=8.f-4.f*power;a.before=a.pos;
    a.vel=direction*(4125.f*(.66f+.34f*power)*pitchScale);
    a.gravity=980.f*.15f*(3.f-2.f*power);a.bounciness=.45f+.20f*power;a.friction=.55f-.20f*power;
    a.bounces = bounces_; a.recon = recon;
    arrows_.push_back(a);
    events.push_back({recon?"E.fire":"Q.fire"});
    events.push_back({recon?"E.fly":"Q.fly",a.id,a.pos});
    cancel(false);recoverSlot_=recon?AbilityE:AbilityQ;recover_=.7f;}
void Sova::moveArrow(Arrow& a, const World& world, float dt) {
    a.age += dt;a.before=a.pos;
    if (a.age > 6) {events.push_back({a.recon?"E.expire":"Q.expire",a.id,a.pos});return;}
    a.vel.z -= a.gravity * dt;
    const Vec3 next = a.pos + a.vel * dt;
    const RayHit hit = world.raycast(a.pos, next, true);
    if (!hit.found) { a.pos = next; return; }
    const Vec3 at = a.pos + (next-a.pos)*hit.t + hit.n*8.f;
    a.pos = at;
    if (a.bounces > 0) {
        --a.bounces;events.push_back({a.recon?"E.bounce":"Q.bounce",a.id,at});const Vec3 normal=hit.n*dot(a.vel,hit.n);a.vel=(a.vel-normal)*(1-a.friction)-normal*a.bounciness;
        return;
    }
    events.push_back({a.recon?"E.impact":"Q.impact",a.id,at});
    if (a.recon) beacons_.push_back({at,0,.7f,0,a.id,unit(a.vel)});
    else {
        // Original explosion actor has InitialDelay .4 and AdditionalAudioDelay .2.
        impacts_.push_back({at,a.id});
    }
    a.age = 99;
}
void Sova::stepDrone(const AbilityInput& in, const World& world, float dt) {
    droneLeft_ -= dt; droneDart_ = nonnegative(droneDart_ - dt);droneBefore_=drone_;droneLook_=unit(in.look);
    if (droneLeft_ <= 0 || in.leaves || in.clicked[AbilityC]) { cancel(); return; }
    const float way = in.moves.yaw;
    Vec3 movement{std::cos(way)*in.moves.forward-std::sin(way)*in.moves.side,
                  std::sin(way)*in.moves.forward+std::cos(way)*in.moves.side,
                  (in.moves.jumpHeld?1.f:0.f)-(in.moves.crouch?1.f:0.f)};
    if (length(movement)>1.f) movement = unit(movement);
    float wish=length(movement);Vec3 desired=movement*325.f;Vec3 change=desired-droneVel_;float difference=length(change);if(difference>0)droneVel_=droneVel_+change*(std::min(difference,1450.f*dt)/difference);Vec3 target=drone_+droneVel_*dt;droneAnim_=wish<.05f||std::abs(in.moves.forward)+std::abs(in.moves.side)<.05f?"world.idle":std::abs(in.moves.forward)>=std::abs(in.moves.side)?(in.moves.forward>=0?"world.n":"world.s"):(in.moves.side>=0?"world.e":"world.w");
    if (length(target-droneOrigin_) > kDroneRange) target = droneOrigin_ + unit(target-droneOrigin_)*kDroneRange;
    target.z = std::clamp(target.z,droneOrigin_.z-180.f,droneOrigin_.z+650.f);
    const RayHit wall=world.raycast(drone_,target,true);if(wall.found)target=drone_+(target-drone_)*std::max(0.f,wall.t-.10f);if(world.deeper(target-Vec3{0,0,35},35,70).background<=1.f)drone_=target;else droneVel_={};
    if (in.fire && !previousFire_ && droneDart_ <= 0) {
        pulses.push_back({PracticePulse::Dart,drone_,unit(in.look),4500,0,.6f,"Sova:DroneDart"});
        events.push_back({"C.dart",0,drone_});
        droneDart_ = kDroneCooldown;
    }
}
void Sova::stepFury(const AbilityInput& in, float dt, bool edge) {
    furyLeft_ -= dt; const float beforeCooldown=furyCooldown_;furyCooldown_ = nonnegative(furyCooldown_-dt);
    if(beforeCooldown>0&&furyCooldown_<=0&&furyAmmo_>0&&furyLeft_>0)events.push_back({"X.rearm"});
    if (furyWind_ > 0) {
        for(auto& b:beams_)if(b.id==furyVisualId_){b.at=in.eye;b.dir=unit(in.look);b.left=furyWind_+.1f;}
        furyWind_ -= dt;
        if (furyWind_ <= 0) {
            furyWind_ = 0;
            events.push_back({"X.fire",0,in.eye});
            events.push_back({"X.stopwarn",furyVisualId_,in.eye});
            const int beam=nextVisualId_++;beams_.push_back({beam,in.eye,unit(in.look),.55f});events.push_back({"X.beam",beam,in.eye});
            furyVisualId_=0;furyDir_=unit({in.look.x,in.look.y,0});furyKick_=.2f;
            pulses.push_back({PracticePulse::Fury,in.eye,unit(in.look),kFuryRange,80,1.f});
            fleeting_.push_back({PracticeMarker::Beam,in.eye,in.eye+unit(in.look)*kFuryRange,175,.36f});
            --furyAmmo_; furyCooldown_ = .75f;
            if (furyAmmo_ <= 0) { cancel(false);recoverSlot_=AbilityX;recover_=1.f; return; }
        }
    } else if (equip_<=0 && furyCooldown_<=0 && edge && furyAmmo_>0) {furyWind_=1.f;furyVisualId_=nextVisualId_++;beams_.push_back({furyVisualId_,in.eye,unit(in.look),1.1f});events.push_back({"X.charge",0,in.eye});events.push_back({"X.warn",furyVisualId_,in.eye});}
    if (furyLeft_<=0 && furyWind_<=0) cancel();
}
void Sova::step(const AbilityInput& in, const Player&, const World& world, float dt) {
    equip_ = nonnegative(equip_-dt);recover_=nonnegative(recover_-dt);droneHit_=nonnegative(droneHit_-dt);furyKick_=nonnegative(furyKick_-dt);
    if (reconWait_>0) { reconWait_=nonnegative(reconWait_-dt); if(reconWait_<=0)reconCharges_=1; }
    if (endless) { droneCharges_=1; shockCharges_=2; reconCharges_=1; reconWait_=0; if(selected_!=AbilityX)ultimate.now=ultimate.most; }
    for (auto& a : arrows_) moveArrow(a,world,dt);
    std::erase_if(arrows_,[](const Arrow& a){return a.age>6;});
    for(auto& impact:impacts_){
        impact.delay-=dt;
        if(impact.delay<=0&&!impact.hit){impact.hit=true;impact.delay+=.2f;
            pulses.push_back({PracticePulse::Shock,impact.pos,{},kShockRadius,75,0});events.push_back({"Q.blast",impact.id,impact.pos});}
        if(impact.hit&&impact.delay<=0)events.push_back({"Q.blastAudio",impact.id,impact.pos});
    }
    std::erase_if(impacts_,[](const ShockImpact& a){return a.hit&&a.delay<=0;});
    for (auto& b : beacons_) {
        b.age += dt;
        if (b.age >= b.next && b.pings < 2) {
            ++b.pings; b.next += 1.6f;events.push_back({"E.pulse",b.id,b.pos});
            waves_.push_back({b.pos});
            fleeting_.push_back({PracticeMarker::Recon,b.pos,{},kReconRadius,.7f});
        }
    }
    for(const auto& b:beacons_)if(b.pings>=2&&b.age>b.next+.275f)events.push_back({"E.expireBeacon",b.id,b.pos});std::erase_if(beacons_,[](const Beacon& b){return b.pings>=2 && b.age>b.next+.275f;});
    // GameObject_Hunter_Q_SonarPing: MaxSonarRadius 3000, SonarSpreadTime 1.875, VerticalScaler .4.
    for(auto& wave:waves_){
        const float inner=kReconRadius*std::clamp(wave.age/1.875f,0.f,1.f);wave.age+=dt;
        const float outer=kReconRadius*std::clamp(wave.age/1.875f,0.f,1.f);
        if(outer>inner)pulses.push_back({PracticePulse::Recon,wave.pos,{},outer,0,.75f,nullptr,inner,.4f});
    }
    std::erase_if(waves_,[](const SonarWave& w){return w.age>=1.875f;});
    for(auto& b:beams_)b.left-=dt;
    std::erase_if(beams_,[](const BeamVisual& b){return b.left<=0;});
    for (auto& m : fleeting_) m.left-=dt;
    std::erase_if(fleeting_,[](const PracticeMarker& m){return m.left<=0;});

    if(droneDeploy_>0){
        droneDeploy_=nonnegative(droneDeploy_-dt);
        if(droneDeploy_<=0){events.push_back({"C.possess",0,drone_});droneActive_=true;droneLeft_=kDroneLife;droneDart_=0;droneVel_={};droneAnim_="world.idle";}
    } else if (droneActive_) stepDrone(in,world,dt);
    else if(recover_<=0) {
        if(in.leaves && furyWind_<=0)cancel();
        for(size_t k=0;k<kAbilities;k++)if(in.clicked[k])choose(AbilityKey(k));
        if (selected_==AbilityX) stepFury(in,dt,in.fire&&!previousFire_);
        else if (selected_==AbilityC && equip_<=0 && in.fire&&!previousFire_) {
            const Vec3 d=unit(in.look);
            droneOrigin_=in.eye;droneHealth_=100;ownerView_=unit(in.look);droneLook_=ownerView_;droneVel_={};
            const auto wall=world.raycast(in.eye,in.eye+d*85.f,true);
            drone_=in.eye+d*(wall.found?std::max(10.f,wall.t*70.f):85.f);droneBefore_=drone_;if(world.deeper(drone_-Vec3{0,0,35},35,70).background>1.f){show();previousFire_=in.fire;return;}
            if(!endless)--droneCharges_;
            // Original DeployDelay_GEN_VARIABLE.TimerLength is 0.18 seconds.
            events.push_back({"C.deploy",0,drone_});events.push_back({"C.spawn",0,drone_});droneDeploy_=.18f;
        } else if (selected_==AbilityE || selected_==AbilityQ) {
            if (in.burst&&!previousAlt_){bounces_=(bounces_+1)%3;events.push_back({selected_==AbilityE?"E.toggle":"Q.toggle"});}
            if (!in.fire) suppressFire_=false;
            if(equip_<=0 && in.fire&&!suppressFire_) { if(!charging_)events.push_back({selected_==AbilityE?"E.charge":"Q.charge"});charging_=true; charge_=std::min(1.f,charge_+dt); }
            if(charging_&&!in.fire&&previousFire_&&!suppressFire_)launch(in);
        }
    }
    previousFire_=in.fire; previousAlt_=in.burst;
    show();
}
void Sova::killed(bool) { if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1); show(); }
void Sova::show() {
    slots[AbilityC]={droneCharges_,1,droneCharges_>0||droneActive_,selected_==AbilityC||droneActive_};
    slots[AbilityQ]={shockCharges_,2,shockCharges_>0,selected_==AbilityQ};
    slots[AbilityE]={reconCharges_,1,reconCharges_>0,selected_==AbilityE};
    slots[AbilityX]={selected_==AbilityX?1:0,1,selected_==AbilityX||ultimate.now>=ultimate.most,selected_==AbilityX};
    ultimate.active=selected_==AbilityX;
    ammo=selected_==AbilityX?furyAmmo_:-1;magazine=3;
    timer=droneActive_?Timer{droneLeft_,kDroneLife}:selected_==AbilityX?Timer{furyLeft_,kFuryLife+kEquip}:Timer{};
    markers=fleeting_;
    thrown.clear();if(droneActive_||droneDeploy_>0){Thrown d;d.id=0;d.pos=drone_;d.before=droneBefore_;d.vel=droneLook_;d.age=kDroneLife-droneLeft_;d.slot=AbilityC;d.worldAnim=droneAnim_;thrown.push_back(d);}for(const auto& a:arrows_)if(a.age<=6)thrown.push_back({a.id,a.pos,a.before,a.vel,a.age,0,0,a.recon?AbilityE:AbilityQ});
    for(const auto& b:beacons_)thrown.push_back({b.id,b.pos,b.pos,b.direction,b.age,0,0,AbilityE});
    for(const auto& b:beams_)thrown.push_back({b.id,b.at,b.at,b.dir,0,0,0,AbilityX});
    for(const auto& a:arrows_)markers.push_back({a.recon?PracticeMarker::ArrowRecon:PracticeMarker::ArrowShock,a.pos,a.pos-a.vel*.045f,0,1});
    for(const auto& b:beacons_)markers.push_back({PracticeMarker::Beacon,b.pos,{},0,1});
}







