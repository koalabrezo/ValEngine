#include "app/app.h"
#include "game/maps/arenas.h"
#include <algorithm>
#include <chrono>
#include <cmath>

void App::startTeam() {
    const bool death = options.deathMode != DeathMode::Off;
    const auto fail = [&](const std::string& reason) {
        pendingTeam = false;
        chat.say(ChatLog::Channel::Error, (options.deathMode == DeathMode::Nightfall ? "Nightfall unavailable. " : death ? "Deathmatch unavailable. " : "Spike 5v5 unavailable. ") + reason, time);
    };
    if ((!takesDrills() && options.deathMode!=DeathMode::Duel) || !ways.valid() || !botRenderer.isReady() || !hasWeapons)
        return fail("This map needs bot and weapon data.");
    if (!test.on && ways.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    if (!ways.get() || ways.get()->empty()) return fail("No walkable ground.");
    if (options.deathMode == DeathMode::Nightfall) {
        if (readingSpike) return;
        auto game = std::make_unique<Nightfall>(level.world(), ways.get(), bots, player, life,
            test.on ? test.folder / "nightfall.sav" : dataFolder.parent_path() / "nightfall.sav");
        std::vector<Vec3> sites;
        auto districts=spikeView.sites(textOf(level.name));
        std::sort(districts.begin(),districts.end(),[](const auto& a, const auto& b){ return a.name < b.name; });
        for (const auto& site : districts) sites.push_back((site.from+site.to)*.5f-Vec3{0,0,44});
        if (sites.size()<2) return fail("Nightfall requires both plant sites.");
        if (!game->configure({1800,-10500,300},sites)) return fail("Nightfall requires the Ascent courtyard.");
        if (!botRenderer.loadCache(renderer,options.exe.parent_path() / "Nightfall.box"))
            chat.say(ChatLog::Channel::Error,"Missing Nightfall.box. Using a field cache.",time);
        pendingTeam = false;
        buildMinimap(*ways.get());
        drill = std::move(game);
        const int equipped=night()->career.worn;
        for(int i=0;i<night()->career.tier();++i)
            if(equipped & (1<<i)) wearReward(i,true);
        changeMatch(nullptr);
        ui.shopOpen = false;
        chatDrill();
        return;
    }
    if (death) {
        if (readingSpike) return;
        pendingTeam = false;
        minimap.sites = spikeView.sites(textOf(level.name));
        buildMinimap(*ways.get());
        const int id=Arenas::index(level.name);
        drill = std::make_unique<LocalDeathmatch>(level.world(), ways.get(), bots, player, life, options.deathMode == DeathMode::Teams,
            options.deathMode==DeathMode::Duel, id<0?0:Arenas::maps[id].half);
        changeMatch(nullptr);
        ui.shopOpen = false;
        chatDrill();
        return;
    }
    if (!spikeError.empty()) return fail(spikeError);
    if (!spikeView.isReady()) {
        if (!readingSpike) fail("Spike data is missing.");
        return;
    }
    auto match = std::make_unique<SpikeMatch>(level.world(), ways.get(), bots, player, options.defendFirst);
    std::vector<Vec3> spawns;
    for (const auto& p : level.map.spawnPoints) spawns.push_back(p.pos);
    if (!match->configure(spawns, spikeView.sites(textOf(level.name))))
        return fail("Ten spawns and a reachable plant site are required.");
    pendingTeam = false;
    if (!minimap.floor.view) {
        minimap.sites = spikeView.sites(textOf(level.name));
        buildMinimap(*ways.get());
    }
    drill = std::move(match);
    changeMatch(nullptr);
    ui.shopOpen = false;
    chatDrill();
}

// Temporary gear never goes to loadout.txt. The original arms stay resident for the next round.
void App::restoreKit() {
    if (!original) return;
    if (handsLoad.valid()) {
        handsLoad.wait();
        pollHands();
    }
    agentInUse = original->agent;
    weapon.hands = knife.hands = original->arms;
    surfaceSounds.use(agentInUse);
    loadout = original->slots;
    if (wantedWeapon != original->gun) {
        use(original->gun, std::string(skinInUse[original->gun]));
        while (weapon.receive(sound, weaponError, true) == 0) {}
    }
    hand = original->hand;
    original.reset();
    triggerReleased = false;
}

void App::teamKeys() {
    if (alive || ui.shopOpen || team()->holds()) return;
    watching = team()->spectator(watching, int(clicked[ActFire]) - int(clicked[ActAim]));
    if (watching < 0 || !clicked[ActUse] || request.reading || handsLoad.valid()) return;
    const Bot& b = bots.list[size_t(watching)];
    if (!team()->takeOver(watching)) return;
    clicked[ActUse] = false;
    if (!original) original = OriginalKit{agentInUse, wantedWeapon, weapon.hands, loadout, hand};
    watching = -1;
    level.veils().clear();
    previousPlayer = shown = player;
    yaw = b.yaw;
    pitch = b.motion.pitch;
    life = b.life;
    alive = true;
    jumpRequested = false;
    triggerReleased = false;
    if (const auto* body = botRenderer.agents.at(b.agent)) {
        useHands(body->file);
        handsLoad.wait();
        pollHands();
    }
    const std::string gun = gunName(b.gun);
    if (wantedWeapon != gun || !weapon.ready() || weapon.name() != gun) {
        use(gun, std::string(skinInUse[gun]));
        while (weapon.receive(sound, weaponError, true) == 0) {}
    }
    hand = slotOf(gun);
    changeHand();
    if (weapon.ready()) {
        weapon.reset();
        weapon.bullets = std::clamp(b.magazine, 0, weapon.num().magazine);
        weapon.unholster(Weapon::Draw::Instant);
    }
    chat.say(ChatLog::Channel::Match, "Controlling " + nameOf(agentInUse) + " until the next round.", time);
}

void App::spectate() {
    watching = team()->spectator(watching, false);
    if (watching < 0) return leaveBody();
    const Bot& b = bots.list[size_t(watching)];
    const Vec3 at = b.ant.pos + (b.j.pos - b.ant.pos) * drawAlpha + Vec3{0, 0, b.j.eye};
    const Vec3 away{-std::cos(b.yaw) * 235, -std::sin(b.yaw) * 235, 88};
    const RayHit hit = level.world().raycast(at, at + away, true);
    camera = {at + away * (hit.found ? hit.t * .88f : 1.f), b.yaw, b.motion.pitch - .18f, 103};
}

void App::teamHud() {
    HudArt& art = gameHud.art;
    const float mid = art.width() * .5f;
    const auto key = [&](Action a) {
        const auto& t = settings.keys.t[a];
        return "[" + keyName(t[0] ? t[0] : t[1]) + "]";
    };
    const auto label = [&](float y, const std::string& text) {
        art.centered(HudArt::Medium, 13, {mid, y}, text, {}, {0, 0, 0, .9f});
    };
    if (pendingTeam) return label(110, options.teamMatch ? "SPIKE 5V5   /   PREPARING MAP" : "DEATHMATCH   /   PREPARING MAP");
    const auto& match = *team();
    drawMinimap();
    const std::string side = match.attacks() ? "ATTACK" : "DEFENSE";
    label(106, "ROUND " + std::to_string(match.round()) + "   /   " + side + "   /   " + match.objective());
    if (const auto point = match.marker(); point && alive && !match.canPlant() && !canDefuse()) {
        const Vec3 delta = *point - camera.eye;
        const float meters = std::hypot(delta.x, delta.y) / 100;
        // A bearing, not a waypoint on the floor. Keep the crosshair free.
        const float angle = std::remainder(std::atan2(delta.y, delta.x) - camera.yaw, 6.2831853f);
        const float x = mid + std::clamp(angle / .95f, -1.f, 1.f) * std::min(mid - 60, 490.f);
        std::string distance = std::to_string(int(std::round(meters))) + " m";
        if (angle < -.95f) distance = "<  " + distance;
        if (angle > .95f) distance += "  >";
        art.centered(HudArt::Medium, 12, {x, 137}, distance, {.45f, 1, .84f}, {0, 0, 0, .9f});
    }
    if (match.finished()) return label(320, key(ActRestart) + " NEW MATCH     [Esc] MENU");
    if (watching >= 0 && !match.holds()) {
        const Bot& b = bots.list[size_t(watching)];
        label(814, "SPECTATING   /   " + fighter(b.agent).name + "   /   " + std::to_string(int(std::ceil(b.life))) + " HP + ARMOR");
        label(848, key(ActAim) + " PREVIOUS ALLY      " + key(ActFire) + " NEXT ALLY      " + key(ActUse) + " TAKE CONTROL");
    } else if (original && alive && !match.holds()) label(816, "PLAYING AS " + nameOf(agentInUse) + "   /   THIS ROUND");
}
