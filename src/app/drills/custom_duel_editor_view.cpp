#include "app/drills/custom_duel_editor.h"
#include "app/game_hud/key_icon.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {
constexpr float pi=3.14159265359f;
constexpr HudColor ally{.12f,.90f,.70f,1},enemy{1,.30f,.39f,1},choice{1,.82f,.33f,1},white{.95f,.95f,.91f,1},glass{.035f,.060f,.080f,.94f};
Vec3 direction(float yaw,float pitch=0){return {std::cos(yaw)*std::cos(pitch),std::sin(yaw)*std::cos(pitch),std::sin(pitch)};}

const char* pointName(CustomDuelEditor::Point p){return p==CustomDuelEditor::Point::Player?"PLAYER":"ENEMY BOT";}
const HudColor& pointColor(CustomDuelEditor::Point p){return p==CustomDuelEditor::Point::Player?ally:enemy;}
// Draw world positions over the current frame in screen pixels. Project each segment separately
// to avoid extending lines behind the editor camera. Rings remain visible even at unusual valid heights.
struct Projection {
    ImDrawList* list;ImVec2 screen;float m[16]{},dpi=1;
    Projection(const Camera& view,float aspect):list(ImGui::GetBackgroundDrawList()),screen(ImGui::GetIO().DisplaySize),dpi(screen.y/1080.f){cameraMatrix(view,aspect,m);}
    bool toScreen(Vec3 p,ImVec2& s)const{const float w=m[12]*p.x+m[13]*p.y+m[14]*p.z+m[15];if(w<10)return false;
        s={(1+(m[0]*p.x+m[1]*p.y+m[2]*p.z+m[3])/w)*screen.x*.5f,(1-(m[4]*p.x+m[5]*p.y+m[6]*p.z+m[7])/w)*screen.y*.5f};return std::isfinite(s.x)&&std::isfinite(s.y);}
    void line(Vec3 a,Vec3 b,HudColor tone,float width=2)const{ImVec2 p,q;if(toScreen(a,p)&&toScreen(b,q)){list->AddLine(p,q,tone.faded(.16f).packed(),width*5*dpi);list->AddLine(p,q,tone.packed(),width*dpi);}}
    void ring(Vec3 p,float r,HudColor tone,float width=2)const{for(int i=0;i<32;i++){const float a=2*pi*i/32,b=2*pi*(i+1)/32;line(p+direction(a)*r,p+direction(b)*r,tone,width);}}
    void figure(Vec3 p,float yaw,HudColor tone,bool active)const{p.z+=3;const float w=active?2.5f:1.5f;
        ring(p,42,tone,w);ring(p+Vec3{0,0,156},42,tone.faded(.7f),w);ring(p+Vec3{0,0,174},20,tone.faded(.8f),w);
        for(int i=0;i<4;i++){Vec3 a=direction(i*pi*.5f)*42;line(p+a,p+a+Vec3{0,0,156},tone.faded(.7f),w);}
        Vec3 tip=p+direction(yaw)*118;line(p+direction(yaw)*48,tip,tone,w);line(tip,tip+direction(yaw+2.6f)*25,tone,w);line(tip,tip+direction(yaw-2.6f)*25,tone,w);
    }
};
void keyPrompt(HudArt& a,int key,float x,float y,const char* text){keyIcon::draw(a,key,{x,y});a.text(HudArt::Regular,12,{x+keyIcon::width(a,key)+8,y+8},tr(text),white);}
}

