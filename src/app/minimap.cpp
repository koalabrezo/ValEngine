#include "app/app.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace {
    constexpr int kSize = 512;
    constexpr float kPi = 3.14159265f;
    constexpr ImU32 kInk = IM_COL32(10, 20, 28, 245), kFriend = IM_COL32(92, 245, 204, 255);

    struct NativePlan { const wchar_t* map; float scale, xScalar, yScalar; };
    constexpr NativePlan kNativePlans[] = {
        {L"Ascent",   7.0e-5f, 0.813895f, 0.573242f},
        {L"Bonsai",   7.8e-5f, 0.842188f, 0.697578f},
        {L"Triad",    7.5e-5f, 1.093450f, 0.642728f},
        {L"Duality",  5.9e-5f, 0.576941f, 0.967566f},
        {L"Port",     7.2e-5f, 0.460214f, 0.304687f},
        {L"Foxtrot",  7.0e-5f, 0.465123f, 0.833078f},
        {L"Canyon",   7.8e-5f, 0.556952f, 1.155886f},
        {L"Pitt",     7.8e-5f, 0.480469f, 0.916016f},
        {L"Jam",      7.2e-5f, 0.454789f, 0.917752f},
        {L"Juliett",  7.8e-5f, 0.500000f, 0.515625f},
        {L"Infinity", 8.1e-5f, 0.500000f, 0.500000f},
        {L"Rook",     7.0e-5f, 0.526158f, 0.500000f},
        {L"Plummet",  7.5e-5f, 0.047401f, 0.978891f},
    };
}

// Bake the walkable footprint once, or bind the official VALORANT floating minimap texture when present.
void App::buildMinimap(const Ways& floor) {
    minimap.mapName = level.name;
    minimap.sites = spikeView.isReady() ? spikeView.sites(textOf(level.name)) : std::vector<BombSite>{};
    minimap.callouts.clear();
    {
        const std::string want = textOf(level.name);
        std::ifstream f(dataFolder / "callouts.txt");
        for (std::string line; std::getline(f, line);) {
            std::istringstream in(line);
            std::string map, name;
            Minimap::Callout c;
            if (std::getline(in, map, '\t') && map == want && std::getline(in, name, '\t')
                && (in >> c.prio >> c.lo.x >> c.lo.y >> c.lo.z >> c.hi.x >> c.hi.y >> c.hi.z)) {
                c.name = std::move(name);
                minimap.callouts.push_back(std::move(c));
            }
        }
    }
    minimap.native = false;
    minimap.floor = {};
    for (const auto& plan : kNativePlans) {
        if (level.name != plan.map) continue;
        if (const HudImage* img = gameHud.art.find("minimap:" + textOf(level.name)); img && img->view) {
            minimap.floor = *img;
            minimap.native = true;
            // MapUIData maps world Y to U, -X to V. Rotate the artwork a quarter
            // turn for attacker-up, then use the same scale on both world axes.
            minimap.scale = plan.scale;
            minimap.center = {(plan.yScalar - .5f) / minimap.scale, (.5f - plan.xScalar) / minimap.scale, 0};
            return;
        }
    }
    if (floor.empty()) return;
    Vec3 lo = floor.at(0), hi = lo;
    for (int i = 1; i < int(floor.size()); ++i) {
        const auto& p = floor.at(i);
        lo.x = std::min(lo.x, p.x);
        lo.y = std::min(lo.y, p.y);
        hi.x = std::max(hi.x, p.x);
        hi.y = std::max(hi.y, p.y);
    }
    minimap.center = (lo + hi) * .5f;
    float radius = Ways::kEach;
    for (int i = 0; i < int(floor.size()); ++i) {
        const Vec3 d = floor.at(i) - minimap.center;
        radius = std::max(radius, std::hypot(d.x, d.y));
    }
    minimap.scale = .46f / (radius + Ways::kEach);
    std::vector<unsigned char> mask(kSize * kSize);
    const float scale = minimap.scale * kSize;
    const int span = std::max(1, int(std::round(scale * Ways::kEach * .72f)));
    for (int i = 0; i < int(floor.size()); ++i) {
        const Vec3 d = floor.at(i) - minimap.center;
        const int x = int(std::round(kSize / 2 + scale * d.x)), y = int(std::round(kSize / 2 + scale * d.y));
        if (x < span || x >= kSize - span || y < span || y >= kSize - span) continue;
        for (int row = y - span; row <= y + span; ++row)
            std::fill_n(mask.begin() + row * kSize + x - span, 2 * span + 1, static_cast<unsigned char>(1));
    }
    std::vector<ImU32> pixels(mask.size());
    for (int y = 3; y < kSize - 3; ++y)
        for (int x = 3; x < kSize - 3; ++x) {
            const int at = y * kSize + x;
            int n = 0;
            for (int j = -3; j <= 3; ++j)
                for (int i = -3; i <= 3; ++i) n += mask[at + j * kSize + i];
            if (n >= 36) pixels[at] = IM_COL32(105, 127, 138, 220);
            else if (n >= 20) pixels[at] = IM_COL32(214, 233, 233, 235);
            else if (n >= 6) pixels[at] = IM_COL32(6, 15, 23, 205);
        }
    CD3D11_TEXTURE2D_DESC desc(DXGI_FORMAT_R8G8B8A8_UNORM, kSize, kSize, 1, 1,
        D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE);
    D3D11_SUBRESOURCE_DATA data{pixels.data(), kSize * sizeof(ImU32), 0};
    P<ID3D11Texture2D> texture;
    auto* dev = renderer.dev();
    if (SUCCEEDED(dev->CreateTexture2D(&desc, &data, &texture)))
        dev->CreateShaderResourceView(texture.Get(), nullptr, &minimap.floor.view);
}

