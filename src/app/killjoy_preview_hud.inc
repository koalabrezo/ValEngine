#include <algorithm>
#include <cmath>
#include <cstdio>
// Real map artwork and world quantities from the Killjoy placement and utility assets.
static void killjoyPreviewMinimap(GameHud& hud,const MapProjection& map,const Killjoy& kit,Vec3 player){
    auto devices=kit.mapDevices();const int k=kit.previewSlot();auto place=k>=0?kit.placementPreview(k):std::nullopt;if(devices.empty()&&!place)return;
    auto& art=hud.art;const float s=300,u=art.unit();const ImVec2 at{22,22};auto* pic=art.find("minimap:"+std::string(map.name));if(!pic)return;
    art.rect(at,{s,s},{0,0,0,.45f});art.image(pic,at,{s,s},{1,1,1,.93f});auto point=[&](Vec3 p){auto uv=map.project(p);return ImVec2{(at.x+uv.u*s)*u,(at.y+uv.v*s)*u};};
    auto* dr=art.list();dr->PushClipRect({at.x*u,at.y*u},{(at.x+s)*u,(at.y+s)*u},true);
    auto ring=[&](Vec3 center,float radius,ImU32 col){ImVec2 pts[65];for(int i=0;i<=64;++i){float a=6.283185307f*i/64;pts[i]=point(center+Vec3{std::cos(a)*radius,std::sin(a)*radius,0});}dr->AddPolyline(pts,65,col,0,1.2f*u);};
    auto cone=[&](Vec3 center,Vec3 dir,ImU32 col){float a=std::atan2(dir.y,dir.x);ImVec2 pts[20];pts[0]=point(center);for(int i=0;i<=17;++i){float q=a-.205395f+.41079f*i/17;pts[i+1]=point(center+Vec3{std::cos(q)*4500,std::sin(q)*4500,0});}pts[19]=pts[0];dr->AddPolyline(pts,20,col,0,u);};
    auto col=HudColor{.04f,1,.970777f,.8f}.packed(),off=HudColor{.8f,.22f,.22f,.7f}.packed();
    bool range=false;
    for(auto& d:devices){auto tint=d.disabled?off:col;dr->AddCircleFilled(point(d.pos),3*u,tint);if(d.slot==AbilityX)ring(d.pos,3200,col);else if(d.slot==AbilityQ){ring(d.pos,550,tint);range=true;}else if(d.slot==AbilityE){cone(d.pos,d.dir,tint);range=true;}else if(d.slot==AbilityC&&d.active)ring(d.pos,460,col);}
    if(range)ring(player,4000,col);
    if(place){dr->AddCircleFilled(point(*place),3*u,col);if(k==AbilityQ){ring(*place,550,col);ring(player,4000,col);}else if(k==AbilityE){cone(*place,kit.previewDirection(),col);ring(player,4000,col);}else if(k==AbilityX)ring(*place,3200,col);}
    auto me=map.project(player);art.image(art.find("face:Killjoy"),{at.x+me.u*s-8,at.y+me.v*s-8},{16,16},{1,1,1,1});dr->PopClipRect();
}
// UE Widget_Killjoy_X_BombTimer uses 200x25 bar and two decimal text.
static void killjoyLockHud(GameHud& hud,const Killjoy& kit){
    auto& art=hud.art;const float cx=art.width()/2;
    if(kit.ultimate.active&&kit.timer.whole>0){const ImVec2 at{cx-100,152};const float f=std::clamp(kit.timer.left/13.f,0.f,1.f);art.rect(at,{200,25},{.025f,.12f,.12f,.92f});art.rect({at.x+2,at.y+2},{196*f,21},{0,.7f,.65f,.75f});for(float y:{at.y,at.y+24})art.rect({at.x,y},{200,1},{.15f,.95f,.9f,1});art.centered(HudArt::Medium,12,{cx,at.y-10},"ALLY KILLJOY",{1,1,1,.9f});char timer[24];std::snprintf(timer,sizeof(timer),"%.2fs",kit.timer.left);art.centered(HudArt::Medium,10,{cx,at.y+12.5f},timer,{1,1,1,1});}
    else if(kit.lockNotificationTime()>0){const int count=kit.lockNotificationCount();const ImVec2 at{cx-100,152};art.rect(at,{200,25},{.025f,.12f,.12f,.92f});art.centered(HudArt::Medium,12,{cx,at.y-10},"ALLY KILLJOY",{1,1,1,.9f});art.centered(HudArt::Medium,12,{cx,at.y+12.5f},count<0?"DESTROYED":std::to_string(count)+" DETAINED",{1,1,1,1});}
}
