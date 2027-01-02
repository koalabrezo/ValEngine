#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Viper final:public AbilityKit{
public:
    Viper(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    const char* label(size_t k)const override;
    const char* timerLabel()const override{return ultimate.active&&outside_>0?"SMOKE INTEGRITY":"TOXIN";}
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override{}
    void step(const AbilityInput&,const Player&,const World&,float)override;
    float takeSelfDamage()override;
    float fuel()const{return fuel_;}std::vector<Vec3> screenPreview()const{return previewLine_;}std::optional<Vec3> screenPreviewEnd()const{return previewEnd_;}float integrity()const{return std::clamp(1.f-outside_/8.f,0.f,1.f);}std::optional<Vec3> pitPreview()const{return previewPit_;}
    bool pitContains(Vec3 at)const; bool screenContains(Vec3 at)const;
    bool cloudOn()const{return cloudOn_;}bool screenOn()const{return screenOn_;}
private:
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0;};
    struct Cell{int id;Vec3 pos;float starts;bool active=false;};
    struct Patch{Vec3 pos;float age=0,tick=0;std::vector<Cell> cells;bool ended=false;};
    struct Valve{int id;Vec3 pos;float start;bool opened=false;};
    int selected_=-1,castSlot_=-1,c_=1,nextId_=1,orbId_=-1;
    bool orbPlaced_=false,cloudOn_=false,screenOn_=false,screenPlaced_=false,wasFire_=false,wasAlt_=false;
    float equip_=0,cast_=0,fuel_=1,drainAge_=0,qCooldown_=0,eCooldown_=0,qAge_=0,eAge_=0,screenAge_=0,selfDamage_=0,outside_=0,pitAge_=0,pitHold_=0,qClose_=0,eClose_=0;
    int screenFlightId_=-1;Vec3 screenStart_{};std::vector<Vec3> previewLine_;std::optional<Vec3> previewPit_,previewEnd_;int previewSlot_=-1;
    Vec3 orb_{},screenDir_{1,0,0};
    std::vector<Flight> flying_;std::vector<Patch> acid_;std::vector<Valve> valves_;std::vector<Cell> pit_;
    void cancel();void after(int,float);void select(int);void show();
    void setCloud(bool);void setScreen(bool);void spread(Patch&,const World&,int,float,float);void openPit(Vec3,const World&,Vec3);void closePit();std::vector<Vec3> valvePath(const Player&,Vec3,const World&)const;std::optional<Vec3> pitTarget(const AbilityInput&,const Player&,const World&)const;void updatePreview(const AbilityInput&,const Player&,const World&);float wallScale(size_t)const;
};