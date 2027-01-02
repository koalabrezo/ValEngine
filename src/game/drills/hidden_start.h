// Where a bot can start without the player seeing it come out of nothing: a place along its own way, or one around the start of it from
// where it walks to it.
#pragma once
#include "game/drills/fight_plan.h"
#include "engine/physics/collision.h"

// Any part of a body standing there can be seen from the eye. Smoke does not hide it: it goes away.
bool showsBody(const World& world, const Vec3& feet, const Vec3& eye);

// The search is made in parts, as all of it is too long for one frame.
class HiddenStart {
public:
    enum class Result { Looking, Found, None };
    void begin() { next_ = 0; }
    // way: on Found, the one to take instead of it
    Result look(const World& world, const Vec3& eye, std::vector<FightStep>& way);
private:
    size_t next_ = 0;
};
