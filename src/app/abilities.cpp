// The abilities in the hands of whoever plays: their keys, what they do to the movement and to the weapon, and who they hit. The rules
// are in game/abilities/ability_kit.h and what is seen and heard in game/abilities/ability_view.h.
#include "app/app.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kDaggerRange = 10000;
    // Ability_Wushu_X_Dagger_Production: the same at any distance
    Damage daggerDamage() {
        Damage d;
        d.distance = {1, 0, 50, 0, 0};
        d.regions = {1, 3, .85f};
        return d;
    }
    constexpr const char* kDagger = "Jett:X";
}

// Not over the music, which has no ground to move on, nor with the editor or the main menu open.
bool App::usesAbilities() const { return abilities && !rhythm && !editor && !level.isMenu && !deathmatch(); }

bool App::abilityInHand() const { return usesAbilities() && abilities->takesHands(); }

const Weapon* App::abilityGun() const {
    if (!usesAbilities() || abilities->gun.empty()) return nullptr;
    for (size_t k = 0; k < abilityGunNames.size(); k++)
        if (abilityGunNames[k] == abilities->gun) return &abilityGuns[k];
    return nullptr;
}

// What the hands hold changed: one is put away and the other comes.
void App::changeHands(AbilityKit::Draw draw) {
    const std::string now = abilityInHand() ? kAbilityItself : abilityGun() ? abilities->gun : "", was = std::exchange(abilityHolds, now);
    if (now == was) return;
    if (was.empty()) {
        (hand == 2 ? knife : weapon).store(sound);
        abilityHand = hand;
        if (settings.autoEquip > 0) pickStrongest();
    } else if (was != kAbilityItself)
        for (size_t k = 0; k < abilityGunNames.size(); k++)
            if (abilityGunNames[k] == was) abilityGuns[k].store(sound);
    if (now == kAbilityItself) return;
    Weapon& next = inHand();
    next.unholster(draw == AbilityKit::Draw::Instant ? Weapon::Draw::Instant : draw == AbilityKit::Draw::Quick ? Weapon::Draw::Quick : Weapon::Draw::Normal);
    if (!now.empty()) next.bullets = abilities->loaded, next.reserve = 0;
}

bool App::returnsToUltimate() const { return clicked[ActLastWeapon] && usesAbilities() && heldBefore.wasUltimate(*abilities); }

// Once per frame, after the hand changed. The abilities that only pass by the hands do not count.
void App::noteHands() {
    if (!abilityInHand() && !abilityGun()) heldBefore.holds(hand);
    else if (abilities->ultimate.active && abilities->slots[AbilityX].held) heldBefore.holds(HeldBefore::kUltimate);
}

// Read from the game once, in the background.
void App::pollAbilities() {
    if (abilitiesOf != agentInUse) {
        abilitiesOf = agentInUse;
        abilityView.quiet(hasSound ? &sound : nullptr);
        abilityView.forget();
        if (abilityGun()) abilityGun()->store(sound);
        abilities = kitOf(agentInUse);
        abilitiesError.clear();
        if (!std::exchange(abilityHolds, "").empty()) (hand == 2 ? knife : weapon).unholster();
        abilityGunNames = abilities ? abilities->guns() : std::vector<std::string>{};
        abilityGunsError.clear();
        for (size_t k = 0; k < abilityGunNames.size(); k++) askAbilityGun(k);
    }
    pollAbilityGuns();
    if (static double checked = 0; readingAbilities && time - checked > .5) {
        checked = time;
        const int r = abilitiesReader.check();
        if (r) readingAbilities = false;
        if (r == 2) abilitiesError = trLater("could not be read from the game");
    }
    if (!usesAbilities() || abilityView.isReady() || readingAbilities || !abilitiesError.empty() || !hasWeapons) return;
    const auto file = dataFolder / abilities->file();
    if (isCurrent(file, AbilityView::kVersion)) abilityView.init(renderer, file, abilitiesError);
    else readingAbilities = abilitiesReader.init({"abilities", agentInUse, textOf(file)});
}

void App::askAbilityGun(size_t which) {
    if (!hasWeapons) return;
    for (Weapon& w : abilityGuns) {
        if (drawsAbilityGuns) break;
        if (!w.init(renderer, abilityGunsError)) return;
        connectGun(w);
        if (impacts.isReady()) connectBullets(w);
    }
    drawsAbilityGuns = true;
    const std::string& name = abilityGunNames[which];
    if (isCurrent(weaponFile(name))) abilityGuns[which].ask(renderer, name, weaponFile(name).wstring(), L"");
    else if (!readingAbilityGuns) {
        std::vector<std::string> args{"weapons", textOf(dataFolder)};
        for (const std::string& n : abilityGunNames)
            if (!isCurrent(weaponFile(n))) args.push_back(n);
        readingAbilityGuns = abilityGunsReader.init(args);
    }
}

