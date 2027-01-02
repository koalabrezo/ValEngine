#pragma once
#include "game/abilities/ability_kit.h"
class Breach final:public AbilityKit{
public:
    Breach(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    const char* label(size_t k)const override;
    const char* timerLabel()const override{return charging_?"FAULT LINE CHARGE":"FAULT LINE RECHARGE";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    float flashRemaining()const override{return flash_;}
    float takeSelfDamage()override; struct PreviewCell{Vec3 center,direction;float halfLength,halfWidth;}; std::vector<PreviewCell> previewCells()const; int wallPreviewState()const{return selected_==AbilityC||selected_==AbilityQ?(target_?1:-1):0;}
private:
    struct Target{Vec3 entry,exit,dir;};
    struct Blast{int id,slot;Vec3 from,entry,exit,dir;float age=0,travel=0;int bursts=0;bool open=false;};
    int wallVisualId_=200000;struct WallVisual{int id;Vec3 pos,dir;};struct Cell{int id;Vec3 pos,dir;float age=0,left=0,width=0,span=0;bool fired=false;std::vector<WallVisual> walls;};
    struct Wave{int slot;Vec3 origin,dir;float age=0;std::vector<Cell> cells;};
    int selected_=-1,castSlot_=-1,previewSlot_=-1,c_=1,q_=2,nextId_=1;float equip_=0,cast_=0,eCooldown_=0,charge_=0,flash_=0,selfDamage_=0,ownConcuss_=0;bool charging_=false,wasFire_=false;
    Vec3 previewOrigin_,previewDirection_{1,0,0};float previewAge_=0; bool longPreview_=false;std::optional<Target> target_;std::vector<Blast> blasts_;std::vector<Wave> waves_;
    void stopPreview();void updatePreview();void cancel();void select(int);void after(int,float);void show();std::optional<Target> wallTarget(const AbilityInput&,const World&)const;void fissure(int,const Player&,Vec3,float,const World&);
};
