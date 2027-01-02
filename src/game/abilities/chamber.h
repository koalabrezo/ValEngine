// Chamber: Trademark (C), Headhunter (Q), Rendezvous (E) and Tour De Force (X). His two guns are weapons like the others, in files of
// their own (Weapon.OfAbilities in the extractor); here is only when they are in the hands and with how many bullets. Every number is the game's, unless it says that it is ours.
#pragma once
#include "game/abilities/ability_kit.h"
#include <optional>

class Chamber : public AbilityKit {
public:
    Chamber() { refill(); }
    const char* file() const override { return "Chamber.abilities"; }
    void refill() override;
    void drop() override;
    void push(Command& c, const Player&, const World&, float) const override;
    void step(const AbilityInput& in, const Player& player, const World& world, float dt) override;
    void killed(bool byAbility) override;
    void felled(const Vec3& feet) override;
    bool takesHands() const override { return hands_ != Weapon && !holdsGun(); }
    bool blocksWeapons() const override { return (takesHands() && hands_ != Card && hands_ != AnchorCard) || (hands_ == Sniper && summons_); }
    std::vector<std::string> guns() const override { return {"Headhunter", "Tour De Force"}; }
    Draw draw(bool wasBlocked) const override;
    float slows(const Vec3& feet, const World& world) const override;
    bool struck(const Vec3& from, const Vec3& dir, float until, float damage) override;

private:
    enum Hands { Weapon, Card, Placing, Recalling, AnchorCard, AnchorPlacing, Taking, Leaving, Arriving, Pistol, Sniper };
    struct Trap {
        int id = 0;
        Vec3 pos;
        float age = 0, life = 0, size = 0;
        bool enabled = true, armed = false;
        std::optional<int> target;
        float locks = 0;   // seconds it has been on it
        float warned = 0;  // until it tells its owner about another one
        float yaw = 0, pitch = 0;
    };
    struct Field { int id = 0; Vec3 center; float age = 0; };
    struct Anchor {
        int id = 0;
        Vec3 pos;  // on the floor below it
        float age = 0, life = 0, yaw = 0;
        bool enabled = true;
    };
    struct Reach { float range = 0, over = 0, offWall = 0; };  // how far a card goes, and how much floor may be missing below
    struct Spot { Vec3 at; bool valid = false; };
    bool holdsGun() const { return hands_ == Pistol || hands_ == Sniper; }
    void say(const std::string& name, int id = 0, const Vec3& at = {}) { events.push_back({name, id, at}); }
    Spot aim(const AbilityInput& in, const World& world, bool anchor) const;
    void place(const Vec3& at, const AbilityInput& in);
    void placeAnchor(const Vec3& at, const AbilityInput& in);
    void leaveAnchor(const char* as);
    bool inReach(const Player& player) const;
    bool atHand(const Player& player) const;
    void askAnchor(const Player& player);
    void take(Hands what);
    void keepGun();
    void giveBack();
    void handle(const AbilityInput& in, const World& world);
    void answer(const AbilityInput& in, const Player& player);
    void shootGun(float dt);
    void leaveTrap(const char* as);
    void watch(const AbilityInput& in, const World& world, float dt);
    void fly(const AbilityInput& in, const World& world, float dt);
    void open(int id, const Vec3& from, const World& world);
    void cover(const Field& f, const World& world);
    bool looksAt(const Vec3& at, float around, const AbilityInput& in) const;
    bool canTakeTrap(const AbilityInput& in) const;
    bool canTakeAnchor(const AbilityInput& in) const;
    void show(const AbilityInput& in, const Player& player, const World& world);

    Hands hands_ = Weapon, before_ = Weapon;  // before_: his gun, when an ability that gives the hands back took them from it
    float t_ = 0, dt_ = 0;  // since they took it; of this step
    int charges_ = 1;
    float back_ = 0;  // seconds until the one that was taken back can be used
    std::array<float, kAbilities> asked_{};  // seconds that a key pressed too soon still waits
    float equips_ = 0;  // seconds until the card can be used
    int bullets_ = 0, shells_ = 0;  // of the pistol and of the sniper; the sniper is his until they end
    bool summons_ = false;  // it is coming out for the first time
    float empty_ = 0;  // seconds since the last bullet of what is in the hands
    bool instant_ = false;  // what comes to the hands now
    int anchors_ = 1;
    float anchorBack_ = 0;  // seconds until it can be placed, or teleport
    bool knowsAnchor_ = false;  // its card was already out
    bool near_ = false;  // it could be used: its owner was told
    std::optional<Anchor> anchor_;
    std::vector<Vec3> fell_;  // where the sniper killed, since the last step
    int lastId_ = 0, dart_ = 0;  // dart_: the one of a trap, in the air
    std::optional<Vec3> lands_;  // where the card is going, from when it is placed until it gets there
    std::optional<Trap> trap_;
    std::vector<Field> fields_;
};
