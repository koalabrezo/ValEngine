// The abilities between the life and the ammo: Widget_Abilities, with one Widget_Ability_Standard for each.
#include "app/game_hud/game_hud.h"
#include "app/game_hud/key_icon.h"
#include "game/settings/keys.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <windows.h>

namespace {
    constexpr float kCell = 93, kBetween = 20, kEnds = 1077;  // where the cells end
    // centers, over the end
    constexpr float kIcon = 45, kIconUp = 81, kPointsUp = 51, kChargesUp = 37, kKeyUp = 17, kKillsUp = 106, kLineUp = 72.5f;
    constexpr HudColor kCharged{.1144f, .855f, .4793f}, kEmpty{1, 1, 1, .498f}, kPoint{.3712f, .9387f, .7305f}, kTime{.016f, 1, .5583f};
    constexpr ImVec2 kCharges{96, 20};
    constexpr float kFaint = .25f;  // what cannot be used
    constexpr double kFlash = .75;

    // Widget_Ability_Element_InputPrompt: what each button does with what is in the hands. at: its top left corner
    void prompt(HudArt& art, const HudImage* does, int key, ImVec2 at) {
        constexpr float kWide = 36, kHigh = 90, kBacking = 15, kCrown = 21, kSmall = 20;
        art.rect({at.x - kWide * .075f, at.y + kBacking}, {kWide * 1.15f, kHigh - kBacking}, {0, 0, 0, .25f});
        art.image("prompt_crown", {at.x, at.y - .5f}, {kWide, kCrown});
        art.image("prompt_sides", {at.x, at.y + kCrown - 5.5f}, {kWide, kHigh - kCrown + 5.5f});
        art.image(does, {at.x + (kWide - kSmall) / 2, at.y + 26}, {kSmall, kSmall});
        keyIcon::draw(art, key, {at.x + (kWide - keyIcon::width(art, key)) / 2, at.y + kHigh - 3 - keyIcon::kHeight});
    }
}

