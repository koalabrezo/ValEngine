#include <cmath>
static void vetoMinimap(GameHud& hud,const MapProjection& map,const Veto& kit,Vec3 player){
    auto marks=kit.visualMap();if(marks.empty())return;auto& art=hud.art;const float s=300,u=art.unit();const ImVec2 at{22,22};auto* pic=art.find("minimap:"+std::string(map.name));if(!pic)return;
    art.rect(at,{s,s},{0,0,0,.45f});art.image(pic,at,{s,s},{1,1,1,.93f});auto point=[&](Vec3 p){auto uv=map.project(p);return ImVec2{(at.x+uv.u*s)*u,(at.y+uv.v*s)*u};};
    auto* dr=art.list();dr->PushClipRect({at.x*u,at.y*u},{(at.x+s)*u,(at.y+s)*u},true);
    for(const auto& m:marks){auto col=HudColor{.05f,.66f,1.f,m.active?.9f:.5f}.packed();ImVec2 pts[65];for(int i=0;i<=64;i++){float a=6.283185307f*i/64;pts[i]=point(m.pos+Vec3{std::cos(a)*m.radius,std::sin(a)*m.radius,0});}dr->AddPolyline(pts,65,col,0,u);dr->AddCircleFilled(point(m.pos),3*u,col);}
    auto me=map.project(player);art.image(art.find("face:Pine"),{at.x+me.u*s-8,at.y+me.v*s-8},{16,16},{1,1,1,1});dr->PopClipRect();
}
