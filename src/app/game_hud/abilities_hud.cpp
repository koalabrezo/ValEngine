// The abilities between the life and the ammo: Widget_Abilities, with one Widget_Ability_Standard for each.
#include "app/game_hud/game_hud.h"
#include "game/ui/language.h"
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
    img(dart>.999f?"E_CenterReticle":"E_CenterReticle_normal",-20,-20,40,40,{.20f,1.f,.67f,1.f});
    if(dart>.999f)art.centered(HudArt::Regular,12,at(0,-151),"FIRE BOLT",{1,1,1,.9f});
}

// Layout and colors from Widget_Hunter_Parent_BoltHUD and UniversalChargeBar;
// TX_Bounce_0/1 are the original in-game textures.
void GameHud::drawSovaDroneHit(float left) {
    if(left<=0)return;
    const float cx=art.width()/2, y=540.f+112.f;
    const float alpha=std::min(1.f,left/.18f);
    art.rect({cx-73.f,y-12.f},{146.f,24.f},{.04f,.08f,.07f,.58f*alpha});
    art.centered(HudArt::Medium,14.f,{cx,y},"TARGET HIT",{.20f,1.f,.67f,alpha});
}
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
        const std::string icon = a.agent=="Iris"&&k==0&&a.miksHeal?"ability:Iris:heal":"ability:" + a.agent + ':' + std::to_string(k);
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
        else art.centered(HudArt::Regular, 10, {x, kEnds - kKeyUp}, tr(keyName(s.key)), {});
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
    if(a.agent=="Rift"){const int n=std::clamp(a.slots[3].charges,0,5);for(int i=0;i<5;i++)art.mask("astra:passive",{art.width()/2-70+i*30.f,923.f},{20,20},i<n?HudColor{.846873f,.637597f,0,1}:HudColor{1,1,1,.5f});}
    if(a.agent=="Sarge"&&a.timerLabel=="COMBAT STIM"&&a.left>0){const float cx=art.width()/2;art.mask("brim:stim:arrow",{cx-425,934},{35,56},{1,.55f,.1f,.8f});art.mask("brim:stim:arrow",{cx+390,934},{35,56},{1,.55f,.1f,.8f});}
    // Original Widget_AbilitySlot_Sprinter_E_Fuel: 430x20, bottom offset114.489.
    // Native nested Overlay_5 padding 2 + ProgressBar_0 padding 5 yields a slim 422x6 resource fill.
    if(a.agent=="Sprinter"&&a.fuel>=0){
        const float cx=art.width()*.5f,fuel=std::clamp(a.fuel,0.f,1.f);
        const ImVec2 p{cx-215,945.511f},track{p.x+4,p.y+7};
        const bool slide=a.slots[2].charges>0; // native IsSlideAvailable = SignatureAbilityResource.GetCurrentCharges()>0
        art.blur(p,{430,20},10,1);art.rect(p,{430,20},{.009721f,.009721f,.009721f,.498039f*.5f});
        art.rect({p.x-1,p.y+2},{432,16},{1,1,1,.1f}); // Image_371 color .2 multiplied by brush tint .5
        art.rect(track,{422,6},{1,1,1,.2f}); // original progress bar background
        if(slide&&art.find("neon:fuel:slide"))art.part("neon:fuel:slide",track,{422,6},fuel,{1,1,1,1});
        else art.rect(track,{422*fuel,6},{.132868f,.545725f,.396755f,1});
        const HudColor line{1,1,1,.5f};
        for(float y:{p.y,p.y+19})art.rect({p.x,y},{430,1},line);
        for(float x:{p.x,p.x+429})art.rect({x,p.y},{1,20},line);
        for(float x:{p.x,p.x+428})for(float y:{p.y,p.y+18})art.rect({x,y},{2,2},{1,1,1,1});
        // HorizontalBox_2 uses four equal fills and +/-45 padding, each 1px divider centered.
        for(int i=0;i<4;++i)art.rect({p.x+45+(i+.5f)*85.f-.5f,p.y+2},{1,16},line);
        // Native FCeil and Conv_IntToText minimum two digits, percent widget collapsed. All three color tracks white.
        const int value=int(std::ceil(fuel*100.f));const std::string number=(value<10?"0":"")+std::to_string(value);
        const float numberWidth=art.measure(HudArt::Medium,15,number).x;
        art.centered(HudArt::Medium,15,{cx+32.5f-numberWidth*.5f,p.y+40.f},number,{1,1,1,1});
    }else if(a.fuel>=0){const ImVec2 p{art.width()/2-215,945.511f};art.blur(p,{430,20},10,.8f);art.rect(p,{430,20},{.0097f,.0097f,.0097f,.498f});for(float y:{p.y,p.y+19})art.rect({p.x,y},{430,1},{1,1,1,.5f});for(float x:{p.x,p.x+429})art.rect({x,p.y},{1,20},{1,1,1,.5f});art.rect({p.x+2,p.y+2},{426*std::clamp(a.fuel,0.f,1.f),16},kCharged);for(int k=1;k<5;k++)art.rect({p.x+2+426*k/5.f,p.y+2},{1,16},{1,1,1,.5f});art.centered(HudArt::Medium,15,{art.width()/2,p.y+33},std::to_string(int(std::round(a.fuel*100))),{});}
    if (a.left < 0) return;
    constexpr float kWide = 250, kHigh = 25, kInside = 7;
    const ImVec2 at{art.width() / 2 - kWide / 2, a.agent=="Breach"&&a.timerLabel=="FAULT LINE CHARGE"?713.f:820.f};
    art.rect(at, {kWide, kHigh}, {.1128f, .1128f, .1128f, .25f});
    for (const float y : {at.y, at.y + kHigh - 1}) art.rect({at.x, y}, {kWide, 1}, {});
    for (const float x : {at.x, at.x + kWide - 1}) art.rect({x, at.y}, {1, kHigh}, {});
    art.rect({at.x + kInside, at.y + kInside}, {kWide - 2 * kInside, kHigh - 2 * kInside}, {1, 1, 1, .2f});
    art.rect({at.x + kInside, at.y + kInside}, {(kWide - 2 * kInside) * a.left, kHigh - 2 * kInside}, a.agent=="Breach"&&a.timerLabel=="FAULT LINE CHARGE"?HudColor{.9395f,0,1,1}:kTime);
    if(a.agent=="Guide"&&a.timerLabel=="GUIDING LIGHT")art.rect({at.x+kInside+(kWide-2*kInside)*.7f,at.y},{2,kHigh-7.3333f},{1,1,1,.8f});
    art.centered(HudArt::Regular, 8, {at.x + kWide / 2, at.y + kHigh + 10}, tr(a.timerLabel), HudColor{1, 1, 1, .5f});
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

