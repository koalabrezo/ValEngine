#pragma once
#include "game/abilities/ability_kit.h"
class Raze final:public AbilityKit{
public:
    Raze(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:castLeft_>0?castSlot_:-1;}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return "SHOWSTOPPER";}
    std::string hint()const override;
    const char* damageName(const PracticePulse& p)const override{return p.source?p.source:"Raze";}
    void refill()override;void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return castLeft_>0;}
    void observeBots(const std::vector<Vec3>& v)override{targets_=v;}
    std::optional<Vec3> utilityTarget()const override;
    int utilityId()const override;
    float utilityRadius()const override;
    void hurtUtility(int,float)override;
    std::vector<UtilityTargetInfo> utilityTargets()const override;
private:
    enum Type{Bot,Pack,Shell,Cluster,Show};
    struct Item{Type type;Vec3 pos,vel;float age=0;bool stuck=false;int id=0;Vec3 before,dir;float hp=0;bool alert=false,armed=false,ground=false,jumping=false;float stopped=0,attack=0;};
    std::vector<Item> active_;
    std::vector<Vec3> targets_;
    
    Vec3 boost_;
    int selected_=-1,c_=1,q_=2,e_=1,kills_=0;
    float equip_=0,ultTime_=0,castLeft_=0;int castSlot_=-1,nextId_=1;
    bool wasFire_=false,wasBurst_=false,returnShow_=false;std::optional<AbilityInput> pendingBot_;
    void select(int,const AbilityInput&,const Player&,const World&);
    void boom(Item&,const Player&);
    void launch(Type,const AbilityInput&,bool underhand=false);
    void event(const char*,const Item&);
    void expire(Item&);
    void beginCast(int,float);
    const Item* device()const;
    void updateHud();
};

