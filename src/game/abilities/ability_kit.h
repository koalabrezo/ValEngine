// The abilities of an agent, without video or sound. Each agent has its own rules on top of this; the application only knows the kit:
// it hands in the keys, moves the player with what the kit asks for and plays the events by their names, which are the ones in the
// file of the agent (tools/extractor/Weapons/Weapon.Abilities.cs).
#pragma once
#include "game/player/movement.h"
#include "game/abilities/utility_target.h"
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum AbilityKey { AbilityC, AbilityQ, AbilityE, AbilityX, kAbilities };

struct AbilitySlot {
    int charges = 0, most = 1;
    bool ready = false;  // can be used now, or is being used
    bool held = false;   // what is in the hands
};

struct AbilityInput {
    std::array<bool, kAbilities> down{}, clicked{};
    bool fire = false, burst = false, reloadClicked = false, useClicked = false, useHeld=false;  // the two buttons of the mouse
    bool leaves = false;  // a weapon was asked for
    Vec3 eye, look{1, 0, 0};
    Command moves;  // what the feet were asked to do
    std::optional<Vec3> mapTarget; // world XY from the authored tactical map, never a view ray
    std::optional<Vec3> spikeTarget;bool spikeDefuse=false; // verified map site or enemy planted spike
};

// What sight does not go through, and bullets do.
struct SmokeCloud {
    int id = 0;
    Vec3 center;
    float age = 0;
    float maxRadius = 0, duration = 0,rise=.25f,fall=.3f;
    float radius() const;
    float left() const;  // seconds until it starts to vanish
    bool gone() const;
};

// Something thrown that is still in the air.
struct Thrown {
    int id = 0;
    Vec3 pos, before, vel;
    float age = 0;
    float yawing = 0, pitching = 0;  // how much it has been turning; from 1 on it sounds the same
    int slot=-1; // original projectile model slot, if present
    float worldScale=1.f,worldOffset=0.f; std::string worldAnim;Vec3 worldStretch{1,1,1};
};

// Shots of an ability that hits as a bullet does.
struct AbilityShot {
    int count = 1;
    float spread = 0;  // degrees
    Vec3 from, dir;
    int first = 0;  // which of what is held left first: the hands may already have something else
    float damage=0,headFactor=1,legFactor=1;int firearm=0; // optional native special weapon stats; zero retains Jett
};

struct AbilityEvent {
    std::string name;
    int id = 0;  // of the thing it is about
    Vec3 at;
    float strength = 1;  // of its sounds
};

// Offline training effects for kits without agent-specific animation archives.
struct PracticePulse {
    enum Kind { Recon, Shock, Dart, Fury, Area, Nearsight, Seek, Flash, Fire, Leer, Decay, Acid, DeviceShot, Vulnerable, Detain, WireTrap, Concuss, CameraDart, GlobalReveal, ScoutBite, Seeker, Suppression, FadeProwler, FadeSeize, FadeHaunt, FadeNightfall, GekkoBlind, HarborSlow, HarborSplash, HarborWave, AstraPull, Meddle, CableNet, CableCapture, CableRelease, CableExecute, VyseVines, VyseJam } kind;
    Vec3 at, direction;
    float range = 0, damage = 0, reveal = 0;
    const char* source = nullptr;
    float innerRange=-1, verticalScale=1; // optional expanding sonar wave
    float damageInner=-1,minimumDamage=1,effectRadius=320;
    std::vector<Vec3> coverage;
};
struct PracticeMarker {
    enum Kind { ArrowRecon, ArrowShock, Beacon, Recon, Shock, Beam, Orb, Blast, Device, Target, Shadow } kind;
    Vec3 pos, to;
    float radius = 0, left = 0;
};

