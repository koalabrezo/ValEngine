#pragma once
#include "game/abilities/ability_kit.h"
#include "game/abilities/practice_effects.h"
#include <map>
#include <set>

class Iso final : public AbilityKit {
public:
    // Host owns domain world, player/target snapshots and bot visibility.
    // Do not acknowledge until both contestants have entered an isolated arena.
    struct DuelRequest { Vec3 playerOrigin, enemyOrigin, direction; float health, armor; };
    struct DuelResult { DuelRequest request; bool won, timedOut; };
    const char* file()const override{return "";}
    Iso(){refill();}
    void refill()override;
    void drop()override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void killed(bool)override;
    void observeKill(Vec3)override;
    void observeBots(const std::vector<Vec3>& b)override{bots_=b;}
    void observeVitals(float health,float armor)override{hp_=health;armor_=armor;}
    float absorbTemporary(float)override;
    float weaponTimeFactor(bool reloading,bool)const override;
    bool takesHands()const override{return selected_>=0||cast_>0;}
    bool blocksWeapons()const override{return takesHands()||phase_==Awaiting||phase_==Intro||phase_==Exit;}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    const char* label(size_t)const override;
    const char* timerLabel()const override;
    std::string hint()const override;
    // Pass nearest ordinary weapon-hit distance (including world, barriers, bots).
    // An orb is only consumed when the player's actual shot intersects first.
    std::optional<float> shootOrb(Vec3 from,Vec3 direction,float nearestHit);
    // Call in App::practicePulse for the tagged Iso:Q only.
    PracticeResult resolveUndercut(Bots&,const PracticePulse&);
    std::optional<DuelRequest> takeDuelRequest();
    bool startDuel();
    void finishDuel(bool playerWon,Vec3 enemyCorpse={});
    std::optional<DuelResult> takeDuelResult();
    bool duelActive()const{return phase_==Intro||phase_==Dueling||phase_==Exit;}
    bool duelCanFight()const{return phase_==Dueling;}
    bool shielded()const{return shield_;}
private:
    enum Phase{None,Capture,Awaiting,Intro,Dueling,Exit};
    struct Wave{int id;Vec3 center,before,dir;float age=0;bool slow=false;};
    struct Bolt{int id;Vec3 pos,before,dir;float age=0;};
    struct Orb{int id;Vec3 center;float left=3;};
    std::vector<Wave> waves_;
    std::vector<Bolt> bolts_;
    std::vector<Orb> orbs_;
    std::vector<Vec3> bots_;
    std::map<int,std::set<size_t>> hit_;
    int c_=1,q_=1,e_=1,selected_=-1,castSlot_=-1,nextId_=100;
    float equip_=0,cast_=0,focus_=0,shieldTag_=0,hp_=100,armor_=0,duelClock_=0,warning_=0;
    bool shield_=false,fire_=false,alt_=false;
    Phase phase_=None;
    std::optional<DuelRequest> request_;
    std::optional<DuelResult> result_;
    Vec3 captureFrom_{},captureDir_{},duelOrb_{};
    bool requestTaken_=false,duelWon_=false,duelTimedOut_=false;
    void show();
    void select(int);
    void cancel();
    void after(int,float);
    void shieldOn();
    void endFocus();
    void spawnOrb(Vec3,bool=false);
    void beginCapture(const AbilityInput&,const Player&);
    void advanceCapture();
    void tickDuel(float);
};