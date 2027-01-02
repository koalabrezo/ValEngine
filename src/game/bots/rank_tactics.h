// Bounded behavior profiles for fictional offline game bots. No change to aim, damage, visibility, weapons, or map navigation permissions.
#pragma once
#include <array>
#include <algorithm>
struct RankTactics {
    float strafeSpeed,strafeInterval,strafeRoom,settle,duckChance,notice,heardAwareness,followNews,holdNews,postContactHold,peekPause,routePause;
    int blendCrouch,blendStill,blendStrafe,blendPath;
    bool cover;
};
inline constexpr std::array<RankTactics,9> kRankTactics{{
  {.60f,1.65f, 65,.18f,.46f,1.45f,.35f,.55f,.75f,1.40f,1.35f,1.3f,15,80,97,99,false}, // Iron
  {.72f,1.40f, 75,.16f,.42f,1.30f,.42f,.70f,.82f,1.25f,1.20f,1.1f,12,70,95,98,false},
  {.84f,1.20f, 85,.14f,.36f,1.15f,.50f,.85f,.92f,1.10f,1.10f,.95f,9,60,94,97,false},
  {1.f, 1.f,   95,.13f,.30f,1.f,  .60f,1.f, 1.f, 1.f,  1.f,  .8f,7,52,93,96,false}, // Gold preserves baseline
  {1.f, .95f, 110,.12f,.26f,.92f,.65f,1.08f,1.05f,.95f,.92f,.7f,6,43,88,94,false},
  {1.f, .86f, 125,.11f,.22f,.84f,.71f,1.15f,1.1f,.90f,.85f,.6f,5,34,82,91,true}, // Diamond
  {1.f, .79f, 140,.10f,.18f,.78f,.77f,1.18f,1.15f,.86f,.8f,.52f,4,28,77,88,true},
  {1.f, .73f, 150,.095f,.15f,.72f,.81f,1.20f,1.20f,.83f,.75f,.46f,3,22,72,85,true},
  {1.f, .68f, 160,.09f,.12f,.65f,.85f,1.22f,1.25f,.80f,.70f,.40f,3,16,66,82,true}, // Radiant
}};
inline constexpr const RankTactics& rankTactics(int rank){return kRankTactics[std::clamp(rank,0,8)];}

