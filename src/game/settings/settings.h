#pragma once
#include "game/ui/crosshair.h"
#include "game/ui/language.h"
#include "game/player/movement.h"
#include "game/settings/keys.h"
#include <filesystem>
#include <string>

inline constexpr size_t kMaxCrosshairs = 15;

struct Settings {
    static constexpr MovementSettings mov{};  // game values, not editable
    Language language = Language::English;
    // same as in the game: see degreesPerCount. adsSens and scopeSens multiply the sensitivity while aiming
    float sens = 0.4f, adsSens = 1, scopeSens = 1;
    Keys keys;
    float toggleCrouch = 0, toggleWalk = 0;  // 0 hold, 1 toggle
    std::vector<Crosshair> crosshairs = std::vector<Crosshair>(1);
    float currentCrosshair = 0, showCrosshair = 1;
    const Crosshair& crosshair() const { return crosshairs[size_t(currentCrosshair)]; }
    float gameFps = 240, menuFps = 60;  // 0 = unlimited
    float resolutionWidth = 0, resolutionHeight = 0;  // stretched to the window; 0: the one of the monitor
    float trueStretch = 0;  // the world is stretched too, and not only the interface
    float renderScale = 100;  // of the world, in %
    float vsync = 0;  // 1: lock presentation to monitor refresh rate (eliminates tearing)
    float showHud = 1;  // off: only the crosshair and the kill banner stay
    float showChat = 1;  // off: no message comes up; its key still opens the chat, also without the HUD
    float showInfo = 1, volume = 0.5f;
    float shootingError = 0;  // firing and movement error of recent shots: 0 off, 1 text, 2 graph, 3 both
    float effectsVolume = 1, speechVolume = 1;  // on top of volume, as in the game: what speaks, and everything else of the match and of the menus
    float hrtf = 0, speakers = 0;  // hrtf: the steps of the bots around the head, for headphones; speakers: 0 stereo, 1 mono
    bool mono() const { return speakers >= 1; }
    bool usesHrtf() const { return hrtf > 0 && !mono(); }  // in mono there are no sides left
    float musicVolume = .6f, musicOffset = 0;  // rhythm mode; offset in ms: positive for sound that reaches the ear late
    float musicVideo = 1, editorVideo = 1;  // the video/background of the song: behind the orbs while playing, and in the beatmap editor
    float editorSnap = 0;  // beatmap editor: orbs stick to the beat grid; off, orbs go exactly where they are put
    float hitVolume = .6f, hitSound = 0;  // rhythm mode; hitSound: position in the list of hit_sounds.cpp
    float musicBanner = 0;  // kill banner on each perfect; off, as it covers the orbs
    float musicOsuStyle = 1;  // 1: osu! circles/skins/numbers/follow points; 0: classic 3D orbs
    float musicDim = 65;  // background dim in %, 0 to 95
    float musicNoRecoil = 1;  // 1: disable weapon recoil/spread in Rhythm mode
    float musicOsuSkin = 0;  // index of loaded .osk skin in osu-skins/
    float musicOsuKey1 = 'Z';  // osu! K1 keyboard shoot key (default Z, rebindable)
    float musicOsuKey2 = 'X';  // osu! K2 keyboard shoot key (default X, rebindable)
    float musicMouseShoot = 1;  // 1: mouse click also shoots in Rhythm; 0: keyboard K1/K2 only
    float musicOsuSpeed = 1;  // 0: HT (0.75x), 1: Normal (1.0x), 2: DT (1.5x)
    float musicOsuDiff = 1;  // 0: EZ (bigger/slower), 1: Normal, 2: HR (smaller/faster)
    float musicGunSound = 0;  // 0: mute loud gun bang in Rhythm (play osu! hitsounds only); 1: normal gun sound
    float musicRightClick = 0;  // 0: Off (no ADS/Classic burst), 1: Shoot (K2), 2: Normal (ADS/Alt-Fire)
    float musicHoldOrbs = 1;  // 1: hold orbs active (works with all guns); 0: convert all holds to crisp 1-tap orbs
    float musicOsuAuto = 0;  // 0: Off (Normal), 1: Autopilot (AP - auto aim, you click), 2: Auto / Showcase (AT - perfect aim + click)
    float musicSongSort = 0;  // 0: Recently Played, 1: Newly Installed, 2: Difficulty (Easy->Hard), 3: Difficulty (Hard->Easy), 4: Title (A-Z)
    float musicSongStars = 0;  // 0: All, 1: 1-3.5*, 2: 3.5-5.5*, 3: 5.5*+
    float blood = 1;  // on bots: 1 blood, 0 sparks
    float tracers = 1;  // what the bullets leave in the air
    float toggleAim = 0, toggleScope = 1;
    float loopKills = 0;  // 1: the kills of the round go from 1 to 5, the ace, and start again
    float endlessAbilities = 0;  // 1: using an ability does not spend it
    float leftHanded = 0;  // the hand that holds the weapons: 0 the right one, 1 the left one
    float autoEquip = 0;  // which weapon comes back after the spike or an ability: 0 the most recent one (as the game comes, on PC), 1 the strongest
    float cycleWraps = 0;  // next and previous weapon: 1 goes around, from the knife to the primary weapon; 0 stops at the ends, as the game comes
    float botsArmor = 1, botsShoot = 1, headshotOnly = 0, botsHitboxes = 0;
    float narration = 1;  // the announcer and the agents speak
    float killBanner = 1, skull = 1;
    float botsGun = 13;  // see BotGun; -1: each one with any of them
    float botsRank = 3;  // see kRanks
    float deathmatchGoal = 40;  // kills that win it
    float drillAmmo = 1;  // in drills: 0 the magazine never empties, 1 only the reserve, 2 as in a match
    float healOnKill = 0;  // 0 by mode (defense heals, attack does not), 1 always heal to full, 2 never heal
    float outline = 1, outlineColor = 0;  // see BotHighlight
    // only for the tests: bots that appear around the player on an open map; see BotsMode
    float botsEnabled = 0, botsCount = 3, botsMode = 0;
    bool botsNear = false;
};

bool loadSettings(Settings& a, const std::filesystem::path& file);
std::string settingsText(const Settings& a);  // what goes in the file
bool saveSettings(const Settings& a, const std::filesystem::path& file);
