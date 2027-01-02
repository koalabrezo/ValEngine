// The settings: general, controls, video and audio. The crosshair has a file of its own.
#include "app/app.h"
#include "app/hud_style.h"
#include "game/settings/valorant_config.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

void App::importValorantSettings() {
    ValorantImport imported;
    std::string error;
    if (!importLatestValorantConfig(settings, imported, error)) {
        settingsNotice = tr(error);
        settingsNoticeAt = time;
        return;
    }
    if (!test.on && !settingsFile.empty()) saveSettings(settings, settingsFile);
    char sensBuf[32];
    std::snprintf(sensBuf, sizeof sensBuf, "%.3g", double(settings.sens));
    std::string summary = tr("Imported from VALORANT: ");
    if (imported.sens) summary += tr("sens ") + std::string(sensBuf);
    if (imported.crosshairs > 0)
        summary += (imported.sens ? ", " : "") + std::to_string(imported.crosshairs)
            + (imported.crosshairs == 1 ? tr(" crosshair") : tr(" crosshairs"));
    if (imported.keys > 0)
        summary += (imported.sens || imported.crosshairs > 0 ? ", " : "") + std::to_string(imported.keys)
            + (imported.keys == 1 ? tr(" custom key") : tr(" custom keys"));
    if (!imported.sens && imported.crosshairs == 0 && imported.keys == 0) summary += tr("settings updated");
    summary += ".";
    settingsNotice = std::move(summary);
    settingsNoticeAt = time;
}

void App::generalPage() {
    if (kit.side(tr("IMPORT FROM VALORANT"))) kit.ask("import valorant");
    kit.sideText(tr("Copies your sensitivity, crosshairs, key bindings and the other settings both games have from the VALORANT on this PC."));
    if (!settingsNotice.empty() && time - settingsNoticeAt < 10) kit.sideText(settingsNotice);
    if (kit.confirm("import valorant", tr("IMPORT FROM VALORANT"),
            tr("Replaces your sensitivity, crosshairs, key bindings, hold or toggle, auto-equip, weapon hand, blood, tracers and enemy highlight color with those of the last VALORANT account used on this PC."),
            tr("IMPORT")))
        importValorantSettings();
    kit.beginList("general", MenuKit::kTop);
    int language = int(settings.language);
    if (kit.dropdown(tr("Language"), language, hud::languageNames()))
        settings.language = Language(language);
    if (!hud::canDisplay(settings.language))
        kit.note(tr("Install the corresponding language fonts in Windows and restart ValEngine."));
    kit.section(tr("ACCESSIBILITY"));
    kit.onOff(tr("Show Enemy Highlight"), settings.outline);
    kit.inside(true);
    kit.enabled(settings.outline > 0);
    int color = int(settings.outlineColor);
    // in the order of BotHighlight
    if (kit.dropdown(tr("Enemy Highlight Color"), color, {tr("Red (Default)"), tr("Purple (Tritanopia)"), tr("Yellow (Deuteranopia)")})) settings.outlineColor = float(color);
    kit.enabled(true);
    kit.inside(false);

    kit.section(tr("MOUSE"));
    kit.slider(tr("Sensitivity: Aim"), settings.sens, .01f, 3, 3, tr("The same number as in VALORANT. Click the box to write it."));
    kit.slider(tr("Scoped Sensitivity Multiplier"), settings.scopeSens, .1f, 3, 3);
    kit.slider(tr("ADS Sensitivity Multiplier"), settings.adsSens, .1f, 3, 3);

    kit.section(tr("OTHER"));
    kit.pair(tr("First Person Handedness"), settings.leftHanded, tr("Right"), tr("Left"), tr("The hand that holds the weapons, the knife and the abilities."));

    kit.section(tr("INTERFACE"));
    kit.onOff(tr("Show HUD"), settings.showHud, tr("Off: only the crosshair and the kill banner stay."));
    const auto& chatKey = settings.keys.t[ActChat];
    kit.onOff(tr("Show Chat"), settings.showChat, (tr("Off: no message comes up. ") + tr(keyName(chatKey[chatKey[0] ? 0 : 1])) + tr(" still opens it.")).c_str());
    kit.onOff(tr("Show Kill Banner"), settings.killBanner, tr("Off: no kill sound either."));
    kit.inside(true);
    kit.enabled(settings.killBanner > 0);
    if (kit.onOff(tr("Show Skull in the Default Banner"), settings.skull)) banner.skull(settings.skull > 0);
    kit.enabled(true);
    kit.inside(false);

    kit.section(tr("EFFECTS"));
    kit.onOff(tr("Show Blood"), settings.blood, tr("Off: sparks."));
    kit.onOff(tr("Show Bullet Tracers"), settings.tracers);
    kit.endList();
}

