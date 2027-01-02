#include "game/settings/settings.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

// start of the key lines: key.jump=32 0
static const std::string kKeyPrefix = "key.";
// and of what was changed of a training mode: mode.Angle Trainer.pace=140
static const std::string kModePrefix = "mode.";
// and of each fight that is not trained: left_out.Duels.Haven=A Site vs A Site
static const std::string kLeftOutPrefix = "left_out.";

template <class F> static void fields(Settings& a, F f) {
    // The values of the game (movement, view, weapons, bots) are not listed here: neither the menu nor the file can change them.
    f("sens", a.sens, 0.001f, 10.f);
    f("ads_sens", a.adsSens, 0.01f, 10.f);
    f("scope_sens", a.scopeSens, 0.01f, 10.f);
    f("toggle_crouch", a.toggleCrouch, 0.f, 1.f);
    f("toggle_walk", a.toggleWalk, 0.f, 1.f);
    f("show_crosshair", a.showCrosshair, 0.f, 1.f);
    f("current_crosshair", a.currentCrosshair, 0.f, 99.f);
    f("game_fps", a.gameFps, 0.f, 500.f);
    f("menu_fps", a.menuFps, 0.f, 500.f);
    f("resolution_width", a.resolutionWidth, 0.f, 16384.f);
    f("resolution_height", a.resolutionHeight, 0.f, 16384.f);
    f("true_stretch", a.trueStretch, 0.f, 1.f);
    f("render_scale", a.renderScale, 50.f, 200.f);
    f("vsync", a.vsync, 0.f, 1.f);
    f("toggle_aim", a.toggleAim, 0.f, 1.f);
    f("toggle_scope", a.toggleScope, 0.f, 1.f);
    f("loop_kills", a.loopKills, 0.f, 1.f);
    f("endless_abilities", a.endlessAbilities, 0.f, 1.f);
    f("left_handed", a.leftHanded, 0.f, 1.f);
    f("auto_equip", a.autoEquip, 0.f, 1.f);
    f("cycle_wraps", a.cycleWraps, 0.f, 1.f);
    f("volume", a.volume, 0.f, 1.f);
    f("sound_effects_volume", a.effectsVolume, 0.f, 1.f);
    f("voice_over_volume", a.speechVolume, 0.f, 1.f);
    f("hrtf", a.hrtf, 0.f, 1.f);
    f("speaker_configuration", a.speakers, 0.f, 1.f);
    f("narration", a.narration, 0.f, 1.f);
    f("music_volume", a.musicVolume, 0.f, 1.f);
    f("music_offset_ms", a.musicOffset, -300.f, 300.f);
    f("hit_volume", a.hitVolume, 0.f, 1.f);
    f("hit_sound", a.hitSound, 0.f, 99.f);
    f("music_video", a.musicVideo, 0.f, 1.f);
    f("editor_video", a.editorVideo, 0.f, 1.f);
    f("editor_snap", a.editorSnap, 0.f, 1.f);
    f("music_banner", a.musicBanner, 0.f, 1.f);
    f("blood", a.blood, 0.f, 1.f);
    f("tracers", a.tracers, 0.f, 1.f);
    f("show_hud", a.showHud, 0.f, 1.f);
    f("show_chat", a.showChat, 0.f, 1.f);
    f("show_info", a.showInfo, 0.f, 1.f);
    f("shooting_error", a.shootingError, 0.f, 3.f);
    f("bots_weapon", a.botsGun, -1.f, 19.f);
    f("bots_rank", a.botsRank, 0.f, 8.f);
    f("guide_line", a.guideLine, 0.f, 1.f);
    f("fight_name", a.fightName, 0.f, 1.f);
    f("deathmatch_goal", a.deathmatchGoal, 5.f, 100.f);
    f("drill_ammo", a.drillAmmo, 0.f, 2.f);
    f("heal_on_kill", a.healOnKill, 0.f, 2.f);
    f("bots_armor", a.botsArmor, 0.f, 1.f);
    f("headshot_only", a.headshotOnly, 0.f, 1.f);
    f("bots_hitboxes", a.botsHitboxes, 0.f, 1.f);
    f("kill_banner", a.killBanner, 0.f, 1.f);
    f("skull", a.skull, 0.f, 1.f);
    f("outline", a.outline, 0.f, 1.f);
    f("outline_color", a.outlineColor, 0.f, 2.f);
    f("bots_shoot", a.botsShoot, 0.f, 1.f);
}

