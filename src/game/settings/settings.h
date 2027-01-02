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
    float limitBackground = 0, backgroundFps = 30;  // while another window is being used
    float limitBattery = 0, batteryFps = 60;  // while the computer is not plugged in
    float frameLimit(bool inMenu, bool inBackground, bool onBattery = false) const;  // the one that counts now; 0 = unlimited
    float windowed = 0;  // 1: a window with a title, instead of one that covers the monitor
    float monitor = 0;  // its number in Windows; 0: the main one, or the one where the window is
    float resolutionWidth = 0, resolutionHeight = 0;  // stretched to the window; 0: the one of the monitor
    float letterbox = 0;  // the image keeps its shape, between black bars, instead of being stretched
    float trueStretch = 0;  // the world is stretched too, and not only the interface
    float renderScale = 100;  // of the world, in %
    float antialiasing = 1;  // see samples
    int samples() const;  // in each pixel of the world: 1, 2 or 4
    float vsync = 0;  // 1: lock presentation to monitor refresh rate (eliminates tearing)
    // What the Low of VALORANT has off stays off: with these numbers the image is the one that was checked against the game.
    float bloom = 0;  // in every map; the space of the rhythm mode always has it
    float vignette = 0, sharpening = 0;
    float clarity = 0;  // more contrast in the middle tones
    float gamma = 2.2f;  // higher: brighter
    float distortion = 1;  // the effects that bend what is behind them
    float textureQuality = 2;  // 0 low, 1 medium, 2 high: whole, as in the files of the game
    int smallerTextures() const;  // how many of the largest sizes of each texture stay out
    float anisotropy = 16;  // see textureFilter
    int textureFilter() const;  // 1, 2, 4, 8 or 16
    float showHud = 1;  // off: only the crosshair and the kill banner stay
    float showChat = 1;  // off: no message comes up; its key still opens the chat, also without the HUD
    float showInfo = 1, volume = 0.5f;
    float shootingError = 0;  // firing and movement error of recent shots: 0 off, 1 text, 2 graph, 3 both
    float effectsVolume = 1, speechVolume = 1;  // on top of volume, as in the game: what speaks, and everything else of the match and of the menus
    float hrtf = 0, speakers = 0;  // hrtf: the steps of the bots around the head, for headphones; speakers: 0 stereo, 1 mono
    bool mono() const { return speakers >= 1; }
    bool usesHrtf() const { return hrtf > 0 && !mono(); }  // in mono there are no sides left
    float musicVolume = .6f, musicOffset = 0;  // rhythm mode; offset in ms: positive for sound that reaches the ear late
    float musicVideo = 0, editorVideo = 1;  // the video of the song: behind the orbs while playing, and in the beatmap editor
    float editorSnap = 0;  // beatmap editor: orbs stick to the beat grid; off, orbs go exactly where they are put
    float hitVolume = .6f, hitSound = 0;  // rhythm mode; hitSound: position in the list of hit_sounds.cpp
    float musicBanner = 0;  // kill banner on each perfect; off, as it covers the orbs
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
