#include "engine/render/occlusion.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <emmintrin.h>
#include <execution>
#include <numeric>

namespace {
    constexpr float kNear = 5;  // the one of cameraMatrix
    constexpr float kSmallest = 1500;  // area of a triangle, in square centimeters, that is worth painting
    constexpr float kPieceSmallest = 40000;  // the same for all of the piece
    constexpr float kSeen = .002f;  // area of a triangle over the square of its distance, to paint it
    constexpr size_t kBunch = 8;  // fours of triangles
    constexpr uint32_t kRow = 16;  // bunches a thread takes at a time
    constexpr float kRoom = 1.003f;  // a wall never hides what touches it

    // of the four
    float lowest(__m128 v) {
        v = _mm_min_ps(v, _mm_movehl_ps(v, v));
        return _mm_cvtss_f32(_mm_min_ss(v, _mm_shuffle_ps(v, v, 1)));
    }
    float highest(__m128 v) {
        v = _mm_max_ps(v, _mm_movehl_ps(v, v));
        return _mm_cvtss_f32(_mm_max_ss(v, _mm_shuffle_ps(v, v, 1)));
    }
}

void Occlusion::addPiece(const std::vector<Vec3>& corners) {
    std::vector<float> area(corners.size() / 3);
    for (size_t i = 0; i < area.size(); i++) {
        const Vec3 n = cross(corners[i * 3 + 1] - corners[i * 3], corners[i * 3 + 2] - corners[i * 3]);
        area[i] = std::sqrt(dot(n, n)) * .5f;
    }
    float largest = 0;
    if (std::accumulate(area.begin(), area.end(), 0.f) >= kPieceSmallest) {
        Vec3 lo, hi;
        size_t lane = 4;
        for (size_t i = 0; i < area.size(); i++) {
            if (area[i] < kSmallest) continue;
            const Vec3* corner = &corners[i * 3];
            if (lane == 4) {
                if (bunches_.size() == start_.back() || fours_.size() - bunches_.back().from == kBunch) {
                    bunches_.push_back({{}, 0, {}, uint32_t(fours_.size())});
                    lo = hi = *corner;
                }
                fours_.push_back({{}, {-1, -1, -1, -1}});
                lane = 0;
            }
            Four& four = fours_.back();
            for (int k = 0; k < 3; k++) {
                const Vec3& p = corner[k];
                four.corner[k][0][lane] = p.x;
                four.corner[k][1][lane] = p.y;
                four.corner[k][2][lane] = p.z;
                lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
                hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            }
            four.area[lane++] = area[i];
            Bunch& b = bunches_.back();
            b.half = (hi - lo) * .5f;
            b.center = lo + b.half;
            b.largest = std::max(b.largest, area[i]);
            largest = std::max(largest, area[i]);
            triangles_++;
        }
    }
    largest_.push_back(largest);
    start_.push_back(uint32_t(bunches_.size()));
}

Occlusion::Corner Occlusion::project(const Vec3& p, float one) const {
    return {vp_[0] * p.x + vp_[1] * p.y + vp_[2] * p.z + vp_[3] * one, vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7] * one,
        vp_[12] * p.x + vp_[13] * p.y + vp_[14] * p.z + vp_[15] * one};
}

