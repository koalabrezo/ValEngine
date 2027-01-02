#pragma once
#include "game/abilities/ability_kit.h"
class Miks final:public AbilityKit{
public:
    Miks(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    bool showsHeldProp()const override{return selected_==AbilityC;}
    bool mapTargeting()const override{return selected_==AbilityE;}
    bool mapTargetValid()const override{return mapTargeting()&&target_.has_value();}
    float mapRange()const override{return 5550.f;}
    float mapCursorRadius()const override{return 410.f;}
    // Original CursorRadius=472 and panel RenderTransform scale .7.
    float mapWidgetScale()const override{return (2.f*472.f*.7f)/1024.f;}
    std::vector<Vec3> mapMarks()const override{return mapTargeting()?marks_:std::vector<Vec3>{};}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return buff_>0?"HARMONIZE":"WAVEFORM";}
    int xConePhase()const{return selected_==AbilityX?0:windup_>0?1:waveVisual_>0?2:-1;}
    float xConeTime()const{return windup_>0?1.6f-windup_:waveVisual_>0?2.f-waveVisual_:0.f;}
    bool healMode()const{return modeHeal_;}
    std::optional<Vec3> targetedAlly()const{return aimAlly_;}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    float fireRateFactor()const override{return buff_>0?1.1f:1.f;}
    float weaponTimeFactor(bool reload,bool equip)const override{return buff_>0?(reload||equip?1.f/.9f:1.1f):1.f;}
    float takeHealing()override;
    void observeVitals(float health,float)override{health_=health;}
    void observeAllies(const std::vector<PracticeAlly>& a)override{allies_=a;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    void hurtUtility(int,float)override;
    int stimAlly()const{return stimAlly_;}
    float stimRemaining()const{return buff_;}
    void observeAllyKill(int id);
private:
    struct Flight{int id;Vec3 pos,before,vel;bool heal;float age=0;};
    struct Device{int id;Vec3 pos;bool heal;float age=0,hp=50;int sent=0;};
    struct Smoke{int id;Vec3 pos;float left;};
    int selected_=-1,castSlot_=-1,nextId_=1,c_=2,q_=1,e_=2,stimAlly_=-1;
    float equip_=0,cast_=0,buff_=0,rechargeTimer_=0,heal_=0,health_=100,windup_=0,waveVisual_=0;
    bool modeHeal_=false,oldFire_=false,oldAlt_=false;
    Vec3 ultimateOrigin_,ultimateDir_;
    std::optional<Vec3> target_,aimAlly_;
    std::vector<Vec3> marks_;
    std::vector<Flight> flights_;
    std::vector<Device> devices_;
    std::vector<Smoke> incoming_;
    std::vector<PracticeAlly> allies_;
    void hud();void cancel();void select(int);void recover(int,float);
    const PracticeAlly* allyAim(const AbilityInput&,const World&)const;
};


