#include "game/abilities/clove.h"
// The abilities in the hands of whoever plays: their keys, what they do to the movement and to the weapon, and who they hit. The rules
// are in game/abilities/ability_kit.h and what is seen and heard in game/abilities/ability_view.h.
#include "app/app.h"
#include "game/abilities/practice_effects.h"
#include "game/abilities/skye.h"
#include "game/abilities/viper.h"
#include "game/abilities/neon.h"
#include "game/abilities/yoru.h"
#include "game/abilities/sova.h"
#include "game/abilities/waylay.h"
#include "game/abilities/veto.h"
#include "game/abilities/iso.h"
#include "game/abilities/kayo.h"
#include "game/abilities/miks.h"
#include "game/abilities/tejo.h"
#include "game/abilities/astra.h"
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
bool App::usesAbilities() const { const auto* duel=customDuelConfig();return abilities && !rhythm && !editor && !level.isMenu && (!deathmatchContext()||settings.deathmatchAbilities>0) && (!duel||duel->skillsEnabled); }

bool App::abilityInHand() const { return usesAbilities() && abilities->takesHands(); }

AbilityView* App::activeAbilityView(){
    if(!usesAbilities())return nullptr;
    if(!abilities->slotAssets())return &abilityView;
    const int k=abilities->visualSlot();
    return k>=0&&k<kAbilities?&abilitySlotViews[size_t(k)]:nullptr;
}

// Read from the game once, in the background.
void App::pollAbilities() {
    if (abilitiesOf != agentInUse) {
        abilitiesOf = agentInUse;
        level.veils().clear();level.veilWalls().clear();level.mutableWorld().solidWalls.clear();level.mutableWorld().slowFields.clear();level.mutableWorld().bulletShields.clear();level.mutableWorld().bulletBarriers.clear();
        abilityView.quiet(hasSound ? &sound : nullptr);
        abilityView.forget();
        for(auto& view:abilitySlotViews){view.quiet(hasSound?&sound:nullptr);view.forget();}
        abilitySlotFailed={}; readingSlot=-1;
        abilities = kitOf(agentInUse);
        abilitiesError.clear();
        if (std::exchange(abilityTook, false)) (hand == 2 ? knife : weapon).unholster();
    }
    if (static double checked = 0; readingAbilities && time - checked > .5) {
        checked = time;
        const int r = abilitiesReader.check();
        if (r) readingAbilities = false;
        if (r == 2) {
            if(readingSlot>=0)abilitySlotFailed[size_t(readingSlot)]=true;
            else abilitiesError = trLater("could not be read from the game");
        }
        if(r)readingSlot=-1;
    }
    pollTargetingView();
    if (!usesAbilities() || readingAbilities || !hasWeapons) return;
    if(abilities->slotAssets()) {
        static constexpr char slots[]="CQEX";
        for(int k=0;k<kAbilities;k++) {
            auto& view=abilitySlotViews[size_t(k)];
            if(view.isReady()||abilitySlotFailed[size_t(k)])continue;
            const auto file=dataFolder/(agentInUse+"."+slots[k]+".abilities");
            if(isCurrent(file,AbilityView::kVersion)){
                std::string error;
                if(!view.init(renderer,file,error)){abilitySlotFailed[size_t(k)]=true;abilitiesError=error;}
            }else{
                readingSlot=k;
                readingAbilities=abilitiesReader.init({"abilities",agentInUse+":"+slots[k],textOf(file)});
                if(!readingAbilities){abilitySlotFailed[size_t(k)]=true;readingSlot=-1;}
                return;
            }
        }
        return;
    }
    if(abilityView.isReady()||!abilitiesError.empty())return;
    if (!abilities->file()[0]) return;  // practice kit renders its own markers without an animation archive
    const auto file = dataFolder / abilities->file();
    if (isCurrent(file, AbilityView::kVersion)) abilityView.init(renderer, file, abilitiesError);
    else readingAbilities = abilitiesReader.init({"abilities", agentInUse, textOf(file)});
}