// Of four triangles, those that are large enough from here, turned to the camera and inside the view.
void Occlusion::paint(const Four& four, const Vec3& eye, float* image) const {
    struct Lanes { __m128 x, y, z; };
    const auto apart = [](const Lanes& a, const Lanes& b) { return Lanes{_mm_sub_ps(a.x, b.x), _mm_sub_ps(a.y, b.y), _mm_sub_ps(a.z, b.z)}; };
    const auto times = [](__m128 a, __m128 b, __m128 c, __m128 d) { return _mm_sub_ps(_mm_mul_ps(a, b), _mm_mul_ps(c, d)); };
    const auto along = [](const Lanes& a, const Lanes& b) { return _mm_add_ps(_mm_add_ps(_mm_mul_ps(a.x, b.x), _mm_mul_ps(a.y, b.y)), _mm_mul_ps(a.z, b.z)); };
    Lanes corner[3];
    for (int k = 0; k < 3; k++) corner[k] = {_mm_loadu_ps(four.corner[k][0]), _mm_loadu_ps(four.corner[k][1]), _mm_loadu_ps(four.corner[k][2])};
    const Lanes q = apart(corner[0], {_mm_set1_ps(eye.x), _mm_set1_ps(eye.y), _mm_set1_ps(eye.z)}), a = apart(corner[1], corner[0]),
        b = apart(corner[2], corner[0]);
    const Lanes n{times(a.y, b.z, a.z, b.y), times(a.z, b.x, a.x, b.z), times(a.x, b.y, a.y, b.x)};
    int left = _mm_movemask_ps(_mm_and_ps(_mm_cmpge_ps(_mm_loadu_ps(four.area), _mm_mul_ps(along(q, q), _mm_set1_ps(kSeen))),
        _mm_cmpgt_ps(along(n, q), _mm_setzero_ps())));
    if (!left) return;
    const __m128 closest = _mm_set1_ps(kNear), one = _mm_set1_ps(1), half = _mm_set1_ps(.5f);
    Lanes seen[3];  // z: how far
    int inside[3], out[4]{15, 15, 15, 15};
    for (int k = 0; k < 3; k++) {
        const auto line = [&](int i) {
            return _mm_add_ps(along(corner[k], {_mm_set1_ps(vp_[i]), _mm_set1_ps(vp_[i + 1]), _mm_set1_ps(vp_[i + 2])}), _mm_set1_ps(vp_[i + 3]));
        };
        seen[k] = {line(0), line(4), line(12)};
        const __m128 w = seen[k].z, less = _mm_sub_ps(_mm_setzero_ps(), w);
        inside[k] = _mm_movemask_ps(_mm_cmpge_ps(w, closest));
        out[0] &= _mm_movemask_ps(_mm_cmpgt_ps(seen[k].x, w));
        out[1] &= _mm_movemask_ps(_mm_cmplt_ps(seen[k].x, less));
        out[2] &= _mm_movemask_ps(_mm_cmpgt_ps(seen[k].y, w));
        out[3] &= _mm_movemask_ps(_mm_cmplt_ps(seen[k].y, less));
    }
    left &= (inside[0] | inside[1] | inside[2]) & ~(out[0] | out[1] | out[2] | out[3]);
    if (!left) return;
    const auto place = [&](const Lanes& p, float* x, float* y, float* z) {
        _mm_storeu_ps(x, _mm_mul_ps(_mm_mul_ps(_mm_add_ps(_mm_div_ps(p.x, p.z), one), half), _mm_set1_ps(kWide)));
        _mm_storeu_ps(y, _mm_mul_ps(_mm_mul_ps(_mm_sub_ps(one, _mm_div_ps(p.y, p.z)), half), _mm_set1_ps(kHigh)));
        _mm_storeu_ps(z, _mm_div_ps(closest, p.z));
    };
    float x[3][4], y[3][4], z[3][4];
    for (int k = 0; k < 3; k++) place(seen[k], x[k], y[k], z[k]);
    const int whole = inside[0] & inside[1] & inside[2];
    for (int lane = 0; lane < 4; lane++) {
        if (!(left & 1 << lane)) continue;
        if (whole & 1 << lane) {
            const float px[4]{x[0][lane], x[1][lane], x[2][lane], x[0][lane]}, py[4]{y[0][lane], y[1][lane], y[2][lane], y[0][lane]},
                pz[3]{z[0][lane], z[1][lane], z[2][lane]};
            fill(px, py, pz, 3, image);
            continue;
        }
        // through the near plane: what is left of it has three or four corners
        float cx[3][4], cy[3][4], cw[3][4], qx[4]{}, qy[4]{}, qw[4]{1, 1, 1, 1};
        for (int k = 0; k < 3; k++) {
            _mm_storeu_ps(cx[k], seen[k].x);
            _mm_storeu_ps(cy[k], seen[k].y);
            _mm_storeu_ps(cw[k], seen[k].z);
        }
        int corners = 0;
        const auto add = [&](float ax, float ay, float aw) {
            qx[corners] = ax;
            qy[corners] = ay;
            qw[corners++] = aw;
        };
        for (int k = 0; k < 3; k++) {
            const Corner c{cx[k][lane], cy[k][lane], cw[k][lane]}, d{cx[(k + 1) % 3][lane], cy[(k + 1) % 3][lane], cw[(k + 1) % 3][lane]};
            if (c.w >= kNear) add(c.x, c.y, c.w);
            if ((c.w >= kNear) != (d.w >= kNear)) {
                const float t = (kNear - c.w) / (d.w - c.w);
                add(c.x + (d.x - c.x) * t, c.y + (d.y - c.y) * t, kNear);
            }
        }
        float px[4], py[4], pz[4];
        place({_mm_loadu_ps(qx), _mm_loadu_ps(qy), _mm_loadu_ps(qw)}, px, py, pz);
        if (corners == 3) px[3] = px[0], py[3] = py[0];
        fill(px, py, pz, corners, image);
    }
}

