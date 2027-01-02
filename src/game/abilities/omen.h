#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
#include <cmath>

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
    std::optional<Vec3> remoteEye()const override;
    bool cloaked()const override{return selected_==AbilityX&&ethereal_;}
    std::optional<Vec3> utilityTarget()const override;
    int utilityId()const override{return shadeId_;}
    float utilityRadius()const override{return ethereal_?45:0;}
    void hurtUtility(int,float)override;
    float shadeVisionRadius()const;
    bool shadeVisual()const{return ethereal_||shadeTail_>0;}
    float shadeFadeFog()const;float shadeNormalScene()const;
    void observeBots(const std::vector<Vec3>& bots)override{enemies_=bots;}
private:
    void updateHud();
    void cancel(bool emit=true);
    void beginAfter(int,float);
    void showTarget();
    Vec3 targetVisualAt()const;
    void stopTarget();
    void select(int);
    std::optional<Vec3> target(const AbilityInput&,const Player&,const World&) const;
    int selected_=-1,c_=2,q_=1,e_=2,cloudId_=0;
    float equip_=0,cast_=0,smokeWait_=0,distance_=800,afterCast_=0,shadeAge_=0,shadeTail_=0;int afterSlot_=-1,nextId_=10,targetId_=0,shadeId_=-1,departId_=-1;
    struct Flight{int id,slot;Vec3 pos,before,dir,target;float left;float formLeft=0;};
    std::vector<Flight> flights_;
    struct FallingSmoke{int id;Vec3 before,floor;};std::vector<FallingSmoke> falling_;
    bool targetShown_=false,blockedTargetShown_=false,ethereal_=false,shadowMode_=true;
    Vec3 smokeDirection_{1,0,0};
    bool oldFire_=false,oldAlt_=false;
    std::optional<Vec3> aim_,destination_,teleport_,smokeLanding_;
    std::vector<PracticeMarker> flashes_;std::vector<Vec3> enemies_;
    std::optional<Vec3> clearShadeSpot(Vec3,const World&)const;
};

