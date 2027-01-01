#include "engine/core/file_reader.h"
#include "engine/render/model.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace {
    void readParts(FileReader& l, MapCpu& m) {
        m.parts.resize(l.count(76));
        for (size_t k = 0; k < m.parts.size(); k++) {
            PartCpu& p = m.parts[k];
            p.name = l.text();
            p.opens = l.one<Vec3>();
            for (float* v : {&p.openTime, &p.closeTime, &p.wait, &p.life}) *v = l.one<float>();
            p.touch = l.one<int>() != 0;
            p.door = l.one<int>() != 0;
            p.hasSwitch = l.one<int>() != 0;
            l.copy(p.switchAt, 64);
            p.place = {p.switchAt[12], p.switchAt[13], p.switchAt[14]};
            const auto pieceAt = [&](int i, int least) {
                if (i < least || i >= int(m.pieces.size())) throw std::runtime_error("bad piece of a part");
                return i;
            };
            p.lamp = pieceAt(l.one<int>(), -1);
            p.lever = pieceAt(l.one<int>(), -1);
            p.pivot = l.one<Vec3>();
            p.axis = l.one<Vec3>();
            p.leverTurn = l.one<float>();
            p.leverTime = l.one<float>();
            l.copy(p.at, 64);
            for (std::string* s : {&p.effect, &p.breaks, &p.starts, &p.ends}) *s = l.text();
            p.pieces.resize(l.count(8));
            for (PartCpu::Piece& i : p.pieces) {
                i.index = pieceAt(l.one<int>(), 0);
                i.showsLife = l.one<int>() != 0;
            }
            std::vector<std::array<Vec3, 3>> faces(l.count(38));
            if (faces.empty() || m.parts.size() > 200) throw std::runtime_error("bad part of the map");
            l.copy(faces.data(), faces.size() * 36);
            p.box = {faces[0][0], faces[0][0]};
            for (const auto& f : faces) {
                const int who = l.one<unsigned char>(), surface = l.one<unsigned char>();
                m.collision.add(f[0], f[1], f[2], who, surface, int(k));
                for (const Vec3& v : f) {
                    p.box.min = {std::min(p.box.min.x, v.x), std::min(p.box.min.y, v.y), std::min(p.box.min.z, v.z)};
                    p.box.max = {std::max(p.box.max.x, v.x), std::max(p.box.max.y, v.y), std::max(p.box.max.z, v.z)};
                }
            }
        }
        // the events come with the volume of each voice after them, so they are read one by one
        const size_t sounds = l.count(8);
        for (size_t k = 0; k < sounds; k++) {
            PartSound s;
            s.event = readEvent(l);
            s.curves.assign(s.event.voices.size(), std::vector<float>(41));
            for (auto& c : s.curves) l.copy(c.data(), 164);
            m.partSounds.push_back(std::move(s));
        }
    }

    Box boxOf(const MeshCpu& mesh, const PieceCpu& p) {
        Box b{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (const Vertex& v : mesh.v) {
            const float* m = p.m;
            const Vec3 q{v.p.x * m[0] + v.p.y * m[4] + v.p.z * m[8] + m[12], v.p.x * m[1] + v.p.y * m[5] + v.p.z * m[9] + m[13],
                v.p.x * m[2] + v.p.y * m[6] + v.p.z * m[10] + m[14]};
            b.min = {std::min(b.min.x, q.x), std::min(b.min.y, q.y), std::min(b.min.z, q.z)};
            b.max = {std::max(b.max.x, q.x), std::max(b.max.y, q.y), std::max(b.max.z, q.z)};
        }
        return b;
    }

    // The doors of the rooms where the teleporters arrive. The file has them as still pieces, known by the name of their drawing. Each half
    // slides to its side; the room is on the +y side of them.
    std::vector<PartCpu> roomDoors(const MapCpu& m) {
        constexpr float kSlide = 262, kRoomWidth = 300, kOpensAt = 420, kStaysAt = 250, kTime = .45f;
        std::vector<PartCpu> doors;
        for (size_t k = 0; k < m.pieces.size(); k++) {
            const std::string& name = m.meshes[size_t(m.pieces[k].mesh)].name;
            const bool left = name.find("_TeleporterDoorA") != std::string::npos;
            if (!left && name.find("_TeleporterDoorB") == std::string::npos) continue;
            PartCpu p;
            p.name = name;
            p.sensor = true;
            p.opens = {left ? -kSlide : kSlide, 0, 0};
            p.openTime = p.closeTime = kTime;
            p.pieces = {{int(k), false}};
            p.box = boxOf(m.meshes[size_t(m.pieces[k].mesh)], m.pieces[k]);
            const float x = left ? p.box.max.x : p.box.min.x, y = p.box.max.y;
            p.inside = {{x - kRoomWidth, y, p.box.min.z - 50}, {x + kRoomWidth, y + kOpensAt, p.box.max.z}};
            p.around = {{p.inside.min.x, y - kStaysAt, p.inside.min.z}, p.inside.max};
            doors.push_back(std::move(p));
        }
        return doors;
    }

    bool holds(const Box& b, const std::array<Vec3, 3>& t) {
        constexpr float kRoom = 12;
        return std::all_of(t.begin(), t.end(), [&](const Vec3& v) {
            return v.x > b.min.x - kRoom && v.x < b.max.x + kRoom && v.y > b.min.y - kRoom && v.y < b.max.y + kRoom && v.z > b.min.z - kRoom
                && v.z < b.max.z + kRoom;
        });
    }
}

