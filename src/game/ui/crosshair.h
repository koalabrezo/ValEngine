// Crosshair: every game option, the import code and where each stroke goes. Independent of window and video.
#pragma once
#include <string>
#include <utility>
#include <vector>

struct CrosshairLines {
    bool shows = true;
    float thickness = 2, length = 6, vertical = 6;
    bool separate = false;
    float offset = 3, opacity = .8f;  // separate: own vertical length
    bool movement = false, shot = true;
    float movementScale = 1, firingScale = 1;  // error that spreads the lines, and how much of it shows
    bool operator==(const CrosshairLines&) const = default;
};

struct CrosshairLayer {
    int color = 0;
    unsigned rgba = 0xFFFFFFFF;
    bool customColor = false;  // 0 to 7: game colors; 8: custom
    bool outline = true;
    float outlineThickness = 1, outlineOpacity = .5f;
    bool point = false;
    float dotThickness = 2, dotOpacity = 1;
    bool noMinError = false;  // "Override Firing Error Offset With Crosshair Offset"
    CrosshairLines inside, outside{true, 2, 2, 2, false, 10, .35f, true, true, 1, 1};
    unsigned finalColor() const;  // 0xRRGGBB
    bool operator==(const CrosshairLayer&) const = default;
};

struct ScopeCrosshair {
    int color = 7;
    unsigned rgba = 0xFFFFFFFF;
    bool customColor = false, point = true;
    float size = 1, opacity = .75f;
    unsigned finalColor() const;
};

struct Crosshair {
    std::string name = "Default";
    bool advanced = false, primaryWhenAiming = true, primaryForAll = false, fadeOnShot = true, spectated = true;
    CrosshairLayer primary, sight;
    ScopeCrosshair scope;
    std::vector<std::pair<std::string, std::string>> others;  // keys we do not know: "P:x" and the value, returned on export
    const CrosshairLayer& layerFor(bool aiming) const { return aiming && !primaryWhenAiming ? sight : primary; }
    void copyPrimary(bool copies);  // turned off for the first time, the one of aiming starts as the primary one
};

extern const unsigned kCrosshairColors[8];
// loose: leaves out what it does not understand, as sections of newer versions of the game, instead of refusing the code
bool parseCode(const std::string& code, Crosshair& c, std::string& error, bool loose = false);  // only changes c if the whole code is valid; the name stays
std::string writeCode(const Crosshair& c);  // only what differs from the default, as the game exports

struct Trace {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, opacity = 1;
    bool top = false;
};

// Strokes in pixels around (x, y). shot and movement: error in pixels; minimum: part of the firing error that already exists
// standing still. top: only the upper line fades during the burst.
std::vector<Trace> crosshairStrokes(const CrosshairLayer& m, float x, float y, float shot, float movement, float minimum,
    float topOpacity);

// Spread from firing, in degrees: on each shot it goes past the real error and returns. Numbers from the game's crosshair files,
// by weapon class.
struct Jump { float perAngle, minimum, returnPerShot, maxReturn; };

Jump weaponJump(const std::string& weapon);
bool roundCrosshair(const std::string& weapon);  // shotguns use a circle
float openness(const Jump& s, float error, float sinceShot, float fireRate);

// Degrees of rotation per mouse count. 0.07 is the number in the game's DefaultInput.ini; while aiming, it is divided by the zoom
// and multiplied by the player's setting.
inline float degreesPerCount(float sens, float times, float magnification) { return sens * .07f * times / magnification; }
