#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Cypher final:public AbilityKit{
public:
    Cypher(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return remote_?-1:selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return remote_||visualSlot()>=0;}
    bool blocksWeapons()const override{return remote_||cast_>0;}
    bool remote()const override{return remote_;}
    std::optional<Vec3> remoteEye()const override{return remote_?std::optional<Vec3>{cameraPos_+cameraNormal_*28}:std::nullopt;}
    Vec3 remoteAim(Vec3 look)const override;
    std::optional<Vec3> takeViewRestore()override;
    float remoteDart()const override{return 1-std::clamp(dart_/6.f,0.f,1.f);}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return cameraCooldown_>0?"CAMERA RECHARGE":"NEURAL THEFT";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void observeKill(Vec3 pos)override;
    void observeBots(const std::vector<Vec3>& bots)override{enemies_=bots;}
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void hurtPlayer()override;
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    std::optional<Vec3> utilityTarget()const override;int utilityId()const override;float utilityRadius()const override;
    void hurtUtility(int,float)override;
    bool cageContains(Vec3)const;
private:
    struct End{Vec3 pos,normal;};struct Trip{int id,aId,bId;End a,b;float age=0,left=0,rearm=0,hp=20;Vec3 target{};bool armed=false;};
    struct Flight{int id;Vec3 pos,before,vel;float age=0;};struct Cage{int id;Vec3 pos;float age=0,left=0;bool active=false;};struct Corpse{Vec3 pos;float age=0;};
    int selected_=-1, castSlot_=-1,c_=2,q_=2,nextId_=1,cameraId_=-1,hatId_=-1,pings_=0;
    float equip_=0,cast_=0,cameraCooldown_=0,dart_=0,ultAge_=0;bool remote_=false,cameraPlaced_=false,wasFire_=false,usedCam_=false;
    Vec3 cameraPos_{},cameraNormal_{1,0,0},bodyLook_{1,0,0},hatFrom_{},hatTo_{};
    std::optional<Vec3> viewRestore_;
    std::optional<End> first_,aimA_,aimB_,cameraPreview_;
    std::optional<Vec3> previewFrom_,previewTo_;int previewState_=-1;
    std::vector<Trip> trips_;std::vector<Flight> flying_;std::vector<Cage> cages_;std::vector<Corpse> corpses_;std::vector<Vec3> enemies_;
    void cancel();void after(int,float);void select(int);void show();void leaveCamera();
    std::optional<End> targetWall(const AbilityInput&,const World&)const;
    void aimTrip(const AbilityInput&,const World&);void placeTrip(End,End);void activateCage(Cage&);Cage* aimedCage(const AbilityInput&);
    std::optional<Vec3> corpseTarget(const AbilityInput&,const World&)const;
};