void CustomDuelEditor::drawMap(HudArt& art,const MapProjection& map,ImVec2 at,float size,bool showCandidate)const{
    art.rect(at,{size,size},glass);if(const auto* picture=art.find("minimap:"+std::string(map.name)))art.image(picture,at,{size,size},white.faded(.62f));
    auto dot=[&](Vec3 p,HudColor tint,const char* label,float yaw){const auto uv=map.project(p);if(uv.u<0||uv.u>1||uv.v<0||uv.v>1)return;ImVec2 c{at.x+uv.u*size,at.y+uv.v*size};const auto uv2=map.project(p+direction(yaw)*320);const float dx=(uv2.u-uv.u)*size,dy=(uv2.v-uv.v)*size;auto* dl=art.list();const float s=art.unit();dl->AddLine({c.x*s,c.y*s},{(c.x+dx)*s,(c.y+dy)*s},tint.packed(),2*s);art.diamond(c,8,tint,true);art.centered(HudArt::Bold,11,{c.x,c.y-15},label,tint);};
    auto area=[&](Vec3 center,HudColor tint){if(effectiveBotSpawnMode(config_)!=DuelBotSpawnMode::Circle||config_.botSpawnRadius<=0)return;auto* dl=art.list();const float scale=art.unit();dl->PushClipRect({at.x*scale,at.y*scale},{(at.x+size)*scale,(at.y+size)*scale},true);std::array<ImVec2,80> poly{};for(size_t k=0;k<poly.size();++k){const auto uv=map.project(center+direction(2*pi*float(k)/float(poly.size()))*config_.botSpawnRadius);poly[k]={(at.x+uv.u*size)*scale,(at.y+uv.v*size)*scale};}for(size_t k=0;k<poly.size();++k)dl->AddLine(poly[k],poly[(k+1)%poly.size()],tint.packed(),2*scale);dl->PopClipRect();};
    if(has(Point::Bot))area(position(Point::Bot),enemy.faded(.75f));if(showCandidate&&selected_==Point::Bot)if(const auto p=candidate())area(*p,choice.faded(.65f));
    if(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Points)for(size_t i=0;i<config_.botSpawnPoints.size();++i){const auto& point=config_.botSpawnPoints[i];const std::string label="B"+std::to_string(i+2);dot(point.pos,int(i)==selectedExtra_?choice:enemy,label.c_str(),point.yaw);}
    if(has(Point::Player))dot(position(Point::Player),ally,"P",heading(Point::Player));if(has(Point::Bot))dot(position(Point::Bot),enemy,"B",heading(Point::Bot));if(showCandidate)if(const auto p=candidate())dot(*p,choice,"+",0);
}
void CustomDuelEditor::draw(GameHud& hud,const Camera& camera,float aspect,const Keys& keys,const MapProjection* map)const{
    auto& art=hud.art;Projection p(camera,aspect);
    if(has(Point::Bot)&&effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Circle&&config_.botSpawnRadius>0)p.ring(position(Point::Bot)+Vec3{0,0,8},config_.botSpawnRadius,enemy.faded(.75f));
    if(pointed_&&pointError_.empty()&&selected_==Point::Bot&&effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Circle&&config_.botSpawnRadius>0)p.ring(*pointed_+Vec3{0,0,8},config_.botSpawnRadius,choice.faded(.55f));
    for(Point point:{Point::Player,Point::Bot})if(has(point)){Vec3 at=position(point);const auto color=pointColor(point);const Vec3 delta=camera.eye-at;if(std::hypot(delta.x,delta.y)>90||delta.z>230||delta.z<0)p.figure(at,heading(point),color,point==selected_);ImVec2 pixel;if(p.toScreen(at+Vec3{0,0,220},pixel)){ImVec2 q{pixel.x/art.unit(),pixel.y/art.unit()};art.rect({q.x-70,q.y-15},{140,30},glass);art.centered(HudArt::Medium,14,q,tr(pointName(point)),color);}}
    if(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Points)for(size_t i=0;i<config_.botSpawnPoints.size();++i){const auto& point=config_.botSpawnPoints[i];const auto tint=int(i)==selectedExtra_?choice:enemy;const Vec3 delta=camera.eye-point.pos;if(std::hypot(delta.x,delta.y)>90||delta.z>230||delta.z<0)p.figure(point.pos,point.yaw,tint,int(i)==selectedExtra_);ImVec2 pixel;if(p.toScreen(point.pos+Vec3{0,0,220},pixel)){const std::string label="B"+std::to_string(i+2);art.centered(HudArt::Medium,14,{pixel.x/art.unit(),pixel.y/art.unit()},label,tint);}}
    if(pointed_){auto tint=pointError_.empty()?pointColor(selected_).faded(.6f):enemy.faded(.65f);p.ring(*pointed_,42,tint,2);if(pointError_.empty())p.figure(*pointed_,yaw_,tint,false);}
    const float width=art.width(),center=width*.5f;art.diamond({center,540},4.5f,glass,true);art.diamond({center,540},3,pointError_.empty()?pointColor(selected_):enemy,true);
    art.rect({center-222,68},{444,100},glass);art.centered(HudArt::Title,25,{center,91},tr("CUSTOM 1V1 - SPAWN EDITOR"),white);art.centered(HudArt::Medium,15,{center,120},appendMode_?tr("ADDING BOT POINTS"):extraSelected()?extraDescription(size_t(selectedExtra_)):tr(pointName(selected_)),pointColor(selected_));
    art.centered(HudArt::Regular,12,{center,145},tr("Choose any standing floor or valid elevated platform."),white.faded(.8f));
    art.rect({22,200},{310,142},glass);art.text(HudArt::Medium,15,{35,213},tr("PLAYER"),ally);art.text(HudArt::Regular,10,{35,239},description(Point::Player),white);art.text(HudArt::Medium,15,{35,263},tr("ENEMY BOT"),enemy);art.text(HudArt::Regular,10,{35,289},description(Point::Bot),white);if(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Circle&&config_.botSpawnRadius>0){char radius[48];std::snprintf(radius,sizeof radius,"%.0f m",config_.botSpawnRadius/100.f);art.text(HudArt::Regular,11,{35,315},std::string(tr("Bot spawn radius"))+": "+radius,enemy);}else if(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Points)art.text(HudArt::Regular,11,{35,315},std::string(tr("Manual bot points: "))+std::to_string(1+config_.botSpawnPoints.size()),enemy);else art.text(HudArt::Regular,11,{35,315},tr("Fixed bot spawn"),enemy);
    const std::string line=error_.empty()?pointError_:error_;if(!line.empty()){art.rect({center-280,575},{560,39},glass);art.centered(HudArt::Regular,13,{center,594},line,enemy);}
    if(map&&width>1260){drawMap(art,*map,{width-244,196},220,false);art.centered(HudArt::Regular,11,{width-134,429},tr("ESC: choose coordinates on map"),white.faded(.75f));}
    const float panel=std::min(width-44,1030.f),x=(width-panel)*.5f;art.rect({x,828},{panel,204},glass);art.centered(HudArt::Medium,14,{center,848},ready()?tr("ENTER TO START / APPLY   |   ESC FOR OPTIONS"):tr("SELECT BOTH SPAWNS THEN PRESS ENTER   |   ESC FOR OPTIONS"),ready()?ally:choice);
    keyPrompt(art,keys.place,x+18,874,appendMode_?"Add bot point":"Place selected spawn");keyPrompt(art,keys.orient,x+panel*.35f,874,"Set spawn facing");keyPrompt(art,keys.switchPoint,x+panel*.68f,874,"Switch player / bot");
    keyPrompt(art,keys.swap,x+18,917,"Swap spawns");keyPrompt(art,keys.up,x+panel*.35f,917,"Fly up");keyPrompt(art,keys.down,x+panel*.54f,917,"Fly down");keyPrompt(art,keys.fast,x+panel*.73f,917,"Fast fly");
    keyPrompt(art,keys.circleMode,x+18,960,"Circle mode / wheel radius");keyPrompt(art,keys.pointsMode,x+panel*.39f,960,"Add points mode");keyPrompt(art,keys.deletePoint,x+panel*.72f,960,"Remove selected point");
}

