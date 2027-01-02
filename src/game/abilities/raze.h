#pragma once
#include "game/abilities/ability_kit.h"
class Raze final:public AbilityKit{
public:
    Raze(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return "SHOWSTOPPER";}
    std::string hint()const override;
    const char* damageName(const PracticePulse& p)const override{return p.source?p.source:"Raze";}
    void refill()override;void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    bool takesHands()const override{return selected_>=0;}
    bool blocksWeapons()const override{return false;}
    void observeBots(const std::vector<Vec3>& v)override{targets_=v;}
private:
    enum Type{Bot,Pack,Shell,Cluster,Show};
    struct Item{Type type;Vec3 pos,vel;float age=0;bool stuck=false;};
    std::vector<Item> active_;
    std::vector<Vec3> targets_;
    std::vector<PracticeMarker> sparks_;
    Vec3 boost_;
    int selected_=-1,c_=1,q_=2,e_=1,kills_=0;
    float equip_=0,ultTime_=0;
    bool wasFire_=false;
    void select(int,const AbilityInput&,const Player&,const World&);
    void boom(Item&,const Player&);
    void launch(Type,const AbilityInput&);
    void updateHud();
};
