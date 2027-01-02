#include "app/iso_domain_arena.h"
bool App::isoCanFight() const {
    const auto* kit = dynamic_cast<const Iso*>(abilities.get());
    return isoDomain && kit && kit->duelCanFight();
}
void App::isoOutcome(bool won) {
    if (auto* kit = dynamic_cast<Iso*>(abilities.get()); isoDomain && kit && kit->duelCanFight())
        kit->finishDuel(won);
}

void App::pollIsoDomain() {
    auto* kit = dynamic_cast<Iso*>(abilities.get());
    if (isoDomain) {
        if (!kit) { restoreIsoDomain(false, false, true); return; }
        if (const auto result = kit->takeDuelResult()) {
            restoreIsoDomain(result->won, result->timedOut); return;
        }
        if (!kit->duelActive()) { restoreIsoDomain(false, false, true); return; }
        return;
    }
    if (!kit || !usesAbilities() || !playing() || !alive || editor || rhythm || level.isMenu || defuse.since >= 0
        || (drill && (drill->holds() || drill->over())) || !botsActive() || !weapon.ready()
        || handsLoad.valid() || !request.weapon.empty() || life<=0) return;
    const auto duel = kit->takeDuelRequest();
    if (!duel) return;
    size_t chosen = bots.list.size();
    float nearest = 300.f * 300.f;
    for (size_t i = 0; i < bots.list.size(); ++i) {
        const Bot& b = bots.list[i];
        if (!b.exists || !b.alive || b.practiceFriendly || (deathmatch()&&b.safe>0)) continue;
        Vec3 off = b.j.pos - duel->enemyOrigin;
        if (float d = dot(off, off); d < nearest) { nearest = d; chosen = i; }
    }
    if (chosen == bots.list.size()) return;
    IsoDomainArena arena; // collision-only fallback when local extraction is unavailable
    MapCpu arenaMap;
    std::unique_ptr<Scene> authenticScene;
    Vec3 spawnPlayer=IsoDomainArena::playerSpawn,spawnEnemy=IsoDomainArena::enemySpawn;
    float spawnYaw=0.f,enemyYaw=3.14159265f;
    if(loadMap((dataFolder / L"IsoDomain.map").wstring(),arenaMap,isoDomainArtError)
       && arenaMap.spawnPoints.size()==2) {
        authenticScene=std::make_unique<Scene>();
        if(authenticScene->init(renderer,arenaMap,isoDomainArtError)) {
            spawnPlayer=arenaMap.spawnPoints[0].pos+Vec3{0,0,1};
            spawnEnemy=arenaMap.spawnPoints[1].pos+Vec3{0,0,1};
            spawnYaw=arenaMap.spawnPoints[0].yaw; enemyYaw=arenaMap.spawnPoints[1].yaw;
        } else authenticScene.reset();
    }
    IsoDomain saved;
    saved.player=player; saved.previous=previousPlayer; saved.shown=shown;
    saved.yaw=yaw; saved.pitch=pitch; saved.life=life; saved.healed=abilityHealed;
    saved.hand=hand; saved.previousHand=previousHand; saved.bullets=weapon.bullets; saved.reserve=weapon.reserve;
    saved.shots=weapon.shots; saved.weaponMatch=Weapon::match;
    saved.hasMap=level.hasMap; saved.backdrop=level.isBackdrop;
    saved.rules=bots.rules; saved.pilot=bots.pilot; saved.rng=bots.rng_;
    saved.botTime=bots.time_; saved.botStep=bots.step_; saved.target=chosen;
    saved.shootBack=bots.rules.shootBack; saved.matchTime=matchTime; saved.revealedAt=botsRevealedAt;
    const Bot& captured = bots.list[chosen];
    Bot opponent;
    opponent.agent = captured.agent; opponent.body = captured.body; opponent.gun = captured.gun;
    opponent.exists = opponent.alive = true; opponent.life = kFullLife;
    opponent.j.pos=spawnEnemy; opponent.j.onGround=true; opponent.j.groundZ=spawnEnemy.z-1;
    opponent.ant = opponent.j; opponent.yaw = opponent.gaze = enemyYaw;
    opponent.motion.look=opponent.motion.feet=opponent.yaw; opponent.before=opponent.motion;
    opponent.mode=Peeking; opponent.pointA=opponent.j.pos; opponent.pointB=opponent.j.pos+Vec3{std::cos(enemyYaw+1.5707963f)*650.f,std::sin(enemyYaw+1.5707963f)*650.f,0}; opponent.motion.gun=gunName(opponent.gun);
    opponent.magazine=captured.magazine; opponent.loaded=captured.loaded;
    std::vector<Bot> duelList{std::move(opponent)};
    saved.blocksWorld=std::move(level.blocksWorld); saved.blocks=std::move(level.blocks);
    saved.drill=std::move(drill); saved.list=std::move(bots.list);
    saved.fallen=std::move(bots.fallen); saved.ally=std::move(bots.practiceAlly);
    saved.botShots=std::move(bots.shots); saved.botSteps=std::move(bots.steps);saved.botKills=std::move(bots.kills);
    isoDomain.emplace(std::move(saved));
        if(authenticScene) { level.blocksWorld=std::move(arenaMap.collision); level.blocks.clear(); }
    else { level.blocksWorld=std::move(arena.collision); level.blocks=std::move(arena.blocks); }
    isoDomainScene=std::move(authenticScene);
    level.hasMap=false; level.isBackdrop=false;
    bots.list=std::move(duelList); bots.fallen.reset(); bots.practiceAlly.reset();
    bots.shots.clear(); bots.steps.clear();bots.kills.clear(); bots.pilot=nullptr;
    bots.rules.living=1; bots.rules.respawn=999; bots.rules.shootBack=false;
    player=Player{}; player.pos=spawnPlayer; player.onGround=true; player.groundZ=spawnPlayer.z-1;
    previousPlayer=shown=player; yaw=spawnYaw; pitch=0; life=kFullLife; abilityHealed=0; alive=true;
    if (weapon.ready()) weapon.bullets=weapon.num().magazine;
    triggerReleased=false; jumpRequested=false; botsRevealedAt=-1;
    ui.shopOpen=false;
    if (!kit->startDuel()) restoreIsoDomain(false,false,true);
    else if (isoDomainScene) kit->events.push_back({"X.arenaIntro",8000,IsoDomainArena::origin+Vec3{0,0,19}});
}
void App::restoreIsoDomain(bool won, bool timeout, bool cancelled) {
    if (!isoDomain) return;
    auto saved = std::move(*isoDomain);
    isoDomain.reset(); isoDomainScene.reset();
    level.blocksWorld=std::move(saved.blocksWorld); level.blocks=std::move(saved.blocks);
    level.hasMap=saved.hasMap; level.isBackdrop=saved.backdrop;
    drill=std::move(saved.drill);
    bots.list=std::move(saved.list); bots.fallen=std::move(saved.fallen); bots.practiceAlly=std::move(saved.ally);
    bots.rules=std::move(saved.rules); bots.pilot=saved.pilot;
    bots.rng_=saved.rng; bots.time_=saved.botTime; bots.step_=saved.botStep;
    bots.shots.clear(); bots.steps.clear();bots.kills.clear();
    bots.shots=std::move(saved.botShots);bots.steps=std::move(saved.botSteps);bots.kills=std::move(saved.botKills);player=saved.player; previousPlayer=saved.previous; shown=saved.shown;
    yaw=saved.yaw; pitch=saved.pitch; life=saved.life; abilityHealed=saved.healed; alive=life>0;
    hand=saved.hand; previousHand=saved.previousHand;
    weapon.bullets=saved.bullets; weapon.reserve=saved.reserve; weapon.shots=saved.shots;
    Weapon::match=std::move(saved.weaponMatch); matchTime=saved.matchTime; botsRevealedAt=saved.revealedAt;
    triggerReleased=false; jumpRequested=false;
    if (cancelled) return;
    if ((won || timeout) && saved.target < bots.list.size() && bots.list[saved.target].alive) {
        Hit hit;
        if(timeout&&!won&&deathmatch()){
            // A contract timeout eliminates both and awards neither a FFA kill.
            auto& target=bots.list[saved.target];hit.found=true;hit.region=Body;hit.damage=10000;
            Vec3 dir=target.j.pos-player.pos;float len=std::sqrt(dot(dir,dir));
            bots.hurt(target,hit,dir*(1.f/std::max(1.f,len)),Bot::kNobody,false);
        }else hit=bots.abilityDamage(saved.target, 10000.f, player.pos);
        if (hit.killed && won) {
            scoreboard.kill(hit);
            Weapon::match.victim=botRenderer.agents.portrait(hit.agent);
            celebrateKill(weapon); feedKill(hit, "Kill Contract", false);rewardKills(1);
        }
    }
    if (!won) { if(auto* match=deathmatch();match&&!timeout&&saved.target<bots.list.size())match->killedBy(int(saved.target));life=0;alive=false;die(Body,{0,0,1}); }
}

