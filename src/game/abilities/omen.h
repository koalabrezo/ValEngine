#pragma once
#include "game/abilities/ability_kit.h"

class Omen final : public AbilityKit {
public:
    Omen(){refill();}
    const char* file() const override{return "";}
    bool practiceKit() const override{return true;}
    bool slotAssets() const override{return true;}
    bool mapTargeting() const override{return selected_==AbilityX&&cast_<=0;}
    bool mapTargetValid() const override{return mapTargeting()&&aim_.has_value();}
    bool shadowTargeting() const override{return selected_==AbilityE&&shadowMode_&&aim_.has_value();}
    std::optional<Vec3> shadowPosition() const override;
    std::optional<Vec3> shadowAim() const override{return shadowTargeting()?aim_:std::nullopt;}
    int visualSlot() const override{return selected_>=0?selected_:afterCast_>0?afterSlot_:-1;}
    const char* label(size_t) const override;
    const char* timerLabel() const override;
    std::string hint() const override;
    void refill() override;
    void drop() override;
    void push(Command&,const Player&,const World&,float) const override;
    void step(const AbilityInput&,const Player&,const World&,float) override;
    void killed(bool) override;
    bool takesHands() const override{return visualSlot()>=0;}
    bool blocksWeapons() const override{return cast_>0||afterCast_>0;}
    std::optional<Vec3> takeTeleport() override;
    void hurtPlayer() override;
private:
    void updateHud();
    void cancel(bool emit=true);
    void beginAfter(int,float);
    void showTarget();
    void stopTarget();
    void select(int);
    std::optional<Vec3> target(const AbilityInput&,const Player&,const World&) const;
    int selected_=-1,c_=2,q_=1,e_=2,cloudId_=0;
    float equip_=0,cast_=0,smokeWait_=0,distance_=1200,afterCast_=0;int afterSlot_=-1,nextId_=10,targetId_=0;
    struct Flight{int id,slot;Vec3 pos,before,dir,target;float left;};
    std::vector<Flight> flights_;
    bool targetShown_=false,ethereal_=false,shadowMode_=true;
    Vec3 smokeDirection_{1,0,0};
    bool oldFire_=false,oldAlt_=false;
    std::optional<Vec3> aim_,destination_,teleport_;
    std::vector<PracticeMarker> flashes_;
};
