#include "game/settings/settings.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

// start of the key lines: key.jump=32 0
static const std::string kKeyPrefix = "key.";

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
    f("deathmatch_goal", a.deathmatchGoal, 5.f, 100.f);
    f("deathmatch_allow_abilities", a.deathmatchAbilities, 0.f, 1.f);
    f("deathmatch_endless_abilities", a.deathmatchEndlessAbilities, 0.f, 1.f);
    f("deathmatch_invulnerable", a.deathmatchInvulnerable, 0.f, 1.f);
    f("deathmatch_ammo", a.deathmatchAmmo, 0.f, 2.f);
    f("deathmatch_bots_shoot", a.deathmatchBotsShoot, 0.f, 1.f);
    f("deathmatch_hitboxes", a.deathmatchHitboxes, 0.f, 1.f);
    f("deathmatch_unlimited_time", a.deathmatchUnlimitedTime, 0.f, 1.f);
    f("drill_ammo", a.drillAmmo, 0.f, 2.f);
    f("unlimited_drill_time", a.unlimitedDrillTime, 0.f, 1.f);
    f("invulnerable", a.invulnerable, 0.f, 1.f);
    f("drill_death_retry", a.drillDeathRetry, 0.f, 2.f);
    f("offer_map_change_on_death", a.offerMapChangeOnDeath, 0.f, 1.f);
    f("drill_auto_advance", a.drillAutoAdvance, 0.f, 2.f);
    f("drill_advance_seconds", a.drillAdvanceSeconds, 1.f, 10.f);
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
        if (name.starts_with(kKeyPrefix)) {
            std::istringstream ts(line.substr(p + 1));
            std::array<int, kBindingSlots> slots{};
            int value = 0, count = 0;
            while (count < kBindingSlots && ts >> value)
                slots[size_t(count++)] = validBinding(value) ? value : 0;
            // Migrate the temporary four-slot format: keep the original two
            // slots and fill a vacant one with a later unique binding if possible.
            for (int extra = kBindingSlots; extra < 4 && ts >> value; ++extra) {
                if (!value || !validBinding(value) || std::find(slots.begin(), slots.end(), value) != slots.end()) continue;
                if (auto empty = std::find(slots.begin(), slots.end(), 0); empty != slots.end()) *empty = value;
            }
            if (count)
                for (size_t i = 0; i < kActionCount; i++)
                    if (name.substr(kKeyPrefix.size()) == kActionInfos[i].lookupKey) {
                        read[i] = true;
                        a.keys.t[i] = slots;
                    }
            continue;
        }
        std::istringstream ss(line.substr(p + 1));
        float v;
        if (!(ss >> v) || !std::isfinite(v)) continue;
        if (name == "lock_weapon_cycle") { a.cycleWraps = v > 0 ? 0.f : 1.f; continue; }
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
    for (size_t i = 0; i < kActionCount; i++) {
        out << kKeyPrefix << kActionInfos[i].lookupKey << '=';
        for (size_t slot = 0; slot < kBindingSlots; slot++)
            out << (slot ? " " : "") << a.keys.t[i][slot];
        out << '\n';
    }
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