void App::keyRow(Action a) {
    auto& slots = settings.keys.t[size_t(a)];
    const int box = kit.keys(tr(kActionInfos[size_t(a)].name), tr(keyName(slots[0])), tr(keyName(slots[1])), ui.captureAction == a ? ui.captureSlot : -1);
    if (box < 0 || ui.captureAction >= 0 || ui.captureRest) return;
    if (box >= 2) slots[size_t(box - 2)] = 0;
    else {
        ui.captureAction = a;
        ui.captureSlot = box;
        ui.captureReleased = false;
    }
}

void App::controlsPage() {
    kit.sideText(tr("Click a box and press a key, a mouse button or the wheel. Esc cancels, and the right button clears it."));
    if (kit.side(tr("RESET KEY BINDINGS"))) kit.ask("reset keys");
    if (kit.confirm("reset keys", tr("RESET KEY BINDINGS"), tr("Every key of the three pages goes back to the default."), tr("RESET"))) settings.keys.standard();
    kit.subtabs({tr("ACTIONS"), tr("EQUIPMENT"), tr("INTERFACE")}, subpage[ControlsPage]);
    kit.beginList("controls", MenuKit::kUnderSubtabs);
    switch (subpage[ControlsPage]) {
        case 0:
            kit.section(tr("MOVEMENT"));
            for (const Action a : {ActForward, ActBack, ActLeft, ActRight}) keyRow(a);
            keyRow(ActWalk);
            kit.onOff(tr("Toggle Walk"), settings.toggleWalk);
            keyRow(ActJump);
            keyRow(ActCrouch);
            kit.onOff(tr("Toggle Crouch"), settings.toggleCrouch);
            kit.section(tr("WORLD"));
            keyRow(ActUse);
            keyRow(ActSpike);
            kit.section(tr("ABILITIES"));
            for (const Action a : {ActAbilityC, ActAbilityQ, ActAbilityE, ActUltimate}) keyRow(a);
            break;
        case 1:
            kit.section(tr("WEAPONS"));
            for (const Action a : {ActFire, ActAim}) keyRow(a);
            kit.pair(tr("Aim Down Sights"), settings.toggleAim, tr("Hold"), tr("Toggle"));
            kit.pair(tr("Sniper Rifle Aim"), settings.toggleScope, tr("Hold"), tr("Toggle"));
            for (const Action a : {ActReload, ActInspect}) keyRow(a);
            kit.section(tr("EQUIP"));
            for (const Action a : {ActPrimary, ActSecondary, ActMelee, ActLastWeapon, ActNextWeapon, ActPreviousWeapon}) keyRow(a);
            kit.onOff(tr("Cycle to Next/Prev Weapon Wraps Inventory"), settings.cycleWraps, tr("After the knife comes the primary weapon again."));
            kit.pair(tr("Auto-Equip Prioritizes"), settings.autoEquip, tr("Most Recent"), tr("Strongest"), tr("Which weapon comes back after an ability or the spike."));
            break;
        default:
            kit.section(tr("INTERFACE"));
            for (const Action a : {ActShop, ActScoreboard, ActChat, ActRestart}) keyRow(a);
    }
    kit.endList();
}

