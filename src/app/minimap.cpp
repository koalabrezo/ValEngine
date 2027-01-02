#include "app/minimap.h"
#include "game/maps/callouts.h"
#include "game/ui/language.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
    constexpr float kPi = 3.14159265f, kHeard = 2200;  // cm: as the steps in Awareness
    constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255), kRed = IM_COL32(255, 70, 85, 255), kDark = IM_COL32(12, 18, 26, 255);
    ImU32 faded(ImU32 c, float a) { return (c & ~IM_COL32_A_MASK) | (ImU32(float(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.f, 1.f)) << IM_COL32_A_SHIFT); }
}

void Minimap::open(ID3D11Device* device, const std::string& map, std::shared_future<std::shared_ptr<const Ways>> ways) {
    close();
    if (Vec3 m; !siteMiddle(map, 'A', m)) return;  // not one of the maps of the game
    device_ = device;
    map_ = map;
    baking_ = std::async(std::launch::async, [ways = std::move(ways)] { return ways.valid() ? pictureOf(*ways.get()) : FloorPicture{}; });
}

void Minimap::close() {
    if (baking_.valid()) baking_.wait();
    baking_ = {};
    floor_ = {};
    image_ = {};
    picture_ = {};
    drawing_ = {};
    settled_ = false;
    marks_.clear();
    map_.clear();
}

bool Minimap::use(const std::filesystem::path& picture) {
    try {
        Bytes file;
        if (!readWhole(picture, file)) return false;
        MapPicture p = readMapPicture(std::move(file));
        drawing_.view = createTextures(device_, {p.texture}).front();
        p.texture = {};
        picture_ = std::move(p);
        return settled_ = true;
    } catch (const std::exception&) {
        return false;
    }
}

