#include "game/maps/callouts.h"
#include <string_view>

namespace {
    struct Region {
        const char* map;
        float x, y;
        const char* name;
    };
    constexpr Region kRegions[]{
#include "game/maps/callouts.inc"
    };
}

const char* calloutAt(const std::string& map, const Vec3& at) {
    const Region* best = nullptr;
    float least = 1e18f;
    for (const Region& r : kRegions) {
        if (map != r.map) continue;
        const float x = r.x - at.x, y = r.y - at.y;
        if (const float far = x * x + y * y; far < least) least = far, best = &r;
    }
    return best ? best->name : nullptr;
}

bool siteMiddle(const std::string& map, char site, Vec3& middle) {
    for (const Region& r : kRegions)
        if (map == r.map && std::string_view(r.name) == std::string{site} + " Site") {
            middle = {r.x, r.y, 0};
            return true;
        }
    return false;
}
