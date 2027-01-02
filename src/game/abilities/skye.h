#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Skye final:public AbilityKit{
public:
    Skye(){refill();}
    const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return remote_?-1:selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return remote_||visualSlot()>=0;}bool blocksWeapons()const override{return remote_||cast_>0||guided_;}
    bool remote()const override{return remote_;}std::optional<Vec3> remoteEye()const override{return remote_?std::optional<Vec3>{wolf_.pos+Vec3{0,0,55}}:std::nullopt;}
    float remoteHealth()const override{return std::clamp(hp_/80.f,0.f,1.f);}float fuel()const{return fuel_/100.f;}std::optional<Vec3> takeViewRestore()override;
    const char* label(size_t)const override;const char* timerLabel()const override{return remote_?"TRAILBLAZER":selected_==AbilityC?"REGROWTH":hawk_?"GUIDING LIGHT":"RECHARGE";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;void hurtPlayer()override;
    void observeBots(const std::vector<Vec3>& b)override{enemies_=b;}void observeAllies(const std::vector<PracticeAlly>& a)override{allies_=a;}
    void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    float flashRemaining()const override{return flash_;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
    struct Bird{int id;Vec3 pos,before,dir;float age=0,bounce=0;int side=0;};struct Seeker{int id;Vec3 pos,before,dir,target;float age=0,hp=120,repath=0,attack=0;std::vector<Vec3> route;size_t node=0;bool seen=false;};
    int selected_=-1,castSlot_=-1,wolfId_=-1,nextId_=1,q_=1,e_=2;float deploy_=0,healReady_=0;float fuel_=100,equip_=0,cast_=0,hawkCooldown_=0,flash_=0,wolfAge_=0,hp_=80,leap_=0,healTick_=0;
    bool remote_=false,guided_=false,healing_=false,wasFire_=false;Player wolf_{};Vec3 wolfBefore_{},wolfDir_{1,0,0},bodyLook_{1,0,0};std::optional<Vec3> viewRestore_;
    float hawkDetonate_=-1;std::optional<Bird> hawk_;std::vector<Seeker> seekers_;std::vector<Vec3> enemies_;std::vector<PracticeAlly> allies_,healingAllies_;Vec3 healAt_;
    void stopHeal();void cancel();void select(int);void after(int,float);void show();void leaveWolf(const char*);void stepWolf(const AbilityInput&,const World&,float);void popHawk(const AbilityInput&,const World&);void stepSeekers(const World&,float);
};