// Until both are there, the abilities that take them out do nothing.
void App::pollAbilityGuns() {
    if (static double checked = 0; readingAbilityGuns && time - checked > .5) {
        checked = time;
        const int r = abilityGunsReader.check();
        if (r) readingAbilityGuns = false;
        if (r == 2) abilityGunsError = trLater("could not be read from the game");
        for (size_t k = 0; r == 1 && k < abilityGunNames.size(); k++)
            if (isCurrent(weaponFile(abilityGunNames[k]))) askAbilityGun(k);
    }
    bool all = !abilityGunNames.empty();
    for (size_t k = 0; k < abilityGunNames.size(); k++) {
        Weapon& w = abilityGuns[k];
        w.hands = weapon.hands;
        const bool comes = w.receive(sound, abilityGunsError) == 1;
        if (comes && abilityGun() == &w) w.bullets = abilities->loaded, w.reserve = 0;
        else if (comes) w.store(sound);
        all = all && w.ready() && w.name() == abilityGunNames[k];
    }
    if (abilities) abilities->armed = all;
}

void App::refillAbilities() {
    if (!abilities) return;
    abilityClicks = {};
    abilities->refill();
    changeHands(AbilityKit::Draw::Normal);
}

// Once per frame, before the steps: a click waits for the step that will use it.
void App::abilityKeys() {
    for (size_t k = 0; k < kAbilities; k++) {
        abilityClicks.down[k] = held[ActAbilityC + k];
        abilityClicks.clicked[k] |= clicked[ActAbilityC + k];
    }
    abilityClicks.clicked[AbilityX] |= returnsToUltimate();
    // a door or a rope at hand comes first
    abilityClicks.use |= clicked[ActUse] && !ropeAtHand() && !(parts.count() && parts.atHand(camera.eye).part >= 0);
    abilityClicks.leaves |= clicked[ActPrimary] || clicked[ActSecondary] || clicked[ActMelee] || clicked[ActLastWeapon]
        || clicked[ActNextWeapon] || clicked[ActPreviousWeapon];
    // the click that chose something in a menu does not throw a knife
    const bool shoots = triggerReleased && !ui.shopOpen && !(drill && drill->holds());
    abilityClicks.fire = shoots && valid[ActFire];
    abilityClicks.burst = shoots && valid[ActAim];
}

void App::pushAbilities(Command& c, float step) const {
    c.jumpHeld = held[ActJump] && alive;
    if (usesAbilities() && alive) abilities->push(c, player, level.world(), step);
    c.top *= mods.rules[RuleSpeed];
    c.gravity *= mods.rules[RuleGravity];
}

// After each step of the movement.
void App::stepAbilities(const Command& c) {
    for (Bot& b : bots.list) b.slowed = 1;
    if (!usesAbilities()) return;
    level.veils().clear();
    AbilityInput in = std::exchange(abilityClicks, [&] {
        AbilityInput next = abilityClicks;
        next.clicked = {};
        next.leaves = next.use = false;
        return next;
    }());
    if (!alive || defuse.since >= 0 || (drill && drill->holds())) in = {};
    if (player.rope) {  // Debuff_RopeAscender: no abilities
        in = {};
        in.leaves = true;
    }
    in.eye = player.pos + Vec3{0, 0, player.eye};
    in.look = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    in.moves = c;
    if (botsActive())
        for (size_t k = 0; k < bots.list.size(); k++)
            if (const Bot& b = bots.list[k]; b.alive) in.foes.push_back({int(k), b.j.pos, b.j.height, bots.head(b)});
    abilities->endless = settings.endlessAbilities > 0;
    const bool wasQuick = abilities->blocksWeapons();
    if (const Weapon* own = abilityGun(); own && !mode->endlessMagazine(settings) && !(mods.rules[RuleInfiniteAmmo] > 0)) abilities->loaded = own->bullets;
    abilities->step(in, player, level.world(), kStep);
    if (const auto to = std::exchange(abilities->moved, {})) teleport(*to);
    for (const int who : std::exchange(abilities->hits, {}))
        if (size_t(who) < bots.list.size()) bots.list[size_t(who)].j.tag(Tag::FarPellet);  // ForceModule_Tag_Light: ours, the lightest there is here
    for (Bot& b : bots.list)
        if (b.alive) b.slowed = abilities->slows(b.j.pos, level.world());
    for (const SmokeCloud& s : abilities->clouds)
        if (s.left() > 0) level.veils().push_back({s.center, s.radius()});
    changeHands(abilities->draw(wasQuick));
    if (Weapon* own = abilityGun()) own->bullets = abilities->loaded;
}

// Stopped, and looking to the same side.
void App::teleport(const Vec3& feet) {
    player.pos = feet;
    player.vel = {};
    player.output = player.apex = feet.z + player.height / 2;  // no fall is counted through it
    player.peakFeet = feet.z;
    player.smooth = player.smoothSpeed = 0;
    previousPlayer = player;
}

