#include "game/modes/retake.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
    constexpr float kInside = 1500, kLevel = 350;  // cm from the spike, along the floor and in height
    constexpr float kNear = 1300, kFar = 4200;  // from the spike to where the defenders begin
    constexpr float kApart[]{900, 500, 250};  // between two defenders, as far as the map has places for it
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

void onlyReachable(std::vector<DrillPlan>& plans, const Ways& ways) {
    constexpr float kBeside = 75, kFarthest = 20000;
    std::vector<int> spikes;
    for (const DrillPlan& p : plans)
        if (p.spike && p.defense) spikes.push_back(ways.nearest(p.spike->pos));
    const auto good = [&](const DrillPlan& p) {
        const int from = ways.nearest(p.start);
        return from >= 0 && flat(ways.at(from), p.start) < kBeside && std::all_of(spikes.begin(), spikes.end(), [&](int to) { return to >= 0 && !ways.route(from, to, kFarthest).empty(); });
    };
    std::vector<const DrillPlan*> reach;
    std::vector<bool> is;
    for (const DrillPlan& p : plans) {
        is.push_back(good(p));
        if (is.back()) reach.push_back(&p);
    }
    std::vector<DrillPlan> r;
    for (size_t i = 0; i < plans.size(); i++) {
        DrillPlan p = plans[i];
        if (!is[i]) {
            // one with the spike is needed for its site: it takes another way in
            if (!(p.spike && p.defense) || reach.empty()) continue;
            const DrillPlan& other = *reach[i % reach.size()];
            p.start = other.start, p.yaw = other.yaw;
        }
        r.push_back(std::move(p));
    }
    plans = std::move(r);
}

RetakeRounds::RetakeRounds(const std::vector<DrillPlan>& plans) {
    for (const DrillPlan& p : plans) {
        if (p.spots.empty()) continue;
        if (p.spike && p.defense) sites_.push_back(p);
        // whoever clears a place begins on one of the ways into it
        if ((p.spike && p.defense) || (!p.spike && !p.defense)) entries_.push_back({p.start, p.yaw, p.site});
    }
}

std::vector<DrillSpot> RetakeRounds::inside(const DrillPlan& site) const {
    std::vector<DrillSpot> r = site.spots;
    const auto away = [&](const DrillSpot& s) { return flat(s.pos, site.spike->pos) + (std::fabs(s.pos.z - site.spike->pos.z) > kLevel ? 2 * kInside : 0); };
    std::stable_sort(r.begin(), r.end(), [&](const DrillSpot& a, const DrillSpot& b) { return away(a) < away(b); });
    // a small site has few places: the nearest ones complete the team
    size_t n = 0;
    while (n < r.size() && (away(r[n]) < kInside || n < size_t(2 * kTeam))) n++;
    r.resize(n);
    return r;
}

std::vector<RetakeRounds::Entry> RetakeRounds::around(const DrillPlan& site, std::mt19937& rng) const {
    std::vector<Entry> r;
    const auto away = [&](const Entry& e) { return flat(e.feet, site.spike->pos); };
    for (const Entry& e : entries_)
        if (away(e) > kNear) r.push_back(e);
    std::shuffle(r.begin(), r.end(), rng);
    const auto far = std::stable_partition(r.begin(), r.end(), [&](const Entry& e) { return away(e) < kFar; });
    std::stable_sort(far, r.end(), [&](const Entry& a, const Entry& b) { return away(a) < away(b); });
    return r;
}

namespace {
    bool seesFrom(const World* world, const Vec3& a, const Vec3& b) {
        constexpr Vec3 kEyes{0, 0, 165};
        if (!world) return false;
        // from a step to any side too: whoever is right behind a corner comes out of it at once
        constexpr Vec3 kSteps[]{{0, 0, 0}, {250, 0, 0}, {-250, 0, 0}, {0, 250, 0}, {0, -250, 0}};
        return std::any_of(std::begin(kSteps), std::end(kSteps), [&](const Vec3& s) { return world->sees(a + kEyes, a + kEyes + s) && world->sees(a + kEyes + s, b + kEyes); });
    }
}

// The bomb site first: one with more drills does not come up more often.
DrillPlan RetakeRounds::draw(std::mt19937& rng) const {
    std::vector<std::string> names;
    for (const DrillPlan& s : sites_)
        if (std::find(names.begin(), names.end(), s.site) == names.end()) names.push_back(s.site);
    const std::string& name = names[rng() % names.size()];
    std::vector<const DrillPlan*> ofIt;
    for (const DrillPlan& s : sites_)
        if (s.site == name) ofIt.push_back(&s);
    return *ofIt[rng() % ofIt.size()];
}

float openYaw(const World* world, const Vec3& feet, float wanted) {
    if (!world) return wanted;
    const Vec3 eye = feet + Vec3{0, 0, 165};
    float best = wanted, most = -1;
    for (int k = 0; k < 24; k++) {
        const float off = float((k + 1) / 2) * (k % 2 ? 1.f : -1.f) * .2617994f, yaw = wanted + off;
        float open = 0;
        for (const float far : {250.f, 500.f, 900.f}) {
            if (!world->isOpen(eye, eye + Vec3{std::cos(yaw), std::sin(yaw), 0} * far)) break;
            open = far;
        }
        if (k == 0 && open >= 500) return wanted;
        if (const float worth = open - 180 * std::fabs(off); worth > most) most = worth, best = yaw;
    }
    return std::remainder(best, 6.2831853f);
}

RetakeRounds::Both RetakeRounds::both(std::mt19937& rng, const World* world) const {
    const DrillPlan p = draw(rng);
    Both r;
    r.site = p.site;
    r.spike = *p.spike;
    r.spike.seconds = Spike::kFuse;
    const Vec3 spike = p.spike->pos;
    const auto towards = [&](const Vec3& from) { return std::atan2(spike.y - from.y, spike.x - from.x); };
    std::vector<DrillSpot> places = inside(p);
    for (const DrillSpot& s : places) r.posts.push_back({s.looksFrom(), s.yaw});
    const std::vector<Entry> ways = around(p, rng);
    for (const float apart : {900.f, 500.f, 250.f, 120.f})
        for (const Entry& e : ways) {
            if (int(r.take.size()) == kTeam) break;
            if (apart > kApart[2] && flat(e.feet, spike) > kFar) continue;
            if (std::any_of(r.take.begin(), r.take.end(), [&](const Place& q) { return flat(q.feet, e.feet) < apart && std::fabs(q.feet.z - e.feet.z) < 200; })) continue;
            r.take.push_back({e.feet, towards(e.feet)});
        }
    // those nobody of the other side sees from where they begin come first
    std::shuffle(places.begin(), places.end(), rng);
    std::vector<std::pair<int, const DrillSpot*>> order;
    for (const DrillSpot& s : places) order.emplace_back(int(std::count_if(r.take.begin(), r.take.end(), [&](const Place& q) { return seesFrom(world, q.feet, s.pos); })), &s);
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const float apart : {250.f, 120.f})
        for (const auto& [seen, s] : order) {
            if (int(r.keep.size()) == kTeam) break;
            if (std::any_of(r.keep.begin(), r.keep.end(), [&](const Place& q) { return flat(q.feet, s->pos) < apart && std::fabs(q.feet.z - s->pos.z) < 200; })) continue;
            r.keep.push_back({s->pos, s->yaw});
        }
    return r;
}
