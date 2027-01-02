// Watching a match of a server: through the eyes of each one, from behind them, or flying free; by hand, or with the camera following the action.
#include "app/app.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kRad = .0174532925f;
    const HudColor kWhite{1, 1, 1, .95f}, kShade{0, 0, 0, .55f}, kOurs{.37f, .9f, .75f, 1}, kTheirs{1, .33f, .38f, 1};
    float away(const Vec3& a, const Vec3& b) { const Vec3 d = a - b; return std::sqrt(dot(d, d)); }
}

// In the order of the panels at the sides; the keys 1 to 0 pick the first ten.
std::vector<int> App::watchOrder() const {
    std::vector<int> r;
    const int places = int(std::min(bots.list.size(), online()->state().lives.size()));  // the ones the match has
    if (teams())
        for (const int side : {0, 1})
            for (int i = side; i < places; i += 2) r.push_back(i);
    else
        for (const int who : online()->standings())
            if (who > 0 && who <= places) r.push_back(who - 1);
    if (!teams()) std::sort(r.begin(), r.end());
    return r;
}

void App::watchPlace(int place) {
    if (place == watching && seenOnce) return;
    watching = place;
    seenOnce = true;
    shotsSeen = 0;
    watchedFor = 0;
}

// Who is worth watching now: who fights, who is about to, and who is on the spike.
void App::direct() {
    if (holdsBodyUntil > time) return;
    if ((directsIn -= dt) > 0) return;
    directsIn = .25f;
    const auto alive = [&](int i) { return i >= 0 && size_t(i) < bots.list.size() && bots.list[size_t(i)].alive; };
    constexpr float kStays = 3.5f, kNear = 3000;
    int best = -1;
    float most = -1;
    const Spike* spike = spikeHere();
    for (size_t i = 0; i < bots.list.size(); i++) {
        const Bot& b = bots.list[i];
        if (!b.alive) continue;
        float worth = b.tFlash < 1.5f ? 2.5f : 0;
        const Vec3 eye = b.j.pos + Vec3{0, 0, b.j.eye};
        if (level.world().sees(eye, eye + Vec3{std::cos(b.yaw), std::sin(b.yaw), 0} * 600)) worth += .8f;  // and not a wall
        if (spike && spike->holder() == int(i)) worth += 3;
        for (size_t j = 0; j < bots.list.size(); j++) {
            const Bot& o = bots.list[j];
            if (i == j || !o.alive || online()->friends(i, j)) continue;
            const float d = away(b.j.pos, o.j.pos);
            if (d < kNear) worth += .4f * (1 - d / kNear);
            const float off = std::fabs(std::remainder(std::atan2(o.j.pos.y - b.j.pos.y, o.j.pos.x - b.j.pos.x) - b.yaw, 6.2831853f));
            if (off < .9f && d < 2 * kNear && level.world().sees(b.j.pos + Vec3{0, 0, b.j.eye}, o.j.pos + Vec3{0, 0, 140})) worth += 2.2f;
        }
        if (int(i) == watching) worth += watchedFor < kStays ? 4.f : 1.2f;
        if (worth > most) most = worth, best = int(i);
    }
    if (best >= 0 && (best != watching || !alive(watching))) watchPlace(best);
}

