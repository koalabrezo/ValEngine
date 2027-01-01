// The teleporters of Bind and the doors of the rooms where they arrive.
#include "game/maps/map_parts.h"
#include "game/maps/teleporters.h"
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

int main() {
    const auto all = teleportersOf("Duality");
    check(all.size() == 2 && teleportersOf("Ascent").empty(), "only Bind has them");
    Player j;
    j.vel = {0, -540, 0};
    j.pos = {9046, -7200, 300};
    check(!teleport(all, j), "in front of the gate nothing happens");
    j.pos = {9046, -7290, 300};
    check(teleport(all, j) && j.pos.y > 5000 && j.vel.y == -540, "B Long leads to A and keeps the speed");
    check(!teleport(all, j), "the room does not lead back");
    j.pos = {9452, 510, 200};
    check(teleport(all, j) && j.pos.y < 0 && j.pos.z > 490, "A Short leads to B");

    MapCpu map;
    PartCpu door;
    door.sensor = true;
    door.opens = {200, 0, 0};
    door.openTime = door.closeTime = .5f;
    door.box = {{-100, -5, 0}, {100, 5, 300}};
    door.inside = {{-200, 0, -50}, {200, 400, 300}};
    door.around = {{-200, -200, -50}, {200, 400, 300}};
    map.parts = {door};
    for (const float x : {-100.f, 100.f}) map.collision.add({x, 0, 0}, {-x, 0, 0}, {-x, 0, 300}, 0, 0, 0);
    map.collision.prepare();
    MapParts parts;
    parts.init(map);
    const auto stay = [&](const Vec3& feet) {
        for (int k = 0; k < 128; k++) parts.step(1 / 128.f, feet, 35, 196);
    };
    const auto blocks = [&] { return map.collision.raycast({0, 50, 60}, {0, -50, 60}).found; };
    check(blocks() && parts.slide(0).x == 0, "the door starts closed");
    stay({0, -100, 0});
    check(blocks(), "it does not open from outside");
    stay({0, 300, 0});
    check(!blocks() && parts.slide(0).x == 200, "it opens from inside");
    stay({0, -100, 0});
    check(!blocks(), "it waits for who goes out");
    stay({0, -600, 0});
    check(blocks(), "it closes behind");
    parts.damage(0, 1000);
    check(blocks(), "bullets do not break it");
    std::printf("%d failures\n", failures);
    return failures != 0;
}