// The knives that left in the last steps, and what is seen and heard of everything.
void App::playAbilities() {
    if (!usesAbilities()) return;
    for (const AbilityEvent& e : abilities->events)
        if ((e.name == "updraft" || e.name.starts_with("dash.f") || e.name.starts_with("dash.l") || e.name == "dash.right" || e.name == "dash.reverse")
            && bots.pilot && botsActive())
            bots.pilot->heard(player.pos);
    abilityView.update(*abilities, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return directionOf(from, camera.eye); }, dt},
        drawAlpha);
    for (AbilityView::Line& l : std::exchange(abilityView.said, {}))
        if (narrates()) narrator.speak(sound, std::move(l.sound), l.priority, false, l.delay, l.patience);
    for (const AbilityShot& s : std::exchange(abilities->shots, {})) throwKnives(s);
}

void App::throwKnives(const AbilityShot& s) {
    static const Damage damage = daggerDamage();
    const Vec3 x = s.dir, y = Vec3{-std::sin(yaw), std::cos(yaw), 0}, z = cross(x, y);
    std::vector<std::pair<Hit, bool>> dead;
    bool head = false, body = false, isNew = true;
    mods.cause = kDagger;
    for (int k = 0; k < s.count; k++) {
        // in a burst, one in the middle and the others around it
        const float turn = s.count > 1 && k > 0 ? 6.2831853f * float(k - 1) / float(s.count - 1) : 0, off = k > 0 ? s.spread * .0174532925f : 0;
        Vec3 dir = x + (y * std::cos(turn) + z * std::sin(turn)) * std::tan(off);
        dir = dir * (1 / std::sqrt(dot(dir, dir)));
        const RayHit wall = level.world().raycast(camera.eye, camera.eye + dir * kDaggerRange);
        Bullet b{camera.eye, dir, {}};
        b.path.until = wall.found ? wall.t * kDaggerRange : kDaggerRange;
        const Hit hit = botsActive() && !(drill && drill->wait() > 0)
            ? bots.shoot(b.from, dir, b.path.until, damage, drawAlpha, &b.path, s.count > 1) : Hit{};
        scoreboard.shot(hit, std::exchange(isNew, false));
        const float reach = hit.found ? hit.dist : b.path.until;
        abilityView.flies(s.first + k + 1, b.from + dir * reach, !hit.found && wall.found);
        if (hit.found) {
            hitEffect(hit, b.from + dir * hit.dist, dir, 1);
            if (hit.damage > 0) (hit.region == Head ? head : body) = true;
            if (hit.killed) dead.emplace_back(hit, false);
        } else if (wall.found) {
            if (wall.part >= 0) parts.damage(wall.part, damage.at(b.path.until, 0));
            impacts.swing(b.from + dir * b.path.until, dot(wall.n, dir) > 0 ? wall.n * -1 : wall.n, dir, 0, "");
            if (hasSound) surfaceSounds.knife(sound, "", wall.surface, b.path.until);
        }
    }
    if ((head || body) && hasSound) sound.play(botRenderer.sounds[head ? 1 : 0]);
    if (dead.empty()) return;
    for (size_t i = 0; i < dead.size(); i++) {
        const Hit& hit = dead[i].first;
        Weapon::match.victim = botRenderer.agents.portrait(hit.agent);
        abilityKill = true;
        celebrateKill(weapon, hit.region == Head);
        abilityKill = false;
        feedKill(hit, kDagger, false);
        narrateKill(hit, false, int(dead.size() - 1 - i));
        abilities->killed(true);
    }
    life = mode->lifeAfterKill(life, settings);
}

void App::hudAbilities() {
    if (!usesAbilities()) return;
    const AbilityKit& a = *abilities;
    GameHud::Abilities h;
    h.agent = agentInUse;
    for (size_t k = 0; k < kAbilities; k++) {
        const auto& keys = settings.keys.t[ActAbilityC + k];
        h.slots[k] = {a.slots[k].charges, a.slots[k].most, a.slots[k].ready, a.slots[k].held, keys[0] ? keys[0] : keys[1], a.slots[k].back, a.slots[k].offers};
    }
    for (size_t k = 0; k < h.uses.size(); k++) {
        const auto& keys = settings.keys.t[k ? ActAim : ActFire];
        h.uses[k] = keys[0] ? keys[0] : keys[1];
    }
    h.points = a.ultimate.now;
    h.pointsMost = a.ultimate.most;
    // the kills only count while the ability is spent
    h.kills = a.slots[AbilityE].ready ? -1 : a.recharge.now;
    h.killsNeeded = a.recharge.needed;
    h.left = a.timer.whole > 0 ? a.timer.left / a.timer.whole : -1;
    gameHud.drawAbilities(h);
}
