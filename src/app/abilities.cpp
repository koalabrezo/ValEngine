// The abilities in the hands of whoever plays: their keys, what they do to the movement and to the weapon, and who they hit. The rules
// are in game/abilities/ability_kit.h and what is seen and heard in game/abilities/ability_view.h.
#include "app/app.h"
#include <algorithm>
#include <cmath>
#include <utility>

// Not over the music, which has no ground to move on, nor with the editor or the main menu open.
bool App::usesAbilities() const { return abilities && !rhythm && !editor && !level.isMenu && !deathmatch(); }

bool App::abilityInHand() const { return usesAbilities() && abilities->takesHands(); }

bool App::concussed() const { return usesAbilities() && abilities->sight.concuss >= 0; }

bool App::returnsToUltimate() const { return clicked[ActLastWeapon] && usesAbilities() && heldBefore.wasUltimate(*abilities); }

// Once per frame, after the hand changed. The abilities that only pass by the hands do not count.
void App::noteHands() {
    if (!abilityInHand()) heldBefore.holds(hand);
    else if (abilities->ultimate.active && abilities->slots[AbilityX].held) heldBefore.holds(HeldBefore::kUltimate);
}

// Read from the game once, in the background.
void App::pollAbilities() {
    if (abilitiesOf != agentInUse) {
        abilitiesOf = agentInUse;
        abilityView.quiet(hasSound ? &sound : nullptr);
        abilityView.forget();
        abilities = kitOf(agentInUse);
        abilitiesError.clear();
        if (std::exchange(abilityTook, false)) (hand == 2 ? knife : weapon).unholster();
    }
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

void App::refillAbilities() {
    if (!abilities) return;
    abilityClicks = {};
    abilities->refill();
    if (std::exchange(abilityTook, false) && !abilities->takesHands()) (hand == 2 ? knife : weapon).unholster();
}

// Once per frame, before the steps: a click waits for the step that will use it.
void App::abilityKeys() {
    for (size_t k = 0; k < kAbilities; k++) {
        abilityClicks.down[k] = held[ActAbilityC + k];
        abilityClicks.clicked[k] |= clicked[ActAbilityC + k];
    }
    abilityClicks.clicked[AbilityX] |= returnsToUltimate();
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
    if (!usesAbilities()) return;
    level.veils().clear();
    level.screens().clear();
    AbilityInput in = std::exchange(abilityClicks, [&] {
        AbilityInput next = abilityClicks;
        next.clicked = {};
        next.leaves = false;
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
    abilities->endless = settings.endlessAbilities > 0;
    const bool wasBlocking = abilities->blocksWeapons();
    abilities->step(in, player, level.world(), kStep);
    for (const SmokeCloud& s : abilities->clouds)
        if (s.left() > 0) level.veils().push_back({s.center, s.radius()});
    level.screens() = abilities->screens;
    const bool takes = abilities->takesHands();
    if (takes == std::exchange(abilityTook, takes)) return;
    if (takes) {
        (hand == 2 ? knife : weapon).store(sound);
        abilityHand = hand;
        if (settings.autoEquip > 0) pickStrongest();
        return;
    }
    const WeaponDraw draw = abilities->draw(wasBlocking);
    (hand == 2 ? knife : weapon).unholster(draw == WeaponDraw::Instant ? Weapon::Draw::Instant : draw == WeaponDraw::Quick ? Weapon::Draw::Quick
        : Weapon::Draw::Normal);
}

// The shots that left in the last steps, what hits the bots where they stand, and what is seen and heard of everything.
void App::playAbilities() {
    if (!usesAbilities()) return;
    for (const AbilityEvent& e : abilities->events)
        if (e.loud && bots.pilot && botsActive()) bots.pilot->heard(player.pos);
    const bool hits = botsActive() && !(drill && drill->wait() > 0);
    for (const AbilityBlast& b : std::exchange(abilities->blasts, {}))
        for (Bot& bot : bots.list)
            if (hits && bot.alive && std::hypot(bot.j.pos.x - b.center.x, bot.j.pos.y - b.center.y) <= b.radius
                && bot.j.pos.z <= b.center.z + b.above && bot.j.pos.z + bot.j.height >= b.center.z - b.below)
                bot.dazed = std::max(bot.dazed, b.dazes);
    if (hits) harmBots();
    abilityView.update(*abilities, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return directionOf(from, camera.eye); }, dt},
        drawAlpha);
    // the beam that is on follows the view to the first wall or bot it meets (RunBeamTrace)
    if (const float reach = abilityView.beamReach(); reach > 0) {
        const Vec3 look{std::cos(camera.yaw) * std::cos(camera.tilt), std::sin(camera.yaw) * std::cos(camera.tilt), std::sin(camera.tilt)};
        const RayHit wall = level.world().raycast(camera.eye, camera.eye + look * reach);
        const Hit body = hits ? bots.aimAt(camera.eye, look, reach, drawAlpha) : Hit{};
        abilityView.beamEnd(beamEnd(camera.eye, look, reach, wall.found ? wall.t * reach : -1, body.found ? body.dist : -1));
    }
    for (AbilityView::Line& l : std::exchange(abilityView.said, {}))
        if (narrates()) narrator.speak(sound, std::move(l.sound), l.priority, false, l.delay, l.patience);
    for (const AbilityShot& s : std::exchange(abilities->shots, {})) abilityShot(s);
}

// What stands too close to something of the abilities that hurts, as long as it stands there: Neon's Fast Lane. Only the bots: our choice.
void App::harmBots() {
    std::vector<Hit> dead;
    for (size_t k = 0; k < bots.list.size(); k++) {
        const Bot& bot = bots.list[k];
        if (!bot.alive) continue;
        const float perSecond = abilities->harm(bot.j.pos);
        if (perSecond <= 0) continue;
        Hit hit = bots.harm(k, perSecond * dt, Vec3{0, 0, -1});
        hit.dist = std::sqrt(dot(bot.j.pos - player.pos, bot.j.pos - player.pos));
        if (hit.killed) dead.push_back(hit);
    }
    if (dead.empty()) return;
    const std::string cause = std::string(abilities->shotCause()).substr(0, std::string(abilities->shotCause()).find(':')) + ":C";
    for (size_t i = 0; i < dead.size(); i++) {
        Weapon::match.victim = botRenderer.agents.portrait(dead[i].agent);
        abilityKill = true;
        celebrateKill(weapon, false);
        abilityKill = false;
        feedKill(dead[i], cause, false);
        narrateKill(dead[i], false, int(dead.size() - 1 - i));
        abilities->killed(true);
    }
    life = mode->lifeAfterKill(life, settings);
}

void App::abilityShot(const AbilityShot& s) {
    const Damage damage = abilities->shotDamage();
    const float range = abilities->shotRange();
    const std::string cause = abilities->shotCause();
    const Vec3 x = s.dir, y = Vec3{-std::sin(yaw), std::cos(yaw), 0}, z = cross(x, y);
    std::vector<std::pair<Hit, bool>> dead;
    bool head = false, body = false, isNew = true;
    mods.cause = cause;
    for (int k = 0; k < s.count; k++) {
        // in a burst, one in the middle and the others around it
        const float turn = s.count > 1 && k > 0 ? 6.2831853f * float(k - 1) / float(s.count - 1) : 0, off = k > 0 ? s.spread * .0174532925f : 0;
        Vec3 dir = x + (y * std::cos(turn) + z * std::sin(turn)) * std::tan(off);
        dir = dir * (1 / std::sqrt(dot(dir, dir)));
        const RayHit wall = level.world().raycast(camera.eye, camera.eye + dir * range);
        Bullet b{camera.eye, dir, {}};
        b.path.until = wall.found ? wall.t * range : range;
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
            const Vec3 at = b.from + dir * b.path.until, facing = dot(wall.n, dir) > 0 ? wall.n * -1 : wall.n;
            if (const std::string impact = abilities->shotImpact(); !impact.empty())
                abilityView.play(impact, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return directionOf(from, camera.eye); }, dt},
                    s.first + k + 1, at, 1, facing);
            else {
                impacts.swing(at, facing, dir, 0, "");
                if (hasSound) surfaceSounds.knife(sound, "", wall.surface, b.path.until);
            }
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
        feedKill(hit, cause, false);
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
        h.slots[k] = {a.slots[k].charges, a.slots[k].most, a.slots[k].ready, a.slots[k].held, keys[0] ? keys[0] : keys[1]};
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
    h.fuel = a.fuel;
    // Is Slide Available of the fuel widget: SignatureAbilityResource.GetCurrentCharges() > 0
    h.slide = a.slots[AbilityE].charges > 0;
    gameHud.drawAbilities(h);
}