struct PracticeBoundBot{int id;Vec3 from,to;};
struct PracticeMarkedBot{int id;Vec3 pos;float left;};
struct PracticeAlly{int id;Vec3 pos;float health=100;bool alive=true;};
struct PracticeSpikeAction{enum Kind{Plant,Defuse} kind;Vec3 pos;float yaw=0;};
struct PracticeAllyAction{enum Kind{Heal,Resurrect} kind;int id;float amount;};
class AbilityKit {
public:
    virtual ~AbilityKit() = default;
    virtual const char* file() const = 0;  // of what is seen and heard of it
    virtual void refill() = 0;  // another round: everything is back
    virtual void drop() = 0;    // the player died: what was in the hands is lost
    // Before a step of the movement: what the abilities do to it. It changes nothing, because the camera asks for it between two steps.
    virtual void push(Command& c, const Player& player, const World& world, float dt) const = 0;
    virtual void step(const AbilityInput& in, const Player& player, const World& world, float dt) = 0;  // after it
    virtual void killed(bool byAbility) = 0;
    virtual void observeKill(Vec3) {}
    virtual void observeAbilityKill(Vec3 pos,int){observeKill(pos);}
    virtual float abilityZoom()const{return 1;}
    virtual float abilityLensFov()const{return 0;}
    virtual float temporaryHealth() const{return 0;}
    virtual float absorbTemporary(float damage){return damage;}
    virtual float fireRateFactor()const{return 1;}
    virtual float weaponTimeFactor(bool,bool)const{return fireRateFactor();}
    virtual float takeSelfDamage(){return 0;}
    virtual bool bloodVision()const{return false;}
    virtual std::optional<Vec3> tetherTarget() const{return {};}
    virtual bool showsHeldProp()const{return true;}
    virtual bool takesHands() const = 0;  // the weapon is away
    virtual bool blocksWeapons() const = 0;  // and cannot be asked for
    virtual bool practiceKit() const { return false; }
    virtual bool slotAssets() const { return false; }
    virtual int visualSlot() const { return -1; }
    virtual const char* label(size_t) const { return ""; }
    virtual const char* timerLabel() const { return "PRESS AGAIN TO DASH"; }
    virtual std::string hint() const { return {}; }
    virtual bool remote() const { return false; }
    virtual Vec3 remoteAim(Vec3 look)const{return look;}
    virtual std::optional<Vec3> takeViewRestore(){return {};}
    virtual bool mapTargeting() const { return false; }
    virtual bool shadowTargeting() const { return false; }
    virtual std::optional<Vec3> shadowPosition() const { return {}; }
    virtual std::optional<Vec3> shadowAim() const { return {}; }
    virtual bool mapTargetValid() const { return false; }
    virtual float mapRange()const{return 0;}
    virtual float mapCursorRadius()const{return 0;}
    virtual float mapWidgetScale()const{return .78f;}
    virtual std::vector<Vec3> mapMarks()const{return {};}
    virtual float remoteDart() const { return 0; }
    virtual float remoteHealth() const { return 1; }
    // A remote device can be hit separately from its owner by simulated opponents.
    virtual std::optional<Vec3> utilityTarget() const { return {}; }
    virtual float utilityRadius() const { return 0; }
    virtual int utilityId() const { return -1; }
    virtual std::vector<UtilityTargetInfo> utilityTargets()const{if(auto t=utilityTarget())return {{utilityId(),*t,utilityRadius()}};return {};}
    virtual void hurtUtility(float) {}
    virtual void hurtUtility(int,float damage) { hurtUtility(damage); }
    virtual void hurtUtilityFrom(int id,float damage,Vec3) { hurtUtility(id,damage); }
    virtual float bowCharge() const { return -1; }
    virtual int bowBounces() const { return 0; }
    virtual std::optional<Vec3> remoteEye() const { return {}; }
    virtual void hurtPlayer() {}
    virtual void observeVitals(float,float) {}
    virtual float takeHealing() { return 0; }
    virtual bool preventLethal() { return false; }
    virtual bool returnImmune() const { return false; }
    virtual bool cloaked() const { return false; }
    virtual std::optional<float> takeRestoredArmor(){return {};}
    virtual float flashRemaining() const{return 0;}
    virtual std::optional<Vec3> takeTeleport() { return {}; }
    virtual void observeBots(const std::vector<Vec3>&) {}
    virtual void observeNoisyBots(const std::vector<Vec3>&) {}
    virtual void observeMarkedBots(const std::vector<PracticeMarkedBot>&) {}
    virtual void observeCableNetted(const std::vector<PracticeMarkedBot>&) {}
    virtual void observeBoundBots(const std::vector<PracticeBoundBot>&) {}
    virtual void observeAllies(const std::vector<PracticeAlly>&) {}
    std::vector<PracticeAllyAction> allyActions;
    std::vector<PracticeSpikeAction> spikeActions;
    virtual const char* damageName(const PracticePulse&) const { return "Ability"; }
    virtual float weaponFactor() const { return 1; }  // of the speed, while it takes the hands

    bool endless = false;  // nothing is spent. In a match it always is, and only the round and the kills give it back
    std::array<AbilitySlot, kAbilities> slots;
    struct Points { int now = 0, most = 0; bool active = false; } ultimate;
    struct Kills { int now = 0, needed = 0; } recharge;  // of the ability that comes back with kills
    struct Timer { float left = 0, whole = 0; } timer;  // of the bar over the abilities; whole 0: none
    float turning = 0;  // from 0, looking straight ahead, to 1, turning: the air sounds different
    int ammo = -1, magazine = 0;  // of what is in the hands; -1: nothing that is counted
    std::vector<SmokeCloud> clouds;
    std::vector<World::VeilWall> walls;
    std::vector<World::SolidWall> solidWalls;
    std::vector<World::BulletShield> bulletShields;
    std::vector<World::VeilWall> bulletBarriers;
    std::vector<World::SlowField> slowFields;
    struct GroundPatch{Vec3 pos;float alpha=1;};
    std::vector<GroundPatch> groundPatches;
    struct WireVisual{int id;Vec3 from,to;};
    std::vector<WireVisual> wires;
    std::vector<Thrown> thrown;
    std::vector<AbilityEvent> events;  // whoever reads them empties the list
    std::vector<PracticePulse> pulses;
    std::vector<PracticeMarker> markers;
    std::vector<AbilityShot> shots;    // the same
};

std::unique_ptr<AbilityKit> kitOf(const std::string& agent);  // by the name of its file; null: none yet

// A piece of a curve of the game: two points with their slopes.
float curvePiece(float t, float t0, float v0, float s0, float t1, float v1, float s1);
