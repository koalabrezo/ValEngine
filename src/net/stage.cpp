#include "net/stage.h"
#include "net/packet.h"
#include <fstream>
#include <iterator>
#include <unordered_map>

namespace {
    constexpr uint32_t kFormat = 0x31535643;  // "CVS1"
    constexpr size_t kMostFile = size_t(1) << 29;

    struct Mark {  // FNV-1a, by words
        uint64_t n = 0xcbf29ce484222325;
        void add(uint32_t v) { n = (n ^ v) * 0x100000001b3; }
        void add(const Vec3& v) { for (const float q : {v.x, v.y, v.z}) add(std::bit_cast<uint32_t>(q)); }
    };

    uint64_t numberOf(const Stage& s, uint64_t stats) {
        Mark m;
        s.world->each([&](const World::Solid& t) {
            m.add(t.a), m.add(t.b), m.add(t.c);
            m.add(uint32_t(t.who) | uint32_t(t.surface) << 8 | uint32_t(t.clear) << 16);
        });
        for (const FallZone& f : s.falls) {
            for (const Vec3& a : f.axis) m.add(a);
            m.add(f.offset);
        }
        for (const FreeStart& p : s.starts) m.add(p.feet);
        m.add(uint32_t(stats)), m.add(uint32_t(stats >> 32));
        return m.n ? m.n : 1;
    }

    std::vector<char> whole(const std::filesystem::path& file) {
        std::ifstream f(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(f), {}};
    }
}

uint64_t statsNumber(const std::filesystem::path& file) {
    const std::vector<char> b = whole(file);
    if (b.empty()) return 0;
    Mark m;
    for (const char c : b)
        if (c != '\r') m.add(uint8_t(c));
    return m.n;
}

void openParts(World& world, const std::vector<PartCpu>& parts) {
    for (size_t k = 0; k < parts.size(); k++) {
        const PartCpu& p = parts[k];
        world.movePart(int(k), p.opens, p.turns != 0 || (dot(p.opens, p.opens) <= 0 && p.life > 0));
    }
}

std::shared_ptr<Stage> makeStage(const std::string& map, const World& world, const std::vector<FallZone>& falls, std::vector<FreeStart> starts,
    const std::filesystem::path& stats) {
    auto s = std::make_shared<Stage>();
    s->map = map;
    s->falls = falls;
    s->starts = std::move(starts);
    auto w = std::make_shared<World>();
    w->expect(world.triangles());
    world.each([&](const World::Solid& t) { w->put(t); });
    w->prepare();
    s->world = w;
    s->files = numberOf(*s, statsNumber(stats));
    return s;
}

void findWays(Stage& s) {
    auto w = std::make_shared<Ways>();
    std::vector<Vec3> from;
    for (const FreeStart& p : s.starts) from.push_back(p.feet);
    w->find(*s.world, from);
    s.ways = w;
}

bool writeStage(const Stage& s, const std::filesystem::path& file) {
    PacketWriter w;
    w.u32(kFormat);
    w.text(s.map);
    w.u64(s.files);
    // each corner once
    struct Key {
        uint32_t x, y, z;
        bool operator==(const Key&) const = default;
    };
    struct Of { size_t operator()(const Key& k) const { return size_t(((uint64_t(k.x) * 0x9e3779b97f4a7c15) ^ k.y) * 0xff51afd7ed558ccd ^ k.z); } };
    std::unordered_map<Key, uint32_t, Of> known;
    PacketWriter corners, solids;
    uint32_t count = 0;
    s.world->each([&](const World::Solid& t) {
        for (const Vec3& v : {t.a, t.b, t.c}) {
            const auto [i, isNew] = known.try_emplace({std::bit_cast<uint32_t>(v.x), std::bit_cast<uint32_t>(v.y), std::bit_cast<uint32_t>(v.z)}, uint32_t(known.size()));
            if (isNew) corners.vec(v);
            solids.u32(i->second);
        }
        solids.u8(t.who), solids.u8(t.surface), solids.u8(t.clear);
        count++;
    });
    w.u32(uint32_t(known.size()));
    w.bytes(corners.b);
    w.u32(count);
    w.bytes(solids.b);
    w.u32(uint32_t(s.falls.size()));
    for (const FallZone& f : s.falls) {
        for (const Vec3& a : f.axis) w.vec(a);
        w.vec(f.offset), w.f32(f.minZ);
    }
    w.u32(uint32_t(s.starts.size()));
    for (const FreeStart& p : s.starts) {
        w.vec(p.feet), w.u8(p.initial), w.u8(uint32_t(p.yaws.size()));
        for (const float y : p.yaws) w.f32(y);
    }
    std::ofstream f(file, std::ios::binary);
    f.write(reinterpret_cast<const char*>(w.b.data()), std::streamsize(w.b.size()));
    return bool(f.flush());
}

std::shared_ptr<Stage> readStage(const std::filesystem::path& file, std::string& error) {
    const auto bad = [&](const char* why) { error = why; return nullptr; };
    std::error_code e;
    if (const auto n = std::filesystem::file_size(file, e); e || n > kMostFile) return bad("it cannot be read");
    const std::vector<char> b = whole(file);
    PacketReader r{{reinterpret_cast<const uint8_t*>(b.data()), b.size()}};
    if (r.u32() != kFormat) return bad("it is not a map for the server, or is of another version");
    auto s = std::make_shared<Stage>();
    s->map = r.text();
    s->files = r.u64();
    const size_t corners = r.u32();
    if (corners > r.left() / 12) return bad("it is cut");
    std::vector<Vec3> at(corners);
    for (Vec3& v : at) v = r.vec();
    const size_t solids = r.u32();
    if (solids > r.left() / 15) return bad("it is cut");
    auto w = std::make_shared<World>();
    w->expect(solids);
    for (size_t i = 0; i < solids; i++) {
        const uint32_t n[3]{r.u32(), r.u32(), r.u32()};
        World::Solid t;
        t.who = uint8_t(r.u8()), t.surface = uint8_t(r.u8()), t.clear = r.u8() != 0;
        if (n[0] >= corners || n[1] >= corners || n[2] >= corners || t.who > 2) return bad("its corners are wrong");
        t.a = at[n[0]], t.b = at[n[1]], t.c = at[n[2]];
        w->put(t);
    }
    w->prepare();
    s->world = w;
    const size_t falls = r.u32();
    if (falls > r.left() / 52) return bad("it is cut");
    s->falls.resize(falls);
    for (FallZone& f : s->falls) {
        for (Vec3& a : f.axis) a = r.vec();
        f.offset = r.vec(), f.minZ = r.f32();
    }
    const size_t starts = r.u32();
    if (starts > r.left() / 14) return bad("it is cut");
    s->starts.resize(starts);
    for (FreeStart& p : s->starts) {
        p.feet = r.vec(), p.initial = r.u8() != 0;
        p.yaws.resize(r.u8());
        for (float& y : p.yaws) y = r.f32();
    }
    if (!r.good || s->starts.empty() || !w->any()) return bad("it is cut");
    return s;
}
