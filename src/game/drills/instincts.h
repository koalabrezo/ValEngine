// What makes the bots of the drills aim and fight as people do: the aim waits at the height of a head, where the player would show up;
// what the team learns of the player (Awareness) moves it to where they would come from; and between bursts one sidesteps, or crouches
// while it sprays. Reaction is what it does with its feet about the same news, instead of going on as if nothing had happened.
#pragma once
#include "game/drills/awareness.h"
#include "game/drills/peek.h"
#include "game/drills/walker.h"
#include <optional>
#include <random>

// How far up or down to look, from there and to that side, to be at the height of the head of who walks there.
float headLevel(const World& world, const Vec3& eyes, float yaw);
// Where a player heard at that place would come into sight: the nearest point beside it that can be seen. Empty when there is none.
std::optional<Vec3> comesOut(const World& world, const Vec3& eyes, const Vec3& heard);

// Where to look from there at who is heard and cannot come into sight: the nearest opening to that side, not the wall between them.
Vec3 towards(const World& world, const Vec3& eyes, const Vec3& heard);

class Instincts {
public:
    static constexpr float kEyes = 165;
    void begin(std::mt19937& rng);
    // Once per step. eyes: from where it will see the player, which is not where it is when it still has to come out.
    // yaw, pitch: where it looks when it knows nothing. It takes a moment to turn, longer for what another one tells it.
    void watch(Bot& b, const Awareness& mind, const Vec3& eyes, float yaw, float pitch, bool looks);
    bool warned() const { return aim_.has_value(); }
    int place() const { return aim_ ? place_ : -1; }  // of the ways: where it takes the player to be
    std::optional<Awareness::Kind> noticed() { return std::exchange(noticed_, std::nullopt); }  // once, when it takes notice
    // The steps while it fights; one that is crouched, behind something low, stays there.
    Command fight(const Bot& b, const World& world, bool crouched, float dt);
    void duck(float seconds) { ducksFor_ = seconds; }  // comes out crouching: once, when the fight begins
    void calm() { began_ = false; ducksFor_ = 0; }  // the fight is over
private:
    std::optional<Vec3> opening(const Awareness& mind, const Vec3& eyes, float yaw) const;
    std::optional<Vec3> aim_;
    std::optional<Awareness::Kind> noticed_;
    int pending_ = 0, knows_ = 0;  // numbers of the news: the one it is about to take notice of, and the last one it did
    int place_ = -1, aimedAt_ = -1;
    Vec3 aimedFrom_;
    float turnsIn_ = 0, slow_ = .3f;  // seconds until it takes notice
    float luck_ = .5f;  // whether it moves while it aims, against how well it plays
    bool keen_ = true;  // also turns its back to what it watches for steps far away
    Vec3 from_;  // where the fight began
    bool began_ = false, ducks_ = false, blocked_ = false;
    float ducksFor_ = 0;  // seconds it stays crouched from when the fight begins
    float side_ = 1, since_ = 0, every_ = .3f;  // of the sidesteps: which way, for how long, and until it turns
    unsigned step_ = 0;
};

// Between one thing and the next: holds where it is, goes for the player, or comes back from it. It goes to where the player should be
// by what the team knows when it leaves, never after where they are.
class Reaction {
public:
    enum Does { Nothing, Holds, Goes, Returns };
    Does does() const { return does_; }
    bool away() const { return away_; }  // out of its place
    void clear() { *this = {}; }
    // Once per step, after Instincts::watch. leaves: may go; home: where it comes back to, or nowhere.
    void step(const Bot& b, const Awareness& mind, Instincts& instincts, bool leaves, const std::optional<Vec3>& home, float dt, std::mt19937& rng);
    Command move(const Bot& b, float dt);
    float faces(const Vec3& pos) const { return peek_.on() ? peek_.yaw(pos) : run_.faces(pos); }  // ahead
    bool hides() const { return does_ == Goes && peek_.hides(); }  // only came to look: it does not stop to fight
private:
    void hold(float seconds) { does_ = Holds, left_ = seconds; }
    Does does_ = Nothing;
    SpikeRun run_;
    Peek peek_;
    bool away_ = false, sawIt_ = false, backs_ = false;
    float left_ = 0, lost_ = 0;  // seconds until it goes on, and since it lost sight of the player
};
