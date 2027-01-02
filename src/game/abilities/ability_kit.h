// The abilities of an agent, without video or sound. Each agent has its own rules on top of this; the application only knows the kit:
// it hands in the keys, moves the player with what the kit asks for and plays the events by their names, which are the ones in the
// file of the agent (tools/extractor/Weapons/Weapon.Abilities.cs).
#pragma once
#include "game/player/movement.h"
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
    float back = 0;      // seconds until it can be used again; 0: it is not coming back
    bool offers = false;  // something of it that is in the world can be used from here
};

// Somebody an ability can find.
struct AbilityFoe {
    int who = 0;
    Vec3 feet;
    float height = 196, eye = 175;
};

struct AbilityInput {
    std::array<bool, kAbilities> down{}, clicked{};
    bool fire = false, burst = false;  // the two buttons of the mouse
    bool leaves = false;  // a weapon was asked for
    bool use = false;     // the key of the doors, with none at hand
    std::vector<AbilityFoe> foes;  // the living ones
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
    std::string looks;  // as in Placed; empty: only its effects are seen
};

// Something that is in the world, and how it was turned a step before.
struct Placed {
    int id = 0;
    std::string looks;  // its pieces in the file of the agent
    Vec3 pos;
    float size = 1, yaw = 0, pitch = 0, yawBefore = 0, pitchBefore = 0;
};

// What paints the ground around a point. Each piece is a square net over the floor and appears when it is reached.
struct GroundPiece {
    static constexpr int kSide = 7;  // points
    Vec3 middle;
    float from = 0;  // seconds after the ground started
    std::array<Vec3, kSide * kSide> points;
    std::array<bool, kSide * kSide> there{};  // not beyond a wall nor over an edge
};
struct Ground {
    int id = 0;
    std::string looks;  // what paints it in the file of the agent
    Vec3 center;
    float age = 0, lasts = 1;
    std::vector<GroundPiece> pieces;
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
};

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
    virtual void felled(const Vec3&) {}  // who died by its gun had the feet there
    virtual bool takesHands() const = 0;  // the weapon is away
    virtual bool blocksWeapons() const = 0;  // and cannot be asked for
    virtual std::vector<std::string> guns() const { return {}; }  // the files of the weapons it can put in the hands
    enum class Draw { Normal, Quick, Instant };  // as in Weapon
    virtual Draw draw(bool wasBlocked) const { return wasBlocked ? Draw::Quick : Draw::Normal; }  // of the weapon that comes to the hands now
    virtual float weaponFactor() const { return 1; }  // of the speed, while it takes the hands
    virtual float slows(const Vec3&, const World&) const { return 1; }  // times the speed of who has the feet there
    virtual bool struck(const Vec3&, const Vec3&, float, float) { return false; }  // a shot of somebody else, from there, to there, until this far, with this damage

    bool endless = false;  // nothing is spent. In a match it always is, and only the round and the kills give it back
    std::array<AbilitySlot, kAbilities> slots;
    struct Points { int now = 0, most = 0; bool active = false; } ultimate;
    struct Kills { int now = 0, needed = 0; } recharge;  // of the ability that comes back with kills
    struct Timer { float left = 0, whole = 0; } timer;  // of the bar over the abilities; whole 0: none
    float turning = 0;  // from 0, looking straight ahead, to 1, turning: the air sounds different
    std::string rest;  // the first word of the clips of what stays in the hands; empty: nothing does
    bool usable = false;  // the use key would do something
    bool places = false;  // what is in the hands shows in the world where it goes: no crosshair
    int ammo = -1, magazine = 0;  // of what is in the hands; -1: nothing that is counted
    std::string gun;      // the weapon of its own that is in the hands, one of guns(); empty: none
    int loaded = 0;       // its bullets: whoever shoots them says here how many are left before each step
    bool armed = true;    // the files of guns() are there
    std::optional<Vec3> moved;  // the player has the feet there now; whoever reads it empties it
    std::vector<Ground> grounds;
    std::vector<SmokeCloud> clouds;
    std::vector<Thrown> thrown;
    std::vector<Placed> placed;
    std::vector<int> hits;  // who it hit, as in AbilityFoe; whoever reads them empties the list
    std::vector<AbilityEvent> events;  // whoever reads them empties the list
    std::vector<AbilityShot> shots;    // the same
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
        return before == kUltimate && kit.ultimate.active && kit.gun.empty() && !kit.takesHands() && !kit.blocksWeapons();
    }
};

std::unique_ptr<AbilityKit> kitOf(const std::string& agent);  // by the name of its file; null: none yet

// A piece of a curve of the game: two points with their slopes.
float curvePiece(float t, float t0, float v0, float s0, float t1, float v1, float s1);
