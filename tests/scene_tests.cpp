#include "engine/render/occlusion.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-52s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static std::vector<Vec3> sheet(const TurnedBox& b) {
    // the two largest faces are enough: the thin side is the first
    std::vector<Vec3> r;
    const Vec3 a = b.center - b.half[1] - b.half[2], c = b.center + b.half[1] - b.half[2], d = b.center + b.half[1] + b.half[2],
        e = b.center - b.half[1] + b.half[2];
    for (const Vec3& p : {a, c, d, a, d, e, a, d, c, a, e, d}) r.push_back(p);  // from both sides
    return r;
}

static TurnedBox upright(const Vec3& center, float x, float y, float z) { return {center, {{x, 0, 0}, {0, y, 0}, {0, 0, z}}}; }

// The same as Occlusion in the simplest way: every triangle and every point, one after the other.
static std::vector<char> plainly(const float vp[16], const Vec3& eye, float width, const std::vector<std::vector<Vec3>>& pieces,
    const std::vector<TurnedBox>& boxes) {
    constexpr int kWide = 256, kHigh = 144;
    constexpr float kNear = 5;
    struct Corner { float x, y, w; };
    const auto project = [&](const Vec3& p, float one) {
        const auto line = [&](int i, float room) { return vp[i] * room * p.x + vp[i + 1] * room * p.y + vp[i + 2] * room * p.z + vp[i + 3] * room * one; };
        return Corner{line(0, 1 - 2.f / kWide), line(4, 1 - 2.f / kHigh), line(12, 1)};
    };
    std::vector<float> depth(size_t(kWide) * kHigh);
    for (const auto& piece : pieces) {
        float whole = 0;
        const auto normal = [&](size_t i) { return cross(piece[i + 1] - piece[i], piece[i + 2] - piece[i]); };
        const auto area = [&](size_t i) { return std::sqrt(dot(normal(i), normal(i))) * .5f; };
        for (size_t i = 0; i < piece.size(); i += 3) whole += area(i);
        for (size_t i = 0; i < piece.size() && whole >= 40000; i += 3) {
            const Vec3 q = piece[i] - eye;
            if (area(i) < 1500 || area(i) < dot(q, q) * .002f || dot(normal(i), q) <= 0) continue;
            const Corner a[3] = {project(piece[i], 1), project(piece[i + 1], 1), project(piece[i + 2], 1)};
            float x[4], y[4], z[4], det = 0, nearest = 0;
            int n = 0, second = 1;
            const auto add = [&](float ax, float ay, float aw) {
                x[n] = (ax / aw + 1) * .5f * kWide;
                y[n] = (1 - ay / aw) * .5f * kHigh;
                z[n] = kNear / aw;
                nearest = std::max(nearest, z[n++]);
            };
            for (int k = 0; k < 3; k++) {
                const Corner &b = a[k], &c = a[(k + 1) % 3];
                if (b.w >= kNear) add(b.x, b.y, b.w);
                if ((b.w >= kNear) == (c.w >= kNear)) continue;
                const float t = (kNear - b.w) / (c.w - b.w);
                add(b.x + (c.x - b.x) * t, b.y + (c.y - b.y) * t, kNear);
            }
            for (int k = 1; k + 1 < n; k++)
                if (const float d = (x[k] - x[0]) * (y[k + 1] - y[0]) - (x[k + 1] - x[0]) * (y[k] - y[0]); std::fabs(d) > std::fabs(det)) {
                    det = d;
                    second = k;
                }
            if (std::fabs(det) < 6) continue;
            const float x1 = x[second] - x[0], y1 = y[second] - y[0], z1 = z[second] - z[0], x2 = x[second + 1] - x[0], y2 = y[second + 1] - y[0],
                z2 = z[second + 1] - z[0], zx = (z1 * y2 - z2 * y1) / det, zy = (x1 * z2 - x2 * z1) / det;
            for (int r = 0; r < kHigh; r++) {
                float lo = 1e9f, hi = -1e9f;
                for (int k = 0; k < n; k++) {
                    const int o = (k + 1) % n, up = y[k] < y[o] ? k : o, down = up == k ? o : k;
                    if (float(r) < y[up] - .5f || float(r) >= y[down] - .5f) continue;
                    const float slope = (x[down] - x[up]) / (y[down] - y[up]), at = x[up] + (.5f - y[up]) * slope + slope * float(r);
                    lo = std::min(lo, at);
                    hi = std::max(hi, at);
                }
                for (int c = 0; c < kWide; c++) {
                    if (float(c) + .5f <= lo || float(c) + .5f > hi) continue;
                    float& d = depth[size_t(r * kWide + c)];
                    const float middle = z[0] + zx * (float(c) + .5f - x[0]) + zy * (float(r) + .5f - y[0]);
                    d = std::max(d, std::min(middle - (std::fabs(zx) + std::fabs(zy)) * .5f, nearest));
                }
            }
        }
    }
    std::vector<char> shown;
    for (const TurnedBox& box : boxes) {
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, closest = 1e9f;
        for (int k = 0; k < 8; k++) {
            const float i = k & 1 ? 1.f : -1.f, j = k & 2 ? 1.f : -1.f, l = k & 4 ? 1.f : -1.f;
            const Corner c = project(box.center + box.half[0] * i + box.half[1] * j + box.half[2] * l, 1);
            closest = std::min(closest, c.w);
            x0 = std::min(x0, c.x / c.w);
            x1 = std::max(x1, c.x / c.w);
            y0 = std::min(y0, c.y / c.w);
            y1 = std::max(y1, c.y / c.w);
        }
        bool seen = closest < kNear;
        if (!seen && x0 <= 1 && x1 >= -1 && y0 <= 1 && y1 >= -1 && std::max(x1 - x0, (y1 - y0) * kHigh / kWide) * .5f * width >= .5f)
            for (int r = std::max(0, int((1 - y1) * .5f * kHigh - 1)); r <= std::min(kHigh - 1, int((1 - y0) * .5f * kHigh + 1)); r++)
                for (int c = std::max(0, int((x0 + 1) * .5f * kWide - 1)); c <= std::min(kWide - 1, int((x1 + 1) * .5f * kWide + 1)); c++)
                    seen |= depth[size_t(r * kWide + c)] < kNear / closest * 1.003f;
        shown.push_back(seen);
    }
    return shown;
}

