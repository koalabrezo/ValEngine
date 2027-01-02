// Offline practice implementation of Sova. Uses the local practice renderer, not Riot's original ability animations.
#pragma once
#include "game/abilities/ability_kit.h"
#include <array>

class Sova final : public AbilityKit {
public:
    Sova() { refill(); }
    const char* file() const override { return ""; }
    bool practiceKit() const override { return true; }
    const char* damageName(const PracticePulse& p) const override { return p.kind==PracticePulse::Shock?"Sova:Q":"Sova:X"; }
    const char* label(size_t k) const override;
    const char* timerLabel() const override;
    std::string hint() const override;
    bool remote() const override { return droneActive_; }
    std::optional<Vec3> remoteEye() const override { return droneActive_ ? std::optional<Vec3>(drone_) : std::nullopt; }
    void hurtPlayer() override;
    void refill() override;
    void drop() override;
    void push(Command&, const Player&, const World&, float) const override;
    void step(const AbilityInput&, const Player&, const World&, float) override;
    void killed(bool) override;
    bool takesHands() const override { return selected_ >= 0 || droneActive_; }
    bool blocksWeapons() const override { return droneActive_ || furyWind_ > 0; }
    float weaponFactor() const override { return selected_ == AbilityX ? .72f : .85f; }
private:
    struct Arrow { Vec3 pos, vel; int bounces = 0; bool recon = false; float age = 0; };
    struct Beacon { Vec3 pos; float age = 0, next = .667f; int pings = 0; };
    std::vector<Arrow> arrows_;
    std::vector<Beacon> beacons_;
    std::vector<PracticeMarker> fleeting_;
    int selected_ = -1, bounces_ = 0, droneCharges_ = 1, shockCharges_ = 2, reconCharges_ = 1, furyAmmo_ = 0;
    float equip_ = 0, charge_ = 0, reconWait_ = 0, droneLeft_ = 0, droneDart_ = 0, furyLeft_ = 0, furyWind_ = 0, furyCooldown_ = 0;
    bool charging_ = false, previousFire_ = false, previousAlt_ = false, suppressFire_ = false, droneActive_ = false;
    Vec3 drone_, droneOrigin_;
    void choose(AbilityKey);
    void cancel();
    void moveArrow(Arrow&, const World&, float);
    void launch(const AbilityInput&);
    void stepDrone(const AbilityInput&, const World&, float);
    void stepFury(const AbilityInput&, float, bool);
    void show();
};