bool loadSettings(Settings& a, const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return false;
    std::string line;
    std::vector<Crosshair> crosshairs;
    std::array<bool, kActionCount> read{};
    while (std::getline(in, line)) {
        const auto p = line.find('=');
        if (p == std::string::npos) continue;
        const std::string name = line.substr(0, p);
        if (name == "language") {
            // The earlier preview used 2 for an explicit choice of Simplified Chinese.
            const auto value = line.substr(p + 1);
            a.language = value == "2" ? Language::Chinese : languageFor(value);
            continue;
        }
        if (name == "crosshair") {
            std::string v = line.substr(p + 1);
            const auto t = v.find('\t');
            Crosshair c;
            std::string e;
            if (t != v.npos && crosshairs.size() < kMaxCrosshairs && parseCode(v.substr(t + 1), c, e)) {
                c.name = v.substr(0, t);
                crosshairs.push_back(std::move(c));
            }
            continue;
        }
        if (name.starts_with(kLeftOutPrefix)) {
            if (std::string fight = line.substr(p + 1); !fight.empty()) a.leftOut[name.substr(kLeftOutPrefix.size())].insert(std::move(fight));
            continue;
        }
        if (name.starts_with(kKeyPrefix)) {
            std::istringstream ts(line.substr(p + 1));
            int k0 = 0, k1 = 0;
            if (ts >> k0 >> k1)
                for (size_t i = 0; i < kActionCount; i++)
                    if (name.substr(kKeyPrefix.size()) == kActionInfos[i].lookupKey) {
                        read[i] = true;
                        a.keys.t[i] = {k0 > 0 && k0 < kKeyCount ? k0 : 0, k1 > 0 && k1 < kKeyCount ? k1 : 0};
                    }
            continue;
        }
        std::istringstream ss(line.substr(p + 1));
        float v;
        if (!(ss >> v) || !std::isfinite(v)) continue;
        if (const auto dot = name.rfind('.'); name.starts_with(kModePrefix) && dot > kModePrefix.size()) {
            for (size_t r = 0; r < kFightRules.size(); r++)
                if (name.substr(dot + 1) == kFightRules[r].key)
                    a.modes[name.substr(kModePrefix.size(), dot - kModePrefix.size())][FightRule(r)] = std::clamp(v, kFightRules[r].least, kFightRules[r].most);
            continue;
        }
        fields(a, [&](const char* n, float& target, float lo, float hi) { if (name == n) target = std::clamp(v, lo, hi); });
    }
    // who already had something on one side of the wheel does not get a weapon on the other
    if (!read[ActNextWeapon] && !read[ActPreviousWeapon])
        for (size_t o = 0; o < kActionCount; o++)
            for (int k : a.keys.t[o])
                if (read[o] && isWheel(k)) a.keys.t[ActNextWeapon] = a.keys.t[ActPreviousWeapon] = {};
    // an action newer than the file does not take a key that already does something
    for (size_t i = 0; i < kActionCount; i++)
        for (size_t o = 0; o < kActionCount && !read[i]; o++)
            for (int k : a.keys.t[o])
                if (read[o] && k && k == a.keys.t[i][0]) a.keys.t[i][0] = 0;
    if (!crosshairs.empty()) a.crosshairs = std::move(crosshairs);
    a.currentCrosshair = std::floor(std::min(a.currentCrosshair, float(a.crosshairs.size() - 1)));
    return true;
}

std::string settingsText(const Settings& a) {
    std::ostringstream out;
    out << "language=" << localeInfo(a.language).code << '\n';
    Settings copy = a;
    fields(copy, [&](const char* n, float& v, float, float) { out << n << '=' << v << '\n'; });
    for (size_t i = 0; i < kActionCount; i++)
        out << kKeyPrefix << kActionInfos[i].lookupKey << '=' << a.keys.t[i][0] << ' ' << a.keys.t[i][1] << '\n';
    for (const auto& [mode, changes] : a.modes)
        for (size_t r = 0; r < kFightRules.size(); r++)
            if (const auto& v = changes[FightRule(r)]; v && mode.find('=') == mode.npos) out << kModePrefix << mode << '.' << kFightRules[r].key << '=' << *v << '\n';
    for (const auto& [mode, fights] : a.leftOut)
        for (const std::string& f : fights)
            if (mode.find('=') == mode.npos) out << kLeftOutPrefix << mode << '=' << f << '\n';
    for (const Crosshair& c : a.crosshairs) out << "crosshair=" << c.name << '\t' << writeCode(c) << '\n';
    return out.str();
}

bool saveSettings(const Settings& a, const std::filesystem::path& file) {
    auto fresh = file;
    fresh += ".tmp";
    std::ofstream out(fresh, std::ios::trunc);
    out << settingsText(a);
    out.close();
    return out && settleFile(fresh, file);
}
