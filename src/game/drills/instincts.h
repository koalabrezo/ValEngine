// What makes the bots of the drills aim and fight as people do: the aim waits at the height of a head, where the player would show up;
// what the team learns of the player (Awareness) moves it to where they would come from; and between bursts one sidesteps, or crouches
// while it sprays. Reaction is what it does with its feet about the same news, instead of going on as if nothing had happened.
#pragma once
#include "game/drills/awareness.h"
#include "game/drills/peek.h"
#include "game/drills/walker.h"
#include <functional>
#include <optional>
#include <queue>
#include <random>
#include <unordered_map>
#include <utility>
#include <vector>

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
    void watch(Bot& b, const Awareness& mind, const Vec3& eyes, float yaw, float pitch, bool looks, bool goes = false);  // goes: on its way to the player
    bool warned() const { return aim_.has_value(); }
    int place() const { return aim_ || search_ ? place_ : -1; }  // of the ways: where it takes the player to be
    std::optional<Awareness::Kind> noticed() { return std::exchange(noticed_, std::nullopt); }  // once, when it takes notice
    // The steps while it fights; one that is crouched, behind something low, stays there.
    Command fight(const Bot& b, const World& world, bool crouched, float dt);
    // To the side where part of it is out of a corner, until it sees what is past it. Empty: nothing to clear, or no room.
    std::optional<Command> clears(const Bot& b, const World& world) const;
    void duck(float seconds) { ducksFor_ = seconds; }  // comes out crouching: once, when the fight begins
    void calm() { began_ = false; ducksFor_ = 0; }  // the fight is over
private:
    bool open(const Bot& b, const World& world, const Vec3& right, float side) const;  // room to step to that side
    void seekFrom(const Vec3& eyes, float yaw);
    bool seek(const Awareness& mind);
    // Of who walks: where it will see the player in a moment, past the corner it is coming out of; or, on its way to them, along that way.
    std::optional<Vec3> ahead(const Awareness& mind, const Vec3& eyes, const Vec3& vel, bool goes) const;
    struct Search {
        int place = -1, tried = 0;
        Vec3 eyes;
        float yaw = 0, first = 1e9f, least = 1e9f;
        std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> next;
        std::unordered_map<int, float> walked;
        std::optional<Vec3> best;
    };
    std::optional<Search> search_;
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

// Under fire from where it cannot see who shoots: a hit, or a second bullet that goes past close by, and after a moment it has to move.
class UnderFire {
public:
    void hit(std::mt19937& rng);
    void bullet(const World& world, const Vec3& feet, const Vec3& from, const Vec3& dir, std::mt19937& rng);
    bool moves(const Bot& b, bool may, float dt);  // once per step; true when it is time to go. may: it can leave now
private:
    float soon_ = 0, wants_ = 0, since_ = 1e9f;  // seconds until it goes; still wanting to; since the last one that went past
    int past_ = 0;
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
    // Out of the line of who shoots from there, to where they do not see it. false: nowhere to go.
    bool flee(const Bot& b, const Awareness& mind, const Vec3& from, std::mt19937& rng);
    bool flees() const { return hides_ && does_ == Goes; }
    bool pushes() const { return does_ == Goes && !hides_; }
    Command move(const Bot& b, float dt);
    float faces(const Vec3& pos) const { return peek_.on() ? peek_.yaw(pos) : run_.faces(pos); }  // ahead
    bool hides() const { return does_ == Goes && peek_.hides(); }  // only came to look: it does not stop to fight
    std::optional<float> posted() const { return does_ == Holds && away_ && hides_ ? std::optional(posted_) : std::nullopt; }
private:
    void hold(float seconds) { does_ = Holds, left_ = seconds; }
    bool hides_ = false;  // left because of the shots, and not to go for the player
    float posted_ = 0;  // where it looks from there: to who shot
    Does does_ = Nothing;
    SpikeRun run_;
    Peek peek_;
    bool away_ = false, sawIt_ = false, backs_ = false;
    float left_ = 0, lost_ = 0;  // seconds until it goes on, and since it lost sight of the player
};