void App::refillAbilities() {
    if(isoDomain)return;
    if (!abilities) return;
    abilityClicks = {};
    abilities->refill();
    if (std::exchange(abilityTook, false) && !abilities->takesHands()) (hand == 2 ? knife : weapon).unholster();
}

const MapProjection* App::abilityMap() const {return mapProjection(std::filesystem::path(options.map).stem().string());}

// Once per frame, before the steps: a click waits for the step that will use it.
void App::abilityKeys() {
    for(size_t key=0;key<plantedKeyUntilRelease.size();++key)if(!pressed[key])plantedKeyUntilRelease[key]=false;
    for (size_t k = 0; k < kAbilities; k++) {
        // A physically held key used for a genuine manual plant cannot activate its shared ability on release/cancel/finish.
        // An independent alternate ability binding remains available.
        const auto& keys=settings.keys.t[ActAbilityC+k];
        const bool free=std::any_of(keys.begin(),keys.end(),[&](int bind){return bindingDown(bind,pressed)&&!plantedKeyUntilRelease[size_t(bindingKey(bind))];});
        abilityClicks.down[k] = held[ActAbilityC + k]&&free;
        abilityClicks.clicked[k] |= clicked[ActAbilityC + k]&&free;
    }
    abilityClicks.leaves |= clicked[ActPrimary] || clicked[ActSecondary] || clicked[ActMelee] || clicked[ActLastWeapon]
        || clicked[ActNextWeapon] || clicked[ActPreviousWeapon];
    // the click that chose something in a menu does not throw a knife
    const auto* clove=usesAbilities()?dynamic_cast<const Clove*>(abilities.get()):nullptr;const bool post=clove&&clove->postDeathRuse(); const bool shoots = triggerReleased && !ui.shopOpen && !(drill && drill->holds()&&!post);
    abilityClicks.fire = shoots && valid[ActFire];
    abilityClicks.burst = shoots && valid[ActAim];
    abilityClicks.reloadClicked |= clicked[ActReload];
    abilityClicks.useClicked |= clicked[ActUse];abilityClicks.useHeld=held[ActUse];
    const bool map=usesAbilities()&&(alive||post)&&abilities->mapTargeting();const Vec3 mapCenter=post?clove->ruseCenter(player.pos):player.pos;
    abilityClicks.mapTarget.reset();
    if(map){
        if(const auto* projection=abilityMap()){
            if(!abilityMapOpen)abilityMapCursor=projection->project(mapCenter);
            float pixels=1024.f*abilities->mapWidgetScale()*renderer.screenHeight()/1080.f;
            if(abilities->mapRange()>0)pixels/=std::max(.001f,2.f*abilities->mapRange()*std::fabs(projection->xMultiplier));
            if(pixels>0){abilityMapCursor.u=std::clamp(abilityMapCursor.u+float(mouseX)/pixels,0.f,1.f);abilityMapCursor.v=std::clamp(abilityMapCursor.v+float(mouseY)/pixels,0.f,1.f);}
            if(test.on){const auto cursor=test.mapCursorAt(elapsed());if(cursor[0]>=0&&cursor[1]>=0)abilityMapCursor={std::clamp(cursor[0],0.f,1.f),std::clamp(cursor[1],0.f,1.f)};}
            const Vec3 planarCursor=projection->unproject(abilityMapCursor);
            if(const auto* tejo=dynamic_cast<const Tejo*>(abilities.get()))abilityClicks.mapTarget=tejo->directionMapPoint(planarCursor);
            if(!abilityClicks.mapTarget){
                abilityClicks.mapTarget=targetingView.targetMapFloor(planarCursor,mapCenter.z,level.world());
                if(!abilityClicks.mapTarget&&abilities->mapRange()>0)abilityClicks.mapTarget=mapFloor(level.world(),planarCursor,mapCenter.z);
            }
        }
    }
    abilityMapOpen=map;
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
    level.veils().clear();level.veilWalls().clear();level.mutableWorld().solidWalls.clear();level.mutableWorld().slowFields.clear();level.mutableWorld().bulletShields.clear();level.mutableWorld().bulletBarriers.clear();
    AbilityInput in = std::exchange(abilityClicks, [&] {
        AbilityInput next = abilityClicks;
        next.clicked = {};
        next.leaves = false;
        next.reloadClicked = false; next.useClicked=false;
        return next;
    }());
    const auto* postClove=dynamic_cast<const Clove*>(abilities.get());const bool postDeath=postClove&&postClove->postDeathRuse()&&!customDuelConfig();if ((!alive&&!postDeath) || defuse.since >= 0 || (drill && drill->holds()&&!postDeath&&!(agentInUse=="Pine"&&drill->wait()>0&&!customDuelConfig()))) in = {};
    if (player.rope) {  // Debuff_RopeAscender: no abilities
        in = {};
        in.leaves = true;
    }
    in.eye = player.pos + Vec3{0, 0, player.eye};
    in.look = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    if(abilities->remote()){in.look=abilities->remoteAim(in.look);yaw=std::atan2(in.look.y,in.look.x);pitch=std::atan2(in.look.z,std::hypot(in.look.x,in.look.y));}else if(auto* k=dynamic_cast<Kayo*>(abilities.get());k&&k->downed()){in.look=k->lockedAim();yaw=std::atan2(in.look.y,in.look.x);pitch=std::atan2(in.look.z,std::hypot(in.look.x,in.look.y));}
    if(agentInUse=="AggroBot"&&drill&&alive){in.spikeTarget.reset();if(auto* spike=spikeHere();spike&&!spike->ours()&&spike->state()==Spike::Planted){Vec3 d=spike->pos()+Vec3{0,0,44}-in.eye;if(std::sqrt(dot(d,d))<3500&&dot(d*(1.f/std::max(.01f,std::sqrt(dot(d,d)))),in.look)>.9f){in.spikeTarget=spike->pos();in.spikeDefuse=true;}}else if(!spikeHere()&&drill->attacks()&&spikeView.isReady()){auto h=level.world().raycast(in.eye,in.eye+in.look*2500,true);if(h.found){Vec3 pos=in.eye+in.look*(2500*h.t);auto floor=level.world().raycast(pos+Vec3{0,0,100},pos-Vec3{0,0,400},true);if(floor.found&&floor.n.z>.55f){pos.z+=100-500*floor.t;for(const auto& site:spikeView.sites(std::filesystem::path(options.map).stem().string()))if(site.placementTraceHolds(pos)&&level.world().deeper(pos+Vec3{0,0,3},42,196).background<5.f){in.spikeTarget=pos;in.spikeDefuse=false;break;}}}}}
    in.moves = c;
    // Test-only movement input, equivalent to astral WASD. No direct position, star, cast, bot or effect mutation.
    if(test.on&&test.astraFixture&&alive&&agentInUse=="Rift"&&elapsed()<7.0&&test.action=="astra-positive"){
        if(const auto* a=dynamic_cast<const Astra*>(abilities.get());a&&a->astral()){
            if(auto focus=a->shadowAim()){
                for(const auto& b:bots.list)if(b.alive){
                    static std::optional<Vec3> goal;
                    if(!goal)goal=b.j.pos; // stationary native bot, fixed once, not moved by fixture
                    Vec3 d=*goal-*focus;float n=std::hypot(d.x,d.y);
                    const float gain=std::min(1.f,n/85.f)/std::max(.001f,n);
                    const Vec3 view{std::cos(yaw),std::sin(yaw),0},side{-view.y,view.x,0};
                    in.moves.forward=dot(d,view)*gain;in.moves.side=dot(d,side)*gain;
                    break;
                }
            }
        }
    }
    abilities->endless = !customDuelContext() && (deathmatchContext()?settings.deathmatchEndlessAbilities:settings.endlessAbilities)>0;
    const bool wasQuick = abilities->blocksWeapons();
    if(test.on&&test.astraFixture&&agentInUse=="Rift")abilities->endless=false;
    const auto* vetoActivation=dynamic_cast<const Veto*>(abilities.get());
    const bool wasVetoActivation=vetoActivation&&vetoActivation->interceptorInstantReequip();
    if(abilities->practiceKit()) {
        std::vector<Vec3> targets;
        if(botsActive())for(const auto& b:bots.list)if(b.alive)targets.push_back(b.j.pos);
        abilities->observeBots(targets); std::vector<Vec3> noisy;if(botsActive())for(const auto& b:bots.list)if(b.alive&&(std::hypot(b.j.vel.x,b.j.vel.y)>220.f||(b.nShot>0&&b.tFlash<.04f)))noisy.push_back(b.j.pos);abilities->observeNoisyBots(noisy);
        std::vector<PracticeMarkedBot> marked;if(botsActive())for(size_t i=0;i<bots.list.size();i++){const auto& b=bots.list[i];if(b.alive&&b.fadeMark>0)marked.push_back({int(i),b.j.pos,b.fadeMark});}abilities->observeMarkedBots(marked);std::vector<PracticeBoundBot> bound;if(botsActive())for(size_t i=0;i<bots.list.size();i++){const auto& b=bots.list[i];if(b.alive&&b.seized>0)bound.push_back({int(i),b.seizeCenter,b.j.pos+Vec3{0,0,100}});}abilities->observeBoundBots(bound);std::vector<PracticeMarkedBot> netted;if(botsActive())for(size_t i=0;i<bots.list.size();i++){const auto& b=bots.list[i];if(b.alive&&b.cableNet>0)netted.push_back({int(i),b.j.pos,b.cableNet});}abilities->observeCableNetted(netted);
    }
    std::vector<PracticeAlly> allies;
    if(bots.practiceAlly){const auto& a=*bots.practiceAlly;allies.push_back({1,a.j.pos,a.life,a.alive});}
    abilities->observeAllies(allies);
    const auto vitals=lifeAndArmor();abilities->observeVitals(vitals.first,vitals.second);
    if(auto* veto=dynamic_cast<Veto*>(abilities.get()))veto->setBuyPhase(drill&&drill->wait()>0);
    if(auto* y=dynamic_cast<Yoru*>(abilities.get());y&&weapon.ready())y->observeWeaponName(weapon.name());
    abilities->step(in, player, level.world(), kStep);
    if(auto aim=abilities->takeViewRestore()){yaw=std::atan2(aim->y,aim->x);pitch=std::atan2(aim->z,std::hypot(aim->x,aim->y));}
    if(float damage=abilities->takeSelfDamage();damage>0&&alive&&!practiceInvulnerable()&&!abilities->returnImmune()){
        damage=abilities->absorbTemporary(damage);if(damage>0){
            if(damage>=life&&abilities->preventLethal())life=1;else{life-=damage;abilities->hurtPlayer();measures.damageTaken+=damage;if(life<=0)die(Body,{0,0,1});}
        }
    }
    for(const auto& action:std::exchange(abilities->spikeActions,{}))if(drill&&!editor){if(action.kind==PracticeSpikeAction::Defuse){if(auto* spike=spikeHere();spike&&!spike->ours()&&spike->state()==Spike::Planted&&spike->reaches(action.pos))spike->hold(Spike::kWingman);}else if(!spikeHere()&&drill->attacks())for(const auto& site:spikeView.sites(std::filesystem::path(options.map).stem().string()))if(site.placementTraceHolds(action.pos)&&level.world().deeper(action.pos+Vec3{0,0,3},42,196).background<5.f){drill->plantPracticeSpike(action.pos,action.yaw);break;}}
    for(const auto& action:std::exchange(abilities->allyActions,{}))if(action.id==1)bots.healPracticeAlly(action.amount,action.kind==PracticeAllyAction::Resurrect);
    if(float healing=abilities->takeHealing();healing>0&&life>0){const float gained=std::min(healing,std::max(0.f,100.f-lifeAndArmor().first));life+=gained;abilityHealed+=gained;}
    if(auto* k=dynamic_cast<Kayo*>(abilities.get()))if(auto hp=k->takeRebootHealth()){life=*hp;abilityHealed=std::max(0.f,50.f/.66f-(150.f-life));}
    if(auto armor=abilities->takeRestoredArmor()){life=100+*armor;abilityHealed=(50-*armor)/.66f-(150-life);}
    level.veilWalls()=abilities->walls;level.mutableWorld().solidWalls=abilities->solidWalls;level.mutableWorld().slowFields=abilities->slowFields;level.mutableWorld().bulletShields=abilities->bulletShields;level.mutableWorld().bulletBarriers=abilities->bulletBarriers;
    stepIsoArenaArt(kStep);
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
        abilityHand = hand;
        if (settings.autoEquip > 0) pickStrongest();
        return;
    }
    (hand == 2 ? knife : weapon).unholster(wasVetoActivation ? Weapon::Draw::Instant : wasQuick ? Weapon::Draw::Quick : Weapon::Draw::Normal);
}

