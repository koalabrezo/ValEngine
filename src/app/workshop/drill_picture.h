// The picture of a drill, drawn from its code: the part of the minimap of the game where it happens, where the player starts and where the bots may be.
#pragma once
#include "app/game_hud/hud_art.h"
#include "game/drills/drill_plan.h"

// light: how bright the map is. False: the map has no minimap in Game.hud, and nothing was drawn.
bool drawDrillPicture(HudArt& art, const DrillPlan& plan, ImVec2 at, ImVec2 size, float light = 1);
