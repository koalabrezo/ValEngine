// How people take an angle. Away from the corner, because whoever is farther from it sees the other one first; and sideways, with the aim
// already on what is about to show up, instead of running into it face first.
#pragma once
#include "engine/physics/collision.h"
#include "game/drills/drill_plan.h"
#include <optional>
#include <vector>

// A turn of a path that hides what comes after it.
struct Corner {
    size_t at = 0;  // the point of the path
    float yaw = 0;  // to where the path goes on from there
};
std::vector<Corner> cornersOf(const World& world, const Vec3& from, const std::vector<Vec3>& path);
// Where to look on the way to that point of the path; empty: ahead. Never so far from where it walks that it would walk backwards.
std::optional<float> cornerYaw(const std::vector<Corner>& corners, const std::vector<Vec3>& path, size_t next, const Vec3& pos);

// The same path with its blind corners taken wide, as far as there is floor.
std::vector<Vec3> swingWide(const World& world, const Vec3& from, std::vector<Vec3> path);

// The same spot, coming out with a step to the side and not too close to what hides it. It stays as it was marked where there is no room.
DrillSpot peekWide(const World& world, const DrillSpot& spot);
