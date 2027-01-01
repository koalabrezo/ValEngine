// The crosshair, with every option of the game: the preview, the profiles and the lines.
#include "app/app.h"
#include "app/crosshair_view.h"
#include "app/i18n/i18n.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
    void colorRows(MenuKit& kit, const char* name, int& color, unsigned& rgba, bool& own) {
        static const std::vector<std::string> kNames{"White", "Green", "Yellow Green", "Green Yellow", "Yellow", "Cyan", "Pink", "Red", "Custom"};
        std::vector<unsigned> samples(std::begin(kCrosshairColors), std::end(kCrosshairColors));
        samples.push_back(rgba >> 8);
        int q = own ? 8 : std::clamp(color, 0, 8);
        if (kit.dropdown(name, q, kNames, nullptr, samples)) {
            color = q;
            own = q == 8;
        }
        if (q != 8) return;
        kit.inside(true);
        kit.color("Custom Color", rgba);
        kit.inside(false);
    }

    void whole(MenuKit& kit, const char* name, float& v, int least, int most) { kit.slider(name, v, float(least), float(most), 0); }
    void real(MenuKit& kit, const char* name, float& v, float most) { kit.slider(name, v, 0, most, 3); }

    // Inner or outer lines.
    void lineRows(MenuKit& kit, const std::string& which, CrosshairLines& l, int longest, int farthest) {
        const auto name = [&](const char* what) { return which + what; };
        std::string title = which + " Lines";
        for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
        kit.section(title.c_str());
        ImGui::PushID(which.c_str());
        kit.onOff(("Show " + which + " Lines").c_str(), l.shows);
        if (l.shows) {
            real(kit, name(" Line Opacity").c_str(), l.opacity, 1);
            whole(kit, name(" Line Length").c_str(), l.length, 0, longest);
            if (kit.onOff("Independent Vertical Length", l.separate)) l.vertical = l.length;
            kit.inside(true);
            if (l.separate) whole(kit, name(" Line Length (Vertical)").c_str(), l.vertical, 0, 20);
            else l.vertical = l.length;
            kit.inside(false);
            whole(kit, name(" Line Thickness").c_str(), l.thickness, 0, 10);
            whole(kit, name(" Line Offset").c_str(), l.offset, 0, farthest);
            kit.onOff("Movement Error", l.movement);
            kit.inside(true);
            if (l.movement) real(kit, "Movement Error Multiplier", l.movementScale, 3);
            kit.inside(false);
            kit.onOff("Firing Error", l.shot);
            kit.inside(true);
            if (l.shot) real(kit, "Firing Error Multiplier", l.firingScale, 3);
            kit.inside(false);
        }
        ImGui::PopID();
    }

    // One of the two screens of the crosshair: normal or aiming. primary: only in the first, the profile it belongs to.
    void layerRows(MenuKit& kit, CrosshairLayer& m, Crosshair* primary) {
        kit.section("CROSSHAIR");
        colorRows(kit, "Crosshair Color", m.color, m.rgba, m.customColor);
        kit.onOff("Outlines", m.outline);
        if (m.outline) {
            kit.inside(true);
            real(kit, "Outline Opacity", m.outlineOpacity, 1);
            kit.slider("Outline Thickness", m.outlineThickness, 1, 6, 0);
            kit.inside(false);
        }
        kit.onOff("Center Dot", m.point);
        if (m.point) {
            kit.inside(true);
            real(kit, "Center Dot Opacity", m.dotOpacity, 1);
            kit.slider("Center Dot Thickness", m.dotThickness, 1, 6, 0);
            kit.inside(false);
        }
        if (primary) {
            kit.onOff("Fade Crosshair With Firing Error", primary->fadeOnShot);
            kit.onOff("Show Spectated Player's Crosshair", primary->spectated);
        }
        kit.onOff("Override Firing Error Offset With Crosshair Offset", m.noMinError);
        lineRows(kit, "Inner", m.inside, 20, 20);
        lineRows(kit, "Outer", m.outside, 10, 40);
    }

    constexpr float kPreviewTall = 170, kListTop = MenuKit::kUnderSubtabs + kPreviewTall + 14;
}

void App::crosshairPage() {
    crosshairProfiles();
    // the buttons above may have changed the profile in use
    Crosshair& c = settings.crosshairs[size_t(settings.currentCrosshair)];
    crosshairPreview(c);
    kit.subtabs({"GENERAL", "PRIMARY", "AIM DOWN SIGHTS", "SNIPER SCOPE"}, subpage[CrosshairPage]);
    kit.beginList("crosshair", kListTop);
    switch (subpage[CrosshairPage]) {
        case 0: {
            kit.section("CROSSHAIR PROFILE");
            std::vector<std::string> names;
            for (const Crosshair& q : settings.crosshairs) names.push_back(q.name);
            int which = int(settings.currentCrosshair);
            if (kit.dropdown("Crosshair Profile", which, names)) settings.currentCrosshair = float(which);
            Crosshair& now = settings.crosshairs[size_t(settings.currentCrosshair)];
            char name[48];
            std::snprintf(name, sizeof name, "%s", now.name.c_str());
            if (kit.text("Crosshair Profile Name", name, sizeof name)) {
                now.name = name;
                std::erase_if(now.name, [](char q) { return q == '\t' || q == '\n' || q == '\r'; });
            }
            kit.section("GENERAL");
            bool off = settings.showCrosshair <= 0;
            if (kit.onOff("Disable Crosshair", off)) settings.showCrosshair = off ? 0.f : 1.f;
            kit.onOff("Use Advanced Options", now.advanced);
            kit.onOff("Override All Primary Crosshairs With My Primary Crosshair", now.primaryForAll);
            if (bool copies = now.primaryWhenAiming; kit.onOff("Copy Primary Crosshair for Aim Down Sights", copies)) {
                now.primaryWhenAiming = copies;
                if (!copies && now.sight.color == 0) now.sight = now.primary;
            }
            break;
        }
        case 1:
            layerRows(kit, c.primary, &c);
            break;
        case 2:
            if (c.primaryWhenAiming) kit.note("It copies the primary crosshair. Turn off \"Copy Primary Crosshair for Aim Down Sights\", in General, to have another one here.");
            else layerRows(kit, c.sight, nullptr);
            break;
        default: {
            ScopeCrosshair& l = c.scope;
            kit.section("CENTER DOT");
            kit.onOff("Center Dot", l.point);
            if (!l.point) break;
            colorRows(kit, "Center Dot Color", l.color, l.rgba, l.customColor);
            real(kit, "Center Dot Opacity", l.opacity, 1);
            real(kit, "Center Dot Thickness", l.size, 4);
        }
    }
    kit.endList();
}

