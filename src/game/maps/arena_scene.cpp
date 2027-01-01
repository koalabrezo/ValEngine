#include "game/maps/arena_scene.h"
#include "game/modes/arena.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
    constexpr float kWall = 350, kThick = 40, kOver = 4000, kRad = .0174532925f;
    constexpr int kConcrete = 1, kMetal = 5, kWood = 6;  // EAresSurfaceType
    constexpr unsigned kPlain = 0x00FFFFFF;  // white, and nothing of the second layer

    // One thing of the yard. Its middle is at x, y, and its base at z.
    struct Thing {
        const char* mesh;
        float x, y, z = 0, turn = 0, size = 1;
        int solid = kConcrete;  // what it is made of; 0: one goes through it
    };

    constexpr const char *kCrate = "FTBox_0_C", *kRadianite = "Shard_0_Box", *kWooden = "Crate_1_Wood", *kLow = "Crate_2_Wood",
        *kGarden = "MidBench_0_GardenBox", *kPlanter = "Shell_3_ChapelPlanterBox", *kColumn = "MidColumn_2_SquareTall",
        *kGenerator = "ModernTech_2_WallGenerator", *kMachine = "ModernTech_6_GeneratorC", *kWell = "AtkWell_3_Base",
        *kLowWall = "AtkWall_1_900", *kBarrel = "Vino_1_WineBarrel", *kBench = "Bench_0", *kBush = "Foliage_8_BushC",
        *kLeaves = "Foliage_8_BushCCanopy", *kIvy = "Foliage_9_IvyTopA";

    const Thing kThings[]{
        // tall ones, which hide whoever is behind
        {kCrate, 1550, 950, 0, 0, 1, kMetal}, {kCrate, -1800, 1350, 0, 90, 1, kMetal}, {kCrate, -850, -2050, 0, 0, 1, kMetal},
        {kCrate, 2150, -1500, 0, 90, 1, kMetal},
        {kColumn, 1000, -250}, {kColumn, 300, 1250}, {kColumn, -1200, 350}, {kColumn, -500, -1150}, {kColumn, 1850, 2000}, {kColumn, -2250, -900},
        {kGenerator, 2500, 300, 0, 90, 1, kMetal}, {kGenerator, -2500, 400, 0, 90, 1, kMetal}, {kGenerator, 350, 2500, 0, 0, 1, kMetal},
        {kMachine, -250, -2550, 0, 0, 1, kMetal}, {kMachine, 2450, 2350, 0, 90, 1, kMetal},
        // as tall as a person
        {kRadianite, 750, 1850, 0, 0, 1, kMetal}, {kRadianite, -1300, -1250, 0, 0, 1, kMetal}, {kRadianite, 1700, -650, 0, 90, 1, kMetal},
        {kRadianite, -2350, 2250, 0, 0, 1, kMetal}, {kRadianite, 1150, -2350, 0, 90, 1, kMetal},
        {kGarden, -700, 1750}, {kGarden, 2250, 1250}, {kGarden, -2050, -1750}, {kGarden, 650, -1450},
        // over which one jumps, or sees the head
        {kWooden, 1150, 550, 0, 0, .5f, kWood}, {kWooden, 1255, 560, 0, 90, .5f, kWood}, {kLow, -1550, -250, 0, 0, .5f, kWood}, {kLow, -1560, -360, 0, 90, .5f, kWood},
        {kWooden, -1555, -300, 100, 0, .5f, kWood}, {kLow, -250, 2100, 0, 0, .5f, kWood}, {kWooden, 1750, -2050, 0, 0, .5f, kWood},
        {kLow, 1650, -2080, 0, 90, .5f, kWood}, {kWooden, -2600, 1500, 0, 0, .5f, kWood}, {kLow, 600, -850, 0, 0, .5f, kWood},
        {kPlanter, 1250, 1400, 0, 0}, {kPlanter, -1050, 950, 0, 90}, {kPlanter, 1350, -1150, 0, 90}, {kPlanter, -1400, -1800, 0, 0},
        {kPlanter, 2600, -700, 0, 90}, {kPlanter, -1900, 500, 0, 0}, {kPlanter, 1100, 2600, 0, 0}, {kPlanter, -1500, 2350, 0, 90},
        {kLowWall, 300, -1950, 0, 0, .6f}, {kLowWall, -1700, 1850, 0, 0, .6f}, {kLowWall, 2050, 250, 0, 90, .6f}, {kLowWall, -2200, -350, 0, 90, .6f},
        {kWell, -350, 2650, 0, 0, .9f},
        {kBarrel, 2750, 1800, 0, 0, 1, kWood}, {kBarrel, 2740, 1880, 0, 40, 1, kWood}, {kBarrel, -1150, -2700, 0, 0, 1, kWood}, {kBarrel, -1070, -2720, 0, 70, 1, kWood},
        {kBench, -2780, -1500, 0, 90, 1, kWood}, {kBench, 1600, 2800, 0, 0, 1, kWood}, {kBench, 2780, -2100, 0, 90, 1, kWood}, {kBench, -900, 2800, 0, 0, 1, kWood},
    };

    struct Around {
        Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
        void add(const Vec3& p) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
        bool meets(const Around& o, float more) const {
            return lo.x < o.hi.x + more && hi.x > o.lo.x - more && lo.y < o.hi.y + more && hi.y > o.lo.y - more && lo.z < o.hi.z + more && hi.z > o.lo.z - more;
        }
    };

    Around boundsOf(const MeshCpu& mesh) {
        Around r;
        for (const Vertex& v : mesh.v) r.add(v.p);
        return r;
    }

    Around placed(const Around& b, const float* m) {
        Around r;
        for (int k = 0; k < 8; k++) {
            const Vec3 p{k & 1 ? b.hi.x : b.lo.x, k & 2 ? b.hi.y : b.lo.y, k & 4 ? b.hi.z : b.lo.z};
            r.add({p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13], p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]});
        }
        return r;
    }

    class Yard {
    public:
        explicit Yard(Level& level) : level_(level), map_(level.map) {
            for (const MeshCpu& m : map_.meshes) bounds_.push_back(boundsOf(m));
            for (const PieceCpu& p : map_.pieces) first_.emplace(shortName(map_.meshes[size_t(p.mesh)].name), p);
            for (size_t k = 0; k < map_.materials.size(); k++) materials_.emplace(shortName(map_.materials[k].name), int(k));
        }

        // Takes out what is where the yard will be, with what was on it, and brings the rest around the origin.
        void clear(const Vec3& center, float half) {
            const Around place{{-half, -half, -150}, {half, half, 1e6f}};
            std::vector<PieceCpu> stays;
            std::vector<Around> where, gone;
            for (PieceCpu& p : map_.pieces) {
                if (map_.meshes[size_t(p.mesh)].name.find("SuperGrid") != std::string::npos) continue;  // gray blocks that the game keeps out of sight
                p.m[12] -= center.x;
                p.m[13] -= center.y;
                p.m[14] -= center.z;
                const Around a = placed(bounds_[size_t(p.mesh)], p.m);
                const Vec3 size = a.hi - a.lo;
                const bool vast = std::max(size.x, size.y) > 20000;  // the sky and the land below
                if (!vast && a.meets(place, 0)) gone.push_back(a);
                else {
                    stays.push_back(std::move(p));
                    where.push_back(a);
                }
            }
            // what was held by a building that left cannot float where it was
            const auto large = [](const Around& a) { return std::max(a.hi.x - a.lo.x, a.hi.y - a.lo.y) > 700 && a.hi.z - a.lo.z > 250; };
            std::vector<char> leaves(stays.size());
            for (size_t k = 0; k < gone.size(); k++) {
                const Around o = gone[k];
                if (std::max({o.hi.x - o.lo.x, o.hi.y - o.lo.y, o.hi.z - o.lo.z}) < 150) continue;
                for (size_t i = 0; i < stays.size(); i++) {
                    if (leaves[i] || large(where[i]) || !where[i].meets(o, 20)) continue;
                    leaves[i] = 1;
                    gone.push_back(where[i]);
                }
            }
            map_.pieces.clear();
            for (size_t k = 0; k < stays.size(); k++)
                if (!leaves[k]) map_.pieces.push_back(std::move(stays[k]));
        }

        void put(const Thing& t) {
            const auto known = first_.find(t.mesh);
            if (known == first_.end()) return;
            PieceCpu p = known->second;
            p.light = p.shadow = -1;  // the baked one is of another place
            const Around& b = bounds_[size_t(p.mesh)];
            const Vec3 middle = (b.lo + b.hi) * .5f;
            const float s = std::sin(t.turn * kRad) * t.size, c = std::cos(t.turn * kRad) * t.size;
            const float m[16]{c, s, 0, 0, -s, c, 0, 0, 0, 0, t.size, 0, t.x - middle.x * c + middle.y * s, t.y - middle.x * s - middle.y * c, t.z - b.lo.z * t.size, 1};
            std::copy(m, m + 16, p.m);
            map_.pieces.push_back(p);
            if (t.solid) {
                const Around a = placed(b, m);
                level_.blocks.push_back({{a.lo, a.hi}, {.5f, .5f, .5f}, -.35f, t.solid});
            }
        }

        // A box made here, with a material of the map. across: cm of the wall that the drawing takes.
        void box(const Box& b, const char* material, float across) {
            MeshCpu mesh;
            const Vec3 lo = b.min, hi = b.max;
            const auto face = [&](Vec3 o, Vec3 x, Vec3 y, Vec3 n) {
                const unsigned at = unsigned(mesh.v.size());
                for (int k = 0; k < 4; k++) {
                    const Vec3 p = o + x * float(k & 1) + y * float(k >> 1);
                    const float u = std::fabs(n.x) > .5f ? p.y : p.x, v = std::fabs(n.z) > .5f ? p.y : -p.z;
                    mesh.v.push_back({p, n, u / across, v / across, 0, 0});
                }
                for (const unsigned i : {0u, 2u, 1u, 1u, 2u, 3u}) mesh.i.push_back(at + i);
            };
            const Vec3 d = hi - lo, x{d.x, 0, 0}, y{0, d.y, 0}, z{0, 0, d.z};
            face({lo.x, lo.y, hi.z}, x, y, {0, 0, 1});
            face(lo, x, z, {0, -1, 0});
            face({hi.x, hi.y, lo.z}, x * -1, z, {0, 1, 0});
            face({hi.x, lo.y, lo.z}, y, z, {1, 0, 0});
            face({lo.x, hi.y, lo.z}, y * -1, z, {-1, 0, 0});
            add(std::move(mesh), find(material));
        }

        // The circle on the ground that the bots try to get to.
        void ring(float radius, float wide, const Vec3& color) {
            MaterialCpu m = map_.materials[0];
            m.name = "ArenaRing";
            m.mode = 1;
            m.color = m.normal = m.mra = m.color2 = m.normal2 = m.mra2 = -1;
            m.options = 262144;  // it does not need any light
            const float tint[3]{color.x, color.y, color.z};
            std::copy(tint, tint + 3, m.tint);
            m.glow = 0;
            for (float& q : m.ao) q = 0;
            m.x[4] = 1;
            map_.materials.push_back(m);
            MeshCpu mesh;
            constexpr unsigned kSides = 128;
            for (unsigned k = 0; k <= kSides; k++)
                for (const float r : {radius - wide, radius}) {
                    const float turn = float(k) / kSides * 6.2831853f;
                    mesh.v.push_back({{std::cos(turn) * r, std::sin(turn) * r, .8f}, {0, 0, 1}, 0, 0, 0, 0});
                }
            for (unsigned k = 0; k < kSides; k++) for (const unsigned i : {0u, 2u, 1u, 1u, 2u, 3u}) mesh.i.push_back(k * 2 + i);
            add(std::move(mesh), int(map_.materials.size()) - 1);
        }

    private:
        static std::string shortName(const std::string& s) { return s.substr(s.find_last_of('.') + 1); }
        int find(const char* material) const {
            const auto i = materials_.find(material);
            return i == materials_.end() ? 0 : i->second;
        }

        void add(MeshCpu mesh, int material) {
            mesh.name = "Arena";
            mesh.s = {{0, 0, int(mesh.i.size())}};
            PieceCpu p{};
            p.mesh = int(map_.meshes.size());
            for (const int k : {0, 5, 10, 15}) p.m[k] = 1;
            p.materials = {material};
            p.surfaces = {kConcrete};
            p.light = p.shadow = -1;
            p.colors = int(map_.colors.size());
            map_.colors.insert(map_.colors.end(), mesh.v.size(), kPlain);
            map_.meshes.push_back(std::move(mesh));
            map_.pieces.push_back(std::move(p));
        }

        Level& level_;
        MapCpu& map_;
        std::vector<Around> bounds_;
        std::map<std::string, PieceCpu> first_;
        std::map<std::string, int> materials_;
    };
}