int main() {
    // at the origin, looking at +x, 90 degrees wide
    const float ratio = 16.f / 9, vp[16] = {0, 1, 0, 0, 0, 0, ratio, 0, 0, 0, 0, 5, 1, 0, 0, 0};
    const auto see = [&](const std::vector<TurnedBox>& boxes, const std::vector<bool>& solid) {
        Occlusion o;
        for (size_t i = 0; i < boxes.size(); i++) o.addPiece(solid[i] ? sheet(boxes[i]) : std::vector<Vec3>{});
        std::vector<char> shown(boxes.size(), 1);
        o.hide(vp, {}, 1920, boxes, shown);
        return shown;
    };
    const TurnedBox wall = upright({500, 0, 0}, 0, 200, 200);
    auto r = see({wall, upright({1000, 0, 0}, 50, 50, 50), upright({1000, 380, 0}, 50, 50, 50), upright({300, 0, 0}, 20, 20, 20),
        upright({500, 0, 0}, 0, 40, 40), upright({1000, 3000, 0}, 50, 50, 50), upright({3000, 1500, 0}, .2f, .2f, .2f)},
        {true, false, false, false, false, false, false});
    verifies("a wall does not hide itself", r[0], 1, 1);
    verifies("behind the wall", r[1], 0, 0);
    verifies("half out of the wall", r[2], 1, 1);
    verifies("in front of the wall", r[3], 1, 1);
    verifies("a drawing on the wall", r[4], 1, 1);
    verifies("out of the image", r[5], 0, 0);
    verifies("too small to be seen", r[6], 0, 0);
    // walls anywhere, even through the camera: whoever can be reached by a clear ray stays
    std::mt19937 rng(7);
    const auto any = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    int wrong = 0, hidden = 0;
    for (int turn = 0; turn < 60; turn++) {
        std::vector<TurnedBox> boxes;
        std::vector<bool> solid;
        World world;
        for (int k = 0; k < 14; k++) {
            const float yaw = any(0, 3.14f), half = any(100, 500), high = any(100, 400);
            boxes.push_back({{any(-100, 2000), any(-1200, 1200), any(-200, 200)}, {{}, {std::cos(yaw) * half, std::sin(yaw) * half, 0}, {0, 0, high}}});
            solid.push_back(true);
            const auto s = sheet(boxes.back());
            for (size_t i = 0; i < s.size(); i += 3) world.add(s[i], s[i + 1], s[i + 2]);
        }
        world.prepare();
        for (int k = 0; k < 200; k++) {
            boxes.push_back(upright({any(200, 4000), any(-3000, 3000), any(-800, 800)}, any(5, 60), any(5, 60), any(5, 60)));
            solid.push_back(false);
        }
        const auto s = see(boxes, solid);
        for (size_t i = 14; i < boxes.size(); i++) {
            if (s[i]) continue;
            hidden++;
            const TurnedBox& b = boxes[i];
            for (int k = 0; k < 40; k++) {
                const Vec3 p = b.center + b.half[0] * any(-1, 1) + b.half[1] * any(-1, 1) + b.half[2] * any(-1, 1);
                if (std::fabs(p.y) > p.x * .999f || std::fabs(p.z) * ratio > p.x * .999f) continue;
                const float close = 5 / p.x;  // what is before the near plane is not drawn
                if (!world.raycast(p * close, p).found) {
                    wrong++;
                    break;
                }
            }
        }
    }
    verifies("hidden among the walls", float(hidden), 3000, 12000);
    // the only ones: seen through a slit thinner than one point of the small image
    verifies("hidden, but a clear ray reaches it", float(wrong), 0, 2);
    // the same as the plain way, with pieces of any number of triangles, from anywhere, with some of them through the camera
    int other = 0, covered = 0, changing = 0;
    for (int turn = 0; turn < 40; turn++) {
        const float yaw = any(0, 6.28f), c = std::cos(yaw), d = std::sin(yaw);
        const Vec3 eye{any(-900, 900), any(-900, 900), any(-200, 200)};
        const float turned[16] = {-d, c, 0, d * eye.x - c * eye.y, 0, 0, ratio, -ratio * eye.z, 0, 0, 0, 5, c, d, 0, -c * eye.x - d * eye.y};
        std::vector<std::vector<Vec3>> pieces;
        std::vector<TurnedBox> boxes;
        Occlusion o;
        for (int k = 0; k < 240; k++) {
            const Vec3 at{any(-3000, 3000), any(-3000, 3000), any(-400, 400)};
            const float large = k < 120 ? any(50, 500) : any(5, 60);
            boxes.push_back(upright(at, large, large, large));
            std::vector<Vec3> corners;
            for (int t = k < 120 ? int(any(0, 90)) : 0; t > 0; t--) {
                const Vec3 a = at + Vec3{any(-.5f, .5f), any(-.5f, .5f), any(-.5f, .5f)} * large;
                for (int i = 0; i < 3; i++) corners.push_back(a + Vec3{any(-.5f, .5f), any(-.5f, .5f), any(-.5f, .5f)} * large);
            }
            o.addPiece(corners);
            pieces.push_back(corners);
        }
        std::vector<char> shown(boxes.size(), 1), again = shown;
        o.hide(turned, eye, 1920, boxes, shown);
        o.hide(turned, eye, 1920, boxes, again);
        const auto expected = plainly(turned, eye, 1920, pieces, boxes), open = plainly(turned, eye, 1920, {}, boxes);
        changing += shown != again;
        for (size_t i = 0; i < boxes.size(); i++) {
            other += shown[i] != expected[i];
            covered += open[i] && !expected[i];
        }
    }
    verifies("hidden by pieces in the plain way", float(covered), 300, 3000);
    verifies("different from the plain way", float(other), 0, 0);
    verifies("different the second time", float(changing), 0, 0);
    // steps: a floor that has no type gives way to the one under it, and is the default one when there is none
    World steps;
    const auto floor = [&](float x, float z, int surface) { steps.add({x, 0, z}, {x, 100, z}, {x + 100, 0, z}, 0, surface); };
    floor(0, 0, 5);
    floor(200, 0, 5);
    floor(200, 4, World::kUntyped);
    floor(400, 0, World::kUntyped);
    steps.prepare();
    const auto under = [&](float x) {
        const RayHit h = steps.stepUnder({x, 20, 20}, {x, 20, -120}, 10);
        return h.found ? float(h.surface) : -1.f;
    };
    verifies("a step on metal", under(20), 5, 5);
    verifies("on a floor with no type over metal", under(220), 5, 5);
    verifies("on a floor with no type alone", under(420), 10, 10);
    verifies("on nothing", under(620), -1, -1);
    std::printf(failures ? "%d FAILURES\n" : "all good\n", failures);
    return failures != 0;
}