void App::crosshairPreview(const Crosshair& c) {
    constexpr float kGap = 8;
    const float left = kit.listLeft(), each = (kit.listWide() - 2 * kGap) / 3, y = MenuKit::kUnderSubtabs;
    const float screen = ImGui::GetIO().DisplaySize.y, unit = kit.art.unit();
    // over something light, something in between and something dark
    static constexpr HudColor kBehind[3]{{.578f, .434f, .262f}, {.107f, .138f, .181f}, {.013f, .014f, .019f}};
    static constexpr const char* kNames[3]{"PRIMARY", "AIM DOWN SIGHTS", "SNIPER SCOPE"};
    ImDrawList* l = ImGui::GetWindowDrawList();
    for (int k = 0; k < 3; k++) {
        const ImVec2 at{left + float(k) * (each + kGap), y};
        kit.art.rect(at, {each, kPreviewTall}, kBehind[k]);
        const ImVec2 middle{std::floor((at.x + each / 2) * unit), std::floor((at.y + kPreviewTall / 2) * unit)};
        l->PushClipRect({at.x * unit, at.y * unit}, {(at.x + each) * unit, (at.y + kPreviewTall) * unit}, true);
        const float least = 3.3f * unit;
        if (k < 2) drawCrosshair(l, c.layerFor(k == 1), middle, least, 0, least, 1, false);
        else if (c.scope.point) drawScopeDot(l, c.scope, middle, screen);
        l->PopClipRect();
        kit.art.text(HudArt::Medium, 10, {at.x + 13, at.y + 11}, kNames[k], {0, 0, 0, .7f});
        kit.art.text(HudArt::Medium, 10, {at.x + 12, at.y + 10}, kNames[k], MenuKit::cream());
        kit.border(at, {each, kPreviewTall}, MenuKit::cream(.3f));
    }
}

// The column on the left: what is done with the profile as a whole.
void App::crosshairProfiles() {
    Crosshair& now = settings.crosshairs[size_t(settings.currentCrosshair)];
    const bool fits = settings.crosshairs.size() < kMaxCrosshairs;
    const auto add = [&](Crosshair fresh) {
        settings.crosshairs.push_back(std::move(fresh));
        settings.currentCrosshair = float(settings.crosshairs.size() - 1);
    };
    std::string title = now.name;
    kit.sideTitle("CROSSHAIR PROFILE", title);
    if (kit.side("DUPLICATE", MenuKit::Look::Plain, fits)) {
        Crosshair copy = now;
        copy.name += i18n::text(" (Copy)");
        return add(std::move(copy));
    }
    if (kit.side("COPY PROFILE CODE")) {
        ImGui::SetClipboardText(writeCode(now).c_str());
        crosshairNotice = "Profile code copied to the clipboard.";
    }
    if (kit.side("IMPORT PROFILE CODE")) {
        const char* copied = ImGui::GetClipboardText();
        Crosshair fresh;
        fresh.name = i18n::text("Imported Profile");
        if (!fits) crosshairNotice = "You have reached the maximum number of profiles.";
        else if (!copied || !*copied) crosshairNotice = "Copy a profile code first: it is taken from the clipboard.";
        else if (parseCode(copied, fresh, crosshairNotice)) {
            crosshairNotice = "Profile imported.";
            return add(std::move(fresh));
        }
    }
    if (kit.side("RESET PROFILE")) kit.ask("reset crosshair");
    if (settings.crosshairs.size() > 1 && kit.side("DELETE PROFILE")) kit.ask("delete crosshair");
    if (!crosshairNotice.empty()) kit.sideText(crosshairNotice);
    if (kit.confirm("reset crosshair", "RESET PROFILE", i18n::format("crosshair.reset.body", {{"name", now.name}}), "RESET")) {
        now = Crosshair{};
        now.name = title;
    }
    if (kit.confirm("delete crosshair", "DELETE PROFILE", i18n::format("crosshair.delete.body", {{"name", now.name}}), "DELETE")) {
        settings.crosshairs.erase(settings.crosshairs.begin() + ptrdiff_t(settings.currentCrosshair));
        settings.currentCrosshair = std::min(settings.currentCrosshair, float(settings.crosshairs.size() - 1));
    }
}
