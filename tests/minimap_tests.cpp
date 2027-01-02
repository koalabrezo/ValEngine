// The regions of the maps and the picture of the floor that the minimap shows.
#include "game/maps/callouts.h"
#include "engine/core/data_versions.h"
#include "game/maps/floor_picture.h"
#include "game/maps/map_picture.h"
#include <cmath>
#include <cstdio>
#include <string>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL %s\n", what), failures++;
}

// A file as the extractor writes it, with a picture of 8 x 4 pixels.
static Bytes pictureFile(float xMultiplier = .001f, int format = 87, int bytes = 8 * 4 * 4) {
    Bytes b;
    const auto put = [&](auto v) { b.insert(b.end(), reinterpret_cast<const char*>(&v), reinterpret_cast<const char*>(&v) + sizeof v); };
    for (const char c : {'T', 'R', 'P', '1'}) put(c);
    for (const float n : {xMultiplier, -.002f, .25f, .75f}) put(n);
    for (const int n : {1, format, 1, 8, 4, 1, bytes}) put(n);
    b.resize(b.size() + size_t(bytes), 'x');
    put(0);  // no materials
    return b;
}

static bool opens(Bytes b) {
    try {
        readMapPicture(std::move(b));
        return true;
    } catch (const std::exception&) {
        return false;
    }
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

    // the picture of the game
    const MapPicture g = readMapPicture(pictureFile());
    check(g.texture.w == 8 && g.texture.h == 4 && !g.texture.srgb, "the picture of the game is read");
    check(std::abs(g.u({0, 500, 0}) - .75f) < 1e-5f && std::abs(g.v({100, 0, 0}) - .55f) < 1e-5f, "y gives the column and x the line");
    for (size_t n = 0; n < pictureFile().size(); n++) {
        Bytes cut = pictureFile();
        cut.resize(n);
        check(!opens(std::move(cut)), "a file cut short is refused");
    }
    Bytes other = pictureFile();
    other[3] = '0';
    check(!opens(std::move(other)), "nor is one of another version");
    check(!opens(pictureFile(0)) && !opens(pictureFile(NAN)) && !opens(pictureFile(.001f, 87, 64)) && !opens(pictureFile(.001f, 61)), "nor what cannot be placed or drawn");
    check(DataVersions::current().of("Ascent.minimap") == 1, "it has a number of its own");
    std::printf("%d failure(s)\n", failures);
    return failures;
}
