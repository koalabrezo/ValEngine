#include "game/abilities/sova.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
    constexpr float kEquip = .8f, kReconRadius = 3000, kReconDelay = 50, kShockRadius = 400;
    constexpr float kDroneLife = 7, kDroneCooldown = 5, kDroneRange = 3500, kFuryLife = 6, kFuryRange = 6600;
    float length(Vec3 p) { return std::sqrt(dot(p, p)); }
    Vec3 unit(Vec3 p) { const float n = length(p); return n > .001f ? p * (1 / n) : Vec3{1,0,0}; }
    float nonnegative(float x) { return std::max(0.f, x); }
}

const char* Sova::label(size_t k) const {
    static const char* labels[] = {"DRONE","SHOCK","RECON","FURY"};
    return k < 4 ? labels[k] : "";
}
const char* Sova::timerLabel() const {
    if (droneActive_) return "OWL DRONE";
    if (selected_ == AbilityX) return "HUNTER'S FURY";
    return "";
}
std::string Sova::hint() const {
    if (droneActive_) return droneDart_ > 0 ? "DRONE | DART RECHARGING | C / weapon to exit" : "DRONE | FIRE to tag | Jump / crouch to move vertically";
    if (selected_ == AbilityX) return "HUNTER'S FURY | FIRE to release blast | " + std::to_string(furyAmmo_) + " shots";
    if (selected_ == AbilityC) return "OWL DRONE | FIRE to deploy";
    if (selected_ == AbilityE || selected_ == AbilityQ) {
        char text[128];
        std::snprintf(text,sizeof text,"%s | CHARGE %d%% | BOUNCES %d | hold FIRE, ALT FIRE to change",
            selected_ == AbilityE ? "RECON BOLT" : "SHOCK BOLT", int(charge_*100), bounces_);
        return text;
    }
    return "";
}
void Sova::refill() {
    selected_ = -1;
    bounces_ = 0; droneCharges_ = 1; shockCharges_ = 2; reconCharges_ = 1; furyAmmo_ = 0;
    equip_ = charge_ = reconWait_ = droneDeploy_ = droneLeft_ = droneDart_ = furyLeft_ = furyWind_ = furyCooldown_ = 0;
    charging_ = previousFire_ = previousAlt_ = suppressFire_ = droneActive_ = false;
    droneHealth_=100;
    ultimate = {8,8,false}; recharge = {};
    arrows_.clear();impacts_.clear();beacons_.clear();waves_.clear();fleeting_.clear();beams_.clear();furyVisualId_=0; pulses.clear(); markers.clear(); events.clear(); shots.clear();
    show();
}
void Sova::cancel(bool emit) {
    if(furyWind_>0&&furyVisualId_)events.push_back({"X.stopwarn",furyVisualId_});
    furyVisualId_=0;
    if(droneActive_)events.push_back({"C.exit"});
    else if(emit&&(selected_==AbilityQ||selected_==AbilityE))events.push_back({selected_==AbilityQ?"Q.cancel":"E.cancel"});
    selected_ = -1; charging_ = false; charge_ = 0; equip_ = 0;
    droneActive_ = false; droneDeploy_=0; droneLeft_ = 0;
    furyLeft_ = furyWind_ = furyCooldown_ = 0; furyAmmo_ = 0; ultimate.active = false;
}
void Sova::drop() { cancel(); show(); }
void Sova::hurtPlayer() { if (droneActive_) { cancel(); show(); } }
void Sova::hurtUtility(int id,float damage){
    if(damage<=0)return;
    if(id==0&&droneActive_){droneHealth_=std::max(0.f,droneHealth_-damage);
        if(droneHealth_<=0){events.push_back({"C.destroy",0,drone_});cancel();show();}return;}
    if(id<=0)return;
    for(auto& b:beacons_)if(b.id==id){b.health-=damage;if(b.health<=0)events.push_back({"E.destroy",b.id,b.pos});}
    std::erase_if(beacons_,[](const Beacon& b){return b.health<=0;});show();
}

