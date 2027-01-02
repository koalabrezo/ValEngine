// A match with many people in it, as the server plays it: who sends what keys, and what comes out of that. People take the places of the
// bots, and the bots keep the ones nobody has. Only rules: no network, video or window.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include "game/modes/retake_match.h"
#include "game/weapons/recoil.h"
#include <algorithm>
#include <deque>
#include <random>
#include <string>

// What one person did in one step. Nothing in it is a fact: where they are and who they hit is found here.
struct RoomInput {
    uint32_t number = 0;  // one more for each step
    uint32_t sawTick = 0;  // the step of the others that was on the screen
    uint8_t life = 0;  // the one these keys are of: what comes late is not of the next one
    float forward = 0, side = 0, yaw = 0, pitch = 0;
    bool jump = false, crouch = false, walk = false, fire = false, aim = false, reload = false, knife = false, use = false;  // use: defuses
    int buys = -1;  // a BotGun for the next life, or for this one before the first shot
};

struct RoomSettings {
    int places = 10;
    bool bots = true;  // in the places nobody has
    int rank = 3, goal = Deathmatch::kGoal;
    bool headshots = false;  // only a shot in the head hurts
    bool snipers = false, pistols = false;  // no other weapon
    bool retake = false;  // two sides and a spike, on a map that has retakes; without it, a deathmatch
    bool again = true;  // another match after each one; without it, whoever has the room says what comes next
    float mostRewind = .2f;  // seconds the others go back for who sees them late
};

// What is played, by its name in the settings of a server and in its votes.
inline constexpr const char* kRoomModes[]{"deathmatch", "headshots", "snipers", "pistols", "retake"};
inline const char* modeOf(const RoomSettings& s) { return s.retake ? "retake" : s.headshots ? "headshots" : s.snipers ? "snipers" : s.pistols ? "pistols" : "deathmatch"; }
inline bool setMode(RoomSettings& s, const std::string& mode) {
    if (std::none_of(std::begin(kRoomModes), std::end(kRoomModes), [&](const char* m) { return mode == m; })) return false;
    s.retake = mode == "retake", s.headshots = mode == "headshots", s.snipers = mode == "snipers", s.pistols = mode == "pistols";
    return true;
}

class Room : public BotPilot {
public:
    static constexpr int kMostPlaces = Deathmatch::kBots;
    Room(std::vector<FreeStart> starts, const World& world, std::shared_ptr<const Ways> ways, const RoomSettings& settings, unsigned seed,
        const std::vector<DrillPlan>* retakes = nullptr);
    Room(const Room&) = delete;
    Room& operator=(const Room&) = delete;
    Bots bots;  // the places; who reads its shots, steps and kills empties them
    const Deathmatch& match() const { return *match_; }
    const RetakeMatch* retake() const { return retake_; }  // null in a deathmatch
    const RoomSettings& settings() const { return settings_; }
    int places() const { return settings_.places; }
    std::vector<FallZone> falls;  // whoever gets into one is dead

    bool over() const { return match_->over(); }
    std::vector<Deathmatch::Call> takeCalls() { return std::exchange(match_->calls, {}); }
    void sit(int place);  // in that one: another room, after the match of the one before
    int join();  // the place, or -1 with no room
    void leave(int place);
    void take(int place, const RoomInput& input);
    void step();
    uint32_t tick() const { return tick_; }

    struct Person {
        bool here = false;
        uint8_t life = 0;
        uint32_t done = 0;  // the last input that was played
        int bullets = 0, reserve = 0;
        float reloads = 0;  // seconds left
        BotGun gun = BotGun::Vandal;
    };
    const Person& person(int place) const { return seats_[size_t(place)].who; }
    int people() const;
    bool allows(BotGun gun) const { return (!settings_.snipers || isSniper(gun)) && (!settings_.pistols || isPistol(gun)); }
    static bool clean(RoomInput& input);  // false: numbers no keys or mouse can make

    static float paceOf(const RoomInput& i, const WeaponStats& w);  // how fast one walks with it
    static unsigned swayOf(uint8_t life, BotGun gun) { return 7919u * life + unsigned(gun) + 1; }  // both sides know which way the recoil goes; only the server, where each bullet does
    bool person(size_t which) const override { return which < seats_.size() && seats_[which].who.here; }
    bool friends(size_t a, size_t b) const override { return match_->friends(a, b); }
    void tick(float dt) override { match_->tick(dt); }
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override { match_->died(which); }
    void slain(size_t which, int by) override;
private:
    struct Seat {
        Person who;
        std::deque<RoomInput> waiting;
        RoomInput now;
        uint32_t newest = 0;  // number of the last one that came
        float silent = 0;  // seconds without any
        bool turned = false;  // already looks where it was told to in this life
        bool fired = false;  // a shot in this life
        bool held = false;  // the trigger, in the last step
        bool defuses = false;
        float shootsIn = 0;
        Recoil recoil;
    };
    struct Was { Vec3 pos; float height = 0, eye = 0; bool alive = false; };
    void load(Seat& s, const WeaponStats& w);
    void shoot(size_t which, float dt);
    void hit(size_t which, const Vec3& from, const Vec3& dir, const std::array<Was, kMostPlaces>& others);

    static constexpr size_t kPast = 64;  // steps: half a second
    RoomSettings settings_;
    const World* world_;
    std::unique_ptr<Deathmatch> match_;
    RetakeMatch* retake_ = nullptr;  // the same one
    std::array<Seat, kMostPlaces> seats_;
    std::array<std::array<Was, kMostPlaces>, kPast> past_{};
    BotRules rules_;
    MovementSettings mov_;
    uint32_t tick_ = 0;
    unsigned seed_;
    std::mt19937 secret_{std::random_device{}()};
};
