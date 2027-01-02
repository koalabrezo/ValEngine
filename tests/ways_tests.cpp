#include "game/maps/ways.h"
#include <cmath>
#include <cstdio>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-58s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

int main() {
    // a floor, a long wall in the middle with one end open, a closed room and a ledge that one can only fall from
    World m;
    m.add({{-2000, -2000, -50}, {2000, 2000, 0}});
    m.add({{-25, -2000, 0}, {25, 1000, 400}});
    m.add({{1000, -2000, 0}, {1050, -1000, 400}});
    m.add({{1000, -1050, 0}, {2000, -1000, 400}});
    m.add({{-2000, 1500, 0}, {-1500, 2000, 250}});
    m.prepare();
    Ways w;
    w.find(m, {{-500, 0, 1}, {-1750, 1750, 251}});
    verifies("walks the whole floor", float(w.size()), 2000, 3300);
    const Vec3 a{-500, 0, 1}, b{500, 0, 1}, up{0, 0, 165};
    const auto path = w.walk(m, a, b);
    float length = 0, top = 0;
    for (size_t i = 0; i < path.size(); i++) {
        if (i) length += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
        top = std::max(top, path[i].y);
    }
    verifies("goes around the end of the wall", top, 1030, 1250);
    verifies("   and not much farther than needed", length, 2200, 2700);
    verifies("no way that short", float(w.route(w.nearest(a), w.nearest(b), 1500).size()), 0, 0);
    verifies("no way into a closed room", float(w.walk(m, a, {1500, -1500, 1}).size()), 0, 0);
    verifies("falls from the ledge", float(!w.walk(m, {-1750, 1750, 251}, a).empty()), 1, 1);
    verifies("   and does not climb it", float(w.walk(m, a, {-1750, 1750, 251}).empty()), 1, 1);
    verifies("in sight, the sound comes straight", w.detour(m, a + up, a + up + Vec3{0, 800, 0}), 0, 0);
    verifies("behind the wall it goes around it", w.detour(m, a + up, b + up), 1100, 1450);
    verifies("   and from beside its end, only a little", w.detour(m, {-300, 1000, 166}, {300, 900, 166}), 1, 150);
    verifies("from a closed room it is as far as it gets", w.detour(m, a + up, {1500, -1500, 166}), 6000, 6000);
    Ways local;
    local.find(m, {{-500, 0, 1}}, 600);
    verifies("local graph has fewer points", float(local.size() < w.size() && !local.empty()), 1, 1);
    verifies("local graph contains its seed", float(local.nearest(a) >= 0), 1, 1);
    verifies("local graph excludes distant floor", float(local.nearest({-1800, 0, 1}) < 0), 1, 1);
    std::atomic_bool cancel{true};
    Ways cancelled;
    cancelled.find(m, {a}, 0, &cancel);
    verifies("cancelled graph does not block game exit", float(cancelled.empty()), 1, 1);
    std::printf("%d failed\n", failures);
    return failures;
}