// Widget_Gumshoe_E_CameraHUD_Production: original five panels and 70x70 reticle, authored scale 0.5714.
// From Widget_Grenadier_SuppressionNotification: centered at +140.42, 40x40 portraits and original warning icon.
void GameHud::drawKayoSuppression(const std::vector<std::string>& faces){
    if(faces.empty())return;const float cx=art.width()/2,y=680.4212f;const size_t n=std::min<size_t>(5,faces.size());float left=cx-22*float(n);
    for(size_t k=0;k<n;k++){art.rect({left+44*k,y},{42,42},{1,1,1,.25f});art.portrait(art.find("agent:"+faces[k]),{left+44*k+1,y+1},{40,40},{0,0,0,.25f},1,false);}
    art.image("kayo:warning",{cx-8,y+11},{16,16},{.8745f,.1059f,.0941f,1});
    art.blur({cx-104,y+42},{208,38},6,.65f);art.rect({cx-104,y+42},{208,38},{.7f,.7f,.7f,.2471f});art.rect({cx-104,y+42},{208,1},{1,1,1,.5f});art.rect({cx-104,y+79},{208,1},{1,1,1,.5f});art.centered(HudArt::Title,20,{cx,y+53},"HOSTILES DETECTED",{});art.centered(HudArt::Regular,12,{cx,y+72},"SUPPRESSED",{});
}
// HUD_Grenadier_Downed: original scale and symmetric Tungsten timers, actual material texture layers.
void GameHud::drawKayoDowned(float remaining,float revive){
    constexpr float s=.5714f;float cx=art.width()/2,cy=540;char t[24];std::snprintf(t,sizeof t,"%05.2f",std::max(0.f,remaining));
    art.centered(HudArt::Title,80*s,{cx+(-1040+190)*s,cy-75*s+40*s},t,{0,1,1,1});art.centered(HudArt::Title,80*s,{cx+(660+190)*s,cy-75*s+40*s},t,{0,1,1,1});
    art.mask("kayo:down:circle",{cx-(615*s)/2,cy-(615*s)/2},{615*s,615*s},{.42f,.68f,1,.5f});art.mask("kayo:down:cube",{cx-64*s,cy-64*s},{128*s,128*s},{.77f,.75f,1,1});
    const ImVec2 at{cx-384.852f*s,cy+362.9205f*s};const ImVec2 span{774.852f*s,43.136f*s};art.rect(at,span,{1,1,1,.1f});art.part("kayo:down:bar",at,span,revive,{.7748f,.7552f,1,1});
}
// Chamber scope uses the original local Deadeye ADS textures and authored crosshair gold.
void GameHud::drawChamberScope(float zoom){
    constexpr float wide=920;const float cx=art.width()/2,cy=540;const ImVec2 at{cx-wide/2,cy-wide/2};
    const HudColor gold{1,.756006f,0,1};
    art.mask("chamber:scope:mask",at,{wide,wide},{0,0,0,.10f});
    // Pattern is a material input, not a full-screen overlay.
    art.mask("chamber:scope:lines",at,{wide,wide},gold);
    art.mask("chamber:scope:center",{cx-14,cy-14},{28,28},gold);
}
void GameHud::drawCypherCamera(){
    constexpr float s=.5714f;const float w=art.width(),h=1080,cx=w*.5f,cy=h*.5f;
    auto img=[&](const char* n,float x,float y,float a,float b){art.image((std::string("cypher:cam:")+n).c_str(),{x,y},{a*s,b*s});};
    img("TopLeft",100*s,75*s,504,235);img("TopRight",w-(100+506)*s,75*s,506,236);
    img("BottomLeft",100*s,h-(75+245)*s,505,245);img("BottomRight",w-(100+508)*s,h-(75+245)*s,508,245);
    art.tilted(art.find("cypher:cam:Center"),{177*s*.5f,cy},{177*s,82*s},3.14159265f);
    img("Center",w-177*s,cy-41*s,177,82);img("Reticle",cx-35*s,cy-35*s,70,70);
}
// From Widget_Hunter_E_Drone: its central panel has scale .7. Use the original
// Hunter texture pack for the indicators, plus the dynamic charge/lifetime values.
void GameHud::drawSovaDrone(float remaining,float dart,float health) {
    const float cx=art.width()/2,cy=540,s=.7f;
    auto at=[&](float x,float y){return ImVec2{cx+x*s,cy+y*s};};
    auto img=[&](const char* n,float x,float y,float w,float h,HudColor color={},bool mirror=false){
        art.mask((std::string("sova:drone:")+n).c_str(),at(x,y),{w*s,h*s},color,mirror);
    };
    auto gauge=[&](float x,float y,float fraction,bool mirror){
        img("Verti_Gauge_BG",x,y,93,172,{1,1,1,.6f},mirror);
        fraction=std::clamp(fraction,0.f,1.f);
        auto a=at(x,y+172*(1-fraction)),b=at(x+93,y+172);float u=art.unit();
        art.list()->PushClipRect({a.x*u,a.y*u},{b.x*u,b.y*u},true);
        img("Verti_Gauge_Fill",x,y,93,172,{1,1,1,.7f},mirror);
        art.list()->PopClipRect();
    };
    gauge(-322,1,health,false);gauge(229,1,dart,true);
    img("E_Health_Icon",-365,66,30,30);img("E_Dart_Icon",335,66,30,30);
    img("MainCircle_solo",-227,0,455,220,{1,1,1,.6f});
    img("E_CircleFragment",-304,-255,64,512,{1,1,1,.44f});
    img("E_CircleFragment",240,-255,64,512,{1,1,1,.44f},true);
    for(float y:{-84.f,80.f}) {
        art.rect(at(-112,y),{28*s,2*s},{1,1,1,.8f});
        art.rect(at(80,y),{28*s,2*s},{1,1,1,.8f});
    }
    for(float y:{-171.f,173.f}){
        art.rect(at(-371,y),{85*s,2*s},{1,1,1,.44f});
        art.rect(at(292,y),{85*s,2*s},{1,1,1,.44f});
    }
    art.rect(at(-486,0),{317*s,3*s},{1,1,1,.44f});
    art.rect(at(168,0),{314*s,3*s},{1,1,1,.44f});
    img("hori_Gauge_BG",-153,248,307,76,{1,1,1,.5f});
    remaining=std::clamp(remaining,0.f,1.f);
    auto a=at(-153+307*(1-remaining),248),b=at(154,324);float u=art.unit();
    art.list()->PushClipRect({a.x*u,a.y*u},{b.x*u,b.y*u},true);
    img("hori_Gauge_Fill",-153,248,307,76);
    art.list()->PopClipRect();
    img("E_Battery_Icon",-16,317,32,32);
    img("E_CenterReticle_Center",-4,-4,8,8,{1,1,1,.7f});
    img(dart>.999f?"E_CenterReticle":"E_CenterReticle_normal",-20,-20,40,40);
    if(dart>.999f)art.centered(HudArt::Regular,12,at(0,-151),"FIRE BOLT",{1,1,1,.9f});
}