void GameHud::drawBrimMap(const MapProjection& map,MapPoint cursor,Vec3 player,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid,const std::vector<MapLabel>& labels){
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
    // Only the authored Brimstone map has callout labels. Positions come from the local map callout volume sidecar.
    std::vector<ImVec4> boxes;
    for(const auto& label:labels){
        const auto p=point(map.project(label.pos));
        const auto m=art.measure(HudArt::Medium,11.f,label.name);
        if(std::hypot(p.x-self.x,p.y-self.y)+std::max(m.x,m.y)*.55f>size*.5f-7.f)continue;
        ImVec4 box{p.x-m.x*.5f-2,p.y-m.y*.5f-2,p.x+m.x*.5f+2,p.y+m.y*.5f+2};
        if(std::any_of(boxes.begin(),boxes.end(),[&](ImVec4 q){return q.x<box.z&&q.z>box.x&&q.y<box.w&&q.w>box.y;}))continue;
        boxes.push_back(box);
        art.centered(HudArt::Medium,11.f,p,label.name,{1,.90f,.60f,.83f},{.10f,.04f,.01f,.86f});
    }
    mark(cursor,valid?HudColor{1,.92f,.5f,1}:HudColor{1,.15f,.08f,.9f},false);
}
void GameHud::drawIrisMap(const MapProjection& map,MapPoint cursor,Vec3 player,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid){
    const float size=1024.f*scale,span=std::max(.001f,2*range*std::fabs(map.xMultiplier));
    const ImVec2 at{(art.width()-size)*.5f,(1080.f-size)*.5f-38.f};
    // Separate Ring widget: layout1042, transform .969, material clip radius .35, instance width .004.
    const float ringSize=1042.f*.969f,ringUnit=art.unit();
    art.list()->AddCircle({art.width()*.5f*ringUnit,(540.f-38.f)*ringUnit},ringSize*.35f*ringUnit,
        HudColor{1,.89627f,.341915f,1}.packed(),128,ringSize*.004f*ringUnit);
    const auto center=map.project(player);
    const auto point=[&](MapPoint uv){return ImVec2{at.x+size*(.5f+(uv.u-center.u)/span),at.y+size*(.5f+(uv.v-center.v)/span)};};
    art.irisMap(art.find("minimap:"+std::string(map.name)),art.find("brimmap:"+std::string(map.name)),at,{size,size},{center.u,center.v},span,float(now_));
    const ImVec2 self=point(center);art.image(art.find("face:Iris"),{self.x-12,self.y-12},{24,24},{1,1,1,.95f});
    const float d=2.f*radius*std::fabs(map.xMultiplier)*size/span,u=art.unit();
    auto mark=[&](MapPoint loc,bool picked,bool canPlace){const ImVec2 pos=point(loc),c{pos.x*u,pos.y*u};const float r=d*.5f*u;
        if(std::hypot(pos.x-self.x,pos.y-self.y)>size*.5f+d*.5f)return;
        const HudColor tint=canPlace?HudColor{.842086f,.78125f,1.f,1}:HudColor{1,.12f,.18f,.95f};
        auto* draw=art.list();draw->AddCircleFilled(c,r,HudColor{.174647f,0,1.f,picked?.42f:.12f}.packed(),64);
        draw->AddCircle(c,r,tint.packed(),64,std::max(1.f,d*u*7.f/64.f));
        draw->AddCircle(c,r*1.10f,HudColor{.174647f,0,1.f,.48f}.packed(),64,1.5f*u);
        draw->AddCircleFilled(c,std::max(2.f,d*.045f*u),HudColor{1.15929f,1.269804f,1.f,1}.packed(),16);
    };
    for(const auto& p:marks)mark(map.project(p),true,true);mark(cursor,false,valid);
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

namespace {
    struct TacticalCircle {
        HudArt& art; const MapProjection& map; MapPoint center; ImVec2 at; float size,span;
        ImVec2 mid()const{return {at.x+size*.5f,at.y+size*.5f};}
        ImVec2 point(MapPoint uv)const {return {at.x+size*(.5f+(uv.u-center.u)/span),at.y+size*(.5f+(uv.v-center.v)/span)};}
        ImVec2 pixel(ImVec2 p)const {return {p.x*art.unit(),p.y*art.unit()};}
        float units(float world)const{return world*std::fabs(map.xMultiplier)*size/span;}
        bool visible(ImVec2 p,float margin=0)const{auto c=mid();return std::hypot(p.x-c.x,p.y-c.y)+margin<=size*.5f;}
        void fill(ImVec2 p,float r,HudColor color)const{art.list()->AddCircleFilled(pixel(p),r*art.unit(),color.packed(),72);}
        void ring(ImVec2 p,float r,HudColor color,float width=1)const{if(r>0)art.list()->AddCircle(pixel(p),r*art.unit(),color.packed(),72,width*art.unit());}
        void line(ImVec2 a,ImVec2 b,HudColor color,float width=1)const{art.list()->AddLine(pixel(a),pixel(b),color.packed(),width*art.unit());}
        void geometry(HudColor background,HudColor area,HudColor outline)const{
            auto c=mid();fill(c,size*.5f,background);
            // The original minimap uses a translated UV window centered on the character.
            // Clip to a true circle in thin strips; this avoids sharing Brimstone's orange tablet shader.
            const float full=size/span, radius=size*.5f; const ImVec2 base{c.x-full*center.u,c.y-full*center.v};
            const std::string lineTex="minimap:"+std::string(map.name),fillTex="brimmap:"+std::string(map.name);
            const auto* picture=art.find(lineTex);const auto* revealed=art.find(fillTex);
            if(!picture)return;
            constexpr int slices=88;
            for(int i=0;i<slices;i++){
                const float y0=-radius+size*float(i)/slices,y1=-radius+size*float(i+1)/slices;
                const float y=(y0+y1)*.5f,half=std::sqrt(std::max(0.f,radius*radius-y*y));
                art.list()->PushClipRect(pixel({c.x-half,c.y+y0}),pixel({c.x+half,c.y+y1}),true);
                if(revealed)art.mask(fillTex.c_str(),base,{full,full},area);
                art.image(picture,base,{full,full},outline);
                art.list()->PopClipRect();
            }
        }
        void face(const std::string& who,float size=24)const{auto c=mid();art.image(art.find("face:"+who),{c.x-size*.5f,c.y-size*.5f},{size,size});}
    };
    TacticalCircle centeredMap(HudArt& art,const MapProjection& map,Vec3 player,float range,float scale){
        const float size=1024.f*scale;
        return {art,map,map.project(player),{(art.width()-size)*.5f,(1080.f-size)*.5f-38},size,std::max(.001f,2.f*range*std::fabs(map.xMultiplier))};
    }
    void arcStroke(const TacticalCircle& h,ImVec2 c,float radius,float a,float b,HudColor tint,float width){
        auto* dl=h.art.list(); dl->PathClear();dl->PathArcTo(h.pixel(c),radius*h.art.unit(),a,b,40);dl->PathStroke(tint.packed(),ImDrawFlags_None,width*h.art.unit());
    }
}
void GameHud::drawRangeMap(const MapProjection& map,MapPoint cursor,Vec3 player,std::string_view agent,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid){
    const auto h=centeredMap(art,map,player,range,scale);
    const HudColor tint{.65f,.87f,.86f,1};
    h.geometry({.015f,.025f,.045f,.94f},{.20f,.40f,.42f,.18f},{.82f,.95f,.96f,.92f});
    h.ring(h.mid(),h.size*.5f,tint,1.5f);h.face(std::string(agent));
    auto mark=[&](ImVec2 p,HudColor color){if(h.visible(p)){h.fill(p,h.units(radius),color.faded(.2f));h.ring(p,h.units(radius),color,2.f);h.fill(p,2.f,color);}};
    for(auto p:marks)mark(h.point(map.project(p)),tint);
    mark(h.point(cursor),valid?tint:HudColor{1,.1f,.1f,1});
}
void GameHud::drawFadeProwlerPrompt(bool bending){
    const float x=art.width()*.5f,y=540.f+110.f;
    const HudColor white{1,1,1,.95f};
    art.mask("fade:prowler:bend",{x-16,y-16},{32,32},white);
    art.centered(HudArt::Medium,12,{x,y+32},bending?"HOLD TO GUIDE":"HOLD FIRE TO GUIDE",white);
}

void GameHud::drawSkyeScoutPrompt(int fireKey,int cancelKey){
    const float x=art.width()*.5f,y=540.f+125.f;const HudColor white{1,1,1,1},pink{1,.479167f,.479167f,1};
    art.mask("skye:scout:attack",{x-72,y-14},{28,28},white);
    keyIcon::draw(art,fireKey,{x-38,y-9});
    art.mask("skye:scout:cancel",{x+14,y-14},{28,28},pink);
    keyIcon::draw(art,cancelKey,{x+46,y-9});
}

void GameHud::drawTejoDrone(float remaining,bool winding) {
    const float cx=art.width()*.5f,cy=540.f,u=art.unit();
    const HudColor amber{.9216f,.8314f,.2745f,.85f}, dim{.9216f,.8314f,.2745f,.46f};
    auto at=[&](float x,float y){return ImVec2{cx+x,cy+y};};
    auto draw=[&](const char* n,float x,float y,float w,float h,HudColor c,bool mirror=false){art.mask(n,at(x,y),{w,h},c,mirror);};
    draw("tejo:drone:outer",-750,-448.15f,320,900,dim);
    draw("tejo:drone:outer",430,-448.15f,320,900,dim,true);
    draw("tejo:drone:top",-656.5f,-383.2f,500,141,amber);
    draw("tejo:drone:top",156.5f,-383.2f,500,141,amber,true);
    draw("tejo:drone:wing",-639.5f,140.5f,500,256,amber);
    draw("tejo:drone:wing",139.5f,140.5f,500,256,amber,true);
    draw("tejo:drone:tech",397.5f,-112.55f,189,25.8f,dim);
    art.centered(HudArt::Regular,12,at(492,-104),winding?"SCANNING":"DETONATION",amber);
    art.centered(HudArt::Regular,10,at(492,-91),winding?"IN PROGRESS":"STANDBY",dim);
    const ImVec2 pos=at(-125,275);remaining=std::clamp(remaining,0.f,1.f);
    art.blur(pos,{250,32},8,.25f);draw("tejo:drone:progress",-125,275,250,32,dim.faded(.30f));
    const ImVec2 a{pos.x*u,pos.y*u},b{(pos.x+250*remaining)*u,(pos.y+32)*u};
    art.list()->PushClipRect(a,b,true);draw("tejo:drone:progress",-125,275,250,32,amber);art.list()->PopClipRect();
    art.centered(HudArt::Medium,11,at(0,320),"[  STEALTH DRONE  ]",amber);
    art.rect(at(-4,-1),{8,2},amber);art.rect(at(-1,-4),{2,8},amber);
}

void GameHud::drawCloveMap(const MapProjection& map,MapPoint cursor,Vec3 player,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid,bool postDeath,int charges,int key){
    // Widget_Smonk_E_Map: 1024 container, .7 minimap centered and y=-38.
    // Widget_Smonk_E_PostDeath_Map: lower-left 600x600 container, offsets +150,-100.
    auto h=centeredMap(art,map,player,range,scale);
    const float container=postDeath?600.f:1024.f;
    if(postDeath){h.at={150.f+(container-h.size)*.5f,1080.f-100.f-container+(container-h.size)*.5f};}
    const auto c=h.mid();const float r=h.size*.5f;
    const HudColor ice{.25f,.81f,1.f,1.f},pink{1.f,.141f,.637192f,1.f},blue{.2f,.413333f,1.f,1.f};
    // BackgroundGradient's real two colors and striped-ring inputs are distinct from the Sarge tablet.
    for(int i=18;i>=1;--i){const float v=float(i)/18.f;h.ring(c,r+v*(postDeath?55.f:120.f),{.2f+.8f*v,.413333f-.272333f*v,1.f-.362808f*v,.09f*(1-v)+.015f},8.f);}
    h.geometry(postDeath?HudColor{.045f,.013f,.11f,.85f}:HudColor{.05f,.026f,.10f,.90f},{.39f,.29f,.58f,.21f},{.83f,.85f,1,.91f});
    h.ring(c,r+4,{.55f,.43f,1,.65f},4);h.ring(c,r+11,blue.faded(.72f),1.5f);
    for(int k=0;k<12;k++){const float a=float(k)*.5235988f;arcStroke(h,c,r+19,a+.035f,a+.40f,(k%3==0?pink:blue).faded(.62f),2.f);}
    if(art.find("clove:map:finelines")){const float size=container*.92f;art.mask("clove:map:finelines",{c.x-size*.5f,c.y-size*.5f},{size,size},{.67f,.37f,1.f,.13f});}
    h.face("Smonk",postDeath?20.f:24.f);
    auto mark=[&](ImVec2 p,bool set,bool allowed){
        if(!h.visible(p))return;
        const float d=h.units(radius);HudColor color=allowed?ice:HudColor{1,.1f,.28f,1};
        if(set){h.fill(p,d,{.29f,.24f,.69f,.40f});if(art.find("clove:map:smoke"))art.mask("clove:map:smoke",{p.x-d,p.y-d},{2*d,2*d},{1.f,.62f,.88f,.65f});}
        h.ring(p,d,color.faded(.28f),6.f);h.ring(p,d,color,2.5f);
        h.fill(p,2.5f,color);if(set)h.ring(p,d*.83f,pink.faded(.82f),1.f);
    };
    for(auto p:marks)mark(h.point(map.project(p)),true,true);
    mark(h.point(cursor),false,valid);
    if(postDeath){
        // Layout of the localized original spectator prompt and flipped ability charge widget.
        art.rect({c.x-150,h.at.y-38},{300,32},{.0701f,.028f,.1823f,.8824f});
        art.rect({c.x-150,h.at.y-38},{300,1},{.5906f,.521f,.8469f,.9f});
        art.rect({c.x-150,h.at.y-7},{300,1},{.5906f,.521f,.8469f,.9f});
        art.centered(HudArt::Regular,11,{c.x,h.at.y-22},"RUSE",{.8388f,.807f,.7529f,1});
        for(int i=0;i<2;i++)h.ring({c.x+(i-.5f)*21,h.at.y-2},7,i<charges?ice:ice.faded(.24f),2);
        keyIcon::draw(art,key,{c.x-keyIcon::width(art,key)*.5f,h.at.y+4});
    }
}
void GameHud::drawCloveRevive(float fraction,int key){
    // Widget_Ability_Smonk_X_PostDeathV2: exact 200px segmented circular progress, 95px icon,
    // original ring textures/winglet and prompt; this is only the current offline reactive-respawn GUI.
    fraction=std::clamp(fraction,0.f,1.f);const ImVec2 c{art.width()*.5f,1080.f-180.f-145.f};const float u=art.unit();auto* dl=art.list();
    art.blur({c.x-175,c.y-140},{350,280},12,.3f);art.rect({c.x-135,c.y+132},{270,36},{0,0,0,.6f});
    art.image("clove:res:wing",{c.x-320,c.y-200},{640,400},{1,1,1,.88f});
    art.image("clove:res:outer",{c.x-128,c.y-128},{256,256});
    art.image("clove:res:inner",{c.x-128,c.y-128},{256,256});
    art.mask("clove:res:top",{c.x-50,c.y-174},{100,100},{.7f,.87f,1,.94f});
    const ImVec2 center{c.x*u,c.y*u};dl->AddCircle(center,100*u,HudColor{.2431f,1,1,.27f}.packed(),96,5*u);dl->PathClear();dl->PathArcTo(center,100*u,-1.5707963f,-1.5707963f+6.2831853f*fraction,96);dl->PathStroke(HudColor{.016f,1,.5583f,1}.packed(),ImDrawFlags_None,6*u);
    art.image("ability:Smonk:3",{c.x-47.5f,c.y-47.5f},{95,95});
    const float kw=keyIcon::width(art,key);art.centered(HudArt::Regular,12,{c.x-kw*.5f-36,c.y+150},"PRESS",{.8388f,.807f,.7529f,1});keyIcon::draw(art,key,{c.x-kw*.5f,c.y+139});art.centered(HudArt::Regular,12,{c.x+kw*.5f+48,c.y+150},"TO REVIVE",{.8388f,.807f,.7529f,1});
}
void GameHud::drawTejoMap(const MapProjection& map,MapPoint cursor,Vec3 player,float range,float radius,float scale,const std::vector<Vec3>& marks,bool valid,bool strike,std::optional<Vec3> origin,std::optional<Vec3> direction,int charges){
    const auto h=centeredMap(art,map,player,range,scale);const auto c=h.mid();const float r=h.size*.5f;
    const HudColor amber{1.f,.879623f,.434154f,1},gold{1.f,.846082f,.29991f,1},orange{1.f,.423223f,.31329f,1};
    // Exact authored Cashew widget palette and sizes. Its scanline/outer ring
    // graphics are not the Brimstone tablet material; map labels are intentionally absent after range rework.
    for(int i=9;i>=1;--i){const float f=float(i)/9;h.ring(c,r+f*(strike?76.f:72.f),orange.faded(.035f*(1-f)+.01f),12.f);}
    h.geometry({.016f,.0015f,.0203f,.82f},{.75f,.48f,.12f,.15f},{1.f,.8796f,.4342f,.92f});
    h.ring(c,r+4,gold.faded(.74f),2.f);h.ring(c,r+15,amber.faded(.28f),1.f);
    for(int i=0;i<4;++i){const float a=i*1.5707963f;arcStroke(h,c,r+24,a+.11f,a+1.38f,amber.faded(.78f),2.f);}
    // M_UI_MapOrnaments_X is mirrored around the map for the four original wings.
    if(strike){
        for(int i=0;i<4;i++){const float dx=(i&1)?148.f:-148.f,dy=(i&2)?112.f:-184.f;art.mask("tejo:map:x:ornament",{c.x+dx-200,c.y+dy-200},{400,400},amber.faded(.73f),bool(i&1),bool(i&2));}
    }else{
        art.mask("tejo:map:e:ornament",{c.x-425,c.y-425},{850,850},amber.faded(.55f));
        const ImVec2 detail{c.x+438,c.y-56};
        art.mask("tejo:map:detail:header",{detail.x,detail.y-26},{71.131f,18},amber);
        art.mask("tejo:map:detail:text",{detail.x+3,detail.y},{32,84.42f},amber.faded(.55f));
        for(int i=0;i<2;i++){
            ImVec2 a{detail.x+47+73*i,detail.y};const bool available=i<charges,set=i<int(marks.size());
            art.rect(a,{66,103},amber.faded(set?.27f:.1f));
            art.rect({a.x,a.y},{2,103},amber.faded(available?.8f:.20f));art.rect({a.x+64,a.y},{2,103},amber.faded(available?.8f:.20f));
            // Original missile flipbook, displayed at frame 0 until selected; set count drives highlight.
            if(art.find("tejo:map:missile"))art.flipbook("tejo:map:missile",{a.x-12,a.y+6},{90,90},amber.faded(available?1.f:.3f),3,3,set?.45f:float(std::fmod(now_*.65,1.0)));
            else art.centered(HudArt::Title,35,{a.x+33,a.y+51},"I",amber.faded(available?1.f:.3f));
        }
    }
    h.face("Cashew");
    const auto aim=h.point(cursor);const auto color=valid?amber:HudColor{1,.12f,.08f,1};
    if(!strike){
        auto mark=[&](ImVec2 p,bool set,int n,HudColor tint){
            if(!h.visible(p))return;const float d=h.units(radius);
            if(set){h.fill(p,d,amber.faded(.24f));h.ring(p,d*.87f,amber.faded(.62f),1.f);}
            h.ring(p,d,tint.faded(.30f),5.f);h.ring(p,d,tint,2.4f);h.fill(p,2.3f,tint);
            if(set)art.centered(HudArt::Medium,12,{p.x,p.y-12},std::to_string(n),tint);
        };
        int i=0;for(auto p:marks)mark(h.point(map.project(p)),true,++i,amber);
        mark(aim,false,0,color);
    }else{
        const ImVec2 anchor=origin?h.point(map.project(*origin)):aim;
        const float inner=h.units(600.f),outer=h.units(3200.f);
        if(h.visible(anchor)){h.ring(anchor,inner,origin?amber:color,2.f);h.fill(anchor,3.f,origin?amber:color);}
        h.ring(anchor,outer,amber.faded(origin?.23f:.45f),1.2f);
        if(origin&&direction){
            Vec3 side{-direction->y,direction->x,0};
            // 16 accurate 200x1200 segments, a 3200-unit wave, projected through actual MapProjection.
            for(int i=0;i<16;i++){Vec3 a=*origin+*direction*(200.f*i),b=a+*direction*200.f;
                ImVec2 qa=h.pixel(h.point(map.project(a-side*600.f))),qb=h.pixel(h.point(map.project(a+side*600.f))),qc=h.pixel(h.point(map.project(b+side*600.f))),qd=h.pixel(h.point(map.project(b-side*600.f)));
                const float f=1-float(i)/20;art.list()->AddQuadFilled(qa,qb,qc,qd,amber.faded(.12f+.17f*f).packed());art.list()->AddQuad(qa,qb,qc,qd,gold.faded(.75f).packed(),1.5f*art.unit());
            }
            const ImVec2 end=h.point(map.project(*origin+*direction*3200.f));const float angle=std::atan2(end.y-anchor.y,end.x-anchor.x);
            art.tilted(art.find("tejo:map:x:arrow"),{(anchor.x+end.x)*.5f,(anchor.y+end.y)*.5f},{48,48},angle+1.5707963f,amber);
        }
    }
}