void App::stepIsoArenaArt(float dt) {
    if (!isoDomain || !isoDomainScene || !abilities) return;
    auto& state=*isoDomain;
    const Vec3 origin=IsoDomainArena::origin;
    const Vec3 offsets[]{{375,425,0},{-375,425,0},{.0033521652f,-625,0}};
    const float yaws[]{-1.04719755f,-2.09439936f,1.57080086f};
    // The three cooked actor placements and largest cube scale are exact.
    // Runtime blueprint curves are not reproduced: TTL uses the FX actor's
    // recorded lifespan 4 s and collision is a conservative planar proxy.
    for (int i=0;i<3;++i) {
        constexpr int id=8100;
        const Vec3 at=origin+offsets[i],normal{std::cos(yaws[i]),std::sin(yaws[i]),0};
        const Vec3 along{-normal.y,normal.x,0};
        if(state.coverAge==0) abilities->events.push_back({"X.cover",id+i,at});
        if(state.coverAge<4.f) {
            const World::VeilWall wall{at-along*150.f,at+along*150.f,520.f};
            level.mutableWorld().bulletBarriers.push_back(wall);
            level.veilWalls().push_back(wall);
            abilities->thrown.push_back({id+i,at,at,normal,state.coverAge});
            if(state.coverAge+dt>=4.f) abilities->events.push_back({"X.coverEnd",id+i,at});
        }
    }
    state.coverAge+=dt;
    state.fightSeen |= isoCanFight();
    if(state.fightSeen&&!isoCanFight()&&!state.outroShown) {
        state.outroShown=true;
        abilities->events.push_back({"X.arenaOutro",8000,origin});
        for(int i=0;i<3;++i)abilities->events.push_back({"X.coverEnd",8100+i,origin+offsets[i]});
        state.coverAge=4.f;
    }
}
