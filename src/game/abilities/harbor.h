#pragma once
#include "game/abilities/ability_kit.h"
class Harbor final:public AbilityKit{
public:
    Harbor(){refill();}
    const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:tide_.going&&wasFire_?AbilityQ:-1;}
    bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return cast_>0||(tide_.going&&wasFire_);}
    bool showsHeldProp()const override{return visualSlot()==AbilityX;}
    bool shadowTargeting()const override{return selected_==AbilityE&&deep_&&aim_.has_value();}
    std::optional<Vec3> shadowPosition()const override;std::optional<Vec3> shadowAim()const override{return shadowTargeting()?aim_:std::nullopt;}
    const char* label(size_t)const override;const char* timerLabel()const override{return selected_==AbilityE?"COVE DISTANCE":wave_.active?"RECKONING":"COVE";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    void observeBots(const std::vector<Vec3>& b)override{enemies_=b;}void hurtUtility(int,float)override;std::vector<UtilityTargetInfo> utilityTargets()const override;
    float selfNear()const{return selfNear_;}float selfSlow()const{return selfSlow_;}bool insideTide(Vec3)const;bool insideTideView(Vec3)const;bool insideWave(Vec3)const;
private:
    struct Flight{int id,slot;Vec3 pos,before,vel,target;float age=0;};
    struct TideNode{int id;Vec3 pos;float born;};struct Splash{int id;Vec3 pos;float left=.6f;};
    struct Tide{bool active=false,going=false;int id=-1;float age=0,distance=0,next=200,tick=0,formAge=0,openDistance=0;Vec3 pos,before,dir{1,0,0},ground;std::vector<TideNode> nodes;};
    struct Wave{bool active=false,going=false,hitSound=false;int id=-1;Vec3 pos,before,dir{1,0,0};float age=0,moved=0,linger=0,tick=0;std::vector<Vec3> cells;};
    struct Cove{int id;Vec3 center;float age=0,hp=680,shieldDelay=-1;bool shield=false,reactivated=false,warned=false;};
    int c_=1,q_=1,e_=1,nextId_=1,selected_=-1,castSlot_=-1,targetId_=-1;float equip_=0,cast_=0,cooldown_=0,distance_=1200,selfNear_=0,selfSlow_=0;
    bool deep_=true,wasFire_=false,wasAlt_=false,xPreview_=false;Vec3 xAt_,xDir_{1,0,0};Vec3 aimDir_{1,0,0};std::optional<Vec3> aim_;
    Tide tide_;Wave wave_;std::vector<Flight> flights_;std::vector<Cove> coves_;std::vector<Splash> splashes_;std::vector<Vec3> enemies_;
    void cancel(bool=true);void after(int,float);void select(int);void show();void stopTide();void stopWave(bool);
    void startTide(const AbilityInput&,const Player&,const World&);void startWave(const AbilityInput&,const Player&);
    void stepTide(const AbilityInput&,const Player&,const World&,float);void stepWave(const Player&,const World&,float);
    void splash(Vec3,const Player&,const World&);void queueSplash(int,Vec3);void placeCove(int,Vec3);void closeCove(Cove&);
    static std::optional<Vec3> floor(const World&,Vec3,float up=600,float down=1000);
};

