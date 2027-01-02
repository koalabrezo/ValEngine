// The places of the fuel gauge and its text, as Widget_AbilitySlot_Sprinter_E_Fuel lays them out (see fuel_gauge.h).
#include "app/game_hud/fuel_gauge.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace {
    int failures = 0;

    void same(float got, float want, const char* what) {
        if (std::fabs(got - want) > 1e-3f) {
            std::printf("%s: %.4f, not %.4f\n", what, got, want);
            failures++;
        }
    }

    void box(const fuelGauge::Box& b, float x, float y, float w, float h, const char* what) {
        same(b.x, x, what);
        same(b.y, y, what);
        same(b.w, w, what);
        same(b.h, h, what);
    }

    void text(float fuel, const std::string& want) {
        if (fuelGauge::percent(fuel) != want) {
            std::printf("fuel %.6f shows \"%s\", not \"%s\"\n", fuel, fuelGauge::percent(fuel).c_str(), want.c_str());
            failures++;
        }
    }
}

int main() {
    // a 16:9 screen is 1920 units wide; the gauge is 430 x 20 with its bottom 114.489 over the bottom of the screen
    const fuelGauge::Layout l = fuelGauge::layout(1920);
    const float x = 960 - 215, y = 1080 - 114.489f - 20;
    box(l.whole, x, y, 430, 20, "whole");
    box(l.glow, x + 2, y + 2, 426, 16, "glow");
    box(l.bar, x + 8, y + 7, 414, 6, "bar");
    // four marks 1 wide, in the middle of four cells of 83 that start 49 in
    for (int k = 0; k < 4; k++) box(l.marks[size_t(k)], x + 90 + 83 * float(k), y + 2, 1, 16, "mark");
    box(l.edges[0], x, y, 430, 2, "top");
    box(l.edges[1], x, y + 18, 430, 2, "bottom");
    box(l.edges[2], x, y, 2, 20, "left");
    box(l.edges[3], x + 428, y, 2, 20, "right");
    box(l.corners[0], x, y, 2, 2, "top left");
    box(l.corners[2], x + 428, y + 18, 2, 2, "bottom right");
    same(l.textRight, 960 + 32.5f, "text right");
    same(l.textTop, y + 27, "text top");
    // centered on any width: a 21:9 screen
    same(fuelGauge::layout(2520).whole.x, 1260 - 215, "wide screen");

    // FCeil(fuel * 100), at least two digits, and never out of 0 to 100
    text(1, "100");
    text(.75f, "75");
    text(.5f, "50");
    text(.015625f, "02");
    text(.0078125f, "01");
    text(0, "00");
    text(-1, "00");
    text(2, "100");

    if (failures == 0) std::printf("fuel gauge: all good\n");
    return failures == 0 ? 0 : 1;
}
