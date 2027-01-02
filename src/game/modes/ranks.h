// How well the bots that shoot play, by the ranks of the game. The game has no such table: the one in the middle, Gold, is the
// reference measurement in BotRules, and the others are a choice of this project. A mode writes its rules for Gold.
#pragma once
#include "game/bots/bots.h"
#include <array>

struct RankSkill {
    const char* name;
    float reaction, error;  // seconds; degrees of the first aim
    float head, control;  // fractions: bursts at the head, recoil held
    float sniper;  // shots of a sniper rifle that hit
    float settle, final;  // seconds to close the aim in, and the degrees left at the end
};

inline constexpr std::array<RankSkill, 9> kRanks{{
    {"Iron", .95f, 11, .07f, .30f, .45f, .65f, 1.5f},
    {"Bronze", .82f, 9.3f, .11f, .40f, .57f, .52f, 1.15f},
    {"Silver", .70f, 7.8f, .16f, .51f, .69f, .40f, .8f},
    {"Gold", .585f, 6.5f, .22f, .61f, .80f, .30f, .5f},
    {"Platinum", .51f, 5.5f, .28f, .69f, .84f, .26f, .42f},
    {"Diamond", .44f, 4.5f, .34f, .76f, .88f, .22f, .35f},
    {"Ascendant", .38f, 3.5f, .41f, .82f, .91f, .18f, .29f},
    {"Immortal", .32f, 2.6f, .49f, .88f, .94f, .15f, .23f},
    {"Radiant", .26f, 1.8f, .58f, .93f, .97f, .12f, .17f},
}};
inline constexpr int kGold = 3;

inline void applyRank(BotRules& r, int rank) {
    rank=std::clamp(rank,0,int(kRanks.size())-1);r.tacticsRank=rank;
    const RankSkill &k = kRanks[size_t(rank)], &gold = kRanks[kGold];
    r.slower = k.reaction / gold.reaction;
    r.reaction *= r.slower;
    r.error *= k.error / gold.error;
    r.head = std::min(.85f, r.head * k.head / gold.head);
    r.control = 1 - (1 - r.control) * (1 - k.control) / (1 - gold.control);
    r.misses = (1 - k.sniper) / (1 - gold.sniper);
    r.settle = k.settle;
    r.finalError = k.final;
}
