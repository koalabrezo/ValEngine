// The crosshair, with every option of the game: the preview, the profiles and the lines.
#include "app/app.h"
#include "game/ui/language.h"
#include "app/crosshair_view.h"
#include <algorithm>
#include <cmath>

namespace {
    void colorRows(MenuKit& kit, const char* name, int& color, unsigned& rgba, bool& own) {
        const std::vector<std::string> kNames{tr("White"), tr("Green"), tr("Yellow Green"), tr("Green Yellow"), tr("Yellow"), tr("Cyan"), tr("Pink"), tr("Red"), tr("Custom")};
        std::vector<unsigned> samples(std::begin(kCrosshairColors), std::end(kCrosshairColors));
        samples.push_back(rgba >> 8);
        int q = own ? 8 : std::clamp(color, 0, 8);
        if (kit.dropdown(name, q, kNames, nullptr, samples)) {
            color = q;
            own = q == 8;
        }
        if (q != 8) return;
        kit.inside(true);
        kit.color(tr("Custom Color"), rgba);
        kit.inside(false);
    }

    void whole(MenuKit& kit, const char* name, float& v, int least, int most) { kit.slider(name, v, float(least), float(most), 0); }
    void real(MenuKit& kit, const char* name, float& v, float most) { kit.slider(name, v, 0, most, 3); }

    // Inner or outer lines.
    void lineRows(MenuKit& kit, const char* which, CrosshairLines& l, int longest, int farthest) {
        const std::string side = tr(which);
        // Use the source field as the widget ID even if two translations happen to match.
        const auto name = [&](const char* key) { return side + tr(key) + "###" + key; };
        const auto lines = side + tr(" Lines");
        kit.section(upperCase(lines).c_str());
        ImGui::PushID(which);
        const std::string showLines = inTurkish()
            ? tr(std::string_view(which) == "Inner" ? "Show Inner Lines" : "Show Outer Lines")
            : tr("Show ") + lines;
        kit.onOff(showLines.c_str(), l.shows);
        if (l.shows) {
            real(kit, name(" Line Opacity").c_str(), l.opacity, 1);
            whole(kit, name(" Line Length").c_str(), l.length, 0, longest);
            if (kit.onOff(tr("Independent Vertical Length"), l.separate)) l.vertical = l.length;
            kit.inside(true);
            if (l.separate) whole(kit, name(" Line Length (Vertical)").c_str(), l.vertical, 0, 20);
            else l.vertical = l.length;
            kit.inside(false);
            whole(kit, name(" Line Thickness").c_str(), l.thickness, 0, 10);
            whole(kit, name(" Line Offset").c_str(), l.offset, 0, farthest);
            kit.onOff(tr("Movement Error"), l.movement);
            kit.inside(true);
            if (l.movement) real(kit, tr("Movement Error Multiplier"), l.movementScale, 3);
            kit.inside(false);
            kit.onOff(tr("Firing Error"), l.shot);
            kit.inside(true);
            if (l.shot) real(kit, tr("Firing Error Multiplier"), l.firingScale, 3);
            kit.inside(false);
        }
        ImGui::PopID();
    }

