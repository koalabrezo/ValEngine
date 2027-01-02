#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr int kSize = 512;
    constexpr float kPi = 3.14159265f;
    constexpr ImU32 kInk = IM_COL32(10, 20, 28, 245), kFriend = IM_COL32(92, 245, 204, 255);
}

// Bake the walkable footprint once. Project all floors into the same plan and
// expand points by the player radius, so stairs and narrow openings stay legible.
void App::buildMinimap(const Ways& floor) {
    if (level.name == L"Ascent" && spikeView.mapArt()) {
        // Ascent_UIData maps world Y to U, -X to V. Rotate the artwork a quarter
        // turn for attacker-up, then use the same scale on both world axes.
        minimap.floor.view = spikeView.mapArt();
        minimap.floor.w = minimap.floor.h = 1024;
        minimap.native = true;
        minimap.scale = .00007f;
        minimap.center = {(.573242f - .5f) / minimap.scale, (.5f - .813895f) / minimap.scale, 0};
        return;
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
        for (int row = y - span; row <= y + span; ++row)
            std::fill_n(mask.begin() + row * kSize + x - span, 2 * span + 1, static_cast<unsigned char>(1));
    }
    // A small box filter smooths the steps of diagonal corridors. One texture
    // provides the interior, bright boundary and dark outside stroke together.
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
    if (!minimap.floor.view) return;
    HudArt& art = gameHud.art;
    ImDrawList* dl = art.list();
    const float unit = art.unit(), size = std::min(350.f, art.width() * .205f);
    const float radius = size * .5f;
    const ImVec2 origin{18, 38}, center{origin.x + radius, origin.y + radius};
    const auto px = [unit](ImVec2 v) { return ImVec2{v.x * unit, v.y * unit}; };
    const bool flip = team() && !team()->attacks();
    const float scale = size * minimap.scale * (flip ? -1.f : 1.f);
    const auto project = [&](Vec3 p) {
        const Vec3 d = p - minimap.center;
        return ImVec2{center.x + scale * d.x, center.y + scale * d.y};
    };
    const auto offset = [](ImVec2 p, float a, float length) {
        return ImVec2{p.x + length * std::cos(a), p.y + length * std::sin(a)};
    };
    dl->AddCircleFilled(px(center), radius * unit, IM_COL32(9, 20, 29, 158), 96);
    dl->AddCircle(px(center), radius * unit, IM_COL32(208, 235, 238, 120), 96, 1.25f * unit);
    for (int i = 0; i < 32; ++i) {
        const float a = float(i) * kPi / 16;
        dl->AddLine(px(offset(center, a, radius - (i % 8 ? 3 : 8))), px(offset(center, a, radius)),
            IM_COL32(220, 247, 247, 150), unit);
    }
    if (minimap.native) art.tilted(&minimap.floor, center, {size, size}, flip ? -kPi / 2 : kPi / 2, {1, 1, 1, .94f});
    else art.image(&minimap.floor, origin, {size, size}, {}, flip, flip);
    for (const auto& site : minimap.sites) {
        const auto a = project(flip ? site.to : site.from), b = project(flip ? site.from : site.to);
        dl->AddRectFilled(px(a), px(b), IM_COL32(103, 241, 209, 80));
        dl->AddRect(px(a), px(b), IM_COL32(156, 255, 227, 220));
        const ImVec2 label = project((site.from + site.to) * .5f);
        art.centered(HudArt::Bold, 14, {label.x, a.y - 12}, site.name, {}, {0, 0, 0, .95f});
    }
    const auto arrow = [&](Vec3 p, float heading, bool focus, const std::string& face) {
        const ImVec2 point = project(p);
        const float a = heading + (flip ? kPi : 0.f);
        if (focus) {
            const Vec3 eye = p + Vec3{0, 0, alive ? player.eye : bots.list[watching].j.eye};
            ImVec2 last;
            for (int j = 0; j <= 48; ++j) {
                const float angle = heading + (float(j) / 48 - .5f) * camera.fovH * kPi / 180;
                const Vec3 delta{std::cos(angle) * 4000, std::sin(angle) * 4000, 0};
                const auto hit = level.world().raycast(eye, eye + delta, true);
                const auto end = px(project(p + delta * (hit.found ? hit.t : 1)));
                if (j) dl->AddTriangleFilled(px(point), last, end, IM_COL32(202, 255, 243, 94));
                last = end;
            }
        }
        if (const auto* icon = art.find("face:" + face)) {
            const float r = focus ? 12.f : 9.f;
            const auto ink = focus ? IM_COL32_WHITE : kFriend;
            const auto v = px(point);
            dl->AddTriangleFilled(px(offset(point, a, r + 10)), px(offset(point, a - .48f, r)), px(offset(point, a + .48f, r)), ink);
            dl->AddCircleFilled(v, (r + 2) * unit, kInk, 28);
            dl->AddCircleFilled(v, r * unit, IM_COL32(20, 84, 79, 255), 28);
            dl->AddImageRounded((ImTextureID)(intptr_t)icon->view.Get(), px({point.x - r, point.y - r}),
                px({point.x + r, point.y + r}), {0, 0}, {1, 1}, IM_COL32_WHITE, r * unit);
            dl->AddCircle(v, r * unit, ink, 28, 1.6f * unit);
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
    // Report only an ally's current visual contact or a target in the
    // player's own viewport with line of sight. Do not expose AI guesses.
    float vp[16];
    cameraMatrix(camera, renderer.aspect(), vp);
    const auto sees = [&](size_t i, const Bot& b) {
        for (const auto& ally : bots.list)
            if (ally.alive && ally.ally && ally.foe == int(i) && ally.seesPlayer && ally.aware) return true;
        if (!alive || darkness() > .5f) return false;
        const Vec3 head = b.j.pos + Vec3{0, 0, b.j.eye};
        const auto coord = [&](int row) { return vp[row] * head.x + vp[row + 1] * head.y + vp[row + 2] * head.z + vp[row + 3]; };
        const float w = coord(12);
        return w > 0 && std::abs(coord(0)) < w && std::abs(coord(4)) < w && level.world().sees(camera.eye, head);
    };
    for (size_t i = 0; i < bots.list.size(); ++i) {
        const auto& b = bots.list[i];
        if (!b.alive) continue;
        if (b.ally) {
            if (int(i) != watching) {
                const auto* body = botRenderer.agents.at(b.agent);
                arrow(b.j.pos, b.yaw, false, body ? body->file : "");
            }
        } else if (night()) {
            dl->AddCircleFilled(px(project(b.j.pos)), 3.8f*unit, IM_COL32(255,60,92,255), 12);
        } else if (sees(i, b)) {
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
    else if (size_t(watching) < bots.list.size() && bots.list[watching].alive) {
        const auto& b = bots.list[watching];
        const auto* body = botRenderer.agents.at(b.agent);
        arrow(b.j.pos, b.yaw, true, body ? body->file : "");
    }
    if (night()) {
        const auto& g=*night();
        for (size_t j=1;j<g.trail.size();++j)
            dl->AddLine(px(project(g.trail[j-1])),px(project(g.trail[j])),IM_COL32(255,209,82,255),unit*2.7f);
        art.diamond(project(g.relays[g.zone].pos),9,{0,1,.8f},true);
        if(g.parcel) art.diamond(project(*g.parcel),8,{.35f,.86f,1},true);
        for(Vec3 p:g.samples) art.diamond(project(p),5,{.7f,.36f,1},true);
        art.diamond(project(night()->box),6,{1,.63f,.12f},true);
        return;
    }
    if (dm()) {
        for (const auto& pack : dm()->packs()) {
            const auto q = project(pack.point);
            art.rect({q.x - 3, q.y - 1}, {6, 2}, {.1f, 1, .55f});
            art.rect({q.x - 1, q.y - 3}, {2, 6}, {.1f, 1, .55f});
        }
        return;
    }
    if (const auto spike = team()->knownSpike()) {
        auto v = project(*spike);
        if (team()->carrying()) v.x += 17;
        if (spikeHere()) dl->AddCircle(px(v), (11 + 3 * std::sin(float(time) * 5)) * unit, IM_COL32(255, 97, 81, 240), 24);
        dl->AddCircleFilled(px(v), 9 * unit, kInk, 24);
        art.image("spike", {v.x - 7, v.y - 7}, {14, 14}, spikeHere() ? HudColor{1, .12f, .09f} : HudColor{1, .69f, .08f});
    }
}
