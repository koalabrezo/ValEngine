#pragma once
#include "game/abilities/ability_kit.h"
class Sage final:public AbilityKit{
public:
    Sage(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    const char* label(size_t)const override;
    const char* timerLabel()const override{return "HEALING";}
    void refill()override;
    void drop()override;
    void push(Command&,const Player&,const World&,float)const override{}
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    void observeVitals(float health,float)override{health_=health;}
    void hurtPlayer()override{if(healLeft_>0&&healAlly_<0)healPause_=.5f;}
    float takeHealing()override;
    void observeAllies(const std::vector<PracticeAlly>& allies)override{allies_=allies;}
    void hurtUtility(int,float)override;
    static constexpr float barrierSegmentLength=260.f,barrierHalfWidth=80.f;
    struct PreviewCell{int index;Vec3 center,along;};
    const std::vector<PreviewCell>& previewCells()const{return previewCells_;}
private:
    struct Segment{int id;Vec3 pos,normal,along;float age=0,hp=400;};
    struct Flight{int id;Vec3 pos,before,vel;float age=0;};
    struct Zone{int id;Vec3 pos;float age=0;struct Cell{Vec3 pos;float distance;};std::vector<Cell> cells;};
    int selected_=-1,castSlot_=-1,wallCharge_=1,slowCharge_=2,nextId_=1,healAlly_=-1,rezAlly_=-1;
    float equip_=0,cast_=0,healCooldown_=0,healLeft_=0,healTick_=0,healPause_=0,heal_=0,health_=100,rezLeft_=0;
    struct PreviewRun{int index,count;Vec3 center,normal;};
    std::vector<PreviewCell> previewCells_;
    std::vector<PreviewRun> previewRuns_;
    Vec3 rezPos_; int rezFxId_=0,healFxId_=0; bool wasFire_=false,wasAlt_=false,rotated_=false;
    std::vector<Segment> segments_;std::vector<Flight> flying_;std::vector<Zone> zones_;std::vector<PracticeAlly> allies_;
    std::optional<Vec3> wallTarget(const AbilityInput&,const Player&,const World&)const;
    const PracticeAlly* target(const AbilityInput&,const World&,bool corpse)const;
    void syncPreview(const std::vector<PreviewCell>&);void clearPreview();void cancel();void after(int,float);void openSlow(Vec3,const World&);void show();
};