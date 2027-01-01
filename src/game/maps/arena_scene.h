// The yard of the arena, made with pieces of Ascent: everything of the map in the place of the yard gives way to a square with a wall around
// it and things to hide behind. The buildings that were around it stay.
#pragma once
#include "game/maps/level.h"

inline constexpr float kYard = 3000;  // half a side

void arenaGround(Level& level);  // what there is before the map is read, or without it
void arenaScene(Level& level);  // after it was read