// Layout and colors from Widget_Hunter_Parent_BoltHUD and UniversalChargeBar;
// TX_Bounce_0/1 are the original in-game textures.
void GameHud::drawSovaBow(float charge,int bounces,int bounceKey) {
    constexpr float w=250,h=25,pad=7,y=540+56.6731f;
    const float x=art.width()/2-w/2;
    art.blur({x,y},{w,h},8,.8f);
    art.rect({x,y},{w,h},{.1128f,.1128f,.1128f,.5f});
    art.rect({x,y},{w,1},{});art.rect({x,y+h-1},{w,1},{});
    art.rect({x,y},{1,h},{});art.rect({x+w-1,y},{1,h},{});
    const float full=w-2*pad;
    art.rect({x+pad,y+pad},{full,h-2*pad},{1,1,1,.20f});
    art.rect({x+pad,y+pad},{full*std::clamp(charge,0.f,1.f),h-2*pad},{.1912f,.6867f,.5029f,1});
    for(int i=1;i<=2;i++)art.rect({x+pad+full*i/3.f,y+pad},{1,h-2*pad},{0,0,0,.7f});
    art.centered(HudArt::Regular,8,{x+w/2,y+h+8},"CHARGE",{1,1,1,.85f});
    for(int i=0;i<2;i++)
        art.image(i<bounces?"sova:bow:bounce1":"sova:bow:bounce0",{x+w/2-27+i*30,y+h+18},{24,24});
    art.centered(HudArt::Light,8,{x+w/2,y+h+52},"BOUNCES [ "+keyName(bounceKey)+" ]",{1,1,1,.5f});
}
void GameHud::drawAbilities(const Abilities& a) {
    const float from = art.width() / 2 - (kCell * float(a.slots.size()) + kBetween * float(a.slots.size() - 1)) / 2;
    const auto centered = [&](const char* name, float x, float up, ImVec2 size, const HudColor& tint) {
        art.image(name, {x - size.x / 2, kEnds - up - size.y / 2}, size, tint);
    };
    if (a.kills > abilityKills_ && abilityKills_ >= 0) abilityKillAt_ = now_;
    abilityKills_ = a.kills;
    for (size_t k = 0; k < a.slots.size(); k++) {
        const Slot& s = a.slots[k];
        const bool last = k + 1 == a.slots.size();  // the ultimate
        const float left = from + (kCell + kBetween) * float(k), x = left + kCell / 2, whole = last ? kCell : kCell + kBetween;
        // what is taken in the hands lights up from behind, and what is spent also sparks
        AbilityFlash& f = abilityFlash_[k];
        if (s.charges < f.charges) f.front = f.back = now_;
        if (s.held && !f.held) f.back = now_;
        f.charges = s.charges;
        f.held = s.held;
        art.flipbook("ability_back", {left, 913.44f}, {whole, 145.56f}, {.077f, .3125f, .2287f}, 6, 2, float((now_ - f.back) / kFlash));
        if (!last) centered("ability_split", left + kCell + kBetween / 2, kLineUp, {kBetween, 1}, {});
        const std::string icon = "ability:" + a.agent + ':' + std::to_string(k);
        if (art.find(icon.c_str()) || a.labels[k].empty())
            centered(icon.c_str(), x, kIconUp, {kIcon, kIcon}, HudColor{1, 1, 1, s.ready ? 1 : kFaint});
        else art.centered(HudArt::Medium, 11, {x,kEnds-kIconUp}, a.labels[k], HudColor{1,1,1,s.ready?1.f:kFaint});
        const bool shared=a.agent=="Vampire"&&(k==1||k==2);
        if(!shared)centered("charge_base", x, kChargesUp, kCharges, {});
        if (last) {
            constexpr float kStep = 8, kHalf = 4.243f;
            for (int p = 0; p < a.pointsMost; p++)
                art.diamond({x + (float(p) - float(a.pointsMost - 1) / 2) * kStep, kEnds - kPointsUp}, kHalf, p < a.points ? kPoint : kEmpty, true);
        }
        // the pieces of the same drawing, one for each charge
        if(a.agent=="Rift"&&last)centered("charge:1_1",x,kChargesUp,kCharges,a.points>=a.pointsMost?kCharged:kEmpty);for (int c = 1; !shared&&!(a.agent=="Rift"&&last)&&c <= s.most; c++)
            centered(("charge:" + std::to_string(s.most) + '_' + std::to_string(c)).c_str(), x, kChargesUp, kCharges,
                c <= (last && s.ready ? s.most : s.charges) ? kCharged : kEmpty);
        if (s.key == VK_LBUTTON || s.key == VK_RBUTTON || s.key == VK_MBUTTON || isWheel(s.key))
            keyIcon::draw(art, s.key, {x - keyIcon::kHeight / 2, kEnds - kKeyUp - keyIcon::kHeight / 2});
        else art.centered(HudArt::Regular, 10, {x, kEnds - kKeyUp}, keyName(s.key), {});
        art.flipbook("ability_front", {left - 3.5f, 953.37f}, {whole + 9, 102.63f}, {.1333f, .5412f, .3961f}, 4, 4, float((now_ - f.front) / kFlash));
        if (s.held) {
            const auto does = [&](int n) { return art.find("prompt:" + a.agent + ':' + std::to_string(k) + ':' + std::to_string(n)); };
            constexpr float kPromptTop = 855, kPromptWide = 36;
            if (does(0) && does(1)) {
                for (int n = 0; n < 2; n++) prompt(art, does(n), a.uses[size_t(n)], {x + float(n - 1) * kPromptWide, kPromptTop});
                art.image("prompt_base", {x - 30, kPromptTop + 90}, {60, 12});
            }
        }
        if (k != 2 || a.kills < 0) continue;
        constexpr float kCircle = 12, kApart = 15.6f;
        for (int q = 0; q < a.killsNeeded; q++) {
            const float t = float(now_ - abilityKillAt_);
            const float grown = q == a.kills - 1 && t < .5f ? 1 + .2f * std::sin(t / .5f * 3.14159265f) : 1;
            centered("ability_kill", x + (float(q) - float(a.killsNeeded - 1) / 2) * kApart, kKillsUp, {kCircle * grown, kCircle * grown},
                HudColor{1, 1, 1, q < a.kills ? .8f : .25f});
        }
    }
    if(a.agent=="Vampire"){
        const int n=std::clamp(a.slots[1].charges,0,2);const bool ready=a.slots[1].ready||a.slots[2].ready;
        const std::string texture=a.slots[3].held?"reyna:charge:ult":n==0?"reyna:charge:0":std::string("reyna:charge:")+std::to_string(n)+(ready?"g":"r");
        centered(texture.c_str(),art.width()/2,kChargesUp,{186,18},{});
    }
    if(a.agent=="Rift"){const int n=std::clamp(a.slots[3].charges,0,5);for(int i=0;i<5;i++)art.mask("astra:passive",{art.width()/2-70+i*30.f,923.f},{20,20},i<n?HudColor{.87f,.64f,1,1}:HudColor{1,1,1,.22f});}
    if(a.agent=="Sarge"&&a.timerLabel=="COMBAT STIM"&&a.left>0){const float cx=art.width()/2;art.mask("brim:stim:arrow",{cx-425,934},{35,56},{1,.55f,.1f,.8f});art.mask("brim:stim:arrow",{cx+390,934},{35,56},{1,.55f,.1f,.8f});}
    // Actual Widget_AbilitySlot_Guide_4_Fuel: 430x20, bottom anchored and four internal separators.
    if(a.fuel>=0){const ImVec2 p{art.width()/2-215,945.511f};art.blur(p,{430,20},10,.8f);art.rect(p,{430,20},{.0097f,.0097f,.0097f,.498f});for(float y:{p.y,p.y+19})art.rect({p.x,y},{430,1},{1,1,1,.5f});for(float x:{p.x,p.x+429})art.rect({x,p.y},{1,20},{1,1,1,.5f});art.rect({p.x+2,p.y+2},{426*std::clamp(a.fuel,0.f,1.f),16},kCharged);for(int k=1;k<5;k++)art.rect({p.x+2+426*k/5.f,p.y+2},{1,16},{1,1,1,.5f});art.centered(HudArt::Medium,15,{art.width()/2,p.y+33},std::to_string(int(std::round(a.fuel*100))),{});}
    if (a.left < 0) return;
    constexpr float kWide = 250, kHigh = 25, kInside = 7;
    const ImVec2 at{art.width() / 2 - kWide / 2, a.agent=="Breach"&&a.timerLabel=="FAULT LINE CHARGE"?713.f:820.f};
    art.rect(at, {kWide, kHigh}, {.1128f, .1128f, .1128f, .25f});
    for (const float y : {at.y, at.y + kHigh - 1}) art.rect({at.x, y}, {kWide, 1}, {});
    for (const float x : {at.x, at.x + kWide - 1}) art.rect({x, at.y}, {1, kHigh}, {});
    art.rect({at.x + kInside, at.y + kInside}, {kWide - 2 * kInside, kHigh - 2 * kInside}, {1, 1, 1, .2f});
    art.rect({at.x + kInside, at.y + kInside}, {(kWide - 2 * kInside) * a.left, kHigh - 2 * kInside}, kTime);
    if(a.agent=="Guide"&&a.timerLabel=="GUIDING LIGHT")art.rect({at.x+kInside+(kWide-2*kInside)*.7f,at.y},{2,kHigh-7.3333f},{1,1,1,.8f});
    art.centered(HudArt::Regular, 8, {at.x + kWide / 2, at.y + kHigh + 10}, a.timerLabel, HudColor{1, 1, 1, .5f});
}

