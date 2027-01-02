// The coordinate conversion on the original UIData of each map. X on the texture follows world Y,
// and Y follows world X. The icon itself is read from that same UIData by the local HUD extractor.
#pragma once
#include "engine/physics/collision.h"
#include <array>
#include <string_view>
#include <optional>
#include <algorithm>
#include <cmath>

struct MapPoint {float u=.5f,v=.5f;};
struct MapProjection {
    std::string_view name;
    float xScalar,xMultiplier,yScalar,yMultiplier;
    MapPoint project(Vec3 world)const{return {world.y*xMultiplier+xScalar,world.x*yMultiplier+yScalar};}
    Vec3 unproject(MapPoint uv)const{return {(uv.v-yScalar)/yMultiplier,(uv.u-xScalar)/xMultiplier,0};}
    static constexpr float widgetSize=1024.f*.78f;
    static constexpr float cursorWorldDiameter=4500.f;
};
inline constexpr std::array<MapProjection,13> kMapProjection{{
    {"Ascent",.813895f,.000070f,.573242f,-.000070f},{"Bonsai",.842188f,.000078f,.697578f,-.000078f},
    {"Triad",1.09345f,.000075f,.642728f,-.000075f},{"Duality",.576941f,.000059f,.967566f,-.000059f},
    {"Port",.460214f,.000072f,.304687f,-.000072f},{"Foxtrot",.465123f,.000070f,.833078f,-.000070f},
    {"Canyon",.556952f,.000078f,1.155886f,-.000078f},{"Pitt",.480469f,.000078f,.916016f,-.000078f},
    {"Jam",.454789f,.000072f,.917752f,-.000072f},{"Juliett",.5f,.000078f,.515625f,-.000078f},
    {"Infinity",.5f,.000081f,.5f,-.000081f},{"Rook",.526158f,.000070f,.5f,-.000070f},
    {"Plummet",.047401f,.000075f,.978891f,-.000075f}
}};
inline const MapProjection* mapProjection(std::string_view name){
    for(const auto& m:kMapProjection)if(m.name==name)return &m;return nullptr;
}
// Map selection has no view ray. Find the walkable, unoccupied surface vertically at the selected
// XY. Prefer the surface nearest the player's current floor so stacked sites remain usable.
inline std::optional<Vec3> mapFloor(const World& w,Vec3 xy,float preferredZ){
    constexpr float top=30000.f,bottom=-30000.f;
    Vec3 from{xy.x,xy.y,top},to{xy.x,xy.y,bottom};
    float best=1e9f;std::optional<Vec3> result;
    for(int i=0;i<48&&from.z>bottom;i++){
        auto hit=w.raycast(from,to,true);if(!hit.found)break;
        const float z=from.z+(to.z-from.z)*hit.t;
        Vec3 feet{xy.x,xy.y,z+3.f};
        if(hit.n.z>=.65f && w.deeper(feet,42,196).background<=1.f){
            const float distance=std::fabs(z-preferredZ);
            if(distance<best){best=distance;result=feet;}
        }
        from.z=z-8.f;
    }
    return result;
}
