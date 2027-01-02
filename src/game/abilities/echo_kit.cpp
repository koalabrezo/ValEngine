#include "game/abilities/echo_kit.h"
#include <algorithm>

namespace {
    constexpr size_t kMost = 16;  // of each thing: more than anybody can have out
    constexpr float kForgets = 1;  // seconds without news of what was flying
}

bool EchoKit::travels(const std::string& e) {
    // the rest are notices for who has the ability
    return e == "reset" || e == "updraft" || e.starts_with("smoke.") || e.starts_with("knives.") || e.starts_with("glide.")
        || e == "dash.prime" || e == "dash.forward" || e == "dash.reverse" || e == "dash.left" || e == "dash.right" || e == "dash.arrive";
}

void EchoKit::hear(const AbilityEvent& e, float late) {
    if (!travels(e.name)) return;
    if (e.name == "reset") {
        clouds.clear();
        thrown.clear();
    } else if (e.name == "smoke.open") {
        std::erase_if(thrown, [&](const Thrown& t) { return t.id == e.id; });
        if (clouds.size() < kMost) clouds.push_back({e.id, e.at, std::clamp(late, 0.f, .5f)});
    } else if (e.name == "smoke.fly" && thrown.size() < kMost) thrown.push_back({e.id, e.at, e.at, {1, 0, 0}, 0});
    if (events.size() < 64) events.push_back(e);
}

void EchoKit::flies(int id, const Vec3& pos, const Vec3& vel, float late) {
    for (Thrown& t : thrown)
        if (t.id == id) {
            t.pos = pos + vel * std::clamp(late, 0.f, .1f);
            t.vel = vel;
            t.age = 0;
        }
}

void EchoKit::pass(float dt) {
    for (Thrown& t : thrown) {
        t.age += dt;
        t.pos = t.pos + t.vel * dt;
        // what is seen goes after it without jumps
        const Vec3 behind = t.pos - t.before;
        t.before = dot(behind, behind) > 600 * 600 ? t.pos : t.before + behind * std::min(1.f, dt * 30);
    }
    std::erase_if(thrown, [](const Thrown& t) { return t.age > kForgets; });
    for (SmokeCloud& c : clouds) c.age += dt;
    std::erase_if(clouds, [](const SmokeCloud& c) { return c.gone(); });
}