void arenaGround(Level& level) {
    const Vec3 stone{.55f, .48f, .42f}, plaster{.62f, .56f, .46f};
    level.isArena = level.isBackdrop = true;
    level.blocks = {{{{-kYard, -kYard, -50}, {kYard, kYard, 0}}, stone}};
    for (const float s : {-1.f, 1.f}) {
        const float in = s * kYard, out = s * (kYard + kThick);
        const Box x{{std::min(in, out), -kYard - kThick, 0}, {std::max(in, out), kYard + kThick, kWall}};
        const Box y{{-kYard, std::min(in, out), 0}, {kYard, std::max(in, out), kWall}};
        for (const Box& b : {x, y}) {
            level.blocks.push_back({b, plaster});
            level.playerWalls.push_back({b.min, {b.max.x, b.max.y, kOver}});
        }
    }
    level.start.pos = {0, 0, 1};
    level.map.sun = {-.6869f, .3760f, .6219f};
}

void arenaScene(Level& level) {
    MapCpu& map = level.map;
    Yard yard(level);
    yard.clear({1000, -4500, 200}, kYard + 120);
    yard.box({{-kYard, -kYard, -20}, {kYard, kYard, 0}}, "Brick_M13_ArcSmallTilesGrass_MI", 300);
    for (const float s : {-1.f, 1.f}) {
        const float a = std::min(s * kYard, s * (kYard + kThick)), b = a + kThick, e = kYard + kThick;
        yard.box({{a, -e, 0}, {b, e, kWall}}, "Plaster_M0_WallPeelingBrickOld_MI", 400);
        yard.box({{-e, a, 0}, {e, b, kWall}}, "Plaster_M0_WallPeelingBrickOld_MI", 400);
        yard.box({{a - 12, -e - 12, kWall}, {b + 12, e + 12, kWall + 22}}, "Marble_M0_DirtyWarn_MI", 300);
        yard.box({{-e - 12, a - 12, kWall}, {e + 12, b + 12, kWall + 22}}, "Marble_M0_DirtyWarn_MI", 300);
        for (float q = -kYard; q <= kYard; q += 750) {
            const float in = s * (kYard - 20);
            yard.box({{in - 40, q - 40, 0}, {in + 40, q + 40, kWall + 40}}, "Marble_M0_DirtyWarn_MI", 300);
            yard.box({{q - 40, in - 40, 0}, {q + 40, in + 40, kWall + 40}}, "Marble_M0_DirtyWarn_MI", 300);
        }
    }
    for (const Thing& t : kThings) {
        yard.put(t);
        // what grows in them
        if (t.mesh == kGarden) yard.put({kLeaves, t.x, t.y, 165, t.x, .9f, 0});
        if (t.mesh != kPlanter) continue;
        for (const float along : {-90.f, 0.f, 90.f}) {
            const float s = std::sin(t.turn * kRad), c = std::cos(t.turn * kRad);
            yard.put({along == 0 ? kLeaves : kBush, t.x + along * c, t.y + along * s, 70, along + t.y, along == 0 ? .7f : .75f, 0});
        }
    }
    for (int k = 0; k < 14; k++) {
        const float q = -2650 + 410 * float(k), side = k % 2 ? 1.f : -1.f;
        yard.put({kIvy, q, side * (kYard - 15), kWall - 70, side > 0 ? 0.f : 180.f, 1.4f, 0});
        yard.put({kIvy, -side * (kYard - 15), q + 130, kWall - 70, side > 0 ? 90.f : -90.f, 1.4f, 0});
    }
    yard.ring(Arena::kCenter, 7, {.10f, .85f, .72f});

    map.sunColor = map.sunColor * 2.4f;  // the light made here is weaker than the baked one
    map.parts.clear();
    map.partSounds.clear();
    map.fallZones.clear();
    map.spawnPoints = {{{-kYard, -kYard, 0}, 0}, {{kYard, kYard, 0}, 0}};  // the shadow of the sun covers what is between them
    level.blocksWorld = {};
    for (const Block& b : level.blocks) level.blocksWorld.add(b.box, 0, b.surface);
    for (const Box& b : level.playerWalls) level.blocksWorld.add(b, 1);
    level.blocksWorld.prepare();
}
