#pragma once
#include "game/abilities/ability_kit.h"
class Yoru final : public AbilityKit {
public:
    Yoru(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return recovery_>0||drift_>0||enter_>0||tpWait_>0;}
    bool showsHeldProp()const override{return visualSlot()==AbilityX&&drift_<=0;}
    int visualSlot()const override{return selected_>=0?selected_:recovery_>0?recoverSlot_:tpWait_>0?AbilityE:enter_>0||drift_>0?AbilityX:-1;}
    const char* label(size_t)const override;
    const char* timerLabel()const override;
    std::string hint()const override;
    void refill()override;
    void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    bool cloaked()const override{return drift_>0;} bool driftNearEnemy()const{return driftNear_&&cloaked();} float driftVisualAmount()const{return driftBlend_;} float driftBlur()const{return driftBlur_;} float driftRemaining()const{return drift_;} float driftStartupRemaining()const{return enter_;} float driftUncloakRemaining()const{return uncloak_;} float driftPostRemaining()const{return postCloak_;} float gatecrashRemaining()const{return beacons_.empty()?0.f:20.f-beacons_.back().age;} float decoyRemaining()const{return clones_.empty()||!clones_.back().active?0.f:10.f-clones_.back().age;} const std::vector<Vec3>& driftVisibleEnemies()const{return driftSeen_;} void observeWeaponName(const std::string& name){if(!name.empty())lastWeapon_=name;} struct CloneVisual{int id;Vec3 pos,dir;std::string weapon;};std::vector<CloneVisual> cloneVisuals()const;
    bool returnImmune()const override{return cloaked();}
    float flashRemaining()const override{return selfFlash_;}
    std::optional<Vec3> takeTeleport()override;
    void observeBots(const std::vector<Vec3>& b)override{bots_=b;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    void hurtUtility(int,float)override;
    void hurtUtilityFrom(int,float,Vec3)override;
private:
    struct Device{int id=0;Player body;Vec3 dir{1,0,0};float age=0,health=20,flash=-1;bool moving=false,active=false;float stepTimer=0;std::string weapon;};
    struct Flash{int id;Vec3 pos,before,vel;float age=0,bounce=-1;};
    std::vector<Device> clones_,beacons_;
    std::vector<Flash> flashes_;
    std::vector<Vec3> bots_,driftSeen_;std::string lastWeapon_;std::optional<Vec3> placement_;bool driftNear_=false,targeter_=false;float driftBlend_=0,driftBlur_=0;
    std::optional<Vec3> teleport_;
    int selected_=-1,recoverSlot_=-1,nextId_=1,c_=1,q_=1,e_=2,tpId_=0,aimed_=0;
    float equip_=0,recovery_=0,enter_=0,drift_=0,tpWait_=0,selfFlash_=0,uncloak_=0,postCloak_=0;
    bool oldFire_=false,oldAlt_=false;
    void hud();void select(int);void cancel();
    void recover(int,float);void endDrift();
    void flash(Vec3,Vec3,bool,const AbilityInput&,const World&);
};



