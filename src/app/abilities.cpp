// The abilities in the hands of whoever plays: their keys, what they do to the movement and to the weapon, and who they hit. The rules
// are in game/abilities/ability_kit.h and what is seen and heard in game/abilities/ability_view.h.
#include "app/app.h"
#include "game/abilities/practice_effects.h"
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
bool App::usesAbilities() const { return abilities && !rhythm && !editor && !level.isMenu; }

bool App::abilityInHand() const { return usesAbilities() && abilities->takesHands(); }

// Read from the game once, in the background.
void App::pollAbilities() {
    if (abilitiesOf != agentInUse) {
        abilitiesOf = agentInUse;
        level.veils().clear();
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
        if (r == 2) abilitiesError = "could not be read from the game";
    }
    if (!usesAbilities() || abilityView.isReady() || readingAbilities || !abilitiesError.empty() || !hasWeapons) return;
    if (!abilities->file()[0]) return;  // practice kit renders its own markers without an animation archive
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
    abilityClicks.leaves |= clicked[ActPrimary] || clicked[ActSecondary] || clicked[ActMelee]
        || clicked[ActNextWeapon] || clicked[ActPreviousWeapon];
    // the click that chose something in a menu does not throw a knife
    const bool shoots = triggerReleased && !ui.shopOpen && !(drill && drill->holds());
    abilityClicks.fire = shoots && valid[ActFire];
    abilityClicks.burst = shoots && valid[ActAim];
}

void App::pushAbilities(Command& c, float step) const {
    c.jumpHeld = held[ActJump] && alive;
    if (usesAbilities() && alive) abilities->push(c, player, level.world(), step);
}

// After each step of the movement.
void App::stepAbilities(const Command& c) {
    if (!usesAbilities()) return;
    level.veils().clear();
    AbilityInput in = std::exchange(abilityClicks, [&] {
        AbilityInput next = abilityClicks;
        next.clicked = {};
        next.leaves = false;
        return next;
    }());
    if (!alive || defuse.since >= 0 || (drill && drill->holds())) in = {};
    in.eye = player.pos + Vec3{0, 0, player.eye};
    in.look = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    in.moves = c;
    abilities->endless = settings.endlessAbilities > 0;
    const bool wasQuick = abilities->blocksWeapons();
    if(abilities->practiceKit()) {
        std::vector<Vec3> targets;
        if(botsActive())for(const auto& b:bots.list)if(b.alive)targets.push_back(b.j.pos);
        abilities->observeBots(targets);
    }
    abilities->step(in, player, level.world(), kStep);
    if(auto to=abilities->takeTeleport()) {
        const bool occupied=std::any_of(bots.list.begin(),bots.list.end(),[&](const Bot& b){return b.alive&&std::abs(b.j.pos.z-to->z)<190.f&&std::hypot(b.j.pos.x-to->x,b.j.pos.y-to->y)<85.f;});
        if(!occupied) { player.pos=*to; player.vel={}; player.smooth=player.smoothSpeed=0; player.onGround=true; player.groundZ=to->z; previousPlayer=player; }
    }
    for (const SmokeCloud& s : abilities->clouds)
        if (s.left() > 0) level.veils().push_back({s.center, s.radius()});
    const bool takes = abilities->takesHands();
    if (takes == std::exchange(abilityTook, takes)) return;
    if (takes) {
        (hand == 2 ? knife : weapon).store(sound);
        if (settings.autoEquip > 0) pickStrongest();
        return;
    }
    (hand == 2 ? knife : weapon).unholster(wasQuick ? Weapon::Draw::Quick : Weapon::Draw::Normal);
}

// The knives that left in the last steps, and what is seen and heard of everything.
void App::playAbilities() {
    if (!usesAbilities()) return;
    for (const AbilityEvent& e : abilities->events)
        if ((e.name == "updraft" || e.name.starts_with("dash.f") || e.name.starts_with("dash.l") || e.name == "dash.right" || e.name == "dash.reverse")
            && bots.pilot && botsActive())
            bots.pilot->heard(player.pos);
    abilityView.update(*abilities, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return sideOf(from, camera.eye); }, dt},
        drawAlpha);
    for (AbilityView::Line& l : std::exchange(abilityView.said, {}))
        if (narrates()) narrator.speak(sound, std::move(l.sound), l.priority, false, l.delay, l.patience);
    for (const AbilityShot& s : std::exchange(abilities->shots, {})) throwKnives(s);
    for (const PracticePulse& pulse : std::exchange(abilities->pulses, {})) practicePulse(pulse);
}

void App::throwKnives(const AbilityShot& s) {
    static const Damage damage = daggerDamage();
    const Vec3 x = s.dir, y = Vec3{-std::sin(yaw), std::cos(yaw), 0}, z = cross(x, y);
    std::vector<std::pair<Hit, bool>> dead;
    bool head = false, body = false, isNew = true;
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
            (hit.region == Head ? head : body) = true;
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
    life = mode->lifeAfterKill(life);
}

void App::practicePulse(const PracticePulse& pulse) {
    if (!botsActive() || (drill && drill->holds())) return;
    const auto result = resolvePracticePulse(bots, level.world(), pulse, drawAlpha);
    if(test.on) std::ofstream(test.folder / L"practice-abilities.txt",std::ios::app)
        << "kind " << int(pulse.kind) << " hits " << result.hits.size() << " revealed " << result.revealed << '\n';
    bool first = true;
    int killed = 0;
    for (const Hit& hit : result.hits) {
        scoreboard.shot(hit,std::exchange(first,false));
        if (hasSound && hit.found) sound.play(botRenderer.sounds[0]);
        if (hit.killed) {
            ++killed;
            Weapon::match.victim=botRenderer.agents.portrait(hit.agent);
            abilityKill=true; celebrateKill(weapon,false); abilityKill=false;
            feedKill(hit,abilities->damageName(pulse),false);
            narrateKill(hit,false,0);
            abilities->killed(true);
        }
    }
    if(killed)life=mode->lifeAfterKill(life);
}
void App::hudAbilities() {
    if (!usesAbilities()) return;
    const AbilityKit& a = *abilities;
    GameHud::Abilities h;
    h.agent = agentInUse;
    h.timerLabel = a.timerLabel();
    for(size_t k=0;k<kAbilities;k++)h.labels[k]=a.label(k);
    for (size_t k = 0; k < kAbilities; k++) {
        h.slots[k] = {a.slots[k].charges, a.slots[k].most, a.slots[k].ready, a.slots[k].held, settings.keys.first(Action(ActAbilityC + k))};
    }
    for (size_t k = 0; k < h.uses.size(); k++) {
        h.uses[k] = settings.keys.first(k ? ActAim : ActFire);
    }
    h.points = a.ultimate.now;
    h.pointsMost = a.ultimate.most;
    // the kills only count while the ability is spent
    h.kills = a.slots[AbilityE].ready ? -1 : a.recharge.now;
    h.killsNeeded = a.recharge.needed;
    h.left = a.timer.whole > 0 ? a.timer.left / a.timer.whole : -1;
    gameHud.drawAbilities(h);
}