bool loadMap(const std::wstring& file, MapCpu& m, std::string& error) try {
    FileReader l;
    if (!readWhole(file, l.b)) {
        error = "could not open the map file";
        return false;
    }
    char mark[4];
    l.copy(mark, 4);
    if (std::memcmp(mark, kMapVersion, 4)) {
        error = "map file from another version; convert it again";
        return false;
    }
    m.sun = l.one<Vec3>();
    m.sunColor = l.one<Vec3>();
    m.indirectLight = l.one<Vec3>();
    l.copy(m.fog, 48);
    m.reflection.resize(l.count(4));
    for (size_t k = 0; k < m.reflection.size(); k++) {
        auto& q = m.reflection[k];
        q.resize(l.count(2));
        if (k > 7 || q.size() != (size_t(128) >> k) * (size_t(128) >> k) * 24)
            throw std::runtime_error("bad reflection");
        l.copy(q.data(), q.size() * 2);
    }
    m.spawnPoints.resize(l.count(16));
    for (auto& i : m.spawnPoints) {
        i.pos = l.one<Vec3>();
        i.yaw = l.one<float>();
    }
    readMaterials(l, m.textures, m.materials);
    for (auto& a : m.materials) l.copy(a.x, 80);
    const int nt = int(m.textures.size());
    m.meshes.resize(l.count(16));
    for (auto& a : m.meshes) {
        a.name = l.text();
        const int nv = l.one<int>(), ni = l.one<int>(), ns = l.one<int>();
        const size_t remaining = l.b.size() - l.p;
        if (nv < 0 || ni < 0 || ns < 0 || size_t(nv) * 40 + size_t(ni) * 4 + size_t(ns) * 12 > remaining)
            throw std::runtime_error("bad mesh");
        a.v.resize(nv);
        l.copy(a.v.data(), a.v.size() * sizeof(Vertex));
        a.i.resize(ni);
        l.copy(a.i.data(), a.i.size() * 4);
        a.s.resize(ns);
        l.copy(a.s.data(), a.s.size() * sizeof(SectionCpu));
        for (auto& s : a.s)
            if (s.start < 0 || s.total < 0 || s.start > ni - s.total) throw std::runtime_error("bad section");
    }
    m.colors.resize(l.count(4));
    l.copy(m.colors.data(), m.colors.size() * 4);
    m.pieces.resize(l.count(164));
    for (auto& a : m.pieces) {
        a.mesh = l.one<int>();
        l.copy(a.m, 64);
        a.materials.resize(l.count(4));
        l.copy(a.materials.data(), a.materials.size() * 4);
        a.surfaces.resize(a.materials.size());
        l.copy(a.surfaces.data(), a.surfaces.size());
        a.colors = l.one<int>();
        a.light = l.one<int>();
        a.shadow = l.one<int>();
        l.copy(a.lightDecal, 80);
        if (a.mesh < 0 || a.mesh >= int(m.meshes.size())) throw std::runtime_error("bad part");
        if (a.light < -1 || a.light >= nt || a.shadow < -1 || a.shadow >= nt || a.colors < -1
            || (a.colors >= 0 && a.colors + m.meshes[a.mesh].v.size() > m.colors.size()))
            throw std::runtime_error("bad part lighting");
        for (int k : a.materials)
            if (k < 0 || k >= int(m.materials.size())) throw std::runtime_error("bad part material");
    }
    std::vector<PartCpu> doors = roomDoors(m);
    struct Face { size_t door; std::array<Vec3, 3> at; int who, surface; };
    std::vector<Face> ofDoors;  // they come after the parts of the file, which are still to read
    for (int only = 0; only < 3; only++) {
        std::vector<std::array<Vec3, 3>> ts(l.count(37));
        if (!ts.empty()) l.copy(ts.data(), ts.size() * 36);
        std::vector<unsigned char> ps(ts.size());
        if (!ps.empty()) l.copy(ps.data(), ps.size());
        m.collision.expect(ts.size());
        for (size_t i = 0; i < ts.size(); i++) {
            const auto door = std::find_if(doors.begin(), doors.end(), [&](const PartCpu& p) { return holds(p.box, ts[i]); });
            if (door != doors.end()) ofDoors.push_back({size_t(door - doors.begin()), ts[i], only, ps[i]});
            else m.collision.add(ts[i][0], ts[i][1], ts[i][2], only, ps[i]);
        }
    }
    m.fallZones.resize(l.count(24));
    for (auto& q : m.fallZones) {
        q.min = l.one<Vec3>();
        q.max = l.one<Vec3>();
    }
    readParts(l, m);
    for (const Face& f : ofDoors) m.collision.add(f.at[0], f.at[1], f.at[2], f.who, f.surface, int(m.parts.size() + f.door));
    m.parts.insert(m.parts.end(), std::make_move_iterator(doors.begin()), std::make_move_iterator(doors.end()));
    m.collision.prepare();
    return true;
}

catch (const std::exception& e) {
    error = e.what();
    return false;
}
