#pragma once
#include "game/abilities/ability_kit.h"

class Neon final : public AbilityKit {
public:
    Neon(){refill();}
    const char* file() const override{return "";}
    bool practiceKit() const override{return true;}
    bool slotAssets() const override{return true;}
    int visualSlot() const override;
    bool takesHands() const override{return visualSlot()>=0;}
    bool blocksWeapons() const override{return cast_>0||slide_>0&&!beam_||sprint_||unequip_>0;}
    const char* label(size_t) const override;
    const char* timerLabel() const override{return ultimate.active?"OVERDRIVE":"HIGH GEAR";}
    float weaponFactor() const override{return 1;}
    void refill() override;
    void drop() override;
    void killed(bool) override;
    void push(Command&,const Player&,const World&,float) const override;
    void step(const AbilityInput&,const Player&,const World&,float) override;
    float fuel()const{return fuel_;}
    bool sprinting()const{return sprint_||beam_;}
    bool sliding()const{return slide_>0;}
    bool beamEquipped()const{return beam_;}
    struct BeamVisual{Vec3 from,to;int slot;float age;};
    const std::vector<BeamVisual>& visualBeams()const{return visuals_;}
    const auto& relayZones()const{return zones_;}
    void observeBeamHit(Vec3 origin,Vec3 end,bool wall);
    float overdriveAge()const{return overdriveAge_;}
    const char* damageName(const PracticePulse& p) const override{return p.source?p.source:"Neon";}
private:
    // Local source: Ability_Sprinter_{4,E,Q,X}_*, Projectile_Neon_C_Tunnel, Projectile_Sprinter_4_GroundStrike,
    // GameObject_Sprinter_4_Tunnel, GameObject_Sprinter_Q_ElectricSphere, Buff_Sprinter_E_Sprint_SpeedBoost.
    struct Bolt{int id;Vec3 pos,prev,vel;float age=0;int impacts=0;};
    struct Zone{int id;Vec3 pos,impact;float age=0;bool burst=false;};
    struct Lane{int id;Vec3 origin,dir,eye;float length,age=0;bool opening=false,fade=false;std::vector<Vec3> sides[2];std::vector<int> fxIds;std::vector<int> fxState;};
    int c_=1,q_=1,e_=1,kills_=0,next_=1,castSlot_=-1,beamAmmo_=40;
    float fuel_=1,cast_=0,slide_=0,unequip_=0,reload_=0,shotCD_=0,beamEquip_=0,concuss_=0,stepMark_=0;
    bool sprint_=false,beam_=false,firing_=false,wasFire_=false,wasAlt_=false,beamLocked_=false,grounded_=true;
    Vec3 slideDir_{1,0,0},beamDir_{1,0,0};
    int locomotion_=-1;float sprintVisualAge_=0;bool footLeft_=false;
    float overdriveAge_=0;
    std::optional<Vec3> actualBeamEnd_;
    std::optional<BeamVisual> beamTrace_;std::vector<BeamVisual> visuals_;
    std::vector<Bolt> bolts_;std::vector<Zone> zones_;std::vector<Lane> lanes_;
    void event(const char* name,int id=0,Vec3 p={},float strength=1){events.push_back({name,id,p,strength});}
    void endBeam();
    void stopSprint(bool cooldown=true);
    void triggerSlide(const AbilityInput&,const Player&);
    void startLane(const AbilityInput&,const Player&,const World&);
    void startBolt(const AbilityInput&);
    void updateLane(Lane&,const World&,float);
    void show();
};