// The keys of who watches, and who is in front of the camera after them.
void App::watchKeys() {
    if (chatOpen || ui.menuOpen) return;
    const std::vector<int> order = watchOrder();
    const auto pick = [&](int place) { watchPlace(place), target.director = false, holdsBodyUntil = 0; };
    for (int k = 0; k < 10; k++) {
        const bool down = pressed[size_t(k == 9 ? '0' : '1' + k)];
        if (down && !std::exchange(digitHeld[size_t(k)], down) && size_t(k) < order.size()) pick(order[size_t(k)]);
        digitHeld[size_t(k)] = down;
    }
    const int turn = int(clicked[ActFire]) - int(clicked[ActAim]);
    if (turn && !order.empty()) {
        const auto at = std::find(order.begin(), order.end(), watching);
        int k = at == order.end() ? 0 : int(at - order.begin());
        for (size_t tries = 0; tries < order.size(); tries++) {
            k = (k + turn + int(order.size())) % int(order.size());
            if (bots.list[size_t(order[size_t(k)])].alive) break;
        }
        pick(order[size_t(k)]);
        if (target.view == OnlineTarget::Free) target.view = OnlineTarget::Eyes;
    }
    if (clicked[ActReload]) {
        target.view = (target.view + 1) % OnlineTarget::kViews;
        if (target.view == OnlineTarget::Free) freeAt = camera.eye, freeSpeed = {}, target.director = false;
    }
    if (clicked[ActUse]) {
        target.director = !target.director;
        if (target.director && target.view == OnlineTarget::Free) target.view = OnlineTarget::Eyes;
    }
}

bool App::inEyes() const { return spectates() && target.view == OnlineTarget::Eyes && holdsBodyUntil <= time && watched(); }

// Instead of the eyes of a player.
void App::spectate() {
    watchKeys();
    watchedFor += dt;
    if (target.director) direct();
    if (!watched() && holdsBodyUntil <= time && target.view != OnlineTarget::Free)
        for (const int i : watchOrder())
            if (bots.list[size_t(i)].alive) { watchPlace(i); break; }
    camera.fovH = 103;
    if (target.view == OnlineTarget::Free) {
        const float fast = valid[ActWalk] ? 260.f : 1100.f, c = std::cos(yaw), s = std::sin(yaw), cp = std::cos(pitch);
        const float ahead = float(valid[ActForward]) - float(valid[ActBack]), side = float(valid[ActRight]) - float(valid[ActLeft]), up = float(valid[ActJump]) - float(valid[ActCrouch]);
        const Vec3 wanted = chatOpen ? Vec3{} : (Vec3{c * cp, s * cp, std::sin(pitch)} * ahead + Vec3{-s, c, 0} * side + Vec3{0, 0, up}) * fast;
        freeSpeed = freeSpeed + (wanted - freeSpeed) * std::min(1.f, dt * 9);
        freeAt = freeAt + freeSpeed * dt;
        camera.eye = freeAt, camera.yaw = yaw, camera.tilt = pitch;
        player.pos = previousPlayer.pos = shown.pos = freeAt - Vec3{0, 0, 165};
        return;
    }
    const Bot* b = watched();
    if (inEyes()) {
        const Vec3 feet = b->ant.pos + (b->j.pos - b->ant.pos) * drawAlpha;
        // the steps of the server are fewer than the images
        const float k = watchedFor < .05f ? 1.f : std::min(1.f, dt * 30);
        yaw = std::remainder(yaw + std::remainder(b->yaw - yaw, 6.2831853f) * k, 6.2831853f);
        pitch += (std::clamp(b->motion.pitch, -1.5f, 1.5f) - pitch) * k;
        player = b->j;
        player.pos = feet;
        previousPlayer = shown = player;
        const Deviation kick = weapon.ready() && hand != 2 ? weapon.camera() : Deviation{};
        camera.eye = feet + Vec3{0, 0, b->j.eye};
        camera.yaw = yaw + kick.lateral * kRad;
        camera.tilt = std::min(pitch + kick.vertical * kRad, 1.553f);
        return;
    }
    Vec3 at;
    if (b) at = b->ant.pos + (b->j.pos - b->ant.pos) * drawAlpha + Vec3{0, 0, b->j.eye + 20};
    else if (size_t(watching) < bots.list.size() && bots.list[size_t(watching)].exists) at = bots.list[size_t(watching)].j.pos + Vec3{0, 0, 110};
    else if (const Spike* s = spikeHere()) at = s->pos() + Vec3{0, 0, 180};
    else return;
    if (b && target.director) yaw = std::remainder(yaw + std::remainder(b->yaw - yaw, 6.2831853f) * std::min(1.f, dt * 4), 6.2831853f), pitch += (-.16f - pitch) * std::min(1.f, dt * 4);
    lookAround(at, b ? 230.f : 320.f);
    player.pos = previousPlayer.pos = shown.pos = at - Vec3{0, 0, 185};
}

