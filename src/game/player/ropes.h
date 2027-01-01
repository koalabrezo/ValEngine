// The ropes of the maps: the ones that go up (ascenders) and the ones between two places (ziplines).
#pragma once
#include "game/player/movement.h"
#include <vector>

struct Rope {
    std::vector<Vec3> path;  // from one end to the other, upwards in the ones that go up
    bool upright = true;
    float length() const;
    Vec3 at(float along) const;
    Vec3 way(float along) const;  // size 1
    float nearest(const Vec3& p) const;
};

// Through the middle of the corners of its drawing, already in the world. No path: it is not long enough to be one.
Rope ropeThrough(const std::vector<Vec3>& corners);

// Who holds a rope. A copy of it can go ahead on its own, as the camera does.
class RopeRide {
public:
    bool holds() const { return on_ >= 0; }
    void letGo() { on_ = -1; }  // at once, wherever it is
    void drop() { drops_ = true; }  // in the next step, to a place where the body fits
    // The rope within reach, or -1.
    static int atHand(const std::vector<Rope>& ropes, const Player& j, const World& world);
    void grab(const std::vector<Rope>& ropes, int which, const Player& j, const World& world);
    // One step in the place of stepMovement. False: nobody holds a rope, or just let it go, and the movement is the usual one.
    bool step(const std::vector<Rope>& ropes, Player& j, const Command& c, float pitch, const MovementSettings& a, const World& world, float dt = kStep);

private:
    Vec3 place(const Rope& r, float along, const Player& j, const World& world);
    bool leave(const Rope& r, Player& j, const MovementSettings& a, const World& world);
    int on_ = -1;
    bool drops_ = false;
    float along_ = 0, most_ = 0, side_ = 0;  // side_: around a rope that goes up, in radians
    Vec3 left_;  // where the last step left the player: anywhere else, something took them away
};
