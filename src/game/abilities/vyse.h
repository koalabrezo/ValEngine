#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Vyse final : public AbilityKit {
public:
    Vyse(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    bool showsHeldProp()const override{return selected_>=0;}
    const char* label(size_t)const override;
    std::string hint()const override;
    const char* timerLabel()const override{return "ARC ROSE RECHARGE";}
    const char* damageName(const PracticePulse& p)const override{return p.source?p.source:"Vyse";}
    float flashRemaining()const override{return flash_;}
    std::optional<Vec3> flashSource()const{return flash_>0?std::optional<Vec3>{flashAt_}:std::nullopt;}
    float ultimateWindupFraction()const{return xWind_>=0?std::clamp(xWind_/4.4f,0.f,1.f):0.f;}
    float takeSelfDamage()override;
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    std::optional<Vec3> utilityTarget()const override;
    float utilityRadius()const override;
    int utilityId()const override;
    void hurtUtility(int,float)override;
    void observeBots(const std::vector<Vec3>& b)override{enemies_=b;}
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    float ultimatePreviewRadius()const{return (selected_==AbilityX||xWind_>=0)?2800.f:0.f;}
    Vec3 ultimateOrigin()const{return xOrigin_;}
    void step(const AbilityInput&,const Player&,const World&,float)override;
    bool hasRose()const{return rose_.has_value();}
    float roseCooldown()const{return roseCooldown_;}
private:
    struct Placement{Vec3 pos,normal;};
    struct Flight{int id;Vec3 pos,before,vel;float age=0;};
    struct Vine{int id;Vec3 pos;float age=0,active=-1,hp=20;std::vector<int> patchIds;};
    struct Shear{int id;Vec3 a,b;float age=0,active=-1;std::vector<bool> entered;std::vector<Vec3> previous;};
    struct Rose{int id;Placement where;float age=0,wind=-1,hp=20;};
    int selected_=-1,castSlot_=-1,c_=2,q_=1,nextId_=1,xId_=0;bool previewQ_=false,previewE_=false,previewThrough_=false;
    float equip_=0,cast_=0,roseCooldown_=0,roseCooldownTotal_=20,flash_=0,selfDamage_=0,selfTravel_=0,xWind_=-1;
    bool previousFire_=false,previousAlt_=false,hadVines_=false,selfWasIn_=false;
    Vec3 xOrigin_,previousSelf_,flashAt_;
    std::optional<Placement> placement_,through_;
    std::optional<std::pair<Vec3,Vec3>> shearPreview_;
    std::optional<Rose> rose_;std::optional<Shear> shear_;
    std::vector<Flight> flying_;std::vector<Vine> vines_;std::vector<Vec3> enemies_;
    void stopPreviews();void updatePreviews();void cancel();void after(int,float);void choose(int);
    void targets(const AbilityInput&,const World&);
    void removeRose(float,const char*);
    void show();
};




