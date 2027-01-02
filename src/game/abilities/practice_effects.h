#pragma once
#include "game/abilities/ability_kit.h"
#include "game/bots/bots.h"

// Resolve a virtual practice ability against the existing bot state and map collision.
struct PracticeResult {
    std::vector<Hit> hits;
    int revealed = 0, concussed = 0;
};
PracticeResult resolvePracticePulse(Bots& bots, const World& world, const PracticePulse& pulse, float alpha = 1);

