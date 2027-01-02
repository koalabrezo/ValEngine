#include "game/maps/floor_picture.h"
#include <algorithm>
#include <cmath>

namespace {
    // The average around each pixel, r to each side: twice it is a soft brush.
    void blur(std::vector<float>& a, int w, int h, int r) {
        std::vector<float> b(a.size());
        for (int pass = 0; pass < 2; pass++) {
            const int n = pass ? h : w, lines = pass ? w : h, step = pass ? w : 1, next = pass ? 1 : w;
            for (int l = 0; l < lines; l++) {
                float sum = 0;
                const auto at = [&](int i) -> float { return i < 0 || i >= n ? 0 : a[size_t(l * next + i * step)]; };
                for (int i = -r; i <= r; i++) sum += at(i);
                for (int i = 0; i < n; i++) {
                    b[size_t(l * next + i * step)] = sum / float(2 * r + 1);
                    sum += at(i + r + 1) - at(i - r);
                }
            }
            a.swap(b);
        }
    }
    float smooth(float a, float b, float x) {
        const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }
}

FloorPicture pictureOf(const Ways& ways) {
    FloorPicture r;
    if (ways.empty()) return r;
    Vec3 low = ways.at(0), high = low;
    for (size_t i = 0; i < ways.size(); i++) {
        const Vec3& p = ways.at(int(i));
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    constexpr float kMargin = 300;
    constexpr int kMost = 4096;
    r.w = std::min(kMost, int((high.y - low.y + 2 * kMargin) / r.kPixel));
    r.h = std::min(kMost, int((high.x - low.x + 2 * kMargin) / r.kPixel));
    r.x = high.x + kMargin;
    r.y = low.y - kMargin;
    // one stands a step away from the walls: each point paints a bit more than its own place
    constexpr int kBrush = int((Ways::kEach / 2 + 20) / FloorPicture::kPixel);
    std::vector<float> floor(size_t(r.w) * size_t(r.h)), tall(floor.size());
    for (size_t i = 0; i < ways.size(); i++) {
        const Vec3& p = ways.at(int(i));
        const int cx = int((p.y - r.y) / r.kPixel), cy = int((r.x - p.x) / r.kPixel);
        const float z = high.z > low.z ? (p.z - low.z) / (high.z - low.z) : 0;
        for (int y = std::max(0, cy - kBrush); y <= std::min(r.h - 1, cy + kBrush); y++)
            for (int x = std::max(0, cx - kBrush); x <= std::min(r.w - 1, cx + kBrush); x++) {
                const size_t k = size_t(y) * size_t(r.w) + size_t(x);
                floor[k] = 1;
                tall[k] = std::max(tall[k], z);
            }
    }
    for (int k = 0; k < 2; k++) blur(floor, r.w, r.h, 1);
    for (int k = 0; k < 2; k++) blur(tall, r.w, r.h, 2);
    r.rgba.resize(floor.size() * 4);
    for (size_t k = 0; k < floor.size(); k++) {
        const float in = smooth(.35f, .6f, floor[k]), edge = in * (1 - smooth(.75f, .98f, floor[k]));
        const float shade = .36f + .2f * tall[k], c = shade + (.92f - shade) * edge;
        for (int i = 0; i < 3; i++) r.rgba[k * 4 + size_t(i)] = uint8_t(255 * std::min(1.f, c + (i == 2 ? .02f : 0.f)));
        r.rgba[k * 4 + 3] = uint8_t(255 * in * (.62f + .33f * edge));
    }
    return r;
}
