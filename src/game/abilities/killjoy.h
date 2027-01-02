#pragma once
#include "game/abilities/ability_kit.h"
class Killjoy final:public AbilityKit{
public:
    Killjoy(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    const char* label(size_t k)const override;
    const char* timerLabel()const override{return ultimate.active?"LOCKDOWN":"RECALL COOLDOWN";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override{}
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void observeBots(const std::vector<Vec3>& bots)override{enemies_=bots;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    std::optional<Vec3> utilityTarget()const override;
    int utilityId()const override;float utilityRadius()const override;
    void hurtUtility(int,float)override;
    float takeSelfDamage()override;
    std::optional<Vec3> placementPreview(int k)const{return selected_==k?preview_:std::nullopt;}Vec3 previewDirection()const{return previewDir_;}int previewSlot()const{return selected_;}
    struct MapDevice{int slot;Vec3 pos,dir;bool disabled,active;};std::vector<MapDevice> mapDevices()const;float lockNotificationTime()const{return lockNotice_;}int lockNotificationCount()const{return lockCount_;}
private:
    struct Flight{int id;Vec3 pos,before,vel;float age=0;};
    struct Device{int id,slot;Vec3 pos,before,forward,aim;float hp,age=0,until=0,tick=0,shotClock=0,shotPose=0,activation=0,reactivate=0;int burst=0;bool armed=false,active=false,disabled=false,chasing=false,detonated=false;};
    int selected_=-1,castSlot_=-1,c_=2,nextId_=1;
    float equip_=0,cast_=0,qCooldown_=0,eCooldown_=0,selfDamage_=0;bool wasFire_=false,wasAlt_=false,reverse_=false,recallQ_=false,recallE_=false;
    float holdQ_=0,holdE_=0,lockNotice_=0,previewYaw_=0,altRotate_=0,eCooldownTotal_=20;int lockCount_=-2,previewFxSlot_=-1;bool qSpent_=false;
    std::optional<Vec3> preview_;Vec3 previewDir_{1,0,0};
    std::vector<Flight> flying_;std::vector<Device> devices_;std::vector<Vec3> enemies_;
    void endPreview();void syncPreview();void cancel();void after(int,float);void select(int);void show();void destroy(Device&,bool recall);
    Device* find(int slot);const Device* find(int slot)const;
    std::optional<Vec3> placement(int,const AbilityInput&,const Player&,const World&)const;
    Device* aimedSwarm(const AbilityInput&);
    void deploy(int id,int slot,Vec3 pos,Vec3 dir);void activateSwarm(Device&);
};