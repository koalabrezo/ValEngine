// A beam that follows the view every frame, as the logic of its effect does (AbilityBeam in tools/extractor/Weapons/Weapon.Abilities.cs,
// FXC_Sprinter_X_Beam_Ability for Neon's Overdrive): where it ends, where its particle sits, and the wait between the hits it
// leaves where it ends. Without video, so it is tested on its own.
#pragma once
#include "engine/physics/collision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// RunBeamTrace: from the eye along the view, to the first thing it meets within its reach, or to the end of the reach. wall and
// body: how far each one is along the view, below 0 when there is none.
inline Vec3 beamEnd(const Vec3& eye, const Vec3& look, float reach, float wall, float body) {
    float until = reach;
    for (const float d : {wall, body})
        if (d >= 0) until = std::min(until, d);
    return eye + look * until;
}

// Its tick: ParticleSystem_1P at share of the way from the effect's "lock" to the end.
inline Vec3 beamMiddle(const Vec3& lock, const Vec3& end, float share) { return lock + (end - lock) * share; }

// The DoOnce before its hit, opened again by a Delay: entered every frame, it lets one through at once and then none until the
// seconds of the Delay have passed since that one.
struct BeamGate {
    float wait = 0;
    bool pass(float dt, float every) {
        wait -= dt;
        if (wait > 0) return false;
        wait = every;
        return true;
    }
};

// Where a number of a collection of global values sits in a material (see the extractor): the material, which of its blocks of
// global values, and its first index there.
struct GlobalPlace {
    int mat = 0, block = 0, at = 0;
};

// Writes size numbers of value at a place of a block, if they fit in it; false when they do not.
inline bool writeGlobal(std::vector<float>& block, int at, int size, const std::array<float, 3>& value) {
    if (at < 0 || size < 1 || size > 3 || size_t(at) + size_t(size) > block.size()) return false;
    for (int k = 0; k < size; k++) block[size_t(at + k)] = value[size_t(k)];
    return true;
}
