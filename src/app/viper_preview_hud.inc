#include <cmath>
// Native map geometry with Viper E preview/deployed path; no synthetic C/Q trajectory assist.
static void viperPreviewMinimap(GameHud& hud,const MapProjection& map,const Viper& kit,Vec3 player){
    const auto end=kit.screenPreviewEnd();if(!end)return;
    auto& art=hud.art;const float s=300,u=art.unit();const ImVec2 at{22,22};
    const auto* pic=art.find("minimap:"+std::string(map.name));if(!pic)return;
    art.rect(at,{s,s},{0,0,0,.45f});art.image(pic,at,{s,s},{1,1,1,.93f});
    auto point=[&](Vec3 p){auto uv=map.project(p);return ImVec2{(at.x+uv.u*s)*u,(at.y+uv.v*s)*u};};
    auto* dr=art.list();dr->PushClipRect({at.x*u,at.y*u},{(at.x+s)*u,(at.y+s)*u},true);
    // Cooked IconBrush 00_White_DIFF is a stretched 6000x175 world rectangle; ColorAndOpacity exact.
    const Vec3 delta=*end-player;const float n=std::max(.001f,std::hypot(delta.x,delta.y));
    const Vec3 side{-delta.y/n*87.5f,delta.x/n*87.5f,0};
    const ImVec2 corners[]={point(player+side),point(*end+side),point(*end-side),point(player-side)};
    dr->AddConvexPolyFilled(corners,4,HudColor{.004025f,.913099f,1,.75f}.packed());
    auto me=map.project(player);art.image(art.find("face:Pandemic"),{at.x+me.u*s-8,at.y+me.v*s-8},{16,16},{1,1,1,1});dr->PopClipRect();
}