void Sova::choose(AbilityKey key) {
    if (droneActive_) {
        if (key == AbilityC) cancel();
        return;
    }
    if (selected_ == key && (key == AbilityE || key == AbilityQ)) {
        charging_ = false; charge_ = 0; suppressFire_ = true; return;
    }
    if ((key == AbilityC && droneCharges_ <= 0) || (key == AbilityQ && shockCharges_ <= 0)
        || (key == AbilityE && reconCharges_ <= 0) || (key == AbilityX && ultimate.now < ultimate.most)) return;
    if (selected_ == AbilityX && furyWind_ > 0) return;
    cancel(); selected_ = key; equip_ = key == AbilityC ? .9f : kEquip; bounces_ = 0;
    static constexpr const char* names[]={"C.equip","Q.equip","E.equip","X.equip"};
    events.push_back({names[key]});
    if (key == AbilityX) {
        ultimate.now = endless ? ultimate.most : 0; ultimate.active = true;
        furyAmmo_ = 3; furyLeft_ = kFuryLife + equip_;
    }
}
void Sova::push(Command& c, const Player&, const World&, float) const {
    if (droneActive_ || droneDeploy_>0 || furyWind_ > 0) {
        c.forward = c.side = 0; c.jump = false;
    }
}
void Sova::launch(const AbilityInput& in) {
    const bool recon = selected_ == AbilityE;
    if (!endless) {
        if (recon) { --reconCharges_; reconWait_ = kReconDelay; }
        else --shockCharges_;
    }
    const float power = std::clamp(charge_,0.f,1.f);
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
    cancel(false);
}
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
        --a.bounces;const Vec3 normal=hit.n*dot(a.vel,hit.n);a.vel=(a.vel-normal)*(1-a.friction)-normal*a.bounciness;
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
    droneLeft_ -= dt; droneDart_ = nonnegative(droneDart_ - dt);
    if (droneLeft_ <= 0 || in.leaves || in.clicked[AbilityC]) { cancel(); return; }
    const float way = in.moves.yaw;
    Vec3 movement{std::cos(way)*in.moves.forward-std::sin(way)*in.moves.side,
                  std::sin(way)*in.moves.forward+std::cos(way)*in.moves.side,
                  (in.moves.jumpHeld?1.f:0.f)-(in.moves.crouch?1.f:0.f)};
    if (length(movement)>1.f) movement = unit(movement);
    Vec3 target = drone_ + movement*(450.f*dt);
    if (length(target-droneOrigin_) > kDroneRange) target = droneOrigin_ + unit(target-droneOrigin_)*kDroneRange;
    target.z = std::clamp(target.z,droneOrigin_.z-180.f,droneOrigin_.z+650.f);
    const RayHit wall = world.raycast(drone_,target,true);
    if (!wall.found) drone_ = target;
    else drone_ = drone_+(target-drone_)*std::max(0.f,wall.t-.10f);
    if (in.fire && !previousFire_ && droneDart_ <= 0) {
        pulses.push_back({PracticePulse::Dart,drone_,unit(in.look),4500,0,3.2f});
        events.push_back({"C.dart",0,drone_});
        droneDart_ = kDroneCooldown;
    }
}
void Sova::stepFury(const AbilityInput& in, float dt, bool edge) {
    furyLeft_ -= dt; furyCooldown_ = nonnegative(furyCooldown_-dt);
    if (furyWind_ > 0) {
        for(auto& b:beams_)if(b.id==furyVisualId_){b.at=in.eye;b.dir=unit(in.look);b.left=furyWind_+.1f;}
        furyWind_ -= dt;
        if (furyWind_ <= 0) {
            furyWind_ = 0;
            events.push_back({"X.fire",0,in.eye});
            events.push_back({"X.stopwarn",furyVisualId_,in.eye});
            const int beam=nextVisualId_++;beams_.push_back({beam,in.eye,unit(in.look),.55f});events.push_back({"X.beam",beam,in.eye});
            furyVisualId_=0;
            pulses.push_back({PracticePulse::Fury,in.eye,unit(in.look),kFuryRange,80,1.f});
            fleeting_.push_back({PracticeMarker::Beam,in.eye,in.eye+unit(in.look)*kFuryRange,175,.36f});
            --furyAmmo_; furyCooldown_ = .75f;
            if (furyAmmo_ <= 0) { cancel(); return; }
        }
    } else if (equip_<=0 && furyCooldown_<=0 && edge && furyAmmo_>0) {furyWind_=1.f;furyVisualId_=nextVisualId_++;beams_.push_back({furyVisualId_,in.eye,unit(in.look),1.1f});events.push_back({"X.charge",0,in.eye});events.push_back({"X.warn",furyVisualId_,in.eye});}
    if (furyLeft_<=0 && furyWind_<=0) cancel();
}
void Sova::step(const AbilityInput& in, const Player&, const World& world, float dt) {
    equip_ = nonnegative(equip_-dt);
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
    std::erase_if(beacons_,[](const Beacon& b){return b.pings>=2 && b.age>b.next+.275f;});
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
        if(droneDeploy_<=0){events.push_back({"C.possess",0,drone_});droneActive_=true;droneLeft_=kDroneLife;droneDart_=0;droneHealth_=100;}
    } else if (droneActive_) stepDrone(in,world,dt);
    else {
        if(in.leaves && furyWind_<=0)cancel();
        for(size_t k=0;k<kAbilities;k++)if(in.clicked[k])choose(AbilityKey(k));
        if (selected_==AbilityX) stepFury(in,dt,in.fire&&!previousFire_);
        else if (selected_==AbilityC && equip_<=0 && in.fire&&!previousFire_) {
            const Vec3 d=unit(in.look);
            droneOrigin_=in.eye;
            const auto wall=world.raycast(in.eye,in.eye+d*85.f,true);
            drone_=in.eye+d*(wall.found?std::max(10.f,wall.t*70.f):85.f);
            if(!endless)--droneCharges_;
            // Original DeployDelay_GEN_VARIABLE.TimerLength is 0.18 seconds.
            events.push_back({"C.deploy",0,drone_});droneDeploy_=.18f;
        } else if (selected_==AbilityE || selected_==AbilityQ) {
            if (in.burst&&!previousAlt_) bounces_=(bounces_+1)%3;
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
    thrown.clear();for(const auto& a:arrows_)if(a.age<=6)thrown.push_back({a.id,a.pos,a.before,a.vel,a.age,0,0,a.recon?AbilityE:AbilityQ});
    for(const auto& b:beacons_)thrown.push_back({b.id,b.pos,b.pos,b.direction,b.age,0,0,AbilityE});
    for(const auto& b:beams_)thrown.push_back({b.id,b.at,b.at,b.dir,0});
    for(const auto& a:arrows_)markers.push_back({a.recon?PracticeMarker::ArrowRecon:PracticeMarker::ArrowShock,a.pos,a.pos-a.vel*.045f,0,1});
    for(const auto& b:beacons_)markers.push_back({PracticeMarker::Beacon,b.pos,{},0,1});
}

