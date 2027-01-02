#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Fade final:public AbilityKit{
public:
    Fade(){refill();}
    const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return cast_>0||guided_;}bool showsHeldProp()const override{return selected_>=0;}bool guided()const{return guided_;}
    const char* label(size_t)const override;const char* timerLabel()const override{return guided_?"PROWLER":ultimate.active?"NIGHTFALL":"HAUNT RECHARGE";}
    std::string hint()const override;void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    void observeBots(const std::vector<Vec3>& b)override{enemies_=b;}void observeMarkedBots(const std::vector<PracticeMarkedBot>& b)override{marked_=b;}void observeBoundBots(const std::vector<PracticeBoundBot>& b)override{bound_=b;}
    std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
    struct Prowler{int id;Vec3 pos,before,dir,target;float age=0,hp=60,attack=0;bool chasing=false;int trailId=-1;size_t trailNode=0;};
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0;bool diving=false,markerStarted=false;};struct Orb{int id,slot;Vec3 pos;float age=0,hp=1;bool opened=false;float scan=0;};
    struct Trail{int id;Vec3 last;float left=0,emit=0;std::vector<Vec3> nodes;};struct Wave{int id;Vec3 origin,dir;float age=0;int count=0;};
    int selected_=-1,castSlot_=-1,c_=2,q_=1,nextId_=1,guidedId_=-1;float equip_=0,cast_=0,eCD_=0;bool wasFire_=false,guided_=false;std::vector<Prowler> prowlers_;std::vector<Flight> flights_;std::vector<Orb> orbs_;std::vector<Trail> trails_;std::vector<int> consumedTrails_;std::vector<Wave> waves_;std::vector<Thrown> indicators_;bool xPreviewActive_=false;Vec3 xPreviewAt_,xPreviewDir_{1,0,0};struct WaveCell{int id;Vec3 pos,dir;float left;};std::vector<WaveCell> cells_;std::vector<PracticeBoundBot> bound_;std::vector<Vec3> enemies_;std::vector<PracticeMarkedBot> marked_;
    void select(int);void cancel();void after(int,float);void launch(int,const AbilityInput&,const Player&);void steer(const AbilityInput&,const World&,float);void show();void updateTrails(float);
};

