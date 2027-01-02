#include "game/abilities/wall_mesh.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr size_t kMostFeet = 4096;  // more than any line of the game: 4500 / 125 + 1

    float flat(const Vec3& a, const Vec3& b) { return std::hypot(b.x - a.x, b.y - a.y); }
    bool finite(const Vec3& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
}

WallMesh buildWall(const std::vector<Vec3>& feet, const WallShape& s) {
    WallMesh m;
    if (feet.size() < 2 || feet.size() > kMostFeet || !(s.high > 0) || !std::all_of(feet.begin(), feet.end(), finite)) return m;
    std::vector<float> at{0};  // distance of each foot along the line
    for (size_t i = 1; i < feet.size(); i++) at.push_back(at.back() + flat(feet[i - 1], feet[i]));
    const float length = at.back();
    if (length < 1e-3f) return m;
    m.length = length;
    const float end = std::clamp(s.endBand, 0.f, length / 2), top = std::clamp(s.topBand, 0.f, s.high);
    const int pieces = std::clamp(s.pieces, 1, 16);

    // the columns: the feet, the pieces between them and where the border of the ends begins
    std::vector<float> columns;
    for (size_t i = 0; i + 1 < feet.size(); i++)
        for (int k = 0; k < pieces; k++) columns.push_back(at[i] + (at[i + 1] - at[i]) * float(k) / float(pieces));
    columns.push_back(length);
    columns.push_back(end);
    columns.push_back(length - end);
    std::sort(columns.begin(), columns.end());
    columns.erase(std::unique(columns.begin(), columns.end(), [](float a, float b) { return b - a < 1e-3f; }), columns.end());
    std::vector<float> rows{0};
    if (top > 0 && top < s.high) rows.push_back(s.high - top);
    rows.push_back(s.high);

    size_t seg = 0;
    for (float d : columns) {
        while (seg + 2 < feet.size() && at[seg + 1] < d) seg++;
        const float span = at[seg + 1] - at[seg], u = span > 1e-6f ? std::clamp((d - at[seg]) / span, 0.f, 1.f) : 0;
        const Vec3 foot = feet[seg] + (feet[seg + 1] - feet[seg]) * u;
        // level, along the piece it is on; on a foot, between the two pieces that meet there
        const Vec3 before = feet[seg], after = feet[seg + 1];
        Vec3 way{after.x - before.x, after.y - before.y, 0};
        if (u >= 1 && seg + 2 < feet.size()) way = way + Vec3{feet[seg + 2].x - after.x, feet[seg + 2].y - after.y, 0};
        if (u <= 0 && seg > 0) way = way + Vec3{before.x - feet[seg - 1].x, before.y - feet[seg - 1].y, 0};
        const float n = std::hypot(way.x, way.y);
        way = n > 1e-6f ? way * (1 / n) : Vec3{1, 0, 0};
        for (float h : rows) {
            WallVertex v;
            v.pos = foot + Vec3{0, 0, h};
            v.tangent = way;
            v.normal = {-way.y, way.x, 0};
            const float toEnd = std::min(d, length - d);
            const float uv[4][2] = {{float(seg) + u, 1 - h / s.high}, {d, h}, {toEnd, s.high - h}, {toEnd, s.high - h}};
            std::copy(&uv[0][0], &uv[0][0] + 8, &v.uv[0][0]);
            m.v.push_back(v);
        }
    }
    const size_t tall = rows.size();
    for (size_t c = 0; c + 1 < columns.size(); c++) {
        const float middle = (columns[c] + columns[c + 1]) / 2;
        for (size_t r = 0; r + 1 < tall; r++) {
            const bool inside = middle > end && middle < length - end && rows[r + 1] <= s.high - top + 1e-3f && top < s.high;
            const uint32_t a = uint32_t(c * tall + r), b = uint32_t((c + 1) * tall + r);
            auto& to = inside ? m.inner : m.rim;
            to.insert(to.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return m;
}
