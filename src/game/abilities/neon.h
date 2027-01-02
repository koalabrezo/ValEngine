// Neon: Fast Lane (C), Relay Bolt (Q), High Gear (E), Overdrive (X) and the fuel that the sprint and the ultimate spend. The numbers
// are the game's (files under /Game/Characters/Sprinter/); what the game does not say is written down where it is chosen.
#pragma once
#include "game/abilities/ability_kit.h"
#include "game/abilities/concussion.h"

class Neon : public AbilityKit {
public:
    static constexpr int kBeamMagazine = 40;
    static constexpr float kSlideLasts = .6f;
    Neon() { refill(); }
    const char* file() const override { return "Neon.abilities"; }
    void refill() override;
    void drop() override;
    void push(Command& c, const Player& player, const World& world, float dt) const override;
    void step(const AbilityInput& in, const Player& player, const World& world, float dt) override;
    void killed(bool byAbility) override;
    bool takesHands() const override { return hands_ != Weapon; }
    bool blocksWeapons() const override { return hands_ == Lane || hands_ == Bolt || hands_ == Slide; }
    WeaponDraw draw(bool) const override { return draw_; }
    Damage shotDamage() const override;
    float shotRange() const override;
    const char* shotCause() const override { return "Neon:X"; }
    const char* shotImpact() const override { return "beam.impact"; }  // FXC_Sprinter_X_LightningGun_Impact, without a mark or a sound
    float harm(const Vec3& feet) const override;
    // during the slide, the pose it came from: its clip is added over it
    const char* pose() const override {
        return hands_ == Beam || (hands_ == Slide && back_ == Beam) ? "held" : hands_ == Sprint || hands_ == Slide ? "sprint" : "";
    }
    bool armsLocomotion() const override { return true; }
    bool sprinting() const { return sprint_; }
    bool sliding() const { return slide_ < kSlideLasts; }
    float concussed() const { return concussion_.left(); }  // seconds the player's own bolt still holds
    // The points of a side of Fast Lane whose floor marks join: SetupAnchorLocation flips EveryOther on each point and, on every
    // other one, marks the floor from the last such point to it.
    static std::vector<std::pair<int, int>> laneDecals(int points);
    // What the walls of Fast Lane give their material, by the seconds since their timeline began: DissolveEnd of DeactivateTimeline
    // (CurveFloat_0 at 1 / DissolveTime) and Opacity Layer 4 UVScale Offset V of EndTelegraphTimeline (CurveFloat_2 at
    // 1 / EndTelegraphDuration).
    static float laneDissolve(float since);
    static float laneTell(float since);
    // FXC_Sprinter_4_Tunnel_Blind: the overlay's alpha by the distance from the eyes to the nearer wall (BlindCurve,
    // Curve_Pandemic_E_Smokescreen_BlindByDistance, times CurrentMaxAlpha, which is 1 once the walls are up).
    static float laneBlind(float distance);

private:
    enum Hands { Weapon, Sprint, Lane, Bolt, Slide, Beam };
    struct Flying { int id; Vec3 pos, before, vel; float age, travelled; int bounces; };
    struct Sphere { int id; Vec3 center; float age; };
    struct Wall {
        int id;
        float age;
        std::array<std::vector<Vec3>, 2> sides;  // feet of each side
        std::vector<float> along;
        Vec3 way;  // of the line
        size_t decals = 0;  // pairs of points already marked on the floor
    };
    // What is seen flying ahead of the walls (Projectile_Neon_C_Tunnel_Cosmetic): along the line, to where it ends.
    struct Dart { int id; Vec3 from, way, pos, before, normal; float age, reach; bool hits; };
    void say(const std::string& name, int id = 0, const Vec3& at = {}, bool loud = false, const Vec3& way = {}) {
        events.push_back({name, id, at, 1, loud, way});
    }
    void answer(const AbilityInput& in, const World& world);
    void take(Hands what);
    void giveBack();
    void startSprint(bool delayed);
    void stopSprint(WeaponDraw how);
    void summon();
    void unsummon();
    bool canSlide(const AbilityInput& in, const Player& player) const;
    void beginSlide(const AbilityInput& in);
    void throwLane(const AbilityInput& in, const World& world);
    void throwBolt(const AbilityInput& in);
    void flyBolts(const World& world, float dt);
    void placeSphere(const Vec3& hit, const Vec3& normal, const World& world);
    void spheres(const Player& player, float dt);
    void lanes(float dt);
    void blind(const Vec3& eye, const Vec3& feet);
    void flyDarts(float dt);
    void beam(const AbilityInput& in, float dt);
    void burn(float dt);
    void fill();
    void show();

    Hands hands_ = Weapon, back_ = Weapon;  // back: what the hands go back to after Fast Lane, Relay Bolt or the slide
    float t_ = 0;  // since they took it
    bool returned_ = false;  // to it, in this step
    WeaponDraw draw_ = WeaponDraw::Quick;  // of the weapon, the next time it comes back
    float fuel_ = 1;
    bool sprint_ = false;
    float sprinted_ = 9999;  // since the sprint began
    float slide_ = 9999;  // since the slide began
    float buffered_ = 0;  // seconds a slide asked in the air still waits for the ground
    Vec3 slideWay_;
    int lanes_ = 1, bolts_ = 1, slides_ = 1;
    bool summoned_ = false;  // the ultimate
    float ready_ = 0;  // seconds until its gun fires
    float wait_ = 0, cool_ = 9999, overheat_ = 0;  // until the next shot, since the last one, and the stop when it emptied
    float beamAmmo_ = kBeamMagazine;
    bool firing_ = false;
    Concussion concussion_;  // the player's own, by Relay Bolt
    float feetZ_ = 0;
    int lastId_ = 0;
    bool lastFire_ = false, lastBurst_ = false;
    std::vector<Flying> flying_;
    std::vector<Sphere> spheres_;
    std::vector<Wall> walls_;
    std::vector<Dart> darts_;
    std::array<float, kAbilities> asked_{};  // seconds that a key pressed too soon still waits
};
