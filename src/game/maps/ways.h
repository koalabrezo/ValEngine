// The floor of a whole map, walked once: from anywhere to anywhere, by foot or by ear. A sound that does not come straight goes around the
// walls, and how much longer that way is says how much they muffle it.
#pragma once
#include "engine/assets/map_file.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

// What takes one from a place to another without walking.
struct WayAids {
    std::vector<PortalCpu> portals;
    std::vector<Rope> ropes;
};

class Ways {
public:
    struct Link {
        int to;
        float cost;  // cm that would be walked in the same time
    };
    static constexpr float kEach = 75;  // cm between two points
    void find(const World& world, const std::vector<Vec3>& starts, const WayAids& aids = {});
    bool empty() const { return points_.empty(); }
    size_t size() const { return points_.size(); }
    const Vec3& at(int i) const { return points_[size_t(i)].at; }
    const std::vector<int>& around(int i) const { return points_[size_t(i)].to; }  // where one walks to from there
    const std::vector<Link>& links(int i) const;  // and where a portal or a rope takes one from there
    bool linked() const { return !links_.empty(); }
    float length(const std::vector<int>& route, bool* links = nullptr) const;  // cm; links: whether it takes any
    int nearest(const Vec3& feet) const;  // -1: nothing there
    std::vector<int> route(int from, int to, float most = 6000) const;  // both included; empty when there is no way that short
    std::vector<Vec3> walk(const World& world, const Vec3& from, const Vec3& to, float most = 6000) const;  // only its corners
    // The same way, with its corners one at a time: finding them is what takes long, and who walks it only needs the next one.
    struct Walk {
        std::vector<int> points;  // empty: no way
        size_t corner = 0;  // the last one that was found
        // of the next one: up to where it is known to go straight, the farthest it may be, and how much farther it tries now
        size_t next = 0, last = 0, step = 0;
        bool grows = false;
        bool whole() const { return corner + 1 >= points.size(); }  // no more corners
    };
    Walk begin(const Vec3& from, const Vec3& to, float most = 6000) const { return {route(nearest(from), nearest(to), most)}; }
    bool look(const World& world, Walk& w) const;  // a bit farther; true: that was the next corner, now w.corner
    // How much longer the way around the walls is, in cm: 0 when nothing is between them.
    float detour(const World& world, const Vec3& ear, const Vec3& sound) const;
private:
    struct Point {
        Vec3 at;
        std::vector<int> to, joined;  // joined: both ways, also up to where one can only fall from
    };
    static int64_t cell(int x, int y) { return (int64_t(x) << 32) ^ uint32_t(y); }
    const Link* between(int from, int to) const;
    float straightTo(const Vec3& from, const Vec3& end) const;  // the least it can be, with the portals
    bool meetsPortal(const Vec3& a, const Vec3& b) const;
    void linkPortals(const World& world, const std::vector<PortalCpu>& portals);
    void linkRopes(const std::vector<Rope>& ropes);
    int known(int x, int y, float z) const;
    std::vector<int> route(int from, int to, float most, bool sound) const;
    struct Shortcut {
        TurnedZone zone;
        Vec3 from, to;
        float cost;
    };
    std::vector<Point> points_;
    std::unordered_map<int, std::vector<Link>> links_;
    std::vector<Shortcut> shortcuts_;  // the portals
    std::unordered_map<int64_t, std::vector<int>> cells_;
};
