// The spike, already planted: how long until it explodes, who is defusing it and how far its explosion got. The times and distances are
// those of the game (PlantedBomb and its effects); kReach comes from the ring it draws on the ground. Only rules: any mode can have one,
// see Drill::spike.
#pragma once
#include "engine/physics/collision.h"
#include <string>

// As it is marked on a map.
struct SpikeSpot {
    Vec3 pos;  // on the ground
    float yaw = 0;
    float seconds = 45;  // until it explodes, when the round starts
};

// A place of a map where the game lets it be planted.
struct BombSite {
    std::string map, name;
    Vec3 from, to;
    // ground: where the feet of whoever plants are. What has to be inside is the middle of the spike.
    bool holds(const Vec3& ground) const {
        const float z = ground.z + 44;
        return ground.x >= from.x && ground.x <= to.x && ground.y >= from.y && ground.y <= to.y && z >= from.z && z <= to.z;
    }
};

class Spike {
public:
    static constexpr float kFuse = 45, kDefuse = 7, kHalf = kDefuse / 2, kReach = 172.5f;
    static constexpr float kLongBeep = 1;  // in the last second one long beep takes the place of the others
    static constexpr int kPlayer = -1, kNobody = -2;  // the others are places in Bots::list
    static constexpr int kPaces = 4;
    enum State { Planted, Defused, Exploded };

    Spike(const SpikeSpot& spot, bool ours);
    bool ours() const { return ours_; }  // planted by the side of the player, so it is the bots who defuse it
    const Vec3& pos() const { return pos_; }
    float yaw() const { return yaw_; }

    void hold(int who);  // on every step of whoever is defusing it; only the first one counts
    void step(float dt);

    bool quick = false;  // the first touch defuses it

    void follow(State state, float left, float progress, int holder, float dt);  // one that is played somewhere else, in the place of step

    State state() const { return state_; }
    float left() const { return left_; }  // seconds until it explodes
    float elapsed() const { return kFuse - left_; }  // since it was planted, had it been planted in this round
    float since() const { return since_; }  // seconds since it was defused or exploded
    int holder() const { return holder_; }
    float progress() const { return progress_; }  // seconds of the defuse, up to kDefuse
    bool half() const { return progress_ >= kHalf; }  // from here on, stopping keeps the first half
    bool reaches(const Vec3& feet) const;
    int beeps() const { return beeps_; }  // so far
    int pace() const;  // place in kEvery: how close the beeps are
    static constexpr float kEvery[kPaces] = {1, .5f, .25f, .15f};
    float blast() const;  // radius within which nobody is alive; 0 when there is none
private:
    Vec3 pos_;
    float yaw_, left_;
    bool ours_;
    State state_ = Planted;
    float since_ = 0, progress_ = 0, nextBeep_ = 0;
    int holder_ = kNobody, asked_ = kNobody, beeps_ = 0;
};