bool Minimap::ready() {
    using namespace std::chrono_literals;
    if (baking_.valid() && baking_.wait_for(0s) == std::future_status::ready) {
        floor_ = baking_.get();
        if (floor_.w > 0) {
            const D3D11_TEXTURE2D_DESC t{UINT(floor_.w), UINT(floor_.h), 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
            const D3D11_SUBRESOURCE_DATA pixels{floor_.rgba.data(), UINT(floor_.w) * 4, 0};
            P<ID3D11Texture2D> texture;
            if (SUCCEEDED(device_->CreateTexture2D(&t, &pixels, &texture))) device_->CreateShaderResourceView(texture.Get(), nullptr, &image_.view);
        }
        floor_.rgba = {};
    }
    return image_.view != nullptr;
}

void Minimap::watch(const World& world, const std::vector<Bot>& enemies, const Frame& f) {
    marks_.resize(enemies.size());
    const float half = std::cos(std::min(f.fov, 170.f) * .00872664626f);
    for (size_t i = 0; i < enemies.size(); i++) {
        const Bot& b = enemies[i];
        Mark& m = marks_[i];
        m.since += f.dt;
        if (!b.alive) {
            if (m.state == Mark::InSight || m.state == Mark::Last) m = {Mark::Dead, b.j.pos, 0, 0};
            if (m.since > kStays) m.state = Mark::Hidden;
            continue;
        }
        if (m.state == Mark::Dead) m.state = Mark::Hidden;  // it came back, somewhere else
        bool seen = false;
        if (f.alive) {
            const float x = b.j.pos.x - f.eye.x, y = b.j.pos.y - f.eye.y, away = std::hypot(x, y);
            if (away < 60 || (x * std::cos(f.yaw) + y * std::sin(f.yaw)) / away > half)
                for (const float tall : {150.f, 100.f, 30.f}) seen = seen || world.sees(f.eye, b.j.pos + Vec3{0, 0, std::min(tall, b.j.eye)});
        }
        if (seen) m = {Mark::InSight, b.j.pos, b.yaw, 0};
        else if (m.state == Mark::InSight) m.state = Mark::Last, m.since = 0;
        else if (m.since > kStays) m.state = Mark::Hidden;
    }
}

void Minimap::draw(HudArt& art, const World& world, const Settings& s, const Frame& f) {
    if (!ready()) return;
    const float u = art.unit(), radius = 138 * s.minimapSize, zoom = .034f * s.minimapZoom;  // units; units of the screen for each cm
    const bool whole = s.minimapCentered <= 0;
    const ImVec2 middle{(28 + radius) * u, (64 + radius) * u};
    const float turn = s.minimapRotates > 0 ? f.yaw : 0, c = std::cos(turn), n = std::sin(turn);
    const Vec3 center = whole ? Vec3{floor_.x - floor_.kPixel * float(floor_.h) / 2, floor_.y + floor_.kPixel * float(floor_.w) / 2, 0} : f.feet;
    const float scale = (whole ? 2 * radius / (floor_.kPixel * std::hypot(float(floor_.w), float(floor_.h))) * 1.12f : zoom) * u;
    const auto place = [&](const Vec3& p) {
        const float x = p.x - center.x, y = p.y - center.y;
        return ImVec2{middle.x + (y * c - x * n) * scale, middle.y - (x * c + y * n) * scale};
    };
    const auto back = [&](ImVec2 q) {
        const float right = (q.x - middle.x) / scale, up = (middle.y - q.y) / scale;
        return Vec3{center.x + up * c - right * n, center.y + up * n + right * c, 0};
    };
    const float edge = radius * u;
    // what is out of the circle stays on its edge
    const auto held = [&](ImVec2 q, float inside) {
        const float x = q.x - middle.x, y = q.y - middle.y, away = std::hypot(x, y), most = edge - inside;
        return away <= most ? q : ImVec2{middle.x + x * most / away, middle.y + y * most / away};
    };
    ImDrawList* d = art.list();
    constexpr int kSides = 64;
    if (!whole) d->AddCircleFilled(middle, edge, IM_COL32(10, 16, 24, 90), kSides);
    const bool game = drawing_.view != nullptr;
    d->PushTexture(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>((game ? drawing_ : image_).view.Get()))));
    d->PrimReserve(kSides * 3, kSides * 3);
    const auto corner = [&](ImVec2 q) {
        const Vec3 p = back(q);
        d->PrimVtx(q, {std::clamp(game ? picture_.u(p) : floor_.u(p), 0.f, 1.f), std::clamp(game ? picture_.v(p) : floor_.v(p), 0.f, 1.f)}, IM_COL32(255, 255, 255, 235));
    };
    const auto rim = [&](int k) { return ImVec2{middle.x + edge * std::cos(2 * kPi * float(k) / kSides), middle.y + edge * std::sin(2 * kPi * float(k) / kSides)}; };
    for (int k = 0; k < kSides; k++) corner(middle), corner(rim(k)), corner(rim(k + 1));
    d->PopTexture();

    for (const char site : {'A', 'B', 'C'})
        if (Vec3 m; siteMiddle(map_, site, m)) {
            const ImVec2 q = place(m);
            if (std::hypot(q.x - middle.x, q.y - middle.y) < edge - 12 * u)
                art.centered(HudArt::Bold, 13 * std::sqrt(s.minimapSize), {q.x / u, q.y / u}, {site}, {1, .93f, .55f, .85f});
        }

    const ImVec2 me = held(place(f.feet), 8 * u);
    if (f.alive) {
        // what is in front, until the first wall
        constexpr int kRays = 40;
        constexpr float kFar = 3800;
        const float open = std::min(f.fov, 110.f) * .0174532925f;
        std::vector<ImVec2> ends;
        for (int k = 0; k <= kRays; k++) {
            const float a = f.yaw + open * (float(k) / kRays - .5f);
            const Vec3 to = f.eye + Vec3{std::cos(a), std::sin(a), 0} * kFar;
            const RayHit hit = world.raycast(f.eye, to);
            ends.push_back(held(place(f.eye + (to - f.eye) * (hit.found ? hit.t : 1.f)), 0));
        }
        d->PrimReserve(kRays * 3, kRays * 3);
        const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
        for (int k = 0; k < kRays; k++) {
            const auto fades = [&](ImVec2 q) { return faded(IM_COL32(255, 255, 255, 105), 1 - .85f * std::hypot(q.x - me.x, q.y - me.y) / (kFar * scale)); };
            d->PrimVtx(me, white, IM_COL32(255, 255, 255, 105));
            d->PrimVtx(ends[size_t(k)], white, fades(ends[size_t(k)]));
            d->PrimVtx(ends[size_t(k) + 1], white, fades(ends[size_t(k) + 1]));
        }
        if (f.loud && kHeard * scale < edge) d->AddCircle(me, kHeard * scale, IM_COL32(255, 255, 255, 110), kSides, 1.5f * u);
    }

    if (f.spike) {
        const ImVec2 q = held(place(*f.spike), 9 * u);
        const float r = 7 * u;
        d->AddQuadFilled({q.x, q.y - r}, {q.x + r, q.y}, {q.x, q.y + r}, {q.x - r, q.y}, kRed);
        d->AddQuad({q.x, q.y - r}, {q.x + r, q.y}, {q.x, q.y + r}, {q.x - r, q.y}, kDark, 1.5f * u);
    }
    const auto beak = [&](ImVec2 q, float yaw, float r, ImU32 color) {  // to where it looks
        const float a = yaw - turn;
        const ImVec2 ahead{std::sin(a), -std::cos(a)}, side{-ahead.y, ahead.x};
        d->AddTriangleFilled({q.x + ahead.x * r * 1.75f, q.y + ahead.y * r * 1.75f}, {q.x + side.x * r * .8f + ahead.x * r * .6f, q.y + side.y * r * .8f + ahead.y * r * .6f},
            {q.x - side.x * r * .8f + ahead.x * r * .6f, q.y - side.y * r * .8f + ahead.y * r * .6f}, color);
    };
    for (const Mark& m : marks_) {
        if (m.state == Mark::Hidden) continue;
        const ImVec2 raw = place(m.at), q = held(raw, 8 * u);
        const float shows = m.state == Mark::InSight ? 1 : std::clamp(kStays - m.since, 0.f, 1.f);
        if (m.state == Mark::Dead) {
            if (q.x != raw.x || q.y != raw.y) continue;
            const float r = 4.5f * u;
            d->AddLine({q.x - r, q.y - r}, {q.x + r, q.y + r}, faded(kRed, shows), 2.2f * u);
            d->AddLine({q.x - r, q.y + r}, {q.x + r, q.y - r}, faded(kRed, shows), 2.2f * u);
            continue;
        }
        const float r = 6.5f * u;
        if (m.state == Mark::InSight) beak(q, m.yaw, r, kRed);
        d->AddCircleFilled(q, r + 1.5f * u, faded(kDark, shows));
        if (m.state == Mark::InSight) d->AddCircleFilled(q, r, kRed);
        else {
            d->AddCircle(q, r, faded(kRed, shows), 0, 1.6f * u);
            art.centered(HudArt::Bold, 8, {q.x / u, q.y / u}, "?", {1, .28f, .33f, shows});
        }
    }
    const float r = 7 * u;
    if (f.alive) beak(me, f.yaw, r, kWhite);
    d->AddCircleFilled(me, r + 1.5f * u, kDark);
    d->AddCircleFilled(me, r, f.alive ? IM_COL32(95, 235, 190, 255) : IM_COL32(120, 130, 140, 255));
    if (s.minimapNames > 0)
        if (const char* name = calloutAt(map_, f.feet))
            art.text(HudArt::Medium, 12, {30, 38}, tr(name), {1, 1, 1, .95f}, {0, 0, 0, .5f});
}
