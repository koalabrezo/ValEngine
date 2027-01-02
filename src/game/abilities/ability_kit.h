// The abilities of an agent, without video or sound. Each agent has its own rules on top of this; the application only knows the kit:
// it hands in the keys, moves the player with what the kit asks for and plays the events by their names, which are the ones in the
// file of the agent (tools/extractor/Weapons/Weapon.Abilities.cs).
#pragma once
#include "game/player/movement.h"
#include "game/weapons/weapon_stats.h"
#include <array>
#include <memory>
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
    bool fire = false, burst = false;  // the two buttons of the mouse
    bool leaves = false;  // a weapon was asked for
    Vec3 eye, look{1, 0, 0};
    Command moves;  // what the feet were asked to do
};

// What sight does not go through, and bullets do.
struct SmokeCloud {
    int id = 0;
    Vec3 center;
    float age = 0;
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
};

// Shots of an ability that hits as a bullet does.
struct AbilityShot {
    int count = 1;
    float spread = 0;  // degrees
    Vec3 from, dir;
    int first = 0;  // which of what is held left first: the hands may already have something else
};

struct AbilityEvent {
    std::string name;
    int id = 0;  // of the thing it is about
    Vec3 at;
    float strength = 1;  // of its sounds
    bool loud = false;  // the bots hear where the player is
    Vec3 way;  // where its effect in the world faces (x ahead); none: as the world is
};

// Something that hits everyone in a place at once, whether it sees them or not.
struct AbilityBlast {
    Vec3 center;  // its foot
    float radius = 0, below = 0, above = 0;  // of the upright cylinder around it
    float dazes = 0;  // seconds that whoever is in it can neither aim nor shoot well
};

// A wall that is seen standing on the floor along a line, drawn with a wall of the file of the agent (AbilityView). The rules say
// where it is and where its timeline is; the file says its shape and its materials.
struct AbilityWall {
    int id = 0, part = 0;  // of the thing it belongs to, and which of its walls
    std::string look;      // its name in the file
    std::vector<Vec3> feet;  // along the floor, in order
    Vec3 way;  // where the line goes (level)
    float since = 0;  // seconds since it began to open
    bool tells = false;  // the warning that it is about to end has begun
    float tell = 0;      // its value now
    bool ending = false;  // it is going away: the whole of it takes the material of its border
    float dissolve = 1;   // from 1, whole, to 0, gone
};

// What the abilities do now to the player's own sight and aim. Whoever concusses or veils is the kit; what it means for the screen,
// the movement and the weapon is the same for every agent (concussion.h, and the view).
struct AbilitySight {
    float concuss = -1;     // level of the player's concussion (Concussion::level), from 0 at its start to 1; -1: not concussed
    float concussFor = 0;   // seconds since it began: the clock of its camera shake
    // A wall the player's eyes are in, drawn over the screen as the game's smoke overlay (Comp_PlayerCharacter_SmokeOverlays):
    // its Alpha, Smoke_Color and Smoke_Color_Fringe; veil 0: none
    float veil = 0;
    Vec3 veilMain, veilFringe;
};

// How the weapon comes back to the hands (EEquipSpeed).
enum class WeaponDraw { Normal, Quick, Instant };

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
    virtual bool takesHands() const = 0;  // the weapon is away
    virtual bool blocksWeapons() const = 0;  // and cannot be asked for
    virtual float weaponFactor() const { return 1; }  // of the speed, while it takes the hands
    // when it gives the weapon back; wasBlocking: it kept the weapon keys until then
    virtual WeaponDraw draw(bool wasBlocking) const { return wasBlocking ? WeaponDraw::Quick : WeaponDraw::Normal; }
    // Of its shots: what they do, how far they go and what the kill feed says
    virtual Damage shotDamage() const { return {}; }
    virtual float shotRange() const { return 0; }
    virtual const char* shotCause() const { return ""; }
    // the event of the world effect a shot leaves where it meets a wall, facing the wall; empty: the mark and the sound of the knife
    virtual const char* shotImpact() const { return ""; }
    // damage per second to a character that stands with its feet there
    virtual float harm(const Vec3&) const { return 0; }
    // the clips of the file the hands take while they only hold something ("held", "sprint"); empty: the view decides by itself
    virtual const char* pose() const { return ""; }
    // whether the arms go on moving under it as the arms' program blends them (arms_locomotion.h); false: as Jett's first view did
    virtual bool armsLocomotion() const { return false; }

    bool endless = false;  // nothing is spent. In a match it always is, and only the round and the kills give it back
    std::array<AbilitySlot, kAbilities> slots;
    struct Points { int now = 0, most = 0; bool active = false; } ultimate;
    struct Kills { int now = 0, needed = 0; } recharge;  // of the ability that comes back with kills
    struct Timer { float left = 0, whole = 0; } timer;  // of the bar over the abilities; whole 0: none
    float turning = 0;  // from 0, looking straight ahead, to 1, turning: the air sounds different
    int ammo = -1, magazine = 0;  // of what is in the hands; -1: nothing that is counted
    float fuel = -1;  // from 0 to 1, of the agents that have it; -1: none
    std::vector<SmokeCloud> clouds;
    std::vector<Thrown> thrown;
    std::vector<AbilityEvent> events;  // whoever reads them empties the list
    std::vector<AbilityShot> shots;    // the same
    std::vector<AbilityBlast> blasts;  // the same
    std::vector<World::Screen> screens;  // what hides now as a wall does
    std::vector<AbilityWall> walls;  // what is seen now as a wall
    AbilitySight sight;
};

// What was in the hands before what is there now: a weapon by its place (0 primary, 1 secondary, 2 knife) or an ultimate that stays out.
struct HeldBefore {
    static constexpr int kUltimate = 3;
    int now = 0, before = 1;
    void holds(int what) {
        if (what == now) return;
        before = now;
        now = what;
    }
    // The ultimate was put away before its end, and nothing else came after it. It never takes out a new one.
    bool wasUltimate(const AbilityKit& kit) const {
        return before == kUltimate && kit.ultimate.active && !kit.takesHands() && !kit.blocksWeapons();
    }
};

std::unique_ptr<AbilityKit> kitOf(const std::string& agent);  // by the name of its file; null: none yet

// A piece of a curve of the game: two points with their slopes.
float curvePiece(float t, float t0, float v0, float s0, float t1, float v1, float s1);
