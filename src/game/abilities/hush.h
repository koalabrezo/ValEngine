#pragma once
#include "game/abilities/ability_kit.h"
class Hush final : public AbilityKit {
public:
    Hush(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:after_>0?afterSlot_:guidedUlt()?AbilityX:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return after_>0||guidedUlt();}
    bool showsHeldProp()const override{return selected_==AbilityQ;}
    bool guidedUlt()const;
    const char* label(size_t)const override;
    const char* timerLabel()const override;
    std::string hint()const override;
    void refill()override;
    void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    float flashRemaining()const override{return selfFlash_;}
    float selfConcussRemaining()const{return selfConcuss_;}
    float weaponTimeFactor(bool reload,bool drawing)const override;
    // Shared environment must use this distance for ordinary pickup / attacker spike / switch interactions.
    float interactionRange()const{return 750.f;}
    void telekinesis(Vec3 at){events.push_back({"P.interact",0,at});}
    float levitationRemaining()const{return levitate_;}
private:
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0,phase=0;bool hover=false,redirected=false,windup=false;float windupLeft=0;bool prepared=false;};
    struct Field{int id;Vec3 at;float left;};
    std::vector<Flight> flights_;
    std::vector<Field> pulls_,lifts_;
    int selected_=-1,afterSlot_=-1,nextId_=1,flowId_=0,c_=1,q_=2,e_=1;
    float equip_=0,after_=0,flowWait_=0,flowMove_=0,selfFlash_=0,levitate_=0;
    Vec3 flowAnchor_,flowDir_,selfPull_;float pulled_=0,selfConcuss_=0;bool selfBonked_=false;
    bool oldFire_=false,oldAlt_=false;
    void hud();void select(int);void cancel();void recover(int,float);void launch(int,bool,const AbilityInput&);void burst(const Flight&,const Player&,const AbilityInput&,const World&); 
};


