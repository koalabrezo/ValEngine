// How a bot comes out of a corner of its way: with its aim already where somebody would be, at full speed and wide, close to the wall,
// one slice at a time, or showing only a shoulder or a jump to find out who is there before it comes out. Which one depends on how well
// it plays and on whether it knows that somebody is near; the worst ones just run around it.
#pragma once
#include "game/bots/bots.h"
#include <optional>
#include <random>
#include <span>

class Peek {
public:
    enum Style { Runs, Tight, Wide, Crouch, Pie, Jiggle, Jump };
    static constexpr int kStyles = 7;
    static constexpr float kEyes = 165;
    // Of each 1000 corners, how many one that plays like that (0 Iron, 1 Radiant) takes that way.
    static int shareOf(Style style, float skill, bool knows, bool sniper);

    // Looks at the next corner of a path, once it is close: whether it opens onto something that could not be seen before. knows: somebody
    // is there, for what it heard or saw. Who is farther from the corner sees the other one first: a good one comes out fast when it is
    // the closer of the two, and slices when it is not.
    bool begin(const Bot& b, const World& world, std::span<const Vec3> path, size_t next, const std::optional<Vec3>& knows, std::mt19937& rng,
        const std::optional<Vec3>& watches = {});  // watches: what it comes out for, instead of what is down the other side
    void clear() { stage_ = None, usable_ = false; }
    void forget() { clear(), tried_ = {}; }  // another path

    bool on() const { return stage_ != None; }
    bool hides() const { return stage_ == Out || stage_ == Back; }  // it does not stop for who it sees: it only came to look
    bool usable() const { return usable_; }  // it may go back behind this corner
    bool saw() const { return saw_; }
    Style style() const { return style_; }
    size_t corner() const { return corner_; }  // place in the path
    bool takePassed() { return std::exchange(passed_, false); }  // the corner is behind it: the path goes on from the next point
    float carries() const { return carries_; }  // seconds it goes on, at the speed it came, after it sees somebody
    void leave() { usable_ = false; }
    void settle() { stage_ = None; }  // it stopped to fight where it is
    bool crouches() const { return style_ == Crouch; }

    // Back behind the corner in the middle of a fight, to come out again in another way.
    bool fallBack(const Bot& b, const World& world);  // false: there is no way back, or it does not hide it from who it fights
    Command move(const Bot& b, float dt);  // once per step, while on
    float yaw(const Vec3& feet) const;  // where the aim waits
    float pitch(const Vec3& feet) const;
    Vec3 hidden() const { return hidden_; }
private:
    enum Stage { None, Comes, Out, Back, Waits, Swings };
    void go(Stage stage) { stage_ = stage, since_ = 0; }
    float along(const Vec3& p) const { return (p.x - edge_.x) * way_.x + (p.y - edge_.y) * way_.y; }  // cm past where it comes into sight
    void comeOut();
    float between(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }
    Stage stage_ = None;
    Style style_ = Runs;
    bool usable_ = false, passed_ = false, saw_ = false, jumped_ = false, retreats_ = false;
    size_t corner_ = 0;
    Vec3 tried_{1e9f, 0, 0};  // the last corner it looked at
    Vec3 way_;  // to the corner
    Vec3 edge_, hidden_, turn_, wide_;  // where the other side comes into sight, a step before, the corner, and the corner away from the wall
    Vec3 watched_, was_;  // was_: where it was in the last step
    float since_ = 0, total_ = 0, rests_ = 0, carries_ = 0, skill_ = 0;
    int tries_ = 0;
    std::minstd_rand rng_{1};
};
