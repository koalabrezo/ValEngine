// Walks every way of the training modes on the real map: fights_check <map file> [--prune] <drill files>...
// --prune: takes the ways nobody can walk out of the files, when the bot has another one.
#include "engine/assets/map_file.h"
#include "game/drills/fight_plan.h"
#include "game/drills/hidden_start.h"
#include "game/drills/walker.h"
#include "game/maps/map_parts.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <tuple>

static float over(const World& w, const Vec3& p) {  // cm to the floor; negative: under it
    const RayHit h = w.raycast(p + Vec3{0, 0, 100}, p - Vec3{0, 0, 300});
    return h.found ? h.t * 400 - 100 : 999;
}

int wmain(int count, wchar_t** args) {
    if (count < 3) return 2;
    MapCpu map;
    std::string error;
    if (!loadMap(args[1], map, error)) return std::printf("%s\n", error.c_str()), 2;
    MapParts parts;  // the doors, open as at the start of a round
    parts.init(map);
    parts.reset();
    const World& w = map.collision;
    std::map<std::tuple<int, int, int, int, int, int, size_t>, bool> known;
    if (std::wstring(args[2]) == L"--spawns") {
        // who would appear in sight of the start, and what is found instead of it
        for (int i = 3; i < count; i++) {
            FightPlan p;
            if (!loadFights(p, args[i])) continue;
            int held = 0, heldSeen = 0, come = 0, seen = 0, bots = 0, noneHidden = 0, lost = 0, stuck = 0, still = 0, looks = 0;
            double worst = 0, moved = 0;
            for (const Fight& f : p.fights)
                for (const FightBot& b : f.bots) {
                    const Vec3 eye = f.start + Vec3{0, 0, 165};
                    int hidden = 0, saved = 0;
                    for (const auto& way : b.ways) {
                        const bool shows = showsBody(w, way[0].at, eye);
                        (b.held ? held : come)++;
                        (b.held ? heldSeen : seen) += shows;
                        hidden += !shows;
                        if (b.held || !shows) continue;
                        HiddenStart s;
                        auto other = way;
                        auto r = HiddenStart::Result::Looking;
                        while (r == HiddenStart::Result::Looking) {
                            const auto t = std::chrono::steady_clock::now();
                            r = s.look(w, eye, other);
                            looks++;
                            worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
                        }
                        if (r == HiddenStart::Result::None) { lost++; continue; }
                        saved++;
                        DrillSpot s2;
                        s2.pos = other[0].at;
                        for (size_t k = 1; k < other.size(); k++) s2.path.push_back(other[k].at);
                        stuck += blockedAt(s2, w).has_value();
                        still += showsBody(w, other[0].at, eye);
                        moved += std::hypot(other[0].at.x - way[0].at.x, other[0].at.y - way[0].at.y);
                    }
                    if (!b.held) bots++, noneHidden += !hidden && !saved;
                }
            std::printf("%-28ls ways in sight %4d/%4d, moved %4d by %4.0f cm, no place %3d, still in sight %d, cannot be walked %d, bots that never come %d/%d, slowest look %.2f ms | held in sight %d/%d\n",
                std::filesystem::path(args[i]).stem().c_str(), seen, come, seen - lost, moved / std::max(1, seen - lost), lost, still, stuck, noneHidden, bots, worst, heldSeen, held);
        }
        return 0;
    }
    const bool prune = std::wstring(args[2]) == L"--prune";
    for (int i = prune ? 3 : 2; i < count; i++) {
        std::set<int> out;
        FightPlan p;
        if (!loadFights(p, args[i])) { std::printf("UNREADABLE %ls\n", args[i]); continue; }
        int starts = 0, ways = 0, blocked = 0, floating = 0, sighted = 0, moving = 0, dead = 0;
        std::string worst;
        for (const Fight& f : p.fights) {
            if (std::fabs(over(w, f.start)) > 40) starts++;
            for (const FightBot& b : f.bots) {
                int good = 0;
                std::vector<int> bad;
                for (const auto& way : b.ways) {
                    ways++;
                    DrillSpot s;
                    s.pos = way[0].at;
                    bool ok = true;
                    for (size_t k = 0; k < way.size(); k++) {
                        if (k) s.path.push_back(way[k].at);
                        if (std::fabs(over(w, way[k].at)) > 60) ok = false;
                    }
                    floating += !ok;
                    const Vec3 &a = way[0].at, &z = way.back().at;
                    const auto key = std::tuple{int(a.x), int(a.y), int(a.z), int(z.x), int(z.y), int(z.z), way.size()};
                    if (!known.contains(key)) known[key] = blockedAt(s, w).has_value();
                    if (known[key]) { blocked++; bad.push_back(ways); if (worst.empty()) worst = f.name + " (" + std::to_string(int(a.x)) + " " + std::to_string(int(a.y)) + " " + std::to_string(int(a.z)) + ")"; }
                    else good++;
                    if (way.size() > 1) moving++, sighted += w.sees(z + Vec3{0, 0, 160}, f.start + Vec3{0, 0, 160});
                }
                dead += !good;
                if (good) out.insert(bad.begin(), bad.end());
            }
        }
        if (prune && !out.empty()) {
            std::ifstream in(args[i]);
            std::string line, all;
            for (int n = 0; std::getline(in, line);)
                if (!line.starts_with("way ") || !out.contains(++n)) all += line + "\n";
            in.close();
            std::ofstream(args[i], std::ios::binary) << all;
        }
        std::printf("%-28ls fights %4zu, starts off the floor %d, ways %5d: off the floor %d, blocked %d, bots with no free way %d, ends that see the start %d/%d %s\n",
            std::filesystem::path(args[i]).stem().c_str(), p.fights.size(), starts, ways, floating, blocked, dead, sighted, moving, worst.c_str());
    }
    return 0;
}