// The window always covers the monitor: what changes is the size of what is drawn, stretched to it.
void App::resolutionRow() {
    struct Shape { int w, h; const char* name; };
    static constexpr Shape kKnown[]{
        {2560, 1440, "16:9"}, {1920, 1080, "16:9"}, {1760, 990, "16:9"}, {1600, 900, "16:9"}, {1366, 768, "16:9"}, {1280, 720, "16:9"},
        {2560, 1600, "16:10"}, {1920, 1200, "16:10"}, {1728, 1080, "16:10"}, {1680, 1050, "16:10"}, {1440, 900, "16:10"}, {1280, 800, "16:10"},
        {1920, 1440, "4:3"}, {1600, 1200, "4:3"}, {1440, 1080, "4:3"}, {1400, 1050, "4:3"}, {1280, 960, "4:3"}, {1152, 864, "4:3"}, {1024, 768, "4:3"},
        {1350, 1080, "5:4"}, {1280, 1024, "5:4"}};
    const int w = int(renderer.windowWidth()), h = int(renderer.windowHeight());
    std::vector<Shape> all{{0, 0, tr("Monitor")}};
    for (const Shape& s : kKnown)
        if (s.w <= w && s.h <= h && (s.w != w || s.h != h)) all.push_back(s);
    std::vector<std::string> names;
    int current = 0;
    for (size_t k = 0; k < all.size(); k++) {
        names.push_back(std::to_string(k ? all[k].w : w) + " x " + std::to_string(k ? all[k].h : h) + " (" + all[k].name + ")");
        if (k && all[k].w == int(settings.resolutionWidth) && all[k].h == int(settings.resolutionHeight)) current = int(k);
    }
    if (!kit.dropdown(tr("Resolution"), current, names, tr("Always stretched to the whole monitor."))) return;
    settings.resolutionWidth = float(all[size_t(current)].w);
    settings.resolutionHeight = float(all[size_t(current)].h);
}

void App::videoPage() {
    const auto fps = [&](const char* name, float& v) {
        int n = int(v);
        if (kit.slider(name, n, 0, 500, nullptr, tr("Unlimited"))) v = n > 0 && n < 30 ? 30.f : float(n);
    };
    kit.beginList("video", MenuKit::kTop);
    kit.section(tr("DISPLAY"));
    resolutionRow();
    const bool changesShape = std::abs(renderer.screenWidth() * renderer.windowHeight() - renderer.windowWidth() * renderer.screenHeight())
        > .01f * renderer.windowWidth() * renderer.screenHeight();
    kit.inside(true);
    kit.enabled(changesShape);
    kit.onOff(tr("True Stretched Resolution"), settings.trueStretch, changesShape
        ? tr("On: the world and the bots are stretched too, and less is seen at the sides. Off: only the interface and the crosshair are.")
        : tr("Choose a resolution with another shape, such as 4:3, to use it."));
    kit.enabled(true);
    kit.inside(false);
    int scale = int(settings.renderScale);
    if (kit.slider(tr("Render Scale"), scale, 50, 200, tr("Of the world only. Below 100: more FPS and less detail. Above it: smoother edges and fewer FPS."), nullptr, "%"))
        settings.renderScale = float(scale);
    kit.section(tr("GRAPHICS QUALITY"));
    int quality = int(settings.graphicsQuality);
    if (kit.dropdown(tr("Quality Preset"), quality, {tr("Low"), tr("Medium"), tr("High"), tr("Custom")},
        tr("Quickly sets all VALORANT graphics options below."))) {
        settings.graphicsQuality = float(quality);
        if (quality == 0) { settings.materialQuality = 0; settings.textureQuality = 0; settings.detailQuality = 0; settings.uiQuality = 0; settings.bloom = 0; settings.vignette = 0; settings.improveClarity = 0; settings.castShadows = 1; }
        else if (quality == 1) { settings.materialQuality = 1; settings.textureQuality = 1; settings.detailQuality = 1; settings.uiQuality = 1; settings.bloom = 1; settings.vignette = 0; settings.improveClarity = 1; settings.castShadows = 1; }
        else if (quality == 2) { settings.materialQuality = 2; settings.textureQuality = 2; settings.detailQuality = 2; settings.uiQuality = 2; settings.bloom = 1; settings.vignette = 1; settings.improveClarity = 1; settings.castShadows = 1; }
    }
    auto markCustom = [&] { settings.graphicsQuality = 3; };
    int matQ = int(settings.materialQuality);
    if (kit.dropdown(tr("Material Quality"), matQ, {tr("Low"), tr("Medium"), tr("High")}, tr("Sunlight, ambient fill, and exposure richness."))) { settings.materialQuality = float(matQ); markCustom(); }
    int texQ = int(settings.textureQuality);
    if (kit.dropdown(tr("Texture Quality"), texQ, {tr("Low"), tr("Medium"), tr("High")}, tr("Live sharpening and edge crispness on walls, floors, and skins."))) { settings.textureQuality = float(texQ); markCustom(); }
    int detQ = int(settings.detailQuality);
    if (kit.dropdown(tr("Detail Quality"), detQ, {tr("Low"), tr("Medium"), tr("High")}, tr("Stored for map extraction (VAL_DETAIL_QUALITY)."))) { settings.detailQuality = float(detQ); markCustom(); }
    int uiQ = int(settings.uiQuality);
    if (kit.dropdown(tr("UI Quality"), uiQ, {tr("Low"), tr("Medium"), tr("High")}, tr("Interface clarity tier."))) { settings.uiQuality = float(uiQ); markCustom(); }
    if (kit.onOff(tr("Vignette"), settings.vignette, tr("Subtle dark edge framing like VALORANT."))) markCustom();
    kit.onOff(tr("VSync"), settings.vsync, tr("Locks presentation to your monitor refresh rate to eliminate tearing and smooth frame pacing."));
    int aniso = int(settings.aniso);
    kit.dropdown(tr("Anisotropic Filtering"), aniso, {"1x", "2x", "4x", "8x", "16x"}, tr("Texture clarity at shallow angles (16x active by default)."));
    settings.aniso = float(aniso);
    if (kit.onOff(tr("Improve Clarity"), settings.improveClarity, tr("Boosts contrast and vibrance for sharper enemy visibility."))) markCustom();
    if (kit.onOff(tr("Bloom"), settings.bloom, tr("Adds soft glow around bright sunlit edges and weapon effects."))) markCustom();
    if (kit.onOff(tr("Cast Shadows"), settings.castShadows, tr("Off lifts dark baked shadows for brighter visibility."))) markCustom();
    kit.section(tr("LIMIT FPS"));
    fps(tr("Max FPS in Game"), settings.gameFps);
    fps(tr("Max FPS in Menus"), settings.menuFps);
    kit.section(tr("STATS"));
    kit.onOff(tr("Show FPS and Speed"), settings.showInfo);
    int error = int(settings.shootingError);
    if (kit.dropdown(tr("Shooting Error"), error, {tr("Off"), tr("Text Only"), tr("Graph Only"), tr("Both Text and Graph")},
        tr("The firing error (yellow) and movement error (blue) of the last five seconds of shots, at the top right.")))
        settings.shootingError = float(error);
    kit.endList();
}