    // One of the two screens of the crosshair: normal or aiming. primary: only in the first, the profile it belongs to.
    void layerRows(MenuKit& kit, CrosshairLayer& m, Crosshair* primary) {
        kit.section(tr("CROSSHAIR"));
        colorRows(kit, tr("Crosshair Color"), m.color, m.rgba, m.customColor);
        kit.onOff(tr("Outlines"), m.outline);
        if (m.outline) {
            kit.inside(true);
            real(kit, tr("Outline Opacity"), m.outlineOpacity, 1);
            kit.slider(tr("Outline Thickness"), m.outlineThickness, 1, 6, 0);
            kit.inside(false);
        }
        kit.onOff(tr("Center Dot"), m.point);
        if (m.point) {
            kit.inside(true);
            real(kit, tr("Center Dot Opacity"), m.dotOpacity, 1);
            kit.slider(tr("Center Dot Thickness"), m.dotThickness, 1, 6, 0);
            kit.inside(false);
        }
        if (primary) {
            kit.onOff(tr("Fade Crosshair With Firing Error"), primary->fadeOnShot);
            kit.onOff(tr("Show Spectated Player's Crosshair"), primary->spectated);
        }
        kit.onOff(tr("Override Firing Error Offset With Crosshair Offset"), m.noMinError);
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
    kit.subtabs({tr("GENERAL"), tr("PRIMARY"), tr("AIM DOWN SIGHTS"), tr("SNIPER SCOPE")}, subpage[CrosshairPage]);
    kit.beginList("crosshair", kListTop);
    switch (subpage[CrosshairPage]) {
        case 0: {
            kit.section(tr("CROSSHAIR PROFILE"));
            std::vector<std::string> names;
            for (const Crosshair& q : settings.crosshairs) names.push_back(q.name);
            int which = int(settings.currentCrosshair);
            if (kit.dropdown(tr("Crosshair Profile"), which, names)) settings.currentCrosshair = float(which);
            Crosshair& now = settings.crosshairs[size_t(settings.currentCrosshair)];
            char name[48];
            copyLabel(name, now.name);
            if (kit.text(tr("Crosshair Profile Name"), name, sizeof name)) {
                now.name = name;
                std::erase_if(now.name, [](char q) { return q == '\t' || q == '\n' || q == '\r'; });
            }
            kit.section(tr("GENERAL"));
            bool off = settings.showCrosshair <= 0;
            if (kit.onOff(tr("Disable Crosshair"), off)) settings.showCrosshair = off ? 0.f : 1.f;
            kit.onOff(tr("Use Advanced Options"), now.advanced);
            kit.onOff(tr("Override All Primary Crosshairs With My Primary Crosshair"), now.primaryForAll);
            if (bool copies = now.primaryWhenAiming; kit.onOff(tr("Copy Primary Crosshair for Aim Down Sights"), copies)) {
                now.primaryWhenAiming = copies;
                if (!copies && now.sight.color == 0) now.sight = now.primary;
            }
            break;
        }
        case 1:
            layerRows(kit, c.primary, &c);
            break;
        case 2:
            if (c.primaryWhenAiming) kit.note(tr("It copies the primary crosshair. Turn off \"Copy Primary Crosshair for Aim Down Sights\", in General, to have another one here."));
            else layerRows(kit, c.sight, nullptr);
            break;
        default: {
            ScopeCrosshair& l = c.scope;
            kit.section(tr("CENTER DOT"));
            kit.onOff(tr("Center Dot"), l.point);
            if (!l.point) break;
            colorRows(kit, tr("Center Dot Color"), l.color, l.rgba, l.customColor);
            real(kit, tr("Center Dot Opacity"), l.opacity, 1);
            real(kit, tr("Center Dot Thickness"), l.size, 4);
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
        kit.art.text(HudArt::Medium, 10, {at.x + 13, at.y + 11}, tr(kNames[k]), {0, 0, 0, .7f});
        kit.art.text(HudArt::Medium, 10, {at.x + 12, at.y + 10}, tr(kNames[k]), MenuKit::cream());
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
    kit.sideTitle(tr("CROSSHAIR PROFILE"), title);
    if (kit.side(tr("DUPLICATE"), MenuKit::Look::Plain, fits)) {
        Crosshair copy = now;
        copy.name += tr(" (Copy)");
        return add(std::move(copy));
    }
    if (kit.side(tr("COPY PROFILE CODE"))) {
        ImGui::SetClipboardText(writeCode(now).c_str());
        crosshairNotice = tr("Profile code copied to the clipboard.");
    }
    if (kit.side(tr("IMPORT PROFILE CODE"))) {
        const char* copied = ImGui::GetClipboardText();
        Crosshair fresh;
        fresh.name = tr("Imported Profile");
        if (!fits) crosshairNotice = tr("You have reached the maximum number of profiles.");
        else if (!copied || !*copied) crosshairNotice = tr("Copy a profile code first: it is taken from the clipboard.");
        else if (parseCode(copied, fresh, crosshairNotice)) {
            crosshairNotice = tr("Profile imported.");
            return add(std::move(fresh));
        } else if (const std::string why = crosshairNotice; parseCode(copied, fresh, crosshairNotice, true)) {
            crosshairNotice = tr("Profile imported, without a part it does not know: ") + why;
            return add(std::move(fresh));
        }
    }
    if (kit.side(tr("RESET PROFILE"))) kit.ask("reset crosshair");
    if (settings.crosshairs.size() > 1 && kit.side(tr("DELETE PROFILE"))) kit.ask("delete crosshair");
    if (!crosshairNotice.empty()) kit.sideText(crosshairNotice);
    if (kit.confirm("reset crosshair", tr("RESET PROFILE"), (inChinese() ? "“" : "\"") + now.name + tr("\" goes back to the default crosshair."), tr("RESET"))) {
        now = Crosshair{};
        now.name = title;
    }
    if (kit.confirm("delete crosshair", tr("DELETE PROFILE"), tr("Delete \"") + now.name + (inChinese() ? "”？" : "\"?"), tr("DELETE"))) {
        settings.crosshairs.erase(settings.crosshairs.begin() + ptrdiff_t(settings.currentCrosshair));
        settings.currentCrosshair = std::min(settings.currentCrosshair, float(settings.crosshairs.size() - 1));
    }
}
