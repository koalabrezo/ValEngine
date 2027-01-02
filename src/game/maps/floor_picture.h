// The floor of a map seen from above, drawn from where one can walk: the picture of the minimap.
#pragma once
#include "game/maps/ways.h"
#include <cstdint>
#include <vector>

struct FloorPicture {
    static constexpr float kPixel = 25;  // cm
    int w = 0, h = 0;
    float x = 0, y = 0;  // of the corner, in the map: the columns go with y and the lines against x, as the north of the game is up
    std::vector<uint8_t> rgba;
    // from 0 to 1, of a point of the map
    float u(const Vec3& p) const { return (p.y - y) / (kPixel * float(w)); }
    float v(const Vec3& p) const { return (x - p.x) / (kPixel * float(h)); }
};
FloorPicture pictureOf(const Ways& ways);  // no picture, w = 0, of a map with no floor