// The knives that left in the last steps, and what is seen and heard of everything.
void App::playAbilities() {
    if (!usesAbilities()) return;
    if(test.on&&test.astraFixture&&agentInUse=="Rift"&&!abilities->events.empty()){
        std::ofstream trace(test.folder/L"astra-events.tsv",std::ios::app);
        for(const auto& e:abilities->events)trace<<elapsed()<<'\t'<<e.name<<'\t'<<e.id<<'\t'<<e.at.x<<'\t'<<e.at.y<<'\t'<<e.at.z<<'\n';
    }
    if(test.on&&(test.action=="clove-positive"||test.action=="clove-expiry")&&agentInUse=="Smonk"&&!abilities->events.empty()){
        std::ofstream f(test.folder/L"clove-x-events.tsv",std::ios::app);
        for(const auto& e:abilities->events)f<<elapsed()<<'\t'<<e.name<<'\t'<<e.id<<'\n';
    }
    for (const AbilityEvent& e : abilities->events)
        if ((e.name == "updraft" || e.name.starts_with("dash.f") || e.name.starts_with("dash.l") || e.name == "dash.right" || e.name == "dash.reverse")
            && bots.pilot && botsActive())
            bots.pilot->heard(player.pos);
    const AbilityView::Ear ear{camera.eye,[this](const Vec3& from){return directionOf(from,camera.eye);},dt};
    auto lines=[&](AbilityView& view){for(AbilityView::Line& l:std::exchange(view.said,{}))if(narrates())narrator.speak(sound,std::move(l.sound),l.priority,false,l.delay,l.patience);};
    if(abilities->slotAssets()) {
        const auto events=std::exchange(abilities->events,{});
        for(auto& view:abilitySlotViews){view.update(*abilities,events,hasSound?&sound:nullptr,ear,drawAlpha);lines(view);}
    }else{abilityView.update(*abilities,hasSound?&sound:nullptr,ear,drawAlpha);lines(abilityView);}
    for (const AbilityShot& s : std::exchange(abilities->shots, {})) throwKnives(s);
    for (const PracticePulse& pulse : std::exchange(abilities->pulses, {})) practicePulse(pulse);
}