void App::audioPage() {
    kit.beginList("audio", MenuKit::kTop);
    kit.section(tr("GAME"));
    const auto volume = [&](const char* name, float& v, const char* hint = nullptr) {
        float hundred = v * 100;
        if (kit.slider(name, hundred, 0, 100, 0, hint)) v = hundred / 100;
    };
    volume(tr("Overall Volume"), settings.volume);
    volume(tr("Sound Effects Volume"), settings.effectsVolume, tr("Weapons, footsteps, abilities, the spike and the menus."));
    volume(tr("Voice-over Volume"), settings.speechVolume, tr("The announcer, the agents and the skins that speak."));
    kit.onOff(tr("Announcer and Agent Voices"), settings.narration);
    int speakers = settings.mono();
    if (kit.dropdown(tr("Speaker Configuration"), speakers, {tr("Stereo"), tr("Mono")}, tr("Mono: both sides play the same. The music of the rhythm mode stays as it is.")))
        settings.speakers = float(speakers);
    const bool can = sound.canHrtf();
    bool around = can && settings.usesHrtf();
    kit.enabled(can && !settings.mono());
    if (kit.onOff(tr("Simulate Surround Sound (HRTF)"), around, !can ? tr("It could not be started.")
            : settings.mono() ? tr("Needs the stereo configuration.")
            : tr("As in the game, the footsteps of the others are heard all around the head: ahead or behind, above or below. Only for stereo headphones, with any other 3D sound off.")))
        settings.hrtf = around ? 1.f : 0.f;
    kit.enabled(true);
    if (!hasSound) kit.note(soundError);
    kit.section(tr("RHYTHM"));
    volume(tr("Music Volume"), settings.musicVolume);
    volume(tr("Hit Volume"), settings.hitVolume);
    if (kit.settled()) hitSound(Judgement::Perfect);
    std::vector<std::string> sounds;
    for (int k = 0; k < HitSounds::count(); k++) sounds.push_back(tr(HitSounds::name(k)));
    int which = int(settings.hitSound);
    if (kit.dropdown(tr("Hit Sound"), which, sounds)) {
        settings.hitSound = float(which);
        hitSound(Judgement::Perfect);
    }
    kit.slider(tr("Timing Offset"), settings.musicOffset, -300, 300, 0, tr("Raise it if your perfect shots count as late."), nullptr, " ms");
    kit.endList();
}
