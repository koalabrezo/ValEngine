// What players call each region of a map.
#pragma once
#include "engine/physics/collision.h"
#include <string>

// In English, for tr(): of the region whose middle is the nearest; null: a map that is not known.
const char* calloutAt(const std::string& map, const Vec3& at);
bool siteMiddle(const std::string& map, char site, Vec3& middle);  // only x and y