void App::throwKnives(const AbilityShot& s) {
    if(auto* d=deathmatch())d->usedAbility();
    Damage damage=daggerDamage();if(s.firearm){damage.distance={1,0,s.damage,0,0};damage.regions={1,s.headFactor,s.legFactor};if(s.firearm==3)damage.distance={1,0,18,0,0,0,2000,18,0,0,1,4500,10,0,0};}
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
        if(s.firearm==3){
            if(auto* neon=dynamic_cast<Neon*>(abilities.get()))neon->observeBeamHit(b.from,b.from+dir*b.path.until,wall.found);
            auto hits=botsActive()&&!(drill&&drill->wait()>0)?bots.shootThroughPlayers(b.from,dir,b.path.until,damage,drawAlpha):std::vector<Hit>{};
            if(hits.empty())scoreboard.shot(Hit{},std::exchange(isNew,false));
            for(const auto& h:hits){scoreboard.shot(h,std::exchange(isNew,false));hitEffect(h,b.from+dir*h.dist,dir,1);if(h.damage>0)(h.region==Head?head:body)=true;if(h.killed)dead.emplace_back(h,false);}
            continue;
        }
        const Hit hit = botsActive() && !(drill && drill->wait() > 0)
            ? bots.shoot(b.from, dir, b.path.until, damage, drawAlpha, &b.path, s.count > 1) : Hit{};
        scoreboard.shot(hit, std::exchange(isNew, false));
        const float reach = hit.found ? hit.dist : b.path.until;
        if(!s.firearm)abilityView.flies(s.first + k + 1, b.from + dir * reach, !hit.found && wall.found);
        if(test.on&&s.firearm)std::ofstream(test.folder/L"ability-shots.txt",std::ios::app)<<"firearm "<<s.firearm<<" hit "<<hit.found<<" region "<<int(hit.region)<<" killed "<<hit.killed<<"\n";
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
        feedKill(hit,s.firearm==1?"Chamber:Q":s.firearm==2?"Chamber:X":s.firearm==3?"Neon:X":kDagger,false);
        narrateKill(hit, false, int(dead.size() - 1 - i));
        abilities->killed(true);if(hit.who>=0&&size_t(hit.who)<bots.list.size())abilities->observeAbilityKill(bots.list[hit.who].j.pos,s.firearm);
    }
    life = mode->lifeAfterKill(life, settings);if(life>=kFullLife)abilityHealed=0;rewardKills(int(dead.size()));
}

