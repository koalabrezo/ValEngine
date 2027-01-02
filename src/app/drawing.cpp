// The 3D image of the frame.
#include "app/app.h"

void App::renderWorld(bool advance) {
    const Light light;
    const Camera& view = viewCamera();
    if(shadowView()){
        const float saved[4]{renderer.sky[0],renderer.sky[1],renderer.sky[2],renderer.sky[3]};
        if(agentInUse=="Mage"){renderer.sky[0]=.018f;renderer.sky[1]=.115f;renderer.sky[2]=.13f;}else{renderer.sky[0]=.02139f;renderer.sky[1]=.01473f;renderer.sky[2]=.1f;}
        renderer.targets();for(int i=0;i<4;i++)renderer.sky[i]=saved[i];
        const SpikeView::Frame shadow{view,light,{},1.f,{0,0,1},nullptr,advance?dt:0.f};
        targetingView.drawTargetMap(renderer,shadow,agentInUse=="Mage"?1:0);
        if(usesAbilities())for(auto& ability:abilitySlotViews)ability.draw(renderer,shadow,*abilities,shown.pos);
        // Sky dome and marker come from the original shadow targeting particles, not the normal-world arms.
        if(usesAbilities())abilitySlotViews[size_t(agentInUse=="Rift"?AbilityX:AbilityE)].drawOver(renderer,shadow);
        renderer.close(light.exposure);
        return;
    }
    if (level.hasMap) {
        scene.draw(renderer, view, light);
        if (!level.glass.empty()) glass.draw(renderer, view, level.map.sun);
        if (level.sign) sign.draw(renderer, view, light.exposure, float(time));
    }
    else if (rhythm) rhythm->draw(renderer, view, light.exposure);
    else {
        renderer.draw(level.blocks, view, light);
        sign.draw(renderer, view, light.exposure, float(time));
    }
    botRenderer.highlight.on = settings.outline > 0 || (usesAbilities()&&abilities->bloodVision());
    botRenderer.highlight.color = int(settings.outlineColor);
    botRenderer.highlight.bloodVision=usesAbilities()&&abilities->bloodVision();
    const Vec3& sun = level.map.sun;
    // the built-in rooms reflect what the weapons do
    ID3D11ShaderResourceView* reflection = level.hasMap ? scene.reflection() : weapon.reflection();
    if (botsActive())
        botRenderer.draw(renderer, bots, drawAlpha, view, light, level.world(), sun, level.hasSun(), level.air, reflection, advance ? dt : 0.f);
    const Vec3 air = level.air.at(view.eye - Vec3{0, 0, AirLight::kBelowEyes});
    impacts.draw(renderer, view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f);
    const SpikeView::Frame spikeFrame{view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f};
    const SpikeView::Frame inHands{camera, light, air, sunVisible, sun, reflection, advance ? dt : 0.f, settings.leftHanded > 0};
    spikeView.draw(renderer, spikeFrame);
    if(usesAbilities()){
        if(abilities->slotAssets()){for(auto& ability:abilitySlotViews)ability.draw(renderer,spikeFrame,*abilities,shown.pos);}
        else abilityView.draw(renderer,spikeFrame,*abilities,shown.pos);
    }
    auto* activeView=activeAbilityView();
    if (defuse.since >= 0 && weapon.hands && spikeView.isReady() && !editor && !bots.fallen)
        spikeView.drawHands(renderer, inHands, *weapon.hands, defuse.since, defuse.leaves,
            spikeHere() ? spikeHere()->progress() : 0);
    else if (abilityInHand() && activeView && activeView->isReady() && weapon.hands && !bots.fallen)
        activeView->drawHands(renderer, inHands, *weapon.hands, *abilities,
            handsPace, slowly || player.height < settings.mov.height - 1, player.onGround);
    else if (!editor && !bots.fallen && !level.isMenu && !(usesAbilities()&&abilities->remote())){
        weapon.empressHands=knife.empressHands=usesAbilities()&&abilities->bloodVision();
        (hand == 2 ? knife : weapon).draw(renderer, view, light, air, sunVisible, sun);
    }
    if(usesAbilities()&&!bots.fallen){if(abilities->slotAssets()){for(auto& ability:abilitySlotViews)ability.drawOver(renderer,spikeFrame);}else abilityView.drawOver(renderer,spikeFrame);}
    renderShowcase(light.exposure);
    const bool raw = Scene::study() > 0 && Scene::study() < 10;
    // Bloom is off, as on VALORANT's low graphics. Only the space of the rhythm mode, which is ours, has it, and not in front of the video.
    const float bloom = rhythm && !rhythm->showsVideo() ? light.bloom : 0.f;
    const auto finish = raw ? Renderer::Finish::Raw : rhythm && !ui.menuOpen ? Renderer::Finish::Soft : Renderer::Finish::Game;
    renderer.close(light.exposure, finish, test.on && test.bloom >= 0 ? test.bloom : bloom);
    if (!editor && !level.isMenu && showsBanner()) banner.draw(renderer.ctx(), renderer.screenWidth(), renderer.screenHeight(), now());
}
