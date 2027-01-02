#include "app/app.h"
#include <algorithm>
#include <cmath>

void App::deathHud() {
    auto& art = gameHud.art;
    const auto& game = *dm();
    drawMinimap();
    const float mid = art.width() * .5f;
    const HudColor shadow{0, 0, 0, .9f};
    const auto label = [&](float y, const std::string& line) {
        art.centered(HudArt::Medium, 13, {mid, y}, line, {}, shadow);
    };
    if (game.duel()) {
        label(106,"1V1   /   "+mapTitle(level.name)+"   /   FIRST TO 10");
        if(game.between()) label(245,alive?"POINT WON":"POINT LOST");
    }
    else if (game.teams()) label(106, "TEAM DEATHMATCH   /   FIRST TO 100");
    else {
        const auto order = game.order();
        const int rank = int(std::find(order.begin(), order.end(), 0) - order.begin()) + 1;
        label(106, "DEATHMATCH   /   #" + std::to_string(rank) + " OF 14   /   FIRST TO 100");
    }
    if (game.finished()) {
        if (!game.teams()) {
            const int winner = game.order().front();
            const auto* bot = winner > 0 ? botRenderer.agents.at(bots.list[winner - 1].agent) : nullptr;
            label(290, std::string("WINNER   /   ") + (winner == 0 ? "YOU" : bot ? nameOf(bot->file) : "BOT"));
        }
        const auto& keys = settings.keys.t[ActRestart];
        label(320, "[" + keyName(keys[0] ? keys[0] : keys[1]) + "] NEW MATCH     [Esc] MENU");
        return;
    }
    if (!alive) {
        label(810, "RESPAWNING IN " + std::to_string(int(std::ceil(game.respawn()))) + " s");
        return;
    }
    // Project the pickup at a constant world size and test the sight line to its center.
    float vp[16];
    const auto& eye = viewCamera();
    cameraMatrix(eye, renderer.aspect(), vp);
    for (const auto& pack : game.packs()) {
        const float age = LocalDeathmatch::kLifetime - pack.left;
        const float fall = std::max(0.f, 1 - age * 4);
        const auto p = pack.point + Vec3{0, 0, 45 + 5 * std::sin(age * 4) + 60 * fall * fall};
        const auto dotRow = [&](int i) { return vp[i] * p.x + vp[i + 1] * p.y + vp[i + 2] * p.z + vp[i + 3]; };
        const float w = dotRow(12);
        if (w < 20 || std::abs(dotRow(0)) > w || std::abs(dotRow(4)) > w || !level.world().sees(eye.eye, p)) continue;
        const float x = mid * (1 + dotRow(0) / w), y = 540 * (1 - dotRow(4) / w);
        const float r = std::clamp(18200.f / w, 5.f, 48.f);
        const float opacity = std::min(1.f, pack.left * 3);
        art.diamond({x, y}, r * 1.65f, {.003f, .22f, .15f, .65f * opacity}, true);
        art.diamond({x, y}, r * 1.65f, {.15f, 1, .52f, opacity}, false);
        const auto cross = [&](float arm, float width, HudColor c) {
            art.rect({x - arm, y - width}, {2 * arm, width * 2}, c);
            art.rect({x - width, y - arm}, {2 * width, arm * 2}, c);
        };
        cross(r, r * .38f, {.04f, .94f, .37f, opacity});
        cross(r * .83f, r * .24f, {.83f, 1, .93f, opacity});
        auto* dl = art.list();
        const float u = art.unit();
        dl->PathArcTo({x * u, y * u}, 1.85f * r * u, -1.571f, -1.571f + 6.283f * pack.left / LocalDeathmatch::kLifetime, 40);
        dl->PathStroke(IM_COL32(92, 250, 188, int(230 * opacity)), 0, 2 * u);
    }
}

void App::deathBoard() {
    auto& art = gameHud.art;
    const auto& game = *dm();
    const float x = art.width() * .5f - 310;
    const auto order = game.order();
    const auto score = *game.score();
    const float top = 540 - (float(order.size()) * 42 + 80) * .5f;
    art.rect({x, top}, {620, float(order.size()) * 42 + 80}, {.006f, .013f, .02f, .92f});
    art.text(HudArt::Title, 23, {x + 24, top + 8}, game.duel()?"ESCARMOUCHE 1V1":game.teams() ? "TEAM DEATHMATCH" : "DEATHMATCH", {});
    art.text(HudArt::Medium, 12, {x + 24, top + 50}, game.teams() ? "TEAM SCORE" : "YOU   /   TOP RIVAL", {.47f, .76f, .79f});
    art.text(HudArt::Bold, 12, {x + 212, top + 50}, std::to_string(score.first) + "   /   " + std::to_string(score.second), {});
    for (auto [dx, title] : {std::pair{458, "KILLS"}, {555, "DEATHS"}})
        art.centered(HudArt::Medium, 12, {x + dx, top + 59}, title, {});
    for (int n = 0; n < int(order.size()); ++n) {
        const int seat = order[n];
        const float y = top + 74 + 42.f * n;
        const bool ally = !seat || (game.teams() && seat < 5);
        const auto& row = game.seats()[seat];
        const auto* bot = seat && size_t(seat) <= bots.list.size() ? botRenderer.agents.at(bots.list[seat - 1].agent) : nullptr;
        const std::string file = seat ? (bot ? bot->file : "") : agentInUse;
        const auto fill = ally ? HudColor{.04f, .52f, .39f, seat ? .32f : .65f} : HudColor{.57f, .04f, .06f, .28f};
        art.rect({x + 8, y}, {604, 40}, fill);
        art.centered(HudArt::Medium, 12, {x + 34, y + 20}, std::to_string(game.teams() ? n % 5 + 1 : n + 1), {});
        if (!file.empty()) art.image(art.find("face:" + file), {x + 63, y + 1}, {38, 38});
        const auto name = file.empty() ? "Bot " + std::to_string(seat) : nameOf(file);
        art.text(HudArt::Bold, 13, {x + 122, y + 9}, seat ? name : name + "   (YOU)", {});
        art.centered(HudArt::Bold, 15, {x + 458, y + 20}, std::to_string(row.kills), {});
        art.centered(HudArt::Medium, 14, {x + 555, y + 20}, std::to_string(row.deaths), {});
    }
}
