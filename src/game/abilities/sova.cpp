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
    equip_ = charge_ = reconWait_ = droneLeft_ = droneDart_ = furyLeft_ = furyWind_ = furyCooldown_ = 0;
    charging_ = previousFire_ = previousAlt_ = suppressFire_ = droneActive_ = false;
    ultimate = {8,8,false}; recharge = {};
    arrows_.clear(); beacons_.clear(); fleeting_.clear(); pulses.clear(); markers.clear(); events.clear(); shots.clear();
    show();
}
void Sova::cancel() {
    selected_ = -1; charging_ = false; charge_ = 0; equip_ = 0;
    droneActive_ = false; droneLeft_ = 0;
    furyLeft_ = furyWind_ = furyCooldown_ = 0; furyAmmo_ = 0; ultimate.active = false;
}
void Sova::drop() { cancel(); show(); }
void Sova::hurtPlayer() { if (droneActive_) { cancel(); show(); } }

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
    if (key == AbilityX) {
        ultimate.now = endless ? ultimate.most : 0; ultimate.active = true;
        furyAmmo_ = 3; furyLeft_ = kFuryLife + equip_;
    }
}
void Sova::push(Command& c, const Player&, const World&, float) const {
    if (droneActive_ || furyWind_ > 0) {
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
    Arrow a; a.pos = in.eye + unit(in.look)*25.f;
    a.vel = unit(in.look) * (1450.f + 2450.f * power);
    a.bounces = bounces_; a.recon = recon;
    arrows_.push_back(a);
    cancel();
}
void Sova::moveArrow(Arrow& a, const World& world, float dt) {
    a.age += dt;
    if (a.age > 6) return;
    a.vel.z -= 900.f * dt;
    const Vec3 next = a.pos + a.vel * dt;
    const RayHit hit = world.raycast(a.pos, next, true);
    if (!hit.found) { a.pos = next; return; }
    const Vec3 at = a.pos + (next-a.pos)*hit.t + hit.n*8.f;
    a.pos = at;
    if (a.bounces > 0) {
        --a.bounces; a.vel = (a.vel - hit.n*(2*dot(a.vel,hit.n)))*.87f;
        return;
    }
    if (a.recon) beacons_.push_back({at});
    else {
        pulses.push_back({PracticePulse::Shock,at,{},kShockRadius,75,0});
        fleeting_.push_back({PracticeMarker::Shock,at,{},kShockRadius,.28f});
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
        droneDart_ = kDroneCooldown;
    }
}
void Sova::stepFury(const AbilityInput& in, float dt, bool edge) {
    furyLeft_ -= dt; furyCooldown_ = nonnegative(furyCooldown_-dt);
    if (furyWind_ > 0) {
        furyWind_ -= dt;
        if (furyWind_ <= 0) {
            furyWind_ = 0;
            pulses.push_back({PracticePulse::Fury,in.eye,unit(in.look),kFuryRange,80,1.f});
            fleeting_.push_back({PracticeMarker::Beam,in.eye,in.eye+unit(in.look)*kFuryRange,175,.36f});
            --furyAmmo_; furyCooldown_ = 1.125f;
            if (furyAmmo_ <= 0) { cancel(); return; }
        }
    } else if (equip_<=0 && furyCooldown_<=0 && edge && furyAmmo_>0) furyWind_=1.f;
    if (furyLeft_<=0 && furyWind_<=0) cancel();
}
void Sova::step(const AbilityInput& in, const Player&, const World& world, float dt) {
    equip_ = nonnegative(equip_-dt);
    if (reconWait_>0) { reconWait_=nonnegative(reconWait_-dt); if(reconWait_<=0)reconCharges_=1; }
    if (endless) { droneCharges_=1; shockCharges_=2; reconCharges_=1; reconWait_=0; if(selected_!=AbilityX)ultimate.now=ultimate.most; }
    for (auto& a : arrows_) moveArrow(a,world,dt);
    std::erase_if(arrows_,[](const Arrow& a){return a.age>6;});
    for (auto& b : beacons_) {
        b.age += dt;
        if (b.age >= b.next && b.pings < 2) {
            ++b.pings; b.next += 1.6f;
            pulses.push_back({PracticePulse::Recon,b.pos,{},kReconRadius,0,.75f});
            fleeting_.push_back({PracticeMarker::Recon,b.pos,{},kReconRadius,.7f});
        }
    }
    std::erase_if(beacons_,[](const Beacon& b){return b.pings>=2 && b.age>b.next;});
    for (auto& m : fleeting_) m.left-=dt;
    std::erase_if(fleeting_,[](const PracticeMarker& m){return m.left<=0;});

    if (droneActive_) stepDrone(in,world,dt);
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
            droneActive_=true; droneLeft_=kDroneLife; droneDart_=0;
        } else if (selected_==AbilityE || selected_==AbilityQ) {
            if (in.burst&&!previousAlt_) bounces_=(bounces_+1)%3;
            if (!in.fire) suppressFire_=false;
            if(equip_<=0 && in.fire&&!suppressFire_) { charging_=true; charge_=std::min(1.f,charge_+dt); }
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
    for(const auto& a:arrows_)markers.push_back({a.recon?PracticeMarker::ArrowRecon:PracticeMarker::ArrowShock,a.pos,a.pos-a.vel*.045f,0,1});
    for(const auto& b:beacons_)markers.push_back({PracticeMarker::Beacon,b.pos,{},0,1});
}

