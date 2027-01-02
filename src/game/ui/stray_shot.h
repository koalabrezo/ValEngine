// Brief impact mark for a burst started before the player stopped.
#pragma once
#include "engine/physics/collision.h"
#include <optional>

struct StrayShot {
    Vec3 aimed, landed;  // aimed includes recoil but excludes spread, at the same distance as landed
    Vec3 from, normal;  // eye at the shot, and the face it hit (zero on a bot)
    float movement = 0;  // movement error of the shot, degrees
    float age = 0;  // seconds since the shot
    float opacity() const;  // 1, then fades to 0
};

class StrayShotMark {
public:
    // Degrees of movement error, roughly the spread of a standing Vandal's first shot.
    static constexpr float kLeast = .25f;
    static constexpr float kHold = .3f, kFade = .4f;  // seconds in full, then fading
    static constexpr float kLasts = kHold + kFade;

    // Only the first shot of a burst can replace or clear the previous mark. aim is a unit direction.
    void fired(float movement, const Vec3& aim, bool firstOfBurst);
    void landed(const Vec3& from, const Vec3& at, const Vec3& normal = {});
    void missed();  // no surface or bot in range
    void advance(float dt);
    void clear() { *this = {}; }
    const StrayShot* shown() const { return shot_ ? &*shot_ : nullptr; }
private:
    std::optional<StrayShot> shot_;
    Vec3 aim_;
    float movement_ = 0;  // of the shot waiting to land; 0: none
};