// The points whose middle is inside keep the nearest depth. Three or four corners; with three, the last one repeats the first.
void Occlusion::fill(const float* x, const float* y, const float* z, int n, float* image) {
    const __m128 half = _mm_set1_ps(.5f), sx = _mm_loadu_ps(x), sy = _mm_loadu_ps(y);
    // the first line of points whose middle is at the height of each corner or under it
    const __m128 height = _mm_sub_ps(_mm_min_ps(_mm_max_ps(sy, _mm_set1_ps(-1)), _mm_set1_ps(kHigh + 1)), half),
        whole = _mm_cvtepi32_ps(_mm_cvttps_epi32(height));
    const __m128 row = _mm_add_ps(whole, _mm_and_ps(_mm_cmplt_ps(whole, height), _mm_set1_ps(1)));
    const int r0 = std::max(int(lowest(row)), 0), r1 = std::min(int(highest(row)), kHigh);
    if (r0 >= r1) return;
    const float nearest = *std::max_element(z, z + n);
    // the depth over the image is a plane, taken from the largest triangle of the corners
    float det = 0;
    int second = 1;
    for (int k = 1; k + 1 < n; k++)
        if (const float d = (x[k] - x[0]) * (y[k + 1] - y[0]) - (x[k + 1] - x[0]) * (y[k] - y[0]); std::fabs(d) > std::fabs(det)) {
            det = d;
            second = k;
        }
    if (std::fabs(det) < 6) return;  // three points of the image
    const float x1 = x[second] - x[0], y1 = y[second] - y[0], z1 = z[second] - z[0], x2 = x[second + 1] - x[0],
        y2 = y[second + 1] - y[0], z2 = z[second + 1] - z[0], zx = (z1 * y2 - z2 * y1) / det, zy = (x1 * z2 - x2 * z1) / det;
    // the farthest the triangle goes inside each point
    const float base = z[0] + zx * (.5f - x[0]) + zy * (.5f - y[0]) - (std::fabs(zx) + std::fabs(zy)) * .5f;
    // each side goes from a corner to the next: where it starts and ends, from top to bottom, and where it crosses each line of points
    const auto next = [](const __m128& v) { return _mm_shuffle_ps(v, v, _MM_SHUFFLE(0, 3, 2, 1)); };
    const auto pick = [](const __m128& which, const __m128& p, const __m128& q) { return _mm_or_ps(_mm_and_ps(which, p), _mm_andnot_ps(which, q)); };
    const __m128 ox = next(sx), oy = next(sy), rows = next(row), falls = _mm_cmplt_ps(sy, oy);
    const __m128 upX = pick(falls, sx, ox), upY = pick(falls, sy, oy), from = pick(falls, row, rows), until = pick(falls, rows, row);
    const __m128 slope = _mm_div_ps(_mm_sub_ps(pick(falls, ox, sx), upX), _mm_sub_ps(pick(falls, oy, sy), upY)),
        zero = _mm_add_ps(upX, _mm_mul_ps(_mm_sub_ps(half, upY), slope));
    const __m128 most = _mm_set1_ps(nearest), four = _mm_set1_ps(zx * 4), along = _mm_set1_ps(zx), steps = _mm_mul_ps(along, _mm_setr_ps(0, 1, 2, 3));
    for (int r = r0; r < r1; r++) {
        const __m128 here = _mm_set1_ps(float(r)), at = _mm_add_ps(zero, _mm_mul_ps(slope, here)),
            crosses = _mm_and_ps(_mm_cmpge_ps(here, from), _mm_cmplt_ps(here, until));
        const float lo = lowest(pick(crosses, at, _mm_set1_ps(1e9f))), hi = highest(pick(crosses, at, _mm_set1_ps(-1e9f)));
        if (hi < 0 || lo > kWide) continue;
        const int c0 = int(std::max(lo, 0.f) + .5f), c1 = std::min(kWide, int(std::min(hi, float(kWide)) + .5f));
        float* line = image + size_t(r) * kWide;
        const float start = base + zy * float(r);
        int c = c0;
        __m128 depth = _mm_add_ps(_mm_set1_ps(start + zx * float(c)), steps);
        for (; c + 4 <= c1; c += 4) {
            _mm_storeu_ps(line + c, _mm_max_ps(_mm_loadu_ps(line + c), _mm_min_ps(depth, most)));
            depth = _mm_add_ps(depth, four);
        }
        if (c >= c1) continue;
        // the last ones, up to three; there is room for the four after the last line too
        static constexpr float kCount[]{0, 1, 2, 3};
        const __m128 count = _mm_loadu_ps(kCount), inside = _mm_cmplt_ps(count, _mm_set1_ps(float(c1 - c)));
        depth = _mm_add_ps(_mm_set1_ps(start), _mm_mul_ps(along, _mm_add_ps(_mm_set1_ps(float(c)), count)));
        _mm_storeu_ps(line + c, _mm_max_ps(_mm_loadu_ps(line + c), _mm_and_ps(inside, _mm_min_ps(depth, most))));
    }
}