void GameHud::drawAbilityMap(const MapProjection& map,MapPoint cursor,Vec3 player,std::string_view agent,bool valid){
    constexpr float size=MapProjection::widgetSize;
    const ImVec2 at{(art.width()-size)*.5f,(1080.f-size)*.5f};
    const auto point=[&](MapPoint uv){return ImVec2{at.x+uv.u*size,at.y+uv.v*size};};
    const auto* picture=art.find("minimap:"+std::string(map.name));
    if(!picture)return;
    art.rect({0,0},{art.width(),1080},{.017f,.025f,.045f,.82f});
    art.image(picture,at,{size,size},{1,1,1,1});
    const auto self=point(map.project(player));
    art.image(art.find("face:"+std::string(agent)),{self.x-12,self.y-12},{24,24},{1,1,1,1});
    const auto aim=point(cursor);
    const float diameter=MapProjection::cursorWorldDiameter*std::fabs(map.xMultiplier)*size;
    art.mask("omen:map:cursor",{aim.x-diameter*.5f,aim.y-diameter*.5f},{diameter,diameter},{1,1,1,.75f});
    const float reticle=diameter*.25f;
    const HudColor tint=valid?HudColor{.42f,.90f,.82f,1}:HudColor{1,.14f,.18f,1};
    // MI_UI_ReticleRing_Wraith inherits the original procedural M_UI_ReticleRing.
    // Authored parameters: Ring Size .3, Ring Thickness 8, FillAlpha .15, Dot Size .05, Dot Thickness 8.
    auto* draw=art.list();const float u=art.unit();const ImVec2 center{aim.x*u,aim.y*u};
    const float radius=reticle*.3f*u,thickness=std::max(1.f,reticle*u/8.f*.4f);
    draw->AddCircleFilled(center,radius,tint.faded(.15f).packed(),48);
    draw->AddCircle(center,radius,tint.packed(),48,thickness);
    draw->AddCircleFilled(center,reticle*.05f*u,tint.packed(),20);
}