// What their hands do, in the weapon at the bottom of the screen.
WeaponButtons App::watchedButtons() {
    WeaponButtons q;
    q.toggleAim = q.toggleScope = false;
    const Bot* b = inEyes() ? watched() : nullptr;
    if (!b) return q;
    const std::string gun = gunName(b->gun);
    if (wantedWeapon != gun && !request.reading && isCurrent(weaponFile(gun))) use(gun, ""), shotsSeen = 0;
    if (!weapon.ready() || weapon.name() != gun) return q;
    const bool reloads = b->tReload < 2;
    if (reloads && !std::exchange(reloadSeen, true)) weapon.bullets = 0, q.reload = true;
    else if (!reloads) reloadSeen = false, weapon.bullets = weapon.num().magazine;
    q.aim = b->zoomed;
    // one press for each shot that came
    if (!std::exchange(pressedLast, !pressedLast && shotsSeen > 0) && shotsSeen > 0) q.shoot = true, shotsSeen--;
    return q;
}

void App::watchedKilled(int by, int who) {
    if (who != watching || target.view == OnlineTarget::Free) return;
    // the fall is seen, and then whoever did it
    holdsBodyUntil = time + 1.6;
    if (target.director && by >= 0 && by != who) nextWatched = by;
}

// The two sides, or everybody in a deathmatch, with their life, weapon and score; and who is being watched.
void App::hudWatching() {
    if (holdsBodyUntil > 0 && holdsBodyUntil <= time) {
        holdsBodyUntil = 0;
        if (const int n = std::exchange(nextWatched, -1); n >= 0 && size_t(n) < bots.list.size() && bots.list[size_t(n)].alive) watchPlace(n);
    }
    HudArt& art = gameHud.art;
    const OnlineMatch& m = *online();
    const auto& lives = m.state().lives;
    constexpr float kWide = 262, kTall = 50, kGap = 5;
    const std::vector<int> order = watchOrder();
    const size_t onLeft = teams() ? (order.size() + 1) / 2 : order.size();
    const float all = float(onLeft) * (kTall + kGap), top = teams() ? 400 : std::max(330.f, 690 - all / 2);
    for (size_t k = 0; k < order.size(); k++) {
        const size_t i = size_t(order[k]);
        const Bot& b = bots.list[i];
        const bool right = k >= onLeft, lives1 = b.alive;
        const float x = right ? art.width() - 24 - kWide : 24, y = top + float(right ? k - onLeft : k) * (kTall + kGap), full = lives1 && i < lives.size() ? std::clamp(float(lives[i]) / 150, 0.f, 1.f) : 0, seen = lives1 ? 1.f : .4f;
        const HudColor team = teams() && !right ? kOurs : kTheirs;
        const bool now = int(i) == watching && target.view != OnlineTarget::Free;
        art.rect({x, y}, {kWide, kTall}, {.02f, .035f, .05f, now ? .88f : .62f});
        art.rect({right ? x + kWide - 3 : x, y}, {3, kTall}, team.faded(seen));
        if (now) art.rect({x, y}, {kWide, 2}, kWhite), art.rect({x, y + kTall - 2}, {kWide, 2}, kWhite);
        const GameHud::Fighter f = fighterOf(int(i) + 1);
        const float face = right ? x + kWide - 3 - kTall : x + 3;
        art.image(art.find("face:" + f.face), {face, y + 1}, {kTall - 2, kTall - 2}, {1, 1, 1, seen}, right);
        const float in = right ? x + 10 : x + kTall + 12, wide = kWide - kTall - 24;
        const std::string key = k < 10 ? std::to_string((k + 1) % 10) : "";
        const Deathmatch::Fighter& s = m.fighter(int(i) + 1);
        const std::string score = std::to_string(s.kills) + " / " + std::to_string(s.deaths);
        std::string name = f.name;
        while (name.size() > 3 && art.measure(HudArt::Medium, 10.5f, name).x > wide - 62) {
            do name.pop_back(); while (!name.empty() && (uint8_t(name.back()) & 0xc0) == 0x80);
        }
        art.text(HudArt::Medium, 10.5f, {in, y + 5}, name, {1, 1, 1, seen});
        art.text(HudArt::Medium, 9, {in + wide - art.measure(HudArt::Medium, 9, score).x, y + 7}, score, {1, 1, 1, .75f * seen});
        if (const HudImage* gun = lives1 ? art.find("kill:" + std::string(gunName(b.gun))) : nullptr) {
            const float h = 15, w = std::min(h * gun->w / gun->h, 84.f);
            art.image(gun, {in, y + 25}, {w, h}, {1, 1, 1, .9f});
        }
        if (lives1 && i < lives.size()) {
            const std::string life = std::to_string(lives[i]);
            art.text(HudArt::Medium, 9, {in + wide - art.measure(HudArt::Medium, 9, life).x, y + 24}, life, kWhite);
        }
        art.rect({in, y + kTall - 7}, {wide, 3}, {1, 1, 1, .16f});
        art.rect({in, y + kTall - 7}, {wide * full, 3}, full < .35f ? HudColor{1, .3f, .3f, 1} : team);
        if (!key.empty()) art.text(HudArt::Medium, 9, {right ? x - 15 : x + kWide + 7, y + 17}, key, {1, 1, 1, .7f}, kShade);
    }
    const float middle = art.width() / 2;
    const auto line = [&](const std::string& s, float y, float points, const HudColor& c) { art.text(HudArt::Medium, points, {middle - art.measure(HudArt::Medium, points, s).x / 2, y}, s, c, kShade); };
    const Bot* b = watched();
    if (target.view != OnlineTarget::Free && b) {
        const GameHud::Fighter f = fighterOf(watching + 1);
        const HudColor team = teams() && m.mate(size_t(watching)) ? kOurs : kTheirs;
        const int life = size_t(watching) < lives.size() ? lives[size_t(watching)] : 0;
        constexpr float kPanel = 330, kHigh = 62, kY = 920;
        art.rect({middle - kPanel / 2, kY}, {kPanel, kHigh}, {.02f, .035f, .05f, .78f});
        art.rect({middle - kPanel / 2, kY}, {kPanel, 3}, team);
        art.image(art.find("face:" + f.face), {middle - kPanel / 2 + 4, kY + 5}, {kHigh - 8, kHigh - 8});
        art.text(HudArt::Bold, 14, {middle - kPanel / 2 + kHigh + 8, kY + 9}, f.name, kWhite);
        art.text(HudArt::Medium, 10, {middle - kPanel / 2 + kHigh + 8, kY + 35}, tr(gunName(b->gun)), {1, 1, 1, .75f});
        const std::string hp = std::to_string(life);
        art.text(HudArt::Bold, 20, {middle + kPanel / 2 - 14 - art.measure(HudArt::Bold, 20, hp).x, kY + 14}, hp, life < 50 ? kTheirs : kWhite);
    }
    const auto key = [&](Action a) { const auto& k = settings.keys.t[a]; return std::string(tr(keyName(k[0] ? k[0] : k[1]))); };
    constexpr std::array kViewNames{trLater("FIRST PERSON"), trLater("THIRD PERSON"), trLater("FREE CAMERA")};
    line(std::string(tr(kViewNames[size_t(target.view)])) + (target.director ? std::string("  |  ") + tr("FOLLOWS THE ACTION") : ""), 990, 10, {1, 1, 1, .9f});
    line(key(ActFire) + " / " + key(ActAim) + tr(": next, previous   ") + "1-0" + tr(": a player   ") + key(ActReload) + tr(": camera   ") + key(ActUse) + tr(": follow the action"), 1012, 8.5f, {1, 1, 1, .6f});
}
