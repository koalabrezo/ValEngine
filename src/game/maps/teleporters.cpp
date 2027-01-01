#include "game/maps/teleporters.h"
#include <algorithm>

// The file of the map has only the drawing of them. The places are of its frames (KingdomTech_1_TeleporterFrame) and of the machines
// where they arrive (TeleporterReceiver_10_MainA).
std::vector<Teleporter> teleportersOf(const std::string& map) {
    if (map != "Duality") return {};
    return {
        {{{8846, -7600, 250}, {9246, -7275, 700}}, {7642, 5720, 104}},  // B Long to A
        {{{9252, 200, 150}, {9652, 527, 600}}, {8902, -1810, 515}},  // A Short to B
    };
}

bool teleport(const std::vector<Teleporter>& all, Player& j) {
    for (const Teleporter& t : all) {
        const Vec3 &a = t.gate.min, &b = t.gate.max, p = j.pos;
        if (p.x < a.x || p.x > b.x || p.y < a.y || p.y > b.y || p.z < a.z || p.z > b.z) continue;
        constexpr float kAside = 60;  // the machine is narrower than the gate
        const float aside = std::clamp(p.x - (a.x + b.x) / 2, -kAside, kAside);
        j.pos = t.arrives + Vec3{aside, 0, 0};
        j.smooth = j.smoothSpeed = 0;
        j.peakFeet = -1e30f;
        return true;
    }
    return false;
}
