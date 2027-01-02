#pragma once
#include "game/abilities/ability_kit.h"
class Phoenix final:public AbilityKit{
public:
    Phoenix(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:after_>0?afterSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return after_>0||returnTime_>0;}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return "RUN IT BACK";}
    const char* damageName(const PracticePulse& p)const override{return p.source?p.source:"Phoenix";}
    void refill()override;void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    void observeVitals(float,float armor)override{armor_=armor;}
    float takeHealing()override;
    bool preventLethal()override;
    bool returnImmune()const override{return returnTime_>0;}
    std::optional<float> takeRestoredArmor()override;
    std::optional<Vec3> takeTeleport()override;
    std::optional<Vec3> takeViewRestore()override;
    void observeBots(const std::vector<Vec3>& bots)override{enemies_=bots;}
    float flashRemaining()const override{return flash_;}
private:
    enum{Lead,Curve,Fireball};
    struct Flight{int id,kind;Vec3 pos,before,vel,dir;float age=0,last=0;bool right=false,warned=false,dropped=false,steering=true;Vec3 lastPoint{};int curveSample=0;float curveInitialSpeed=0;Vec3 curveAxis{};};
    struct Burn{int id;Vec3 pos,dir;float time,elapsed=0;bool wall=false;int cast=0;float age=0;std::vector<Vec3> cells;};
    int selected_=-1,afterSlot_=-1,c_=1,q_=2,e_=1,kills_=0,nextId_=1,anchorId_=0;
    float equip_=0,after_=0,ult_=0,returnTime_=0,healingTime_=0,heal_=0,armor_=50,oldArmor_=50,flash_=0;
    bool wasFire_=false,wasAlt_=false,returnDeath_=false;
    Vec3 anchor_{};float wallTick_=0;std::vector<int> healCasts_;bool activating_=false;
    std::optional<Vec3> teleport_,viewRestore_;
    Vec3 anchorLook_{1,0,0};std::vector<Vec3> enemies_;
    std::optional<float> restore_;
    std::vector<Flight> flying_;std::vector<Burn> burns_;
    struct WallSound{int id;Vec3 at;float time;};std::vector<WallSound> wallSounds_;
    void select(int,const Player&);
    void cancel();
    void after(int,float);
    void show();
    void beginReturn(bool);
    std::optional<Vec3> clearReturnSpot(const World&) const;
    void ignite(Vec3,Vec3,bool,int);
};
