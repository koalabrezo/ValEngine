// The 3D image of the frame.
#include "app/app.h"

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
    Light light;
    // Live Material Quality + Cast Shadows adjustments (instant visual feedback, no restart needed)
    const int matQ = int(settings.materialQuality);
    if (matQ == 1) { light.sun = 1.12f; light.ambient = 1.05f; light.exposure = 1.04f; }
    else if (matQ >= 2) { light.sun = 1.28f; light.ambient = 1.10f; light.exposure = 1.08f; }
    if (settings.castShadows <= 0) { light.open = 1.85f; light.sun *= 0.85f; }
    const Camera& view = viewCamera();
    weapon.drawn.reset();
    knife.drawn.reset();
    ModPoints& points = mods.bridge.pointsOf;
    if (level.hasMap) {
        points.beforeMap();
        scene.draw(renderer, view, light);
    }
    else if (rhythm) rhythm->draw(renderer, view, light.exposure);
    else {
        renderer.draw(level.blocks, view, light);
        sign.draw(renderer, view, light.exposure, float(time));
    }
    botRenderer.highlight.on = settings.outline > 0;
    botRenderer.highlight.color = int(settings.outlineColor);
    const Vec3& sun = level.map.sun;
    // the built-in rooms reflect what the weapons do
    ID3D11ShaderResourceView* reflection = level.hasMap ? scene.reflection() : weapon.reflection();
    // the body of the player, when it is seen from outside
    bots.held.reset();
    bots.bare = points.spread;
    bots.unseen = !outside() || mods.rules[RuleNoBody] > 0;
    if (outside() || points.spread) standBody(advance ? dt : 0.f);
    else bots.standing.reset();
    botRenderer.shield = deathmatch() ? deathmatchView.shield() : nullptr;
    if (botsActive() || ((bots.fallen || bots.standing) && botRenderer.isReady()))
        botRenderer.draw(renderer, level.hasMap ? &scene : nullptr, bots, drawAlpha, view, light, level.world(), sun, level.hasSun(), level.air, reflection, advance ? dt : 0.f, botsActive());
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
    spikeView.drawSolid(renderer, spikeFrame);
    if (usesAbilities()) abilityView.drawSolid(renderer, spikeFrame);
    // what one sees through goes over the solid things behind it
    if (level.hasMap) {
        scene.drawTranslucent(renderer);
        if (!level.glass.empty()) glass.draw(renderer, view, level.map.sun);
        if (level.sign) sign.draw(renderer, view, light.exposure, float(time));
    }
    impacts.draw(renderer, view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f);
    const SpikeView::Frame inHands{camera, light, air, sunVisible, sun, reflection, advance ? dt : 0.f, settings.leftHanded > 0};
    spikeView.draw(renderer, spikeFrame);
    if (deathmatch()) deathmatchView.draw(renderer, spikeFrame);
    if (usesAbilities()) abilityView.draw(renderer, spikeFrame, *abilities, shown.pos);
    if (defuse.since >= 0 && weapon.hands && spikeView.isReady() && !editor && !bots.fallen)
        spikeView.drawHands(renderer, inHands, *weapon.hands, defuse.since, defuse.leaves,
            spikeHere() ? spikeHere()->progress() : 0);
    else if (abilityInHand() && abilityView.isReady() && weapon.hands && !bots.fallen)
        abilityView.drawHands(renderer, inHands, *weapon.hands, *abilities,
            handsPace, slowly || player.height < settings.mov.height - 1, player.onGround);
    else if (!editor && !bots.fallen && !level.isMenu && !outside() && !(mods.rules[RuleNoWeapon] > 0)) (hand == 2 ? knife : weapon).draw(renderer, view, light, air, sunVisible, sun);
    else (hand == 2 ? knife : weapon).unseen();
    if (const auto& gun = (hand == 2 ? knife : weapon).drawn; gun && !onWeapon.empty()) {
        // the models of the game look to +Z with the right on +X; the ones of the mods, to +X with up on +Z
        static constexpr Matrix kFront{0, 0, 1, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 1};
        Camera near1 = view;
        near1.fovH = gun->fov;
        for (MeshView::Item& i : onWeapon) i.place = i.place * kFront * gun->place;
        mods.bridge.meshView.draw(renderer, {near1, light, air, sun, sunVisible}, onWeapon);
    }
    if (usesAbilities() && !bots.fallen) abilityView.drawOver(renderer, spikeFrame);
    renderShowcase(light.exposure);
    const bool raw = Scene::study() > 0 && Scene::study() < 10;
    const int quality = int(settings.graphicsQuality);
    float bloom = 0.f;
    if (rhythm && !rhythm->showsVideo()) bloom = light.bloom;
    else if (settings.bloom > 0) bloom = (quality >= 2) ? light.bloom * 1.15f : light.bloom * 0.70f;
    const auto finish = raw ? Renderer::Finish::Raw
        : ((rhythm && !ui.menuOpen) || settings.bloom > 0 || settings.materialQuality >= 1) ? Renderer::Finish::Soft
        : Renderer::Finish::Game;
    const float sharpness = (int(settings.textureQuality) == 0) ? -0.35f : (int(settings.textureQuality) >= 2 ? 0.85f : 0.0f);
    renderer.close(light.exposure, finish, test.on && test.bloom >= 0 ? test.bloom : bloom,
        settings.improveClarity, settings.vignette, sharpness);
    if (!editor && !level.isMenu && showsBanner()) banner.draw(renderer.ctx(), renderer.screenWidth(), renderer.screenHeight(), now());
}