void App::practicePulse(const PracticePulse& pulse) {
    if(isoDomain)return;
    if (!botsActive() || (drill && drill->holds())) return;
    if(auto* d=deathmatch()){
        // FFA has no teammates: Miks' self heal is already handled by its kit.
        if(pulse.source&&std::string(pulse.source)=="Miks:Heal")return;
        d->usedAbility();
    }
    if(pulse.source&&std::string(pulse.source).starts_with("Waylay:"))if(auto* waylay=dynamic_cast<Waylay*>(abilities.get())){
        const auto affected=waylay->hinderTargets(bots,level.world(),pulse);
        for(size_t id:affected)if(id<bots.list.size()){auto& bot=bots.list[id];if(pulse.reveal>=bot.hindered){bot.hindered=bot.hinderedTotal=pulse.reveal;}/* Convergent Paths hinders only; it does not reveal opponents through walls. */}
        if(test.on){std::ofstream trace(test.folder/L"practice-abilities.txt",std::ios::app);trace<<"source "<<pulse.source<<" hits "<<affected.size()<<" half_width "<<pulse.range<<" duration "<<pulse.reveal;for(auto id:affected)if(id<bots.list.size())trace<<" bot "<<id<<" hindered "<<bots.list[id].hindered<<" revealed "<<bots.list[id].revealed;trace<<"\n";}
        return;
    }
    const auto result = pulse.source&&std::string(pulse.source)=="Iso:Q"&&dynamic_cast<Iso*>(abilities.get())?static_cast<Iso*>(abilities.get())->resolveUndercut(bots,pulse):resolvePracticePulse(bots, level.world(), pulse, drawAlpha);
    if(result.revealed&&pulse.source&&std::string(pulse.source)=="Sova:DroneDart")if(auto* s=dynamic_cast<Sova*>(abilities.get()))s->confirmDroneDart();
    if(test.on) std::ofstream(test.folder / L"practice-abilities.txt",std::ios::app)
        << "kind " << int(pulse.kind) << " hits " << result.hits.size() << " revealed " << result.revealed << " concussed " << result.concussed << '\n';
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
            abilities->killed(true);if(hit.who>=0&&size_t(hit.who)<bots.list.size())abilities->observeKill(bots.list[hit.who].j.pos);
        }
    }
    if(killed){life=mode->lifeAfterKill(life, settings);if(life>=kFullLife)abilityHealed=0;rewardKills(killed);}
}
bool App::makePracticeAlly(bool downed){ if(customDuelConfig()||deathmatchContext())return false;
    if(!alive||level.isMenu||!botsActive())return false;
    const Vec3 d{std::cos(yaw),std::sin(yaw),0},side{-d.y,d.x,0};const auto& w=level.world();
    const std::array<float,3> distances=agentInUse=="Grenadier"?std::array<float,3>{150,175,180}:std::array<float,3>{500,400,300};
    for(float dist:distances)for(float offset:{0.f,100.f,-100.f,200.f,-200.f}){
        const Vec3 raw=player.pos+d*dist+side*offset;
        auto floor=w.raycast(raw+Vec3{0,0,180},raw-Vec3{0,0,250},true);if(!floor.found||floor.n.z<.65f)continue;
        Vec3 at=raw+Vec3{0,0,182-430*floor.t};
        if(w.deeper(at,42,196).background>1||!w.sees(camera.eye,at+Vec3{0,0,50}))continue;
        if(std::any_of(bots.list.begin(),bots.list.end(),[&](const Bot& b){return b.alive&&std::hypot(b.j.pos.x-at.x,b.j.pos.y-at.y)<100;}))continue;
        bots.setPracticeAlly(at,yaw+3.14159265f,downed,w);return true;
    }
    return false;
}
void App::hudAbilities() {
    if (!usesAbilities()) return;
    const AbilityKit& a = *abilities;
    GameHud::Abilities h;
    h.agent = agentInUse;
    if(const auto* miks=dynamic_cast<const Miks*>(&a))h.miksHeal=miks->healMode();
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
    h.left = a.timer.whole > 0 && !(a.slotAssets()&&a.remote()) ? a.timer.left / a.timer.whole : -1;
    if(const auto* skye=dynamic_cast<const Skye*>(&a)){h.fuel=skye->fuel();if(h.timerLabel=="REGROWTH")h.left=-1;if(a.remote())h.left=a.timer.whole>0?a.timer.left/a.timer.whole:-1;}
    if(const auto* viper=dynamic_cast<const Viper*>(&a)){h.fuel=viper->fuel();if(h.timerLabel=="TOXIN")h.left=-1;}
    if(const auto* neon=dynamic_cast<const Neon*>(&a)){h.fuel=neon->fuel();h.left=-1;h.kills=a.slots[AbilityE].charges>0?-1:a.recharge.now;}
    if(const auto* k=dynamic_cast<const Kayo*>(&a);k&&k->downed())h.left=-1;
    if(agentInUse=="Hunter"&&a.visualSlot()==AbilityX)h.left=-1;if(agentInUse=="AggroBot"&&a.remote())h.left=a.timer.whole>0?a.timer.left/a.timer.whole:-1;
    gameHud.drawAbilities(h);
}

void App::pollTargetingView(){
    if(!usesAbilities()||(agentInUse!="Wraith"&&agentInUse!="Sarge"&&agentInUse!="Mage"&&agentInUse!="Rift"&&agentInUse!="Cashew"&&agentInUse!="Iris")||targetingView.isReady()||targetingFailed||!hasWeapons)return;
    if(targetingReading){const int status=targetingReader.check();if(!status)return;targetingReading=false;if(status==2){targetingFailed=true;return;}}
    const auto* map=abilityMap();if(!map){targetingFailed=true;return;}
    auto file=dataFolder/(std::string(map->name)+".targeting");
    if(isCurrent(file,AbilityView::kTargetVersion)){
        std::string error;if(!targetingView.initTargetMap(renderer,file,error)){targetingFailed=true;abilitiesError=error;}
    }else if(!targetingReading){targetingReading=targetingReader.init({"targeting",std::string(map->name),textOf(file)});targetingFailed=!targetingReading;}
}
#include "app/iso_domain_host.inc"
