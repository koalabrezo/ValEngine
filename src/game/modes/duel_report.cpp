#include "game/modes/duel_report.h"
#include <algorithm>
#include <cmath>

namespace {
    using Count = std::map<std::string, int>;

    std::string most(const Count& all) {
        const auto i = std::max_element(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        return i == all.end() ? "" : i->first;
    }
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

std::vector<DuelReport::Place> DuelReport::places(By by) const {
    constexpr float kSame = 250, kFloor = 150;  // cm
    struct Group {
        Place p;
        Count guns;
    };
    std::vector<Group> all;
    const auto at = [&](const Duel& d) -> const Vec3& { return by == TheirPlace ? d.bot : d.player; };
    const auto near = [&](const Vec3& p) {
        Group* best = nullptr;
        float least = kSame;
        for (Group& g : all)
            if (const float d = flat(g.p.at, p); d < least && std::fabs(g.p.at.z - p.z) < kFloor) least = d, best = &g;
        return best;
    };
    // the ones lost make the places, and then the ones won fall in them
    for (const Duel& d : duels_) {
        if (!d.lost) continue;
        Group* g = near(at(d));
        if (!g) g = &all.emplace_back(), g->p.at = at(d);
        Place& p = g->p;
        const float part = 1 / float(++p.lost);
        p.at = p.at + (at(d) - p.at) * part;
        p.other = p.other + ((by == TheirPlace ? d.player : d.bot) - p.other) * part;
        p.away += (flat(d.bot, d.player) - p.away) * part;
        p.head += d.head;
        p.wall += d.wall;
        g->guns[d.gun]++;
    }
    for (const Duel& d : duels_)
        if (Group* g = d.lost ? nullptr : near(at(d))) g->p.won++;
    std::vector<Place> r;
    for (Group& g : all) {
        g.p.gun = most(g.guns);
        r.push_back(g.p);
    }
    std::stable_sort(r.begin(), r.end(), [](const Place& a, const Place& b) { return a.lost != b.lost ? a.lost > b.lost : a.won < b.won; });
    return r;
}

std::vector<DuelReport::Killer> DuelReport::killers() const {
    std::vector<std::pair<Killer, Count>> all;
    for (const Duel& d : duels_) {
        if (!d.lost) continue;
        auto i = std::find_if(all.begin(), all.end(), [&](const auto& k) { return k.first.name == d.name; });
        if (i == all.end()) i = all.insert(all.end(), {{d.name, d.face, "", 0, 0}, {}});
        i->first.kills++;
        i->first.head += d.head;
        i->second[d.gun]++;
    }
    std::vector<Killer> r;
    for (auto& [k, guns] : all) {
        k.gun = most(guns);
        r.push_back(k);
    }
    std::stable_sort(r.begin(), r.end(), [](const Killer& a, const Killer& b) { return a.kills > b.kills; });
    return r;
}