// Whether the box is not all on the other side of one of the sides of the view.
bool Occlusion::isInView(const Bunch& b) const {
    const auto reaches = [&](int line, float side) {
        const float *v = vp_ + line, *w = vp_ + 12, x = v[0] * side + w[0], y = v[1] * side + w[1], z = v[2] * side + w[2], o = v[3] * side + w[3];
        // as far as the corner that is the most inside
        return x * b.center.x + y * b.center.y + z * b.center.z + o + std::fabs(x) * b.half.x + std::fabs(y) * b.half.y + std::fabs(z) * b.half.z >= 0;
    };
    return reaches(0, 1) && reaches(0, -1) && reaches(4, 1) && reaches(4, -1);
}

bool Occlusion::isHidden(const TurnedBox& box, float width) const {
    const Corner o = project(box.center, 1), a = project(box.half[0], 0), b = project(box.half[1], 0), c = project(box.half[2], 0);
    const float closest = o.w - std::fabs(a.w) - std::fabs(b.w) - std::fabs(c.w);
    if (closest < kNear) return false;
    // four of its corners at once: those of one end of the third side, and then the others
    const __m128 i = _mm_setr_ps(-1, 1, -1, 1), j = _mm_setr_ps(-1, -1, 1, 1), one = _mm_set1_ps(1);
    __m128 lowX = _mm_set1_ps(1e9f), highX = _mm_set1_ps(-1e9f), lowY = lowX, highY = highX;
    for (const float end : {-1.f, 1.f}) {
        const auto at = [&](float Corner::* f) {
            const __m128 side = _mm_add_ps(_mm_set1_ps(o.*f), _mm_mul_ps(_mm_set1_ps(a.*f), i));
            return _mm_add_ps(_mm_add_ps(side, _mm_mul_ps(_mm_set1_ps(b.*f), j)), _mm_set1_ps(c.*f * end));
        };
        const __m128 w = _mm_div_ps(one, at(&Corner::w)), x = _mm_mul_ps(at(&Corner::x), w), y = _mm_mul_ps(at(&Corner::y), w);
        lowX = _mm_min_ps(lowX, x);
        highX = _mm_max_ps(highX, x);
        lowY = _mm_min_ps(lowY, y);
        highY = _mm_max_ps(highY, y);
    }
    const float x0 = lowest(lowX), x1 = highest(highX), y0 = lowest(lowY), y1 = highest(highY);
    if (x0 > 1 || x1 < -1 || y0 > 1 || y1 < -1) return true;
    // smaller than half a point of the real image
    if (std::max((x1 - x0), (y1 - y0) * kHigh / kWide) * .5f * width < .5f) return true;
    // one more point around: the walls are only right at the middle of each point
    const int c0 = std::max(0, int((x0 + 1) * .5f * kWide - 1)), c1 = std::min(kWide - 1, int((x1 + 1) * .5f * kWide + 1)),
        r0 = std::max(0, int((1 - y1) * .5f * kHigh - 1)), r1 = std::min(kHigh - 1, int((1 - y0) * .5f * kHigh + 1));
    const float z = kNear / closest * kRoom;
    const __m128 all = _mm_set1_ps(z);
    for (int r = r0; r <= r1; r++) {
        const float* line = &depth_[0][size_t(r) * kWide];
        int c4 = c0;
        for (; c4 + 3 <= c1; c4 += 4)
            if (_mm_movemask_ps(_mm_cmplt_ps(_mm_loadu_ps(line + c4), all))) return false;
        for (; c4 <= c1; c4++)
            if (line[c4] < z) return false;
    }
    return true;
}

