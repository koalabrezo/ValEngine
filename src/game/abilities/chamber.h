#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Chamber final:public AbilityKit{
public:
    Chamber(){refill();}const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return cast_>0||selected_==AbilityQ||selected_==AbilityX;}bool showsHeldProp()const override{return selected_>=0;}
    const char* label(size_t)const override;const char* timerLabel()const override{return anchor_?"RENDEZVOUS":"RENDEZVOUS RECHARGE";}
    std::string hint()const override;void refill()override;void drop()override;void killed(bool)override;void observeAbilityKill(Vec3,int)override;void observeBots(const std::vector<Vec3>& a)override{enemies_=a;}
    float abilityZoom()const override{return selected_==AbilityQ&&zoom_?1.5f:selected_==AbilityX?zoom_==2?5.f:zoom_==1?2.5f:1.f:1.f;}
    float abilityLensFov()const override{return zoom_&&selected_==AbilityQ?25.f:zoom_&&selected_==AbilityX?5.f:0.f;}
    float formationProgress()const{
        if(!forming_||selected_!=AbilityX)return 1.f;
        // FXC_Deadeye_S0_Sniper_Equip GradientMaskTime.Fade: -.85 at 0/.65, .811533 at .84, 1 at 1.4.
        const float t=std::clamp(2.25f-equip_,0.f,2.25f);
        if(t<=.65f)return 0.f;
        if(t<.84f)return (.81153345f+.85f)/1.85f*std::clamp((t-.65f)/.19f,0.f,1.f);
        if(t<1.4f)return (.81153345f+.85f+(.18846655f)*std::clamp((t-.84f)/.56f,0.f,1.f))/1.85f;
        return 1.f;
    }std::optional<Vec3> anchorPosition()const{return anchor_?std::optional<Vec3>{anchor_->pos}:std::nullopt;}bool anchorInRange()const{return inRange_;}std::optional<Vec3> trapPosition()const{return trap_?std::optional<Vec3>{trap_->pos}:std::nullopt;}bool trapArmed()const{return trap_&&trap_->armed;}bool trapAcquiring()const{return trap_&&trap_->acquire>0;}static constexpr float trademarkDetectionRadius=1000.f;std::optional<Vec3> placementPreview(int slot)const{return selected_==slot?preview_:std::nullopt;}float weaponFactor()const override{return selected_==AbilityQ?.85f:selected_==AbilityX?.65f:1;}
    void push(Command&,const Player&,const World&,float)const override;void step(const AbilityInput&,const Player&,const World&,float)override;
    std::optional<Vec3> takeTeleport()override;std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
    struct Device{int id;Vec3 pos;float age=0,hp=20,acquire=0;Vec3 aim{1,0,0};bool armed=false;};struct Anchor{int id;Vec3 pos;float hp=50,age=0;};struct Patch{int id;Vec3 pos;float age=0;};
    int selected_=-1,castSlot_=-1,resumeSlot_=-1,c_=1,q_=8,x_=0,nextId_=1,zoom_=0;float equip_=0,cast_=0,shotCD_=0,eCD_=0,trapCD_=0,tpLeft_=0;bool forming_=false,wasFire_=false,wasAlt_=false,inRange_=false;
    std::optional<Anchor> anchor_;std::optional<Device> trap_;std::optional<Vec3> preview_,teleport_,tpTarget_;std::vector<Patch> patches_;std::vector<Vec3> enemies_;
    void select(int);void cancel();void after(int,float);void show();std::optional<Vec3> placement(const AbilityInput&,const Player&,const World&,int)const;void addPatch(Vec3);void shoot(const AbilityInput&,const Player&);
};