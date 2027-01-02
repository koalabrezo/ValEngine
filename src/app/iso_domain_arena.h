#pragma once
#include "engine/render/renderer.h"
#include "engine/physics/collision.h"
#include <vector>
// Isolated collision and visible geometry. Replace these temporary meshes
// only when the original arena resources and their transforms are identified.
struct IsoDomainArena {
    static constexpr Vec3 origin{60000.f,-60000.f,10000.f};
    static constexpr Vec3 playerSpawn={origin.x-1250,origin.y,origin.z+1};
    static constexpr Vec3 enemySpawn={origin.x+1250,origin.y,origin.z+1};
    World collision;
    std::vector<Block> blocks;
    IsoDomainArena() {
        const auto block=[&](Vec3 low,Vec3 high,Vec3 color) {
            Box b{origin+low,origin+high}; collision.add(b,0,1);
            blocks.push_back({b,color,0,1});
        };
        const Vec3 floorColor{.115f,.065f,.19f}, wallColor{.17f,.09f,.275f}, barrierColor{.39f,.12f,.60f};
        block({-1800,-1100,-60},{1800,1100,0},floorColor);
        block({-1800,-1100,0},{-1740,1100,700},wallColor);
        block({1740,-1100,0},{1800,1100,700},wallColor);
        block({-1740,-1100,0},{1740,-1040,700},wallColor);
        block({-1740,1040,0},{1740,1100,700},wallColor);
        block({-700,-440,0},{-540,440,235},barrierColor);
        block({540,-440,0},{700,440,235},barrierColor);
        collision.prepare();
    }
};
