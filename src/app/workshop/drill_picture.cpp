#include "app/workshop/drill_picture.h"
#include "app/menu/menu_kit.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kLeast = .26f;  // of the minimap, across: closer than this, one cannot tell which place it is
    constexpr float kAround = .15f;  // left free on each side, of the picture
}

bool drawDrillPicture(HudArt& art, const DrillPlan& plan, ImVec2 at, ImVec2 size, float light) {
    const Minimap* const map = art.minimap(plan.map);
    const HudImage* const image = map ? art.find("minimap:" + plan.map) : nullptr;
    if (!image || image->w <= 0 || image->h <= 0 || size.x <= 0 || size.y <= 0) return false;

    // everything of the drill is seen, and the middle of it is the middle of the picture
    ImVec2 least = map->at(plan.start), most = least;
    const auto reaches = [&](const Vec3& place) {
        const ImVec2 p = map->at(place);
        least = {std::min(least.x, p.x), std::min(least.y, p.y)};
        most = {std::max(most.x, p.x), std::max(most.y, p.y)};
    };
    for (const DrillSpot& s : plan.spots) {
        reaches(s.pos);
        if (s.opens) reaches(*s.opens);
        for (const Vec3& p : s.path) reaches(p);
    }
    if (plan.spike) reaches(plan.spike->pos);
    const float shape = size.x / size.y * image->h / image->w;  // of the picture, in parts of the minimap
    const float wide = std::max({(most.x - least.x) / (1 - 2 * kAround), (most.y - least.y) / (1 - 2 * kAround) * shape, kLeast * std::max(shape, 1.f)}), high = wide / shape;
    // no further than the minimap goes, when it is larger than what is seen
    const auto from = [](float a, float b, float seen) { return seen < 1 ? std::clamp((a + b - seen) / 2, 0.f, 1 - seen) : (1 - seen) / 2; };
    const ImVec2 corner{from(least.x, most.x, wide), from(least.y, most.y, high)};

    const float unit = art.unit();
    ImDrawList* const list = art.list();
    const ImVec2 a{at.x * unit, at.y * unit}, b{(at.x + size.x) * unit, (at.y + size.y) * unit};
    const auto seen = [&](ImVec2 p) { return ImVec2{at.x + (p.x - corner.x) / wide * size.x, at.y + (p.y - corner.y) / high * size.y}; };  // in units
    const auto onScreen = [&](const Vec3& place) { const ImVec2 p = seen(map->at(place)); return ImVec2{p.x * unit, p.y * unit}; };
    list->PushClipRect(a, b, true);
    list->AddRectFilled(a, b, MenuKit::dark().packed());
    const ImVec2 first = seen({0, 0}), last = seen({1, 1});
    art.image(image, first, {last.x - first.x, last.y - first.y}, {.62f * light, .62f * light, .62f * light, 1});

    const float mark = std::clamp(size.y * .026f, 2.8f, 11.f) * unit, line = std::max(mark * .28f, 1.f);
    const ImU32 red = MenuKit::red().packed(), trail = MenuKit::red(.65f).packed(), edge = MenuKit::dark(.9f).packed(), green = MenuKit::green().packed();
    for (const DrillSpot& s : plan.spots) {  // under every mark
        ImVec2 p = onScreen(s.pos);
        const auto goes = [&](const Vec3& to) { const ImVec2 q = onScreen(to); list->AddLine(p, q, trail, line); p = q; };
        if (s.opens) goes(*s.opens);
        for (const Vec3& to : s.path) goes(to);
    }
    for (const DrillSpot& s : plan.spots) {
        const ImVec2 p = onScreen(s.pos);
        list->AddCircleFilled(p, mark + line, edge);
        list->AddCircleFilled(p, mark, red);
    }
    if (const HudImage* spike = plan.spike ? art.find("spike_planted") : nullptr) {
        const ImVec2 p = seen(map->at(plan.spike->pos));
        const float tall = mark / unit * 4.2f, across = spike->h > 0 ? tall * spike->w / spike->h : tall;
        art.image(spike, {p.x - across / 2, p.y - tall / 2}, {across, tall}, MenuKit::cream());
    }
    // the player: an arrow to where it looks. What is ahead on the map is found as any other place, whichever way the minimap is turned
    const ImVec2 p = onScreen(plan.start), ahead = onScreen({plan.start.x + std::cos(plan.yaw) * 100, plan.start.y + std::sin(plan.yaw) * 100, plan.start.z});
    const float length = std::max(std::hypot(ahead.x - p.x, ahead.y - p.y), 1e-4f), x = (ahead.x - p.x) / length, y = (ahead.y - p.y) / length;
    const auto arrow = [&](float r, ImU32 color) {
        const ImVec2 tip{p.x + x * r * 1.5f, p.y + y * r * 1.5f}, left{p.x - x * r + y * r, p.y - y * r - x * r}, right{p.x - x * r - y * r, p.y - y * r + x * r}, back{p.x - x * r * .45f, p.y - y * r * .45f};
        list->AddTriangleFilled(tip, left, back, color);
        list->AddTriangleFilled(tip, back, right, color);
    };
    arrow(mark * 1.9f + line * 2, edge);
    arrow(mark * 1.9f, green);
    list->PopClipRect();
    return true;
}