void GameHud::drawBrimMap(const MapProjection& map,MapPoint cursor,Vec3 player,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid){
    const float size=1024.f*scale,span=std::max(.001f,2*range*std::fabs(map.xMultiplier));
    const ImVec2 at{(art.width()-size)*.5f,(1080.f-size)*.5f-38};
    const auto center=map.project(player);
    const auto point=[&](MapPoint uv){return ImVec2{at.x+size*(.5f+(uv.u-center.u)/span),at.y+size*(.5f+(uv.v-center.v)/span)};};
    const auto* picture=art.find("minimap:"+std::string(map.name));
    art.brimMap(picture,art.find("brimmap:"+std::string(map.name)),at,{size,size},{center.u,center.v},span,float(now_));
    const ImVec2 self=point(center);
    art.image(art.find("face:Sarge"),{self.x-12,self.y-12},{24,24},{1,1,1,.95f});
    const float d=2.f*radius*std::fabs(map.xMultiplier)*size/span;
    const auto mark=[&](MapPoint location,const HudColor& color,bool selected){
        const ImVec2 c=point(location);
        if(selected)art.mask("brim:reticle",{c.x-d*.5f,c.y-d*.5f},{d,d},{1,.56f,.12f,.55f});
        art.mask("brim:reticle",{c.x-d*.5f,c.y-d*.5f},{d,d},color);
    };
    for(const auto& p:marks)mark(map.project(p),{1,.61f,.13f,1},true);
    mark(cursor,valid?HudColor{1,.92f,.5f,1}:HudColor{1,.15f,.08f,.9f},false);
}
void GameHud::drawPhoenixFlash(float remaining){
    // Original FXC_Blinded_Shared uses 1P_FlashBackground (black) and Phoenix 1P_FlashCore,
    // whose authored color ramps and glow/noise textures are exported from the local UI.
    const float fade=std::clamp(remaining*1.75f,0.f,1.f),core=std::clamp(remaining*2.8f,0.f,1.f);
    art.rect({0,0},{art.width(),1080},{0,0,0,fade});
    const float wide=art.width()*2.0f,high=wide;
    art.mask("phoenix:flash:core",{(art.width()-wide)*.5f,(1080-high)*.5f},{wide,high},{1.f,.285714f,.1f,fade});
    art.mask("phoenix:flash:core",{(art.width()-wide*.8f)*.5f,(1080-high*.8f)*.5f},{wide*.8f,high*.8f},{1.f,1.f,.5f,core});
    art.mask("phoenix:flash:noise",{0,0},{art.width(),1080},{1.f,.285714f,.1f,fade*.12f});
}

void GameHud::drawShadowToggle(int key){
    const auto* i=art.find("omen:shadow:toggle");if(!i)return;
    const float center=art.width()*.5f;
    art.image(i,{center-18,761},{36,36});
    keyIcon::draw(art,key,{center-keyIcon::width(art,key)*.5f,797});
}
