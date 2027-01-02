#pragma once
#include "engine/physics/collision.h"
// A destructible device in the offline practice world. A finite reveal radius represents an armed concealed device.
struct UtilityTargetInfo {int id=-1;Vec3 pos;float radius=0,revealRange=1e9f;};