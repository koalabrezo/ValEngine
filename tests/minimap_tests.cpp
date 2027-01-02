// The regions of the maps and the picture of the floor that the minimap shows.
#include "game/maps/callouts.h"
#include "game/maps/floor_picture.h"
#include <cstdio>
#include <string>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL %s\n", what), failures++;
}

int main() {
    for (const char* map : {"Ascent", "Bonsai", "Canyon", "Duality", "Foxtrot", "Infinity", "Jam", "Juliett", "Pitt", "Plummet", "Port", "Rook", "Triad"}) {
        Vec3 a, b;
        check(siteMiddle(map, 'A', a) && siteMiddle(map, 'B', b), map);
        check(calloutAt(map, a) == std::string("A Site") && calloutAt(map, b) == std::string("B Site"), map);
    }
    Vec3 none;
    check(!siteMiddle("Range", 'A', none) && !calloutAt("Range", {}), "a map that is not known has no regions");

    check(pictureOf(Ways{}).w == 0, "no floor, no picture");
    // a floor of 20 by 10 meters
    World world;
    world.add({{0, 0, -50}, {2000, 1000, 0}});
    world.prepare();
    Ways ways;
    ways.find(world, {{1000, 500, 0}});
    const FloorPicture p = pictureOf(ways);
    check(p.w > 30 && p.h > p.w, "longer along x, which goes up");
    const auto at = [&](const Vec3& q) {
        const int x = int(p.u(q) * float(p.w)), y = int(p.v(q) * float(p.h));
        return x < 0 || y < 0 || x >= p.w || y >= p.h ? 0 : int(p.rgba[size_t(y * p.w + x) * 4 + 3]);
    };
    check(at({1000, 500, 0}) > 100 && at({200, 200, 0}) > 100 && at({1800, 800, 0}) > 100, "the floor is drawn");
    check(at({1000, -150, 0}) == 0 && at({2200, 500, 0}) == 0, "out of it there is nothing");
    check(p.v({2000, 0, 0}) < p.v({0, 0, 0}) && p.u({0, 1000, 0}) > p.u({0, 0, 0}), "x goes up and y to the right");
    std::printf("%d failure(s)\n", failures);
    return failures;
}