void App::drawMinimap() {
    if (!level.hasMap || level.isMenu || level.isBackdrop || rhythm) return;
    if (minimap.mapName != level.name || !minimap.floor.view) {
        if (ways.valid() && ways.wait_for(std::chrono::seconds(0)) == std::future_status::ready && ways.get())
            buildMinimap(*ways.get());
        else
            buildMinimap(Ways{});
    }
    if (minimap.sites.empty() && spikeView.isReady()) minimap.sites = spikeView.sites(textOf(level.name));
    if (!minimap.floor.view) return;

    HudArt& art = gameHud.art;
    ImDrawList* dl = art.list();
    const float unit = art.unit();
    const float mapSize = std::clamp(settings.minimapSize, .5f, 1.2f);
    const float zoom = std::clamp(settings.minimapZoom, .5f, 1.f);
    const float size = std::min(360.f, art.width() * .205f) * mapSize;
    const float radius = size * .5f;
    const ImVec2 origin{18, 44}, center{origin.x + radius, origin.y + radius};
    const auto px = [unit](ImVec2 v) { return ImVec2{v.x * unit, v.y * unit}; };

    const bool rotateMode = settings.minimapFixed < .5f;
    const bool flip = !rotateMode && settings.minimapOrientation > .5f && (!drill || !drill->attacks());
    const Vec3 focusPos = player.pos;
    const float focusYaw = yaw;
    const bool centered = settings.minimapCentered > .5f;
    const float rotAngle = rotateMode ? (-focusYaw - kPi * .5f) : (flip ? kPi : 0.f);
    const float cosR = std::cos(rotAngle), sinR = std::sin(rotAngle);
    const float zoomMul = centered ? (zoom / .65f) : std::clamp(zoom / .72f, .72f, 1.45f);
    const float pxPerWorld = size * minimap.scale * zoomMul;
    const Vec3 viewOrigin = centered ? focusPos : minimap.center;

    const auto project = [&](Vec3 p) {
        const float dx = (p.x - viewOrigin.x) * pxPerWorld;
        const float dy = (p.y - viewOrigin.y) * pxPerWorld;
        return ImVec2{center.x + dx * cosR - dy * sinR, center.y + dx * sinR + dy * cosR};
    };
    const auto offset = [](ImVec2 p, float a, float length) {
        return ImVec2{p.x + length * std::cos(a), p.y + length * std::sin(a)};
    };

    // Subtle VALORANT radial dark fade + thin outer ring
    if (!minimap.native) {
        dl->AddCircleFilled(px(center), radius * unit, IM_COL32(9, 20, 29, 158), 96);
        dl->AddCircle(px(center), radius * unit, IM_COL32(208, 235, 238, 120), 96, 1.25f * unit);
    } else {
        for (int k = 0; k < 16; ++k) {
            const float r = radius * (1.f - float(k) / 16.f);
            dl->AddCircleFilled(px(center), r * unit, IM_COL32(8, 12, 16, 6), 72);
        }
        dl->AddCircle(px(center), radius * unit, IM_COL32(255, 255, 255, 58), 96, 1.15f * unit);
    }

    // Region / callout name centered above the minimap
    const int regionMode = int(settings.minimapRegionNames);
    const bool showRegions = regionMode == 2 || (regionMode == 1 && drill && drill->wait() > 0);
    if (showRegions) {
        std::string region;
        int bestPrio = -999999;
        for (const auto& c : minimap.callouts) {
            if (focusPos.x >= c.lo.x && focusPos.x <= c.hi.x && focusPos.y >= c.lo.y && focusPos.y <= c.hi.y
                && focusPos.z >= c.lo.z - 120.f && focusPos.z <= c.hi.z + 120.f && c.prio >= bestPrio) {
                bestPrio = c.prio;
                region = c.name;
            }
        }
        if (region.empty()) {
            for (const auto& site : minimap.sites) {
                const float x0 = std::min(site.from.x, site.to.x) - 350.f, x1 = std::max(site.from.x, site.to.x) + 350.f;
                const float y0 = std::min(site.from.y, site.to.y) - 350.f, y1 = std::max(site.from.y, site.to.y) + 350.f;
                if (focusPos.x >= x0 && focusPos.x <= x1 && focusPos.y >= y0 && focusPos.y <= y1) {
                    region = site.name + " Site";
                    break;
                }
            }
        }
        if (!region.empty())
            art.centered(HudArt::Bold, 14.5f, {center.x, origin.y - 22}, region, {1, 1, 1, .95f}, {0, 0, 0, .75f});
    }

    const bool clip = centered || zoomMul > 1.02f;
    struct ClipGuard { ImDrawList* d; bool on; ~ClipGuard() { if (on) d->PopClipRect(); } } clipGuard{dl, clip};
    if (clip) dl->PushClipRect(px(origin), px({origin.x + size, origin.y + size}), true);

    const ImVec2 mapCenter = project(minimap.center);
    const float mapDrawSize = size * zoomMul;
    if (!minimap.native) {
        art.tilted(&minimap.floor, mapCenter, {mapDrawSize, mapDrawSize}, rotAngle, {1, 1, 1, .94f});
    } else {
        art.tilted(&minimap.floor, mapCenter, {mapDrawSize, mapDrawSize}, rotAngle + kPi * .5f, {1, 1, 1, .96f});
    }

    struct SiteLabel { std::string name; Vec3 sum{}; int count = 0; float topY = 1e9f; };
    std::vector<SiteLabel> labels;
    for (const auto& site : minimap.sites) {
        const auto a = project(flip ? site.to : site.from), b = project(flip ? site.from : site.to);
        if (!minimap.native) {
            dl->AddRectFilled(px(a), px(b), IM_COL32(103, 241, 209, 80));
            dl->AddRect(px(a), px(b), IM_COL32(156, 255, 227, 220));
        }
        auto it = std::find_if(labels.begin(), labels.end(), [&](const SiteLabel& l) { return l.name == site.name; });
        if (it == labels.end()) labels.push_back({site.name, (site.from + site.to) * .5f, 1, std::min(a.y, b.y)});
        else {
            it->sum = it->sum + (site.from + site.to) * .5f;
            it->count++;
            it->topY = std::min(it->topY, std::min(a.y, b.y));
        }
    }
    if (showRegions) {
        for (const auto& l : labels) {
            const ImVec2 pos = project(l.sum * (1.f / float(l.count)));
            if (minimap.native) {
                if (const HudImage* letter = art.find("site:" + l.name))
                    art.image(letter, {pos.x - 10, pos.y - 10}, {20, 20}, {1, 1, 1, .92f});
                else
                    art.centered(HudArt::Bold, 15, {pos.x, pos.y - 8}, l.name, {0.20f, 0.23f, 0.21f, .92f}, {1, 1, 1, .35f});
            } else {
                art.centered(HudArt::Bold, 14, {pos.x, l.topY - 12}, l.name, {}, {0, 0, 0, .95f});
            }
        }
    }

    const bool showCones = settings.minimapCones > .5f;
    const auto arrow = [&](Vec3 p, float heading, bool focus, const std::string& face) {
        const ImVec2 point = project(p);
        const float a = heading + rotAngle;
        if (showCones) {
            const Vec3 eye = p + Vec3{0, 0, focus ? player.eye : 130.f};
            const int rays = focus ? 44 : 16;
            const float reach = focus ? 4200.f : 1800.f;
            const ImU32 coneCol = focus ? IM_COL32(236, 242, 244, 118) : IM_COL32(215, 235, 232, 46);
            ImVec2 last;
            for (int j = 0; j <= rays; ++j) {
                const float angle = heading + (float(j) / float(rays) - .5f) * camera.fovH * kPi / 180;
                const Vec3 delta{std::cos(angle) * reach, std::sin(angle) * reach, 0};
                const auto hit = level.world().raycast(eye, eye + delta, true);
                const auto end = px(project(p + delta * (hit.found ? hit.t : 1)));
                if (j) dl->AddTriangleFilled(px(point), last, end, coneCol);
                last = end;
            }
        }
        if (focus && alive && std::hypot(player.vel.x, player.vel.y) > 360.f && player.onGround) {
            dl->AddCircle(px(point), 2200.f * pxPerWorld * unit, IM_COL32(255, 255, 255, 58), 64, 1.f * unit);
        }
        if (const auto* icon = art.find("face:" + face)) {
            const float r = focus ? 11.f : 9.f;
            const auto ink = focus ? IM_COL32_WHITE : kFriend;
            const auto v = px(point);
            dl->AddTriangleFilled(px(offset(point, a, r + 9)), px(offset(point, a - .52f, r)), px(offset(point, a + .52f, r)), ink);
            dl->AddCircleFilled(v, (r + 1.5f) * unit, kInk, 28);
            dl->AddCircleFilled(v, r * unit, IM_COL32(20, 84, 79, 255), 28);
            dl->AddImageRounded((ImTextureID)(intptr_t)icon->view.Get(), px({point.x - r, point.y - r}),
                px({point.x + r, point.y + r}), {0, 0}, {1, 1}, IM_COL32_WHITE, r * unit);
            dl->AddCircle(v, r * unit, ink, 28, 1.7f * unit);
            return;
        }
        const float width = focus ? 10.f : 6.f;
        const auto tri = [&](float r, ImU32 color) {
            dl->AddTriangleFilled(px(offset(point, a, r * 1.35f)), px(offset(point, a + 2.4f, r)),
                px(offset(point, a - 2.4f, r)), color);
        };
        tri(width + 3, kInk);
        tri(width, focus ? IM_COL32_WHITE : kFriend);
    };

    float vp[16];
    cameraMatrix(camera, renderer.aspect(), vp);
    const auto sees = [&](const Bot& b) {
        if (!alive || darkness() > .5f) return false;
        const Vec3 head = b.j.pos + Vec3{0, 0, b.j.eye};
        const auto coord = [&](int row) { return vp[row] * head.x + vp[row + 1] * head.y + vp[row + 2] * head.z + vp[row + 3]; };
        const float w = coord(12);
        return w > 0 && std::abs(coord(0)) < w && std::abs(coord(4)) < w && level.world().sees(camera.eye, head);
    };
    for (const auto& b : bots.list) {
        if (!b.alive) continue;
        if (sees(b)) {
            const auto v = px(project(b.j.pos));
            dl->AddCircleFilled(v, 11.f * unit, kInk, 24);
            dl->AddCircleFilled(v, 9.5f * unit, IM_COL32(206, 47, 60, 255), 24);
            if (const auto* body = botRenderer.agents.at(b.agent)) {
                if (const auto* face = art.find("face:" + body->file)) {
                    const float r = unit * 8.5f;
                    dl->AddImageRounded((ImTextureID)(intptr_t)face->view.Get(), {v.x - r, v.y - r}, {v.x + r, v.y + r},
                        {0, 0}, {1, 1}, IM_COL32_WHITE, r);
                }
            }
            dl->AddCircle(v, 9 * unit, IM_COL32(255, 87, 94, 255), 24, 1.8f * unit);
        }
    }
    if (alive) arrow(player.pos, yaw, true, agentInUse);
    if (const Spike* s = spikeHere(); s && s->state() == Spike::Planted) {
        const auto v = project(s->pos());
        dl->AddCircle(px(v), (11 + 3 * std::sin(float(time) * 5)) * unit, IM_COL32(255, 97, 81, 240), 24);
        dl->AddCircleFilled(px(v), 9 * unit, kInk, 24);
        art.image("spike", {v.x - 7, v.y - 7}, {14, 14}, HudColor{1, .12f, .09f});
    }
}
