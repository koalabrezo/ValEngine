// The spike in the hands of whoever plays: defusing it, what its explosion does and what the screen says about it. Its rules are in
// game/spike/spike.h and its looks in game/spike/spike_view.h.
#include "app/app.h"
#include <algorithm>
#include <utility>

Spike* App::spikeHere() { return drill && !editor ? drill->spike() : nullptr; }

SpikeView::Ear App::spikeEar() const {
    return {camera.eye, [this](const Vec3& from) { return directionOf(from, camera.eye); }, dt};
}

// Read from the game once, in the background, and from the disk only when a drill has one.
void App::pollSpike() {
    if (static double checked = 0; readingSpike && time - checked > .5) {
        checked = time;
        const int r = spikeReader.check();
        if (r) readingSpike = false;
        if (r == 2) spikeError = trLater("could not be read from the game");
    }
    if (spikeView.isReady() || readingSpike || !spikeError.empty() || !hasWeapons || !(spikeHere() || editor || (drill&&drill->attacks()))) return;
    if (!isCurrent(spikeFile, SpikeView::kVersion)) readingSpike = spikeReader.init({"spike", textOf(spikeFile)});
    else if (spikeView.init(renderer, spikeFile, spikeError)) botRenderer.defuser = spikeView.defuser();
}

bool App::canDefuse() {
    if(usesAbilities()&&abilities->cloaked())return false;
    const Spike* s = spikeHere();
    return s && !ownMovement() && !s->ours() && s->state() == Spike::Planted && alive && player.onGround && !drill->holds() && s->reaches(player.pos);
}

bool App::canPlant() {
    if(!drill||editor||!drill->canPracticePlant()||!alive||!player.onGround||player.rope||ownMovement()||!spikeView.isReady())return false;
    if(usesAbilities()&&(abilities->cloaked()||abilities->remote()||abilities->blocksWeapons()||abilityInHand()))return false;
    const Vec3 p=player.pos;
    const auto floor=level.world().raycast(p+Vec3{0,0,12},p-Vec3{0,0,24},true);
    if(!floor.found||floor.n.z<.65f||level.world().deeper(p+Vec3{0,0,3},42,196).background>=5.f)return false;
    return spikeView.validPlantSite(std::filesystem::path(options.map).stem().string(),p);
}

// Before each step of movement: contextual plant/defuse takes priority only inside a valid objective.
void App::holdDefuse(Command& c) {
    const bool plants = defuse.since>=0 ? defuse.planting : valid[ActSpike]&&!canDefuse()&&canPlant();
    if (plants) {
        // Release, movement invalidation, death or another planter cancels completely. No half-plant.
        if(!valid[ActSpike]||ui.shopOpen||!canPlant()) {if(defuse.planting)dropDefuse();return;}
        if(defuse.since<0){defuse.since=0;defuse.planting=true;for(int bind:settings.keys.t[ActSpike])if(bindingDown(bind,pressed))plantedKeyUntilRelease[size_t(bindingKey(bind))]=true;spikeView.plantAudio(hasSound?&sound:nullptr,true);(hand==2?knife:weapon).store(sound);if(settings.autoEquip>0)pickStrongest();}
        defuse.since+=kStep;
        c.forward=c.side=0;c.jump=c.jumpHeld=false;
        if(defuse.since>=Spike::kPlant-1e-5f){drill->plantPracticeSpike(player.pos,yaw);dropDefuse();}
        return;
    }
    if (!valid[ActSpike] || ui.shopOpen || defuse.leaves >= 0 || !canDefuse()) {
        letDefuse();
        return;
    }
    if (defuse.since < 0) {
        defuse.since = 0;
        (hand == 2 ? knife : weapon).store(sound);
        if (settings.autoEquip > 0) pickStrongest();
        if (narrates()) narrator.say(sound, narration.defuse(spikeHere()->left()));
    }
    defuse.since += kStep;
    c.forward = c.side = 0;
    c.jump = false;
    c.crouch = true;
    spikeHere()->hold(Spike::kPlayer);
}

// The defuser goes down before the weapon comes back.
void App::letDefuse() {
    if (defuse.since < 0) return;
    if (defuse.leaves < 0) defuse.leaves = 0;
    else if ((defuse.leaves += kStep) >= SpikeView::kLeaves) dropDefuse();
}

// "Auto-Equip Prioritizes: Strongest": the primary, or else the sidearm, comes back whatever was in the hand, after the spike and
// after an ability. Chosen as the hands are taken, so a weapon that has to be read from the disk is ready by the time they are free.
void App::pickStrongest() {
    const int best = loadout[0].empty() ? 1 : 0;
    if (hand == best || loadout[size_t(best)].empty() || request.reading) return;
    if (slotOf(wantedWeapon) == best) hand = best;
    else use(loadout[size_t(best)], std::string(skinInUse[loadout[size_t(best)]]));
    changeHand();
    weapon.store(sound);
}

// The game draws what comes back with its instant equip: the short animation at double speed, ready in .15 to .25 s (.5 s on the
// Operator).
void App::dropDefuse(bool instant) {
    const auto before=std::exchange(defuse, {});
    if(before.since<0)return;
    if(before.planting&&before.since<Spike::kPlant-1e-5f)spikeView.plantAudio(hasSound?&sound:nullptr,false);
    spikeView.lowerHands();
    triggerReleased = false;
    (hand == 2 ? knife : weapon).unholster(instant ? Weapon::Draw::Instant : Weapon::Draw::Normal);
}

// Nothing stops the explosion, not even walls.
void App::feelExplosion() {
    const Spike* s = spikeHere();
    const float radius = s ? s->blast() : 0;
    if (radius <= 0) return;
    if (botsActive()) spikeView.kills(hasSound ? &sound : nullptr, spikeEar(), bots.blast(s->pos(), radius));
    if (practiceInvulnerable()) return;
    const Vec3 d = s->pos() - (player.pos + Vec3{0, 0, player.height / 2});
    const float away = std::sqrt(dot(d, d));
    if (life <= 0 || away > radius) return;
    life = 0;
    spikeView.killsPlayer(hasSound ? &sound : nullptr);
    die(Body, d * (-1 / std::max(1.f, away)));
    if (bots.fallen) bots.fallen->exists = false;  // nothing is left of the body
}

void App::seeSpike(bool runs) {
    if (editor && editor->plan.spike) spikeView.show(*editor->plan.spike);
    else spikeView.update(spikeHere(), runs, hasSound ? &sound : nullptr, spikeEar());
}

void App::hudSpike() {
    const bool active=defuse.since>=0&&defuse.leaves<0;
    if(active&&defuse.planting)gameHud.drawDefuse(settings.keys.first(ActSpike),defuse.since/Spike::kPlant,true);
    else if(spikeHere()&&((active&&!defuse.planting)||canDefuse()))gameHud.drawDefuse(settings.keys.first(ActSpike),active?spikeHere()->progress()/Spike::kDefuse:-1);
    else if(canPlant())gameHud.drawDefuse(settings.keys.first(ActSpike),-1,true);
}
