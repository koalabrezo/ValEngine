#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Kayo final:public AbilityKit{
public:
    Kayo(){refill();}const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return down_>0?AbilityX:selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool showsHeldProp()const override{return selected_>=0;}bool downed()const{return down_>0;}std::optional<Vec3> remoteEye()const override{return down_>0?std::optional<Vec3>{body_+Vec3{0,0,58}}:std::nullopt;}float rebootProgress()const{return std::clamp(revive_/1.5f,0.f,1.f);}float downSeconds()const{return down_;}float shellHealth()const{return downHP_;}Vec3 lockedAim()const{return bodyLook_;}std::optional<float> takeRebootHealth();bool overloaded()const{return overloadBuff_&&ult_>0&&ultWindup_<=0&&down_<=0;}struct MapMark{int slot;Vec3 pos;float radius;};std::vector<MapMark> mapMarksOriginal()const;
    bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return cast_>0||down_>0;}
    const char* label(size_t k)const override;const char* timerLabel()const override{return down_>0?"REBOOT REQUIRED":ultimate.active?"NULL/CMD":"ZERO/POINT RECHARGE";}
    std::string hint()const override;void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    float flashRemaining()const override{return flash_;}float fireRateFactor()const override{return overloaded()?1.1f:1;}
    bool preventLethal()override;float weaponTimeFactor(bool reload,bool drawing)const override{return overloaded()?(reload||drawing?1.f/.9f:1.1f):1.f;}float takeSelfDamage()override;float absorbTemporary(float)override;float takeHealing()override;
    void observeAllies(const std::vector<PracticeAlly>& a)override{allies_=a;}void observeBots(const std::vector<Vec3>& a)override{enemies_=a;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0,fuse=0;bool under=false;float release=0;bool armed=false,bounced=false;};
    struct Mine{int id,slot;Vec3 pos,normal;float age=0,hp=20;int pulses=0;};
    int selected_=-1,castSlot_=-1,c_=1,q_=2,nextId_=1,ultPulses_=0;float equip_=0,cast_=0,eCooldown_=0,flash_=0,selfDamage_=0,ult_=0,down_=0,downHP_=0,revive_=0,healed_=0,giveUp_=0,ultWindup_=0;std::optional<float> rebootHealth_;bool overloadBuff_=false,reviveChannel_=false;
    bool wasFire_=false,wasAlt_=false;Vec3 body_{},bodyLook_{1,0,0};std::vector<Flight> flights_;std::vector<Mine> mines_;std::vector<PracticeAlly> allies_;std::vector<Vec3> enemies_;
    void select(int);void cancel();void after(int,float);void show();void launch(int,bool,const AbilityInput&);void pulse(const Player&,const World&,Mine&);void failDown();
};