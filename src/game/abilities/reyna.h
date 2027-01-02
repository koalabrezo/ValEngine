#pragma once
#include "game/abilities/ability_kit.h"
class Reyna final:public AbilityKit{
public:
    Reyna(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_?AbilityC:phase_>0||ending_>0?AbilityE:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return phase_>0||ending_>0||cast_>0;}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return phase_>0?"DISMISS":"DEVOUR";}
    void refill()override;void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    void observeKill(Vec3)override;
    void observeVitals(float health,float armor)override{health_=health;armor_=armor;}
    float takeHealing()override;
    float temporaryHealth()const override{return extra_;}
    float absorbTemporary(float damage)override;
    bool returnImmune()const override{return phase_>0;}
    float fireRateFactor()const override{return ultimate.active?1.25f:1.f;}
    std::optional<Vec3> utilityTarget()const override;
    int utilityId()const override;
    float utilityRadius()const override{return 60.f;}
    void hurtUtility(int,float damage)override;
    bool bloodVision()const override{return ultimate.active;}
    std::optional<Vec3> tetherTarget()const override{return channel_>0&&!automatic_?std::optional<Vec3>{channelAt_}:std::nullopt;}
private:
    struct Orb{int id;Vec3 pos;float left=3;};
    struct Eye{int id;Vec3 pos,dir;float distance=0,age=0,health=60,pulse=0,travel=1000;bool open=false;};
    std::vector<Orb> orbs_;std::vector<Eye> eyes_;
    int charges_=2,leer_=2,nextId_=1,castSlot_=-1,channelId_=0;
    bool selected_=false,wasFire_=false,automatic_=false;
    float equip_=0,cast_=0,phase_=0,ending_=0,channel_=0,heal_=0,extra_=0,health_=100,armor_=50,overhealLeft_=0,channelLost_=0;
    Vec3 channelAt_{};
    void show();void beginHeal(Orb,bool);void endHeal();
};