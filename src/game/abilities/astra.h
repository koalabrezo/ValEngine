#pragma once
#include "game/abilities/ability_kit.h"
class Astra final:public AbilityKit{
public:
    Astra(){refill();}
    const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    bool shadowTargeting()const override{return astral_;}std::optional<Vec3> shadowPosition()const override{return astral_?std::optional<Vec3>{focus_-viewDir_*500+Vec3{0,0,altitude_}}:std::nullopt;}std::optional<Vec3> shadowAim()const override{return astral_?std::optional<Vec3>{focus_}:std::nullopt;}
    int visualSlot()const override{return astral_?AbilityX:cast_>0?castSlot_:-1;}bool takesHands()const override{return astral_||cast_>0;}bool blocksWeapons()const override{return astral_||cast_>0;}
    bool showsHeldProp()const override{return false;}float weaponTimeFactor(bool,bool)const override{return selfConcuss_>0?.6f:1.f;}
    const char* label(size_t k)const override;const char* timerLabel()const override{return cosmic_?"COSMIC DIVIDE":"ASTRAL FORM";}std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    std::optional<Vec3> takeViewRestore()override;int starCharges()const{return starsLeft_;}bool astral()const{return astral_;}
    struct WallVisual { Vec3 at,axis;float alpha,age;bool preview; };
    std::optional<WallVisual> wallVisual()const;
    struct NovaVisual { Vec3 at;float age; };
    std::vector<NovaVisual> novaVisuals()const;
private:
    struct Star{int id;Vec3 pos;float age=0;};struct Effect{int id,slot;Vec3 pos;float age=0,tick=0;bool triggered=false;};
    struct Cosmic{int id=-1;Vec3 origin,axis{1,0,0};float age=0;};
    int starsLeft_=5,eCharges_=2,nextId_=101,castSlot_=-1;float cast_=0,cCD_=0,qCD_=0,eCD_=0,altitude_=2200,formAge_=0,selfConcuss_=0;bool preview_=false,astral_=false,wallSelect_=false,wasFire_=false,wasAlt_=false;Vec3 focus_{},viewDir_{1,0,0},bodyLook_{1,0,0};std::optional<Vec3> pivot_,restore_;
    std::vector<Star> stars_;std::vector<Effect> effects_;std::vector<float> recharge_;std::optional<Cosmic> cosmic_;
    void toggle(const AbilityInput&,const Player&);void leave();void show();std::optional<Vec3> target(const World&,Vec3)const;int aimed(const AbilityInput&)const;void activate(int,int);void recall(int);void placeWall(Vec3);
};