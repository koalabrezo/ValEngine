// The arena: the player is in the middle of a yard and the bots show up all around, at any distance, and come to the center moving as
// people do in a duel: sideways, jumping, crouching. No rounds and no clock: whoever dies appears somewhere else.
#pragma once
#include "game/bots/bots.h"
#include <random>
#include <vector>

struct Arena : BotPilot {
    static constexpr float kCenter = 500;  // radius of the circle they try to get to
    static constexpr float kNearest = 900;  // no one appears closer than this

    // What the player chose, before each step.
    float farthest = 2700;
    bool comes = true;  // to the center; if not, they stay around where they appeared
    bool tricks = true;  // they jump and crouch

    int reached = 0, streak = 0, best = 0;  // streak: kills since the last time that one of them got to the center, or won

    explicit Arena(const World& world) : world_(&world) {}
    void reset(unsigned seed);
    void playerDied() { streak = 0; }

    void tick(float) override { step_++; }
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t which, const Bot& b) override;
    void died(size_t) override { best = std::max(best, ++streak); }

private:
    struct Runner {
        float side = 0, ahead = 0;  // of the way to the center: across it, and along it
        float lasts = 0, home = 0, checks = 0;  // seconds of this move; distance where it appeared; seconds since it was seen moving
        bool crouches = false, walks = false, jumps = false;
        Vec3 was;
    };
    void decide(Runner& r, float away);
    float chance() { return std::uniform_real_distribution<float>(0, 1)(rng_); }
    const World* world_;
    std::vector<Runner> runners_;
    std::mt19937 rng_{1};
    unsigned step_ = 0;
};
