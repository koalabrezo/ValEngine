#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Gekko final:public AbilityKit{
public:
    Gekko(){refill();}const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return remote_?-1:reclaimSlot_>=0?reclaimSlot_:selected_>=0?selected_:cast_>0?castSlot_:-1;}bool takesHands()const override{return remote_||visualSlot()>=0;}bool blocksWeapons()const override{return remote_||cast_>0||reclaimTime_>0;}bool showsHeldProp()const override{return selected_>=0;}
    bool remote()const override{return remote_;}float remoteHealth()const override{return sharkHP_/180.f;}float sharkSightProgress()const{return remote_?std::clamp(sharkAge_/.1f,0.f,1.f):0.f;}std::optional<Vec3> remoteEye()const override{return remote_?std::optional<Vec3>{shark_.pos-sharkDir_*270+Vec3{0,0,180}}:std::nullopt;}std::optional<Vec3> takeViewRestore()override;
    const char* label(size_t)const override;const char* timerLabel()const override{return remote_?"THRASH TIMER":reclaimTime_>0?"RECLAIM":"RECHARGING";}std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;void hurtPlayer()override;void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    float takeSelfDamage()override{float v=selfDamage_;selfDamage_=0;return v;}void observeBots(const std::vector<Vec3>& a)override{enemies_=a;}std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0;};struct Patch{int id;Vec3 pos;float age=0,tick=0;int bursts=0;};
    struct Wing{int id;Vec3 pos,before,dir,goal;float age=0,hp=60,attack=0,work=0;bool spike=false,defuse=false,chasing=false;};struct Dizzy{int id;Vec3 pos,before,vel;float age=0,hp=20;bool fired=false;};struct Orb{int id,slot;Vec3 pos;float age=0;};struct Plasma{int id;Vec3 pos,before,target;};
    int selected_=-1,castSlot_=-1,c_=1,q_=1,e_=1,xReuse_=0,nextId_=1,sharkId_=-1,reclaimId_=-1,reclaimSlot_=-1;float selfDamage_=0,equip_=0,cast_=0,cCD_=0,qCD_=0,eCD_=0,xCD_=0,reclaimTime_=0,deploy_=0,sharkHP_=180,sharkAge_=0,leap_=0;bool remote_=false,wasFire_=false,wasAlt_=false;
    Player shark_{};Vec3 sharkBefore_{},sharkDir_{1,0,0},bodyLook_{1,0,0};std::optional<Vec3> viewRestore_;std::vector<Vec3> enemies_;std::vector<Flight> flights_;std::vector<Patch> patches_;std::vector<Wing> wings_;std::vector<Dizzy> dizzies_;std::vector<Orb> orbs_;std::vector<Plasma> plasma_;std::optional<Vec3> spikePreview_;
    void select(int);void cancel();void after(int,float);void launch(int,bool,const AbilityInput&,const Player&);void leaveShark(const char*,bool);void stepShark(const AbilityInput&,const World&,float);void show();void orb(int,Vec3,int);void reclaim(const AbilityInput&,const World&,float);
};