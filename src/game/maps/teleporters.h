// The teleporters of Bind: one way, from a gate to the room of the other site.
#pragma once
#include "game/player/movement.h"
#include <string>
#include <vector>

struct Teleporter {
    Box gate;  // who has the feet in here leaves
    Vec3 arrives;
};

std::vector<Teleporter> teleportersOf(const std::string& map);

// True: the player is now in the other room. Keeps the speed and the side they were on, as both ends face the same way.
bool teleport(const std::vector<Teleporter>& all, Player& j);
