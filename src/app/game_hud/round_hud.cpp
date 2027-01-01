// The end of a round (Ceremony_RoundOutcome_Default): its places, colors and curves, with the words of who calls. Compared
// frame by frame with a recording of the game, where nothing moves once the words are in. Only the fade at the end is ours.
#include "app/game_hud/game_hud.h"
#include "app/i18n/i18n.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
    constexpr HudColor kWon{.1333f, .5412f, .3961f}, kLost{.8745f, .1059f, .0941f}, kWhite;

    // A key of the curves of the game. Hold: the value stays until the next key and jumps.
    enum Until { Line, Hold, Curve };
    struct Key { float t, value; Until until = Line; float arrives = 0, leaves = 0; };

    // The training rules stay language-neutral; only the sentence put on the HUD is shaped for the reader here.
    std::string outcomeDetail(const std::string& raw) {
        if (!i18n::isChinese()) return raw;
        constexpr std::string_view best = "BEST TIME: ";
        if (raw.starts_with(best) && raw.ends_with(" SECONDS")) {
            const std::string number = raw.substr(best.size(), raw.size() - best.size() - 8);
            return i18n::format("hud.outcome.best_time", {{"time", number}});
        }
        if (raw.ends_with(" SECONDS")) {
            const std::string number = raw.substr(0, raw.size() - 8);
            char* end = nullptr;
            std::strtof(number.c_str(), &end);
            if (end && *end == 0) return i18n::format("hud.outcome.time", {{"time", number}});
        }
        int n = 0, used = 0;
        if (std::sscanf(raw.c_str(), "%d%n", &n, &used) == 1) {
            const std::string tail = raw.substr(size_t(used));
            const std::string count = std::to_string(n);
            if (tail == " KILLS") return i18n::format("hud.outcome.kills", {{"n", count}});
            if (tail == " KILL") return i18n::format("hud.outcome.kills_one", {{"n", count}});
            if (tail == " ENEMIES LEFT") return i18n::format("hud.outcome.enemies_left", {{"n", count}});
            if (tail == " ENEMY LEFT") return i18n::format("hud.outcome.enemies_left_one", {{"n", count}});
        }
        return raw;
    }

    float along(std::initializer_list<Key> keys, float t) {
        const Key* a = keys.begin();
        if (t <= a->t) return a->value;
        for (const Key& b : keys) {
            if (t < b.t) {
                const float d = b.t - a->t, k = (t - a->t) / d, r = 1 - k;
                if (a->until == Hold) return a->value;
                if (a->until == Line) return a->value + (b.value - a->value) * k;
                return r * r * r * a->value + 3 * r * r * k * (a->value + a->leaves * d / 3) + 3 * r * k * k * (b.value - b.arrives * d / 3)
                    + k * k * k * b.value;
            }
            a = &b;
        }
        return a->value;
    }
}

void GameHud::drawFrame(ImVec2 at, ImVec2 size, const HudColor& tint, float alpha) {
    constexpr float kBlur = 8;
    constexpr ImVec2 kCap{16, 6};
    art.blur(at, size, kBlur, alpha);
    art.rect(at, size, tint.faded(alpha));
    for (const bool bottom : {false, true}) {
        const float y = bottom ? at.y + size.y - 1 : at.y;
        art.rect({at.x, y}, {size.x, 1}, kWhite.faded(.5f * alpha));
        for (const bool right : {false, true})
            art.image(art.find("caps"), {right ? at.x + size.x - kCap.x : at.x, bottom ? at.y + size.y - kCap.y : at.y}, kCap,
                kWhite.faded(alpha), right, !bottom);
    }
}