void Occlusion::hide(const float vp[16], const Vec3& eye, float width, const std::vector<TurnedBox>& boxes, std::vector<char>& shown) {
    std::copy(vp, vp + 16, vp_);
    width_ = width;
    // one point of room around the image, for what only shows at its border
    for (int i = 0; i < 4; i++) {
        vp_[i] *= 1 - 2.f / kWide;
        vp_[4 + i] *= 1 - 2.f / kHigh;
    }
    near_.clear();
    for (size_t i = 0; i < largest_.size(); i++) {
        if (!shown[i] || largest_[i] <= 0) continue;
        const TurnedBox& b = boxes[i];
        const Vec3 d = b.center - eye, *h = b.half;
        const float away = std::max(0.f, std::sqrt(dot(d, d)) - std::sqrt(dot(h[0], h[0]) + dot(h[1], h[1]) + dot(h[2], h[2])));
        if (largest_[i] < away * away * kSeen) continue;
        for (uint32_t k = start_[i]; k < start_[i + 1]; k += kRow) near_.push_back({k, std::min(k + kRow, start_[i + 1])});
    }
    std::array<int, kParts> parts;
    std::iota(parts.begin(), parts.end(), 0);
    // whoever is free takes the next ones: nobody waits for a thread that starts late
    std::atomic<size_t> next{0};
    for (std::vector<float>& image : depth_) image.clear();
    const auto clean = [](std::vector<float>& image) { image.assign(size_t(kWide) * kHigh + 3, 0.f); };  // fill goes over the end
    std::for_each(std::execution::par, parts.begin(), parts.end(), [&](int part) {
        std::vector<float>& image = depth_[size_t(part)];
        for (size_t row; (row = next++) < near_.size();) {
            if (image.empty()) clean(image);
            for (uint32_t k = near_[row].first; k < near_[row].second; k++) {
                const Bunch& n = bunches_[k];
                const Vec3 e = n.center - eye,
                    out{std::max(0.f, std::fabs(e.x) - n.half.x), std::max(0.f, std::fabs(e.y) - n.half.y), std::max(0.f, std::fabs(e.z) - n.half.z)};
                if (n.largest < dot(out, out) * kSeen || !isInView(n)) continue;
                const size_t until = k + 1 < bunches_.size() ? bunches_[k + 1].from : fours_.size();
                for (size_t f = n.from; f < until; f++) paint(fours_[f], eye, image.data());
            }
        }
    });
    if (depth_[0].empty()) clean(depth_[0]);
    for (size_t part = 1; part < kParts; part++)
        for (size_t i = 0; i + 4 <= depth_[part].size(); i += 4)
            _mm_storeu_ps(&depth_[0][i], _mm_max_ps(_mm_loadu_ps(&depth_[0][i]), _mm_loadu_ps(&depth_[part][i])));
    std::for_each(std::execution::par, parts.begin(), parts.end(), [&](int part) {
        for (size_t i = shown.size() * size_t(part) / kParts; i < shown.size() * size_t(part + 1) / kParts; i++)
            if (shown[i] && isHidden(boxes[i], width)) shown[i] = 0;
    });
}
