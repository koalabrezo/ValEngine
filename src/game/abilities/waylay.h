#pragma once
#include "game/abilities/ability_kit.h"
#include "game/bots/bots.h"
#include <map>
#include <set>
class Waylay final:public AbilityKit {
public:
    Waylay(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    void refill()override;
    void drop()override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void push(Command&,const Player&,const World&,float)const override;
    void killed(bool)override;
    bool takesHands()const override{return selected_>=0||cast_>0||dash_>0||dashGap_>0||rewind_>0;}
    bool blocksWeapons()const override{return takesHands();}
    int visualSlot()const override{return rewind_>0?AbilityE:(dash_>0||dashGap_>0)?AbilityQ:selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool returnImmune()const override{return rewind_>0&&rewindStarted_;}
    bool preventsFallDamage()const{return fallImmune_;}
    bool hidesEnemies()const{return returnImmune();}bool cloaked()const override{return returnImmune();}
    std::optional<Vec3> takeTeleport()override;
    std::optional<Vec3> takeViewRestore()override;
    float flashRemaining()const override{return arrivalFlash_;}
    float weaponTimeFactor(bool reloading,bool drawing)const override;
    const char* label(size_t)const override;
    const char* timerLabel()const override;
    std::string hint()const override;
    bool hasHaste()const{return haste_>0;}
    int dashesRemaining()const{return dashCount_;}
    struct WarningFootprint {Vec3 center,direction;float halfLength,halfWidth;};
    std::vector<WarningFootprint> xWarningFootprints()const; // native two minimap warning components
    // Route tagged Waylay:C and Waylay:X pulses here before generic effect resolution.
    // Caller applies a dedicated Hinder status to returned indices (no blur, no disarm).
    std::vector<size_t> hinderTargets(Bots&,const World&,const PracticePulse&);
private:
    struct Grenade{int id;Vec3 pos,before,vel;float age=0,windup=0;bool grounded=false,dropping=false;};
    struct Beam{int id;Vec3 origin,dir;float age=0;int tick=0;bool warned=false;};
    int c_=1,q_=1,e_=1,kills_=0,selected_=-1,castSlot_=-1,next_=100,previewId_=0,anchorId_=0,dashCount_=0;
    float equip_=0,cast_=0,dash_=0,dashGap_=0,record_=0,arm_=0,rewind_=0,rewindTotal_=0,rewindDelay_=0,haste_=0,hinder_=0,arrivalFlash_=0,aimLock_=0;
    bool fire_=false,alt_=false,fallImmune_=false,rewindStarted_=false;
    Vec3 dashDir_{},anchor_{},rewindTarget_{},returnLook_{},previewFrom_{},previewDir_{1,0,0},lastAim_{1,0,0};
    std::vector<Grenade> grenades_;
    std::vector<Beam> beams_;
    std::vector<Vec3> trail_;
    std::vector<float> trailDistances_;
    std::map<int,std::set<size_t>> hit_;
    std::optional<Vec3> teleport_,viewRestore_;
    void show();
    void cancel();
    void select(int);
    void after(int,float);
    void startDash(Vec3,bool);
    void beginAnchor(const Player&,const World&);
    void beginRewind(const Player&,const World&,Vec3);
    void advanceRewind(const Player&,float);
};