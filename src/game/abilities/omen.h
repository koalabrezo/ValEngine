#pragma once
#include "game/abilities/ability_kit.h"

class Omen final : public AbilityKit {
public:
    Omen(){refill();}
    const char* file() const override{return "";}
    bool practiceKit() const override{return true;}
    const char* label(size_t) const override;
    const char* timerLabel() const override;
    std::string hint() const override;
    void refill() override;
    void drop() override;
    void push(Command&,const Player&,const World&,float) const override;
    void step(const AbilityInput&,const Player&,const World&,float) override;
    void killed(bool) override;
    bool takesHands() const override{return selected_>=0;}
    bool blocksWeapons() const override{return cast_>0;}
    std::optional<Vec3> takeTeleport() override;
    void hurtPlayer() override;
private:
    void updateHud();
    void cancel();
    void select(int);
    std::optional<Vec3> target(const AbilityInput&,const Player&,const World&) const;
    int selected_=-1,c_=2,q_=1,e_=2,cloudId_=0;
    float equip_=0,cast_=0,smokeWait_=0,distance_=1200;
    bool oldFire_=false,oldAlt_=false;
    std::optional<Vec3> aim_,destination_,teleport_;
    std::vector<PracticeMarker> flashes_;
};
