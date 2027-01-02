// Sova gameplay rules; per-slot presentation is extracted locally.
#pragma once
#include "game/abilities/ability_kit.h"
#include <array>
#include <algorithm>

class Sova final : public AbilityKit {
public:
    Sova() { refill(); }
    const char* file() const override { return ""; }
    bool practiceKit() const override { return true; }
    bool slotAssets() const override { return true; }
    bool showsHeldProp()const override{return visualSlot()!=AbilityC||selected_==AbilityC&&!droneActive_;} int visualSlot() const override { return droneActive_?-1:selected_>=0?selected_:recover_>0?recoverSlot_:-1; }
    float furyWindFraction()const{return furyWind_>0?1.f-furyWind_:0.f;}float furyRemainingFraction()const{return std::clamp(furyLeft_/6.f,0.f,1.f);} float droneHitConfirm()const{return droneHit_;} void confirmDroneDart(){droneHit_=2.f;events.push_back({"C.hitConfirm"});} std::optional<Vec3> takeViewRestore()override{auto r=restoreView_;restoreView_.reset();return r;} float bowCharge() const override { return selected_==AbilityQ||selected_==AbilityE?charge_:-1.f; }
    float furyHudAge()const{return selected_==AbilityX?std::max(0.f,6.8f-furyLeft_):1.2f;}
    float furyHudFireAge()const{return furyCooldown_>0?.75f-furyCooldown_:-1.f;}
    float furyHudOutroAlpha()const{return selected_==AbilityX?1.f:std::clamp((recover_-.5f)*2.f,0.f,1.f);}
    int bowBounces() const override { return bounces_; }
    const char* damageName(const PracticePulse& p) const override { return p.kind==PracticePulse::Shock?"Sova:Q":"Sova:X"; }
    const char* label(size_t k) const override;
    const char* timerLabel() const override;
    std::string hint() const override;
    bool remote() const override { return droneActive_; }
    float remoteDart() const override { return 1-std::clamp(droneDart_/5.f,0.f,1.f); }
    float remoteHealth() const override { return std::clamp(droneHealth_/100.f,0.f,1.f); }
    std::optional<Vec3> utilityTarget() const override { if(droneActive_)return drone_;if(!beacons_.empty())return beacons_.front().pos;return {}; }
    float utilityRadius() const override { return droneActive_?35.f:40.f; }
    int utilityId() const override { return droneActive_?0:beacons_.empty()?-1:beacons_.front().id; }
    std::vector<UtilityTargetInfo> utilityTargets()const override{std::vector<UtilityTargetInfo> out;if(droneActive_||droneDeploy_>0)out.push_back({0,drone_,35});for(auto& b:beacons_)out.push_back({b.id,b.pos,40});return out;} void hurtUtility(float damage) override {hurtUtility(0,damage);}
    void hurtUtility(int id,float damage) override;
    std::optional<Vec3> remoteEye() const override { return droneActive_ ? std::optional<Vec3>(drone_) : std::nullopt; }
    void hurtPlayer() override;
    void refill() override;
    void drop() override;
    void push(Command&, const Player&, const World&, float) const override;
    void step(const AbilityInput&, const Player&, const World&, float) override;
    void killed(bool) override;
    bool takesHands() const override { return visualSlot()>=0 || droneActive_; }
    bool blocksWeapons() const override { return droneActive_ || droneDeploy_>0 || furyWind_ > 0 || recover_>0; }
    float weaponFactor() const override { return selected_ == AbilityX ? .72f : .85f; }
private:
    struct Arrow { Vec3 pos, vel; int bounces = 0; bool recon = false; float age = 0; int id=0; Vec3 before; float gravity=147, bounciness=.65f, friction=.35f; };
    struct Beacon { Vec3 pos; float age = 0, next = .7f; int pings = 0; int id=0; Vec3 direction; float health=20; };
    std::vector<Arrow> arrows_;
    struct ShockImpact {Vec3 pos;int id;float delay=.4f;bool hit=false;};
    std::vector<ShockImpact> impacts_;
    std::vector<Beacon> beacons_;
    struct SonarWave {Vec3 pos;float age=0;};
    std::vector<SonarWave> waves_;
    std::vector<PracticeMarker> fleeting_;
    struct BeamVisual {int id;Vec3 at,dir;float left;};
    std::vector<BeamVisual> beams_;int furyVisualId_=0;
    int nextVisualId_=1;
    int selected_ = -1, bounces_ = 0, droneCharges_ = 1, shockCharges_ = 2, reconCharges_ = 1, furyAmmo_ = 0;
    float equip_ = 0, charge_ = 0, reconWait_ = 0, droneDeploy_=0, droneHealth_=100, droneLeft_ = 0, droneDart_ = 0, furyLeft_ = 0, furyWind_ = 0, furyCooldown_ = 0;
    bool charging_ = false, previousFire_ = false, previousAlt_ = false, suppressFire_ = false, droneActive_ = false;
    Vec3 drone_,droneBefore_,droneOrigin_,droneVel_,droneLook_{1,0,0},ownerView_{1,0,0},furyDir_{1,0,0};std::optional<Vec3> restoreView_;int recoverSlot_=-1;float recover_=0,droneHit_=0,furyKick_=0;std::string droneAnim_="world.idle";
    void choose(AbilityKey);
    void cancel(bool emit=true);
    void moveArrow(Arrow&, const World&, float);
    void launch(const AbilityInput&);
    void stepDrone(const AbilityInput&, const World&, float);
    void stepFury(const AbilityInput&, float, bool);
    void show();
};




