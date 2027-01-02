#include "game/drills/fight_plan.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace {
    constexpr const char* kHeader = "fights 1";
    bool good(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
    float within(float v, float least, float most) { return std::isfinite(v) ? std::clamp(v, least, most) : least; }
    std::istream& operator>>(std::istream& in, Vec3& v) { return in >> v.x >> v.y >> v.z; }
}

bool isFightPlan(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    return std::getline(in, line) && line.starts_with(kHeader);
}

size_t FightPlan::firstOf(size_t fight) const {
    while (fight && fights[fight - 1].group == fights[fight].group) fight--;
    return fight;
}

std::vector<FightChoice> FightPlan::choices() const {
    std::vector<FightChoice> all;
    for (size_t i = 0, next; i < fights.size(); i = next) {
        const auto same = std::find_if(all.begin(), all.end(), [&](const FightChoice& c) { return c.name == fights[i].name; });
        FightChoice& c = same == all.end() ? all.emplace_back(FightChoice{fights[i].name}) : *same;
        c.groups++;
        int bots = 0;
        for (next = i; next < fights.size() && fights[next].group == fights[i].group; next++)
            for (const FightBot& b : fights[next].bots) {
                bots += b.times;
                c.varies |= b.chance < 1;
            }
        c.waves = std::max(c.waves, int(next - i));
        c.bots = std::max(c.bots, bots);
    }
    return all;
}

bool FightPlan::settle() {
    if (map.empty()) return false;
    first = within(first, 0, 20);
    spacing = within(spacing, 0, 20);
    swingLeast = within(swingLeast, 0, 20);
    swingMost = within(swingMost, swingLeast, 20);
    reach = within(reach, 0, 1000);
    for (Fight& f : fights) {
        f.gap = within(f.gap, 0, 20);
        for (size_t i = 0; i < f.bots.size(); i++) {
            FightBot& b = f.bots[i];
            std::erase_if(b.ways, [](const auto& w) { return w.empty(); });
            b.from = within(b.from, 0, 60);
            b.until = within(b.until, b.from, 60);
            b.chance = within(b.chance, 0, 1);
            b.delayLeast = within(b.delayLeast, 0, 60);
            b.delayMost = within(b.delayMost, b.delayLeast, 60);
            b.againLeast = within(b.againLeast, 0, 60);
            b.againMost = within(b.againMost, b.againLeast, 60);
            b.times = std::clamp(b.times, 1, 50);
            b.hurry = within(b.hurry, 0, 1.5f);
            // only on one that is before it: no circles
            if (b.after >= int(i)) b.after = -1;
            if (b.with >= int(i)) b.with = -1;
        }
    }
    std::erase_if(fights, [](const Fight& f) {
        return !good(f.start) || !std::isfinite(f.yaw) || f.bots.empty() || std::any_of(f.bots.begin(), f.bots.end(), [](const FightBot& b) { return b.ways.empty(); });
    });
    return !fights.empty();
}

bool loadFights(FightPlan& plan, const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    if (!std::getline(in, line) || !line.starts_with(kHeader)) return false;
    FightPlan p;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream s(line);
        std::string what, word;
        s >> what >> std::ws;
        Fight* f = p.fights.empty() ? nullptr : &p.fights.back();
        if (what == "title") std::getline(s, p.title);
        else if (what == "map") std::getline(s, p.map);
        else if (what == "side") s >> word, p.defense = word == "defense";
        else if (what == "order") s >> word, p.shuffle = word == "shuffle";
        else if (what == "first") s >> p.first;
        else if (what == "spacing") s >> p.spacing;
        else if (what == "swing") s >> p.swingLeast >> p.swingMost;
        else if (what == "freeze") p.freeze = true;
        else if (what == "learn") p.learn = true;
        else if (what == "reach") s >> p.reach;
        else if (what == "fight") {
            Fight q;
            if (!(s >> q.gap >> q.start >> q.yaw >> q.group)) return false;
            p.fights.push_back(q);
        } else if (!f) continue;
        else if (what == "name") std::getline(s, f->name);
        else if (what == "trail") {
            for (Vec3 v; s >> v;)
                if (good(v)) f->trail.push_back(v);
        } else if (what == "bot") {
            FightBot b;
            if (!(s >> b.held >> b.from >> b.until >> b.chance >> b.after >> b.delayLeast >> b.delayMost >> b.times >> b.againLeast >> b.againMost >> b.with >> b.hurry)) return false;
            f->bots.push_back(b);
        } else if (what == "way" && !f->bots.empty()) {
            std::vector<FightStep> way;
            for (FightStep q; s >> q.at >> q.wait;)
                if (good(q.at)) way.push_back({q.at, within(q.wait, 0, 60)});
            f->bots.back().ways.push_back(std::move(way));
        }
    }
    if (!p.settle()) return false;
    plan = std::move(p);
    return true;
}