void GameHud::drawOutcome(const Outcome& o) {
    constexpr float kTop = 135, kHeight = 143, kLeast = 258, kSides = 60, kPoints = 75, kLeaves = .3f;
    constexpr ImVec2 kCap{16, 6};
    const float t = o.since, stays = std::clamp(o.left / kLeaves, 0.f, 1.f), gone = stays * stays * (3 - 2 * stays);  // all of it leaves together
    const std::string detail = outcomeDetail(o.detail);
    const HudColor& team = o.good ? kWon : kLost;
    const float width = std::max(kLeast, art.measure(HudArt::Title, kPoints, o.title).x + 2 * kSides);
    const float center = art.width() / 2, left = center - width / 2, middle = kTop + kHeight / 2;

    // the panel opens from the middle
    if (const float open = along({{.253f, 0}, {.308f, 1}}, t), seen = along({{.253f, 0, Curve, 0, 3.24f}, {.308f, 1}}, t) * gone; open > 0) {
        const ImVec2 at{left, middle - kHeight / 2 * open}, size{width, kHeight * open};
        art.blur(at, size, 8, seen);
        art.rect(at, size, team.faded(.38f * seen));
    }
    // two lines grow side by side, cross each other and go to the edges, with their ends
    const float wide = width * along({{0, 0}, {.116f, 1}}, t), away = along({{.256f, 82}, {.297f, 0}}, t);
    const float inwards = along({{0, width / 2 - 8}, {.116f, 0}}, t), across = along({{.253f, 82}, {.308f, 0}}, t);
    if (wide >= 1)
        for (const float y : {kTop + away, kTop + kHeight - 1 - away}) art.rect({center - wide / 2, y}, {wide, 1}, kWhite.faded(.5f * gone));
    for (const bool bottom : {false, true})
        for (const bool right : {false, true})
            art.image(art.find("caps"), {right ? left + width - kCap.x - inwards : left + inwards,
                bottom ? kTop + kHeight - kCap.y - across : kTop + across}, kCap, kWhite.faded(along({{0, 0}, {.014f, 1}}, t) * gone), right, !bottom);

    // streaks sweep the panel from the left, come back, and sweep it once more behind the title, out through the right
    const float bar = along({{.307f, 0, Curve}, {.557f, 1, Line, 4.02f}, {.585f, 1}, {.635f, 0, Hold}, {.735f, .01f, Curve, 7.98f, 7.98f},
        {.761f, 1, Curve, 21.12f, 21.12f}, {.781f, .731f, Curve, -3.66f, -3.66f}, {1.035f, 0}}, t);
    const float from = t < .707f ? 0.f : 1.f;  // the side it is held by
    if (bar > 0) art.image("glitch", {left + from * width * (1 - bar), kTop}, {width * bar, kHeight}, team.faded(.75f * gone));

    // the banner, and over it the title: first with pieces missing, small and then big, and at last whole, coming from the right
    const float detailY = kTop + 122, titleY = kTop + 58;
    constexpr float kBanner = 27.67f, kPattern = 1;  // when the pattern of the pieces starts
    if (const float tall = kBanner * along({{.501f, 0}, {.557f, 1}}, t); tall > 0)
        art.image("banner", {left, detailY - tall / 2}, {width, tall}, team.faded(.75f * .25f * gone));
    if (t >= .307f && t < .707f) art.cutLetters(HudArt::Title, kPoints, t < .507f ? 1.f : 1.5f, {center, titleY}, o.title, team.faded(gone), kPattern + t);
    if (t >= .707f)
        art.centered(HudArt::Title, kPoints, {center + along({{.707f, 243.87f, Curve, 0, -3220.26f}, {.857f, 0, Hold, -381.78f}}, t), titleY}, o.title,
            kWhite.faded(.9f * gone));
    if (const float words = along({{.71f, 0, Curve, 0, 1.14f}, {.861f, 1}}, t) * gone; words > 0)
        art.centered(HudArt::Medium, 10, {center + along({{.71f, 235.91f}, {.861f, 0}}, t), detailY}, detail, kWhite.faded(.75f * words), {0, 0, 0, 0}, 2.67f);
}
