#include "game/maps/map_parts.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kReach = 200;  // UseDistance of the switches (UsableTunings, PC)
    constexpr float kOwnSize = 35;  // of the box of a switch
    constexpr float kRoom = 6;
    constexpr float kPasses = .5f;  // how open a sliding door has to be to let somebody through
    bool moves(const PartCpu& p) { return p.sensor || p.opens.z != 0; }
    bool within(const Box& b, const Vec3& p) { return p.x > b.min.x && p.x < b.max.x && p.y > b.min.y && p.y < b.max.y && p.z > b.min.z && p.z < b.max.z; }
}

void MapParts::init(MapCpu& map) {
    map_ = &map;
    states_.resize(map.parts.size());
    reset();
}

void MapParts::reset() {
    news_.clear();
    for (size_t k = 0; k < states_.size(); k++) {
        states_[k] = {};
        states_[k].life = map_->parts[k].life;
        if (map_->parts[k].sensor) states_[k].open = 0, states_[k].opening = false;
        place(k);
    }
}

void MapParts::place(size_t k) { map_->collision.movePart(int(k), up(int(k)), states_[k].gone || (map_->parts[k].sensor && states_[k].open > kPasses)); }

Vec3 MapParts::slide(int part) const {
    const PartCpu& p = map_->parts[size_t(part)];
    return p.sensor ? p.opens * states_[size_t(part)].open : Vec3{};
}

float MapParts::up(int part) const { return map_->parts[size_t(part)].opens.z * states_[size_t(part)].open; }

// Emissive Mult, written by WindowShield and RespawningWallPlate at each hit: red as the life ends. A whole door has its own color.
Vec3 MapParts::glow(int part) const {
    const PartCpu& p = map_->parts[size_t(part)];
    const float life = p.life > 0 ? std::clamp(states_[size_t(part)].life / p.life, 0.f, 1.f) : 1;
    if (p.door && life >= 1) return {0, 1, 1};
    const float k = std::pow(life, 5.f);
    return {2 - 2 * k, 2 * k, 1.147283f * k};
}

// Mat_Emissive_GreenGlow and Mat_Emissive_RedGlowB
Vec3 MapParts::lamp(int part) const {
    const State& s = states_[size_t(part)];
    return s.gone || s.wait > 0 ? Vec3{10, .871f, 0} : Vec3{.466f, 10, 1.08f};
}

Box MapParts::box(int part) const {
    const Vec3 room{kRoom, kRoom, kRoom}, moved{0, 0, up(part)};
    const Box& b = map_->parts[size_t(part)].box;
    return {b.min + moved - room, b.max + moved + room};
}

void MapParts::step(float dt, const Vec3& feet, float radius, float height) {
    for (size_t k = 0; k < states_.size(); k++) {
        State& s = states_[k];
        const PartCpu& p = map_->parts[k];
        s.wait = std::max(0.f, s.wait - dt);
        if (p.leverTime > 0) s.lever = s.pulled ? std::min(1.f, s.lever + dt / p.leverTime) : std::max(0.f, s.lever - dt / p.leverTime);
        if (s.gone) continue;
        if (p.touch) {
            const Box b = box(int(k));
            if (feet.x + radius > b.min.x && feet.x - radius < b.max.x && feet.y + radius > b.min.y && feet.y - radius < b.max.y
                && feet.z + height > b.min.z && feet.z < b.max.z)
                damage(int(k), s.life);
            continue;
        }
        if (p.sensor) s.opening = within(s.opening ? p.around : p.inside, feet);
        const float goal = s.opening ? 1.f : 0.f;
        if (!moves(p) || s.open == goal) continue;
        const float way = dt / std::max(.01f, s.opening ? p.openTime : p.closeTime);
        s.open = s.opening ? std::min(1.f, s.open + way) : std::max(0.f, s.open - way);
        place(k);
        if (s.open == goal) news_.push_back({Arrives, int(k)});
    }
}

int MapParts::atHand(const Vec3& eye) const {
    for (size_t k = 0; k < states_.size(); k++) {
        const PartCpu& p = map_->parts[k];
        const Vec3 d = p.place - eye;
        if (!p.hasSwitch || states_[k].gone || dot(d, d) >= kReach * kReach) continue;
        // not through a wall; the switch itself may be in the way
        const RayHit wall = map_->collision.raycast(eye, p.place);
        if (!wall.found || (1 - wall.t) * std::sqrt(dot(d, d)) < kOwnSize) return int(k);
    }
    return -1;
}

void MapParts::use(int part) {
    State& s = states_[size_t(part)];
    if (s.gone || s.wait > 0) return;
    s.opening = !s.opening;
    s.pulled = !s.pulled;
    s.wait = map_->parts[size_t(part)].wait;
    news_.push_back({Starts, part});
}

void MapParts::damage(int part, float amount) {
    State& s = states_[size_t(part)];
    if (s.gone || amount <= 0 || map_->parts[size_t(part)].life <= 0) return;
    s.life -= amount;
    if (s.life > 0) return;
    s.gone = true;
    place(size_t(part));
    news_.push_back({Breaks, part});
}
