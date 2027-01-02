#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
// Offline ValEngine implementation of the fictional VALORANT Cashew kit.
class Tejo final : public AbilityKit {
public:
    Tejo(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return remote_?-1:selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return remote_||visualSlot()>=0;}
    bool blocksWeapons()const override{return remote_||deploy_>0||cast_>0;}
    bool showsHeldProp()const override{return deploy_<=0;}
    bool remote()const override{return remote_;}
    float remoteHealth()const override{return std::clamp(droneHP_/42.f,0.f,1.f);}
    float remoteDart()const override{return remote_&&droneWind_<=0?1.f:0.f;}
    std::optional<Vec3> remoteEye()const override{return remote_?std::optional<Vec3>(drone_+Vec3{0,0,55}):std::nullopt;}
    std::optional<Vec3> takeViewRestore()override;
    std::optional<Vec3> utilityTarget()const override{return remote_?std::optional<Vec3>(drone_):std::nullopt;}
    int utilityId()const override{return remote_?droneId_:-1;}
    float utilityRadius()const override{return 42.f;}
    void hurtUtility(int,float)override;
    void hurtPlayer()override;
    bool mapTargeting()const override{return selected_==AbilityE||selected_==AbilityX;}
    bool mapTargetValid()const override{return target_.has_value()&&(!xOrigin_||strikeDirection().has_value());}
    float mapRange()const override{return selected_==AbilityX?5250.f:4500.f;}
    float mapCursorRadius()const override{return selected_==AbilityX?600.f:450.f;}
    float mapWidgetScale()const override{return selected_==AbilityX?.7f:705.f/1024.f;}
    std::vector<Vec3> mapMarks()const override;
    std::optional<Vec3> strikeOrigin()const{return xOrigin_;}
    std::optional<Vec3> directionMapPoint(Vec3 cursor)const;
    std::optional<Vec3> strikeDirection()const;
    const char* label(size_t)const override;
    const char* timerLabel()const override{return "STEALTH DRONE";}
    std::string hint()const override;
    const char* damageName(const PracticePulse& p)const override{return p.source?p.source:"Tejo";}
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    float takeSelfDamage()override;
private:
    struct Grenade{int id;Vec3 pos,before,vel;float age=0,wind=0;int bounces=0;bool stuck=false;};
    struct Salvo{int id;Vec3 from,at,pos,before;float age=0,travel=0;int ticks=0;bool landed=false;std::vector<Vec3> route;float distance=0;bool second=false;};
    struct Segment{int id;Vec3 at,dir;float age=0,next=0;int ticks=0;bool warned=false;};
    int selected_=-1,castSlot_=-1,c_=1,q_=1,e_=2,nextId_=1,droneId_=0;
    float equip_=0,cast_=0,deploy_=0,droneHP_=42,droneLeft_=0,droneWind_=0,jumpVel_=0,selfDamage_=0,scanAge_=-1;int scanId_=0;
    bool previousFire_=false,previousAlt_=false,remote_=false,droneMoving_=false,wasJump_=false;
    Vec3 drone_,droneDir_{1,0,0},restoreLook_{1,0,0},droneWindOrigin_,scanPos_;
    std::optional<Vec3> restored_,target_,xOrigin_;
    std::vector<Vec3> marks_;
    std::vector<Grenade> grenades_;std::vector<Salvo> salvos_;std::vector<Segment> segments_;
    void choose(int);void cancel();void after(int,float);void endDrone(const char*);void moveDrone(const AbilityInput&,const World&,float,bool);
    void show();
};



