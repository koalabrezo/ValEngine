// The 3D image of the frame.
#include "app/app.h"
#include "game/abilities/veto.h"
#include "game/abilities/waylay.h"

static BotPose::Ride rideOf(const ModPose& p) {
    BotPose::Ride r;
    r.seat = p.seat;
    for (int k = 0; k < 2; k++) r.grip[k] = p.hand[k], r.out[k] = p.along[k], r.peg[k] = p.foot[k];
    r.bend = p.bend;
    r.side = p.side;
    r.look = p.look;
    r.nod = p.nod;
    return r;
}

void App::standBody(float since) {
    const AgentBody* mine = botRenderer.agents.at(AgentPool::kPlayer);
    if (const auto& posed = mods.bridge.posed; posed && mine) bots.held.emplace(Bots::Held{posed->place, rideOf(posed->pose)});
    Player body = player;
    body.pos = shown.pos;
    bots.stand(body, yaw, pitch, gunInHand(), mine ? AgentPool::kPlayer : -1, mine ? mine->body : 0, since);
}

void App::renderWorld(bool advance) {
    const Light light;
    const Camera& view = viewCamera();
    weapon.drawn.reset();
    knife.drawn.reset();
    ModPoints& points = mods.bridge.pointsOf;
    if(shadowView()){
        const float saved[4]{renderer.sky[0],renderer.sky[1],renderer.sky[2],renderer.sky[3]};
        if(agentInUse=="Mage"){renderer.sky[0]=.018f;renderer.sky[1]=.115f;renderer.sky[2]=.13f;}else{renderer.sky[0]=.02139f;renderer.sky[1]=.01473f;renderer.sky[2]=.1f;}
        renderer.targets();for(int i=0;i<4;i++)renderer.sky[i]=saved[i];
        const SpikeView::Frame shadow{view,light,{},1.f,{0,0,1},nullptr,advance?dt:0.f};
        targetingView.drawTargetMap(renderer,shadow,agentInUse=="Mage"?1:agentInUse=="Rift"?2:0);
        if(usesAbilities())for(auto& ability:abilitySlotViews)ability.draw(renderer,shadow,*abilities,shown.pos);
        // Sky dome and marker come from the original shadow targeting particles, not the normal-world arms.
        if(usesAbilities())abilitySlotViews[size_t(agentInUse=="Rift"?AbilityX:AbilityE)].drawOver(renderer,shadow);
        renderer.close(light.exposure);
        return;
    }
    if (isoDomain && isoDomainScene) isoDomainScene->draw(renderer,view,light);
    else if (level.hasMap) {
        points.beforeMap();
        scene.draw(renderer, view, light);
    }
    else if (rhythm) rhythm->draw(renderer, view, light.exposure);
    else {
        renderer.draw(level.blocks, view, light);
        if (!isoDomain) sign.draw(renderer, view, light.exposure, float(time));
    }
    botRenderer.highlight.on = settings.outline > 0 || (usesAbilities()&&abilities->bloodVision());
    botRenderer.highlight.color = int(settings.outlineColor);
    botRenderer.highlight.bloodVision=usesAbilities()&&abilities->bloodVision();
    const Vec3& sun = level.map.sun;
    // the built-in rooms reflect what the weapons do
    ID3D11ShaderResourceView* reflection = isoDomain&&isoDomainScene ? isoDomainScene->reflection() : level.hasMap ? scene.reflection() : weapon.reflection();
    // the body of the player, when it is seen from outside
    bots.held.reset();
    bots.bare = points.spread;
    bots.unseen = !outside() || mods.rules[RuleNoBody] > 0;
    if (outside() || points.spread) standBody(advance ? dt : 0.f);
    else bots.standing.reset();
    botRenderer.shield = deathmatch() ? deathmatchView.shield() : nullptr;
    if (!duelEditor.editing()&&(botsActive() || ((bots.fallen || bots.standing) && botRenderer.isReady())))
        botRenderer.draw(renderer, level.hasMap ? &scene : nullptr, bots, drawAlpha, view, light, level.world(), sun, level.hasSun(), level.air, reflection, advance ? dt : 0.f, botsActive(),usesAbilities()&&dynamic_cast<const Waylay*>(abilities.get())&&static_cast<const Waylay*>(abilities.get())->hidesEnemies());
    const Vec3 air = level.air.at(view.eye - Vec3{0, 0, AirLight::kBelowEyes});
    std::vector<MeshView::Item> onWeapon;  // drawn over it
    if (auto& meshes = mods.bridge.meshes; !meshes.empty()) {
        const std::optional<Matrix> eyes = botRenderer.playerEyes(bots, drawAlpha);
        std::erase_if(meshes, [&](MeshView::Item& i) {
            if (i.on == ModLook::Weapon) onWeapon.push_back(i);
            if (i.on != ModLook::Eyes) return i.on == ModLook::Weapon;
            if (eyes) i.place = i.place * *eyes;
            return !eyes;
        });
        mods.bridge.meshView.draw(renderer, {view, light, air, sun, sunVisible}, meshes);
        meshes.clear();
    }
    points.draw(view, light, reflection, advance ? dt : 0.f);
    const SpikeView::Frame spikeFrame{view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f};
    if(!isoDomain)spikeView.drawSolid(renderer, spikeFrame);
    if (!duelEditor.editing()&&usesAbilities()) { if (abilities->slotAssets()) for (auto& ability: abilitySlotViews) ability.drawSolid(renderer,spikeFrame); else abilityView.drawSolid(renderer,spikeFrame); }
    // what one sees through goes over the solid things behind it
    if (isoDomain && isoDomainScene) isoDomainScene->drawTranslucent(renderer);
    else if (level.hasMap) {
        scene.drawTranslucent(renderer);
        if (!level.glass.empty()) glass.draw(renderer, view, level.map.sun);
        if (level.sign) sign.draw(renderer, view, light.exposure, float(time));
    }
    impacts.draw(renderer, view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f);
    const SpikeView::Frame inHands{camera, light, air, sunVisible, sun, reflection, advance ? dt : 0.f, settings.leftHanded > 0};
    if(!isoDomain)spikeView.draw(renderer, spikeFrame);
    if (deathmatch()) deathmatchView.draw(renderer, spikeFrame);
    if(!duelEditor.editing()&&usesAbilities()){
        if(abilities->slotAssets()){for(auto& ability:abilitySlotViews)ability.draw(renderer,spikeFrame,*abilities,shown.pos);}
        else abilityView.draw(renderer,spikeFrame,*abilities,shown.pos);
        if(agentInUse=="Stealth"&&abilities->slotAssets())for(const auto& clone:abilitySlotViews[size_t(AbilityC)].cloneGuns()){
            // Existing native default third-person firearm for the cloned type; no fabricated gun for melee.
            for(int i=0;i<kBotGuns;++i){const auto g=BotGun(i);if(_stricmp(clone.weapon.c_str(),gunName(g))!=0)continue;
                botRenderer.drawCloneGun(renderer,g,clone.socket,view,light,sun,sunVisible,level.air,reflection);break;
            }
        }
    }
    auto* activeView=activeAbilityView();
    if (!duelEditor.editing() && defuse.since >= 0 && weapon.hands && spikeView.isReady() && !editor && !bots.fallen)
        {if(!defuse.planting)spikeView.drawHands(renderer, inHands, *weapon.hands, defuse.since, defuse.leaves,
            spikeHere() ? spikeHere()->progress() : 0);
         else if(!spikeView.drawPlantHands(renderer,inHands,*weapon.hands,defuse.since))(hand==2?knife:weapon).unseen();}
    else if (!duelEditor.editing() && abilityInHand() && activeView && activeView->isReady() && weapon.hands && !bots.fallen)
        activeView->drawHands(renderer, inHands, *weapon.hands, *abilities,
            handsPace, slowly || player.height < settings.mov.height - 1, player.onGround);
    else if (!duelEditor.editing() && !editor && !bots.fallen && !level.isMenu && !outside() && !(mods.rules[RuleNoWeapon] > 0) && !(usesAbilities()&&abilities->remote())){
        weapon.empressHands=knife.empressHands=usesAbilities()&&abilities->bloodVision();const auto* veto=usesAbilities()?dynamic_cast<const Veto*>(abilities.get()):nullptr;weapon.evolutionHands=knife.evolutionHands=veto&&veto->ultimate.active;
        (hand == 2 ? knife : weapon).draw(renderer, view, light, air, sunVisible, sun);
    }
    else (hand == 2 ? knife : weapon).unseen();
    if (const auto& gun = (hand == 2 ? knife : weapon).drawn; gun && !onWeapon.empty()) {
        // the models of the game look to +Z with the right on +X; the ones of the mods, to +X with up on +Z
        static constexpr Matrix kFront{0, 0, 1, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 1};
        Camera near1 = view;
        near1.fovH = gun->fov;
        for (MeshView::Item& i : onWeapon) i.place = i.place * kFront * gun->place;
        mods.bridge.meshView.draw(renderer, {near1, light, air, sun, sunVisible}, onWeapon);
    }
    if(!duelEditor.editing()&&usesAbilities()&&!bots.fallen){if(abilities->slotAssets()){for(auto& ability:abilitySlotViews)ability.drawOver(renderer,spikeFrame);}else abilityView.drawOver(renderer,spikeFrame);}
    renderShowcase(light.exposure);
    const bool raw = Scene::study() > 0 && Scene::study() < 10;
    // Bloom is off, as on VALORANT's low graphics. Only the space of the rhythm mode, which is ours, has it, and not in front of the video.
    const float bloom = rhythm && !rhythm->showsVideo() ? light.bloom : 0.f;
    const auto finish = raw ? Renderer::Finish::Raw : rhythm && !ui.menuOpen ? Renderer::Finish::Soft : Renderer::Finish::Game;
    renderer.close(light.exposure, finish, test.on && test.bloom >= 0 ? test.bloom : bloom);
    if (!duelEditor.editing()&&!editor && !level.isMenu && showsBanner()) banner.draw(renderer.ctx(), renderer.screenWidth(), renderer.screenHeight(), now());
}
