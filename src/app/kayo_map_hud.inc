#include <algorithm>
#include <cmath>
// Native teammate minimap indicators for FLASH/drive, ZERO/point, and active NULL/cmd.
// Uses authored map artwork; no fabricated pre-throw trajectory.
static void kayoMinimap(GameHud& hud,const MapProjection& map,const Kayo& kit,Vec3 player){
    auto marks=kit.mapMarksOriginal();if(marks.empty())return;
    auto& art=hud.art;const float size=300.f,u=art.unit();const ImVec2 at{22,22};
    auto* image=art.find("minimap:"+std::string(map.name));if(!image)return;
    art.rect(at,{size,size},{0,0,0,.45f});art.image(image,at,{size,size},{1,1,1,.93f});
    auto point=[&](Vec3 p){auto uv=map.project(p);return ImVec2{(at.x+uv.u*size)*u,(at.y+uv.v*size)*u};};
    auto* draw=art.list();draw->PushClipRect({at.x*u,at.y*u},{(at.x+size)*u,(at.y+size)*u},true);
    for(const auto& m:marks){auto c=HudColor{.26f,.75f,1,.9f}.packed();if(m.radius>0){ImVec2 pts[65];for(int i=0;i<=64;++i){float a=6.283185307f*i/64;pts[i]=point(m.pos+Vec3{std::cos(a)*m.radius,std::sin(a)*m.radius,0});}draw->AddPolyline(pts,65,c,0,1.2f*u);}draw->AddCircleFilled(point(m.pos),3*u,c);}
    auto me=map.project(player);art.image(art.find("face:Grenadier"),{at.x+me.u*size-8,at.y+me.v*size-8},{16,16},{1,1,1,1});draw->PopClipRect();
}
