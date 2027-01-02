// The picture the game itself has of a map seen from above, read from <map>.minimap (format in tools/extractor/Maps/MapPicture.cs).
#pragma once
#include "engine/assets/map_file.h"
#include "engine/core/bytes.h"
#include "engine/physics/collision.h"

struct MapPicture {
    static constexpr const char* kVersion = "TRP1";
    float xMultiplier = 0, yMultiplier = 0, xScalar = 0, yScalar = 0;  // as the game writes them
    TextureCpu texture{};
    // from 0 to 1, of a point of the map: the columns go with y and the lines with x
    float u(const Vec3& p) const { return p.y * xMultiplier + xScalar; }
    float v(const Vec3& p) const { return p.x * yMultiplier + yScalar; }
};
MapPicture readMapPicture(Bytes file);  // throws when it is of another version, cut short or cannot be drawn
