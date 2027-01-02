#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    const HudColor gold{1,.75f,.31f}, mint{.32f,1,.85f}, red{1,.28f,.38f}, fog{.69f,.8f,.86f};
    const HudColor ink{.018f,.035f,.07f,.88f}, black{.01f,.018f,.04f,.97f};
    std::string two(int n) { return (n < 10 ? "0" : "")+std::to_string(n); }
    int seconds(float t) { return int(std::ceil(t)); }
    float ease(float x) { x = std::clamp(x,0.f,1.f); return x*x*(3-2*x); }
    const HudColor badgeColors[]={{.96f,.47f,.12f},{.16f,.74f,1},{1,.26f,.22f},{.94f,.22f,.64f},{.16f,.82f,.47f},
        {.63f,.38f,1},{.12f,.72f,.81f},{.92f,.62f,.2f},{.94f,.21f,.31f},{.35f,.86f,1}};
    void medal(HudArt& a,int id,ImVec2 xy,float size) {
        auto* dl=a.list();
        const HudColor col=badgeColors[id];
        const float u=a.unit(), radius=size*u;
        const auto v=[&](float x,float y){return ImVec2{xy.x*u+x*radius,xy.y*u+y*radius};};
        const auto stroke=[&](float x,float y,float end,float bottom,float width=.095f){
            dl->AddLine(v(x,y),v(end,bottom),IM_COL32_WHITE,width*radius);
        };
        ImVec2 shield[]{v(-.88f,-.89f),v(.88f,-.89f),v(.88f,.51f),v(0,1.04f),v(-.88f,.51f)};
        dl->AddConvexPolyFilled(shield,5,black.packed());
        dl->AddConvexPolyFilled(shield,5,col.faded(.65f).packed());
        dl->AddPolyline(shield,5,col.packed(),ImDrawFlags_Closed,radius*.068f);
        dl->AddTriangleFilled(shield[0],shield[1],shield[4],IM_COL32(255,255,255,38));
        const auto ring=[&](float x,float y,float r) { dl->AddCircle(v(x,y),r*radius,IM_COL32_WHITE,20,radius*.095f); };
        switch(id) {
        case 0: for(int i=0;i<3;i++) stroke(-.48f,.3f-.27f*i,.18f+.13f*i,.3f-.27f*i,.18f); break;
        case 1: ring(.25f,-.32f,.25f); stroke(.08f,-.14f,-.42f,.38f,.19f); break;
        case 2: ring(0,-.07f,.42f); ring(0,-.07f,.14f); stroke(0,-.72f,0,-.32f); stroke(.27f,-.07f,.65f,-.07f); break;
        case 3: stroke(0,-.6f,0,.49f,.31f); stroke(-.53f,-.06f,.53f,-.06f,.31f); break;
        case 4: case 9:
            for(float y : {-.55f,-.08f}) { stroke(-.52f,y+.36f,0,y,.15f); stroke(0,y,.52f,y+.36f,.15f); } break;
        case 5: ring(-.29f,-.35f,.16f); ring(.29f,.22f,.16f); stroke(.45f,-.55f,-.45f,.42f); break;
        case 6: stroke(-.48f,-.52f,.48f,-.52f); for(float s:{-1.f,1.f}) { stroke(.48f*s,-.52f,.36f*s,.25f); stroke(.36f*s,.25f,0,.51f); } break;
        case 7: ring(0,-.06f,.49f); stroke(0,-.46f,0,-.06f); stroke(0,-.06f,.25f,.1f); break;
        case 8: dl->AddTriangleFilled(v(.27f,-.71f),v(-.53f,.12f),v(.04f,.12f),IM_COL32_WHITE);
                dl->AddTriangleFilled(v(-.3f,.6f),v(.55f,-.23f),v(-.04f,-.23f),IM_COL32_WHITE); break;
        }
    }

    struct Reward { const char* weapon; const char* id; const char* title; };
    constexpr Reward rewards[]={
        {"Classic","BasePistol_VCTCaps24_GES_Standard_Chroma","VCT x GE Classic"},
        {"Ghost","LugerPistol_Sovereign_Gold_Chroma","Sovereign Ghost"},
        {"Knife","Melee_HypeBeast2_Standard_Chroma","Prime Karambit"},
        {"Sheriff","RevolverPistol_Soulstealer_Red_Chroma","Reaver Sheriff"},
        {"Guardian","DMR_Syndra_V3_Chroma","CYRAX Guardian"},
        {"Knife","Melee_Mythic_Standard_Chroma","Crimsonbeast Hammer"},
        {"Phantom","Carbine_Snake_v2_Chroma","Helix Phantom"},
        {"Knife","Melee_Soulstealer2_v3_Chroma","Reaver Karambit"},
        {"Vandal","AK_Champions_Standard_Chroma","Champions Vandal"},
        {"Knife","Melee_Champions_Standard_Chroma","Champions Karambit"}
    };
}

void App::nightKeys() {
    auto& g = *night();
    g.save(false);
    const int key=valid[ActScoreboard] ? (pressed[VK_RIGHT]?1:pressed[VK_LEFT]?-1:pressed[VK_DOWN] || pressed[VK_UP]?2:0) : 0;
    if (key && key!=g.navKey) {
        if (g.preview<0) g.preview=std::min(9,g.career.tier());
        g.preview = key==2 ? (g.preview+10)%20 : g.preview/10*10+(g.preview+10+key)%10;
    }
    g.navKey=key;
    if (g.finished || !alive) return;
    g.rank = std::clamp(int(settings.botsRank),0,8);
    if(!chatOpen) for(int i=0;i<3;++i)
        if(clicked[ActAbilityC+i] && g.power(i) && hasSound && gameHud.art.ready())
            sound.play(gameHud.art.sounds[HudArt::SkinEquip]);
    if (!request.reading) g.interact(clicked[ActUse],held[ActUse],dt);
    const int cue = g.rolling() ? int(g.display.gun) : g.offer ? 50 : -1;
    const auto play = [&](int id) {
        if (hasSound && gameHud.art.ready()) sound.play(gameHud.art.sounds[id]);
    };
    if (cue != nightSound) {
        if (g.offer) play(g.display.kunai ? HudArt::RoundWon : HudArt::SkinEquip);
        else if (g.rolling()) play(nightSound < 0 ? HudArt::ShopOpen : HudArt::GunHover);
        nightSound = cue;
    }
    if (!g.equip) return;
    play(HudArt::ShopBuy);
    if (g.equip->kunai) {
        refillAbilities();
        abilityClicks.clicked[AbilityX] = true;
    } else {
        const std::string gun = g.equip->name();
        if (slotOf(gun) == 0) nightPrimary = true;
        if (abilityInHand()) abilityClicks.leaves = true;
        if (weapon.ready() && weapon.name() == gun && wantedWeapon == gun) {
            hand = slotOf(gun);
            weapon.reset();
        } else use(gun,std::string(skinInUse[gun]));
    }
    triggerReleased = false;
    g.equip.reset();
}

void App::nightProps(const Camera& view, const Light& light) {
    auto& g = *night();
    const float t = g.age;
    std::vector<Block> blocks;
    blocks.reserve(240);
    const Vec3 steel{.095f,.127f,.19f}, slate{.022f,.034f,.062f}, rim{.36f,.42f,.5f};
    const Vec3 fire{4,1.35f,.08f}, ice{.02f,2.1f,2.55f}, rose{4,.045f,.32f}, uv{1.96f,.32f,5};
    const Vec3 charge = g.offer && g.display.kunai ? fire*2 : g.open() ? uv : ice;
    const auto block = [&](Vec3 center, Vec3 size, Vec3 color, bool glow=false, float roll=0, float yawAngle=0, float tilt=0) {
        blocks.push_back({{center-size*.5f,center+size*.5f},color,glow?kGlows:0,1,roll,yawAngle,tilt});
    };
    constexpr float tau = 6.2831853f;
    const auto ring = [&](Vec3 p, float radius, Vec3 color, float a, int n) {
        for (int i=0;i<n;++i) {
            const float theta = a + tau*i/n;
            block(p+Vec3{std::cos(theta),std::sin(theta),0}*radius,{2.4f,4.7f*radius/n,1.2f},color,true,0,theta);
        }
    };
    const Vec3 p = g.box;
    const float opening=ease(g.lid);
    const float hinge = -1.73f*opening;
    const auto lid = [&](float x, float y, float z, Vec3 size, Vec3 color, bool glow=false) {
        const float c=std::cos(hinge), s=std::sin(hinge);
        block(p+Vec3{x,35+c*y-s*z,65+s*y+c*z},size,color,glow,hinge);
    };
    block(p+Vec3{0,0,9},{179,56,18},slate);
    block(p+Vec3{0,0,18},{183,58,2},steel);
    if (!botRenderer.drawCache(renderer,view,p+Vec3{0,0,19},hinge)) {
        block(p+Vec3{0,0,36},{174,61,36},steel);
        lid(0,-35,0,{180,70,10},rim);
    }
    if (opening > .03f)
        block(p+Vec3{0,0,49},{165,48,1},charge*(opening*.32f),true);
    if (opening > 0 && g.open()) {
        ring(p+Vec3{0,0,75},33,charge,.8f*t,16);
        const Vec3 perch = p+Vec3{0,0,69+opening*(67+4*std::sin(t*3))};
        for (int i=0;i<38;++i) {
            const float a = float(i)*2.4f+t*1.1f;
            const float h = std::fmod(t*(.61f+.04f*(i%9))+float(i)*.363f,1.f);
            const float r = 13+39*h+g.glow*26;
            block(p+Vec3{1.25f*r*std::cos(a),.6f*r*std::sin(a),65+h*119*opening},
                {1.1f,1.1f,2.6f+6*g.glow},charge*(1.3f-h),true,0,a,.3f);
        }
        if (g.glow > 0) ring(p+Vec3{0,0,72+56*g.glow},87-48*g.glow,charge*g.glow,t,24);
        if (!g.display.kunai) botRenderer.prize(renderer,view,g.display.gun,perch,.34f*std::sin(t*2),1.22f);
        else {
            const SpikeView::Frame f{view,light,{1.5f,1.6f,2.f},1,{0,-.7f,.7f},scene.reflection()};
            abilityView.showKnives(renderer,f,perch,t);
        }
    }
    {
        const auto& pad=g.relays[g.zone];
        const Vec3 at = pad.pos;
        const Vec3 c = pad.hit > 0 || !pad.hp ? rose : ice;
        ring(at+Vec3{0,0,2},107,c*.56f,0,20);
        block(at+Vec3{0,0,6},{86,86,12},slate,false,0,.785f);
        block(at+Vec3{0,0,16},{65,65,10},steel,false,0,.785f);
        for (int i=0;i<4;++i) {
            const float a = tau*i/4;
            const Vec3 radius{std::cos(a),std::sin(a),0};
            block(at+radius*36+Vec3{0,0,42},{14,14,72},steel,false,0,a);
            block(at+radius*44+Vec3{0,0,49},{2,5,45},c,true,0,a);
        }
        if (pad.hp > 0) {
            block(at+Vec3{0,0,81+6*std::sin(3*t)},{27,27,42},c,true,.72f,t,.54f);
            ring(at+Vec3{0,0,105},32,c,-t,9);
        }
    }
    for (const auto& d : g.drops) {
        const Vec3 at = d.pos+Vec3{0,0,38+5*std::sin(t*3)};
        ring(d.pos+Vec3{0,0,2},33,d.med ? ice : fire,t,9);
        if (d.med) {
            block(at,{28,7,8},ice,true,0,t);
            block(at,{8,7,28},ice,true,0,t);
        } else botRenderer.prize(renderer,view,d.item.gun,at,t,1);
    }
    if(g.parcel) {
        const auto v=*g.parcel;
        ring(v+Vec3{0,0,4},68,ice,t,14);
        block(v+Vec3{0,0,47},{54,43,38},steel,false,0,t);
        block(v+Vec3{0,0,47},{55,8,39},ice,true,0,t);
        block(v+Vec3{0,0,47},{9,44,39},ice,true,0,t);
        for(int i=0;i<3;i++) block(v+Vec3{0,0,92+18.f*i+6*std::sin(t*4)},{20.f-i*4,20.f-i*4,3},ice,true,0,.785f);
    }
    for(Vec3 v:g.samples) {
        const Vec3 at=v+Vec3{0,0,52+8*std::sin(t*4)};
        block(at,{20,20,29},uv,true,.785f,t,.71f);
        ring(v+Vec3{0,0,4},40,uv,-t,9);
    }
    for(const auto& f:g.fields) {
        using F=Nightfall::Field;
        const float k=f.left/f.duration;
        const bool acid=f.type==F::Acid;
        const Vec3 c=acid?rose:f.type==F::Pulse?fire:f.type==F::Heal?Vec3{.1f,3,.43f}:ice;
        const auto v=f.pos+Vec3{0,0,8};
        if(acid) {
            ring(v,f.size,c*1.6f,-t,26);
            ring(v+Vec3{0,0,3},f.size*k,c,t*2,16);
            for(int j=0;j<12;++j) {
                const float a=j*tau/12+t;
                block(v+Vec3{std::cos(a),std::sin(a),0}*f.size+Vec3{0,0,18},{3,6,40},c,true,0,a);
            }
        } else {
            ring(v+Vec3{0,0,32},f.type==F::Ward?f.size:f.size*(1-k*k),c*k,t*2,34);
            ring(v+Vec3{0,0,55},f.size*(1-k),c*k,t,21);
        }
    }
    for(size_t i=0;i<bots.list.size() && i<g.horde.size();++i) {
        const auto& s=g.horde[i];
        if(!s.active || !bots.list[i].alive) continue;
        const auto v=bots.list[i].j.pos;
        if(s.frost>0) {
            for(int j=0;j<5;++j) {
                const float a=tau*j/5;
                block(v+Vec3{35*std::cos(a),35*std::sin(a),39},{8,10,60.f+9*j},ice,true,.28f,a,.12f);
            }
        } else if(s.kind==Nightfall::Kind::Medic || s.link>0)
            ring(v+Vec3{0,0,106},46,{0,2,.52f},t*2,9);
        else if(s.kind==Nightfall::Kind::Spitter) ring(v+Vec3{0,0,112},44,uv,-t*2,10);
        else if(s.kind==Nightfall::Kind::Titan) ring(v+Vec3{0,0,12},70,fire,t*2,12);
    }
    renderer.drawProps(blocks,view,light);
}

void App::nightHud() {
    auto& a = gameHud.art;
    const auto& g = *night();
    const float mid = a.width()*.5f;
    const auto bind = [&](Action action) {
        const auto& keys = settings.keys.t[action];
        return "["+keyName(keys[0] ? keys[0] : keys[1])+"]";
    };
    const auto title = [&](float x, float y, float size, const std::string& msg, HudColor c={}) {
        a.centered(HudArt::Bold,size,{x,y},msg,c,black);
    };
    const auto bar = [&](float x,float y,float w,float k,HudColor c) {
        a.rect({x,y},{w,5},{.22f,.28f,.33f});
        a.rect({x,y},{w*std::clamp(k,0.f,1.f),5},c);
    };
    const float w=a.width(), u=a.unit();
    auto* dl=a.list();
    const auto pt=[&](float x,float y){return ImVec2{x*u,y*u};};
    const auto line=[&](float x,float y,float end,float bottom,HudColor color,float width=2.f){
        dl->AddLine(pt(x,y),pt(end,bottom),color.packed(),width*u);
    };
    const auto disc=[&](float x,float y,float r,HudColor color){
        dl->AddCircleFilled(pt(x,y),r*u,color.packed(),48);
    };
    const auto grad=[&](float x,float y,float width,float height,HudColor l,HudColor r){
        dl->AddRectFilledMultiColor(pt(x,y),pt(x+width,y+height),l.packed(),r.packed(),r.packed(),l.packed());
    };
    const HudColor ash{.04f,.035f,.04f,.87f}, clear{0,0,0,0}, scar{.94f,.035f,.045f};
    const auto& pad=g.relays[g.zone];
    const int metres=int(std::sqrt(dot(player.pos-pad.pos,player.pos-pad.pos))*.01f);
    if ((g.wave>1 && metres>7) || g.objective()==2) drawMinimap();
    // Rough tapered tally marks, grouped in fives. Switch to a large stencilled count in later rounds.
    const auto slash=[&](float x,float y,float dx,float dy,float thick) {
        for (int i=0;i<8;i++) {
            const float ox=std::sin(5.43f*i)*thick, oy=std::cos(i*8.15f)*5;
            const float cut=1-.04f*(i%4);
            const auto c=i==0 ? IM_COL32(46,4,0,215) : i%2 ? IM_COL32(182,9,10,220) : IM_COL32(244,16,15,168);
            const float s=i==0 ? thick*1.6f : thick*.45f;
            dl->AddTriangleFilled(pt(x+ox-s,y+oy),pt(x+ox+s,y+oy-2),pt(x+dx*cut+ox*.5f,y+dy*cut+oy+6),c);
            if(i%2) line(x+ox,y+oy,x+dx*cut+ox*.45f,y+dy*cut,scar.faded(.7f),1.2f);
        }
    };
    if (g.wave<=10) {
        for (int i=0;i<g.wave;++i) {
            const float x=w-61-114*(i/5);
            if(i%5==4) slash(x-80,55,91,66,7);
            else slash(x-21*(i%5),52+std::sin(i*7.f)*6,8+std::cos(i*4.f)*5,84,7.3f);
        }
    } else a.centered(HudArt::Title,66,{w-99,91},two(g.wave),scar,black);
    title(w-115,164,12,g.rest>0 ? "PREP   "+two(seconds(g.rest))+"s" : std::to_string(g.remaining())+"   INFECTED");
    const auto padColor=pad.hit>0 || pad.hp<35 ? red : mint;
    const bool transit=g.wave>1 && metres>7;
    const std::string destination=std::string(g.rest>0 && metres>7 ? "REACH   " : "DEFEND   ")+g.zoneName()+"     /     "+std::to_string(metres)+" m";
    title(mid,53,14,destination,padColor);
    bar(mid-124,75,248,pad.hp/g.capacity(),padColor);
    if (transit && g.trail.size()>1) {
        Vec3 next=pad.pos;
        for(auto point:g.trail) if(dot(point-player.pos,point-player.pos)>160*160) { next=point; break; }
        const float ang=std::atan2(next.y-player.pos.y,next.x-player.pos.x)-yaw;
        const float x=mid+105*std::sin(ang), y=151-48*std::cos(ang);
        const auto tip=[&](float v,float r){return pt(x+r*std::sin(v),y-r*std::cos(v));};
        dl->AddTriangleFilled(tip(ang,16),tip(ang+2.35f,13),tip(ang-2.35f,13),gold.packed());
    }
    // Portrait, segmented shield, health, wallet and progression.
    const auto [hp,armor]=lifeAndArmor();
    grad(38,928,431,114,ash,clear);
    a.rect({50,938},{88,95},{.32f,.11f,.075f,.9f});
    a.cover(a.find("face:"+agentInUse),{50,938},{88,95});
    dl->AddRect(pt(49,937),pt(139,1034),gold.faded(.63f).packed(),0,0,u*1.6f);
    disc(141,949,16,black);
    disc(141,949,13,{.18f,.56f,.2f});
    title(141,949,10,std::to_string(g.career.level()));
    for (int i=0;i<3;++i) {
        const float x=159+52.f*i;
        a.rect({x,968},{49,6},ash);
        a.rect({x,968},{49*std::clamp(armor*.06f-i,0.f,1.f),6},{.21f,.62f,1});
    }
    a.rect({159,980},{217,6},ash);
    a.rect({159,980},{217*std::clamp(hp*.01f,0.f,1.f),6},hp>35?HudColor{}:scar);
    a.centered(HudArt::Title,17,{347,964},std::to_string(seconds(hp))+" HP",{},black);
    a.diamond({168,1011},9,gold,true);
    a.text(HudArt::Bold,15,{186,997},std::to_string(g.credits),gold,black);
    a.text(HudArt::Medium,12,{272,1000},"+"+std::to_string(g.earned)+" XP",{},black);
    // Gun counter with a segmented radial magazine and the ability readiness lamp.
    const bool blades=abilityInHand() && abilities->ammo>=0, gun=weaponInHand();
    const int ammo=blades?abilities->ammo:gun?weapon.bullets:0;
    const int mag=blades?5:gun?std::max(1,weapon.num().magazine):1;
    const auto hue=g.legendary ? gold : HudColor{.34f,.89f,1};
    const float cx=w-109, cy=972;
    grad(w-426,923,331,102,clear,{.06f,.055f,.05f,.93f});
    for(int i=6;i>0;--i) disc(cx,cy,57+float(i)*4,hue.faded(.035f));
    disc(cx,cy,63,ash);
    for (int i=0;i<28;++i) {
        const float from=2.06f+float(i)*.19f;
        dl->PathArcTo(pt(cx,cy),56*u,from,from+.165f,4);
        const bool full=i*mag<ammo*28;
        dl->PathStroke(full?hue.packed():IM_COL32(115,115,119,204),0,(full?5:3)*u);
    }
    dl->AddCircle(pt(cx,cy),46*u,hue.faded(.55f).packed(),48,u*1.7f);
    disc(cx,cy,41,black);
    const auto* icon=a.find(blades ? "gun:Jett:X" : gun ? "gun:"+weapon.name() : "gun:Knife");
    if (icon && icon->w>0 && !blades) {
        const float size=std::min(69.f/icon->w,50.f/icon->h);
        a.image(icon,{cx-size*icon->w/2,cy-size*icon->h/2},{size*icon->w,size*icon->h},hue);
    } else {
        for(int i=-1;i<=1;++i) {
            const float x=cx+float(i)*16;
            dl->AddTriangleFilled(pt(cx+float(i)*9-4,cy+10),pt(cx+float(i)*9+4,cy+10),pt(x,cy-24+std::abs(i)*7.f),hue.packed());
            line(cx+float(i)*9,cy+11,cx+float(i)*7,cy+21,hue,3);
        }
    }
    const std::string name=blades?"Jett Kunai":gun?weapon.name():"Melee";
    a.centered(HudArt::Title,42,{cx-177,cy-10},blades||gun?std::to_string(ammo):"--",ammo?HudColor{}:red,black);
    a.centered(HudArt::Title,21,{cx-102,cy-3},blades?"/ 5":gun?"/ "+std::to_string(weapon.reserve):"",hue,black);
    a.centered(HudArt::Medium,13,{cx-139,cy+31},gun && weapon.reloading()?"RELOADING":name,{},black);
    title(mid,1045,11,bind(ActScoreboard)+"   BATTLE PASS     /     "+std::to_string(g.kills)+"  KILLS",fog);
    if (g.saveError) title(mid,235,14,"SAVE UNAVAILABLE   /   PROGRESS IS TEMPORARY",red);
    for(int i=0;i<g.career.tier();++i)
        medal(a,i,{mid+(i-(g.career.tier()-1)*.5f)*52,993},20);
    if(!g.finished) nightOverlay(a);
    if (g.finished) {
        a.rect({mid-342,365},{684,304},black);
        a.rect({mid-342,365},{684,4},g.won?mint:red);
        title(mid,409,14,"NIGHTFALL     /     WAVE  "+two(g.wave),gold);
        a.centered(HudArt::Title,48,{mid,475},g.news().text,{},black);
        title(mid,540,15,std::to_string(g.kills)+" KILLS     /     +"+std::to_string(g.earned)+" XP     /     BEST CLEAR  "+two(g.career.best),mint);
        if(g.op>=0) title(mid,579,13,g.won ? (g.firstWin?"MEDAILLE    /    +"+std::to_string(g.bounty(g.grade))+" XP INCLUS":"OPERATION TERMINEE") : g.goalText(),gold);
        title(mid,621,13,bind(ActRestart)+"  PLAY AGAIN        "+bind(ActScoreboard)+"  PASS        [Esc]  MENU");
        return;
    }
    if (g.noticeTime>0 && !g.offer) title(mid,transit?243.f:148.f,15,g.notice,gold);
    if (g.legendary && abilities) {
        const std::string ready = abilities->ultimate.active || abilities->ultimate.now >= abilities->ultimate.most ?
            "READY" : std::to_string(seconds((g.career.tier()>=9?4.f:8.f)-knifeCharge))+"s";
        title(mid,928,14,bind(ActUltimate)+"    JETT KUNAI    /    "+ready,gold);
    }
    const auto [what,dropIndex]=g.nearby();
    const auto panel = [&](std::string headline,std::string hint,HudColor accent) {
        a.rect({mid-224,609},{448,78},ink);
        a.rect({mid-224,609},{3,78},accent);
        title(mid,633,14,headline,accent);
        title(mid,664,12,hint);
    };
    const std::string useKey = bind(ActUse);
    if (what==Nightfall::Action::Repair) {
        panel(std::string("RELAY    /    ")+g.zoneName(),"HOLD  "+useKey+"   REPAIR   /   +35",mint);
        bar(mid-220,682,444,g.repair,mint);
    } else if (what==Nightfall::Action::Loot) panel(g.drops[dropIndex].item.name(),useKey+"    RECOVER WEAPON",gold);
    else if (what==Nightfall::Action::Take) panel(g.offer->kunai ? "LEGENDARY    /    JETT KUNAI" : g.offer->name(),useKey+"    TAKE REWARD",g.offer->kunai ? gold : mint);
    else if (what==Nightfall::Action::Open) {
        if (g.rolling()) {
            panel("MYSTERY BOX     /     SCANNING",g.display.name(),mint);
            bar(mid-220,682,444,1-g.roll/Nightfall::rollTime,mint);
        } else if (g.rest>0 || g.credits>=g.cost()) panel("MYSTERY BOX     /     "+std::to_string(g.cost())+" CR",useKey+"    OPEN     /     "+(g.legendary ? "WEAPON DRAW" : "KUNAI IN  "+std::to_string(std::max(1,g.guarantee()-g.draws))+"  DRAWS MAX"),gold);
    } else if (g.rest>0) title(mid,840,13,"HOLD  "+useKey+"  NEAR A RELAY TO REPAIR     /     TAP TO COLLECT WEAPONS",mint);
    float vp[16];
    const auto& eye=viewCamera();
    cameraMatrix(eye,renderer.aspect(),vp);
    const auto project = [&](Vec3 p, ImVec2& at) {
        const auto row = [&](int i){return vp[i]*p.x+vp[i+1]*p.y+vp[i+2]*p.z+vp[i+3];};
        const float w=row(12);
        if (w<70 || std::abs(row(0))>w || std::abs(row(4))>w || !level.world().sees(eye.eye,p)) return false;
        at={mid*(1+row(0)/w),540*(1-row(4)/w)};
        return at.y>124 && at.y<955;
    };
    ImVec2 pos;
    if (metres>2 && what!=Nightfall::Action::Open && what!=Nightfall::Action::Take
        && project(g.box+Vec3{0,0,120},pos)) {
        a.diamond(pos,18,ink,true);
        title(pos.x,pos.y,14,"?",gold);
    }
    if(g.parcel && project(*g.parcel+Vec3{0,0,150},pos)) title(pos.x,pos.y,12,"+350 CR",mint);
    for(Vec3 v:g.samples) if(project(v+Vec3{0,0,100},pos)) title(pos.x,pos.y,11,"CRISTAL",{.85f,.66f,1});
    if (project(pad.pos+Vec3{0,0,151},pos)) {
            a.diamond(pos,17,ink,true);
            title(pos.x,pos.y,11,"+",padColor);
        }
    for (size_t i=0;i<bots.list.size() && i<g.horde.size();++i) {
        const Bot& b=bots.list[i];
        const auto& s=g.horde[i];
        if (!b.alive || s.maxHp<=0 || !project(b.j.pos+Vec3{0,0,219},pos)) continue;
        const bool titan=s.kind==Nightfall::Kind::Titan;
        const bool medic=s.kind==Nightfall::Kind::Medic, spit=s.kind==Nightfall::Kind::Spitter;
        if(!titan && !medic && !spit && b.life>=s.maxHp && s.frost<=0) continue;
        const float length=titan ? 140.f : 54.f;
        if(s.frost>0) title(pos.x,pos.y-18,11,"GEL",mint);
        else if(titan || medic || spit) title(pos.x,pos.y-18,12,titan?"TITAN":medic?"SOIGNEUR":"CRACHEUR",medic?mint:gold);
        bar(pos.x-.5f*length,pos.y,length,b.life/s.maxHp,titan ? gold : red);
    }
}

const Skin* App::nightSkin(int i) {
    for(const auto& item:skinsOf(rewards[i].weapon))
        if (item.color.ends_with(rewards[i].id)) return &item;
    return nullptr;
}

void App::wearReward(int i,bool restoring) {
    const auto* skin=nightSkin(i);
    if(!skin || i>=night()->career.tier() || !isCurrent(skinFile(dataFolder,*skin),"TRAt") || request.reading) return;
    const std::string gun=rewards[i].weapon;
    int mask=night()->career.worn;
    const bool clear=!restoring && (mask & (1<<i))!=0;
    for (int j=0;j<10;j++) if (gun==rewards[j].weapon) mask &= ~(1<<j);
    if(!clear) mask|=1<<i;
    if (!restoring) night()->outfit(mask);
    use(gun,clear?std::string{}:skin->color,false);
}

void App::nightBoard() { nightPass(gameHud.art,false); }

void App::nightPass(HudArt& a,bool interactive) {
    auto& g=*night();
    const auto& c=g.career;
    const float w=a.width(),u=a.unit(),margin=std::max(40.f,(w-1880.f)*.5f);
    const float left=margin+159, step=(w-margin-left)/10;
    auto* dl=a.list();
    const auto pt=[&](float x,float y){return ImVec2{x*u,y*u};};
    const auto grad=[&](float x,float y,float width,float height,HudColor top,HudColor bottom) {
        dl->AddRectFilledMultiColor(pt(x,y),pt(x+width,y+height),top.packed(),top.packed(),bottom.packed(),bottom.packed());
    };
    const auto fit=[&](const HudImage* image,ImVec2 xy,float width,float height,float angle=0.f){
        if(!image || !image->w || !image->h) return;
        const float k=std::min(width/image->w,height/image->h);
        a.tilted(image,{xy.x+5,xy.y+10},{image->w*k,image->h*k},angle,{0,0,0,.62f});
        a.tilted(image,xy,{image->w*k,image->h*k},angle,{});
    };
    if (g.preview<0) g.preview=std::min(c.tier(),9);
    const int index=g.preview%10;
    const bool perk=g.preview>=10, ready=index<c.tier(), worn=(c.worn&(1<<index))!=0;
    const Skin* skin=nightSkin(index);
    const auto& prize=rewards[index];
    const auto* backdrop=skin ? pictures.wallpaper(skin->color) : nullptr;
    a.rect({0,interactive?170.f:0.f},{w,interactive?810.f:1080.f},{.01f,.018f,.04f,1});
    const float top=interactive?170.f:0.f;
    a.cover(backdrop?backdrop:a.find("mode:Ascent"),{0,top},{w,680-top},{.71f,.64f,.74f,.85f},1.04f);
    grad(0,top,w,660-top,ink.faded(.7f),ink.faded(.07f));
    grad(0,315,w,374,{0,0,0,0},black);
    dl->AddRectFilledMultiColor(pt(0,top),pt(w*.53f,640),black.packed(),0,0,black.packed());
    const HudColor color=perk?mint:gold;
    const float x=margin+28;
    if(!interactive) a.text(HudArt::Bold,14,{x,133},"NIGHTFALL     /     SEASON  01",gold,black);
    a.text(HudArt::Title,46,{x-2,168},"BATTLE PASS",{},black);
    a.text(HudArt::Medium,13,{x,261},"LEVEL "+two(c.level())+"      "+std::to_string(c.xp%400)+"  /  400 XP",fog,black);
    a.rect({x,296},{310,5},{.22f,.26f,.3f});
    a.rect({x,296},{310*(c.xp%400)/400.f,5},mint);
    a.text(HudArt::Bold,13,{x,375},(perk?"SURVIVAL PERK     /     ":"WEAPON SKIN     /     ")+two(index+1),color,black);
    const std::string desc=NightCareer::perks[index];
    const std::string label=perk?desc.substr(0,desc.find("   ")):prize.title;
    const float sz=std::min(32.f,w*.32f/std::max(1.f,a.measure(HudArt::Title,32,label).x)*32.f);
    a.text(HudArt::Title,sz,{x,404},label,{},black);
    a.text(HudArt::Medium,13,{x,475},perk?desc.substr(desc.find("/   ")+4):prize.weapon,{},black);
    const std::string state=ready ? (perk?"ACTIVE":worn?"ÉQUIPÉ":"DÉBLOQUÉ") : "VERROUILLÉ     /     "+std::to_string((index+1)*400-c.xp)+" XP RESTANTS";
    a.text(HudArt::Bold,13,{x,532},state,ready?mint:gold,black);
    const float stage=w*.6f;
    if (perk) medal(a,index,{stage,349},interactive?121.f:144.f);
    else {
        const auto* image=skin ? pictures.of(prize.weapon,skin->color) : nullptr;
        fit(image?image:a.find("gun:"+std::string(prize.weapon)),{stage,355+5*std::sin(float(time)*1.6f)},w*.42f,interactive?282.f:360.f,-.14f);
    }
    const float edge=w-margin-156;
    a.centered(HudArt::Medium,13,{edge,196},"SEASON PROGRESS",fog,black);
    a.centered(HudArt::Title,31,{edge,239},two(c.tier())+"   /   10",gold,black);
    a.centered(HudArt::Medium,12,{edge,284},std::to_string(c.xp)+"   TOTAL XP",{},black);
    if(!perk) {
        a.text(HudArt::Medium,12,{x,566},std::string("Apparence uniquement   /   ")+prize.weapon,fog,black);
        a.text(HudArt::Medium,12,{x,588},std::string(prize.weapon)=="Knife"?"Visible en sortant ton couteau.":"Visible quand tu récupères cette arme.",fog,black);
    }
    if (interactive && ready && !perk) {
        const bool present=skin && isCurrent(skinFile(dataFolder,*skin),"TRAt");
        if (kit.button(!present?"FICHIER ABSENT":worn?"RETIRER":"ÉQUIPER",{stage-164,539},{328,48},MenuKit::Look::Green,present))
            wearReward(index);
    }
    for (int row=0; row<2; ++row) {
        const float y=642+row*155.f;
        const HudColor hue=row?mint:gold;
        a.rect({margin,y},{150,149},hue.faded(.1f));
        a.centered(HudArt::Title,19,{margin+75,y+60},row?"SURVIE":"ARSENAL",hue);
        a.centered(HudArt::Bold,10,{margin+75,y+94},row?"BONUS AUTO":"APPARENCES",fog);
        for (int i=0;i<10;++i) {
            const bool available=i<c.tier(), selected=i+row*10==g.preview;
            const float bx=left+step*i, bw=step-6, center=bx+bw*.5f;
            bool over=false;
            if (interactive && kit.zone(("reward"+std::to_string(row*10+i)).c_str(),{bx,y},{bw,149},&over,HudArt::GunHover,HudArt::GunSelect))
                g.preview=i+row*10;
            const auto back=row?badgeColors[i]:hue;
            grad(bx,y,bw,149,back.faded(selected || over?.36f:.13f),{.05f,.06f,.085f,.86f});
            if (!row) {
                const auto* item=nightSkin(i);
                const auto* pic=item?pictures.of(rewards[i].weapon,item->color):nullptr;
                fit(pic?pic:a.find("gun:"+std::string(rewards[i].weapon)),{center,y+75},bw*.9f,97,-.32f);
            } else medal(a,i,{center,y+68},41);
            if (!available) {
                const float cx=bx+16;
                dl->AddCircle(pt(cx,y+14),5*u,fog.packed(),16,2*u);
                a.rect({cx-7,y+14},{14,10},fog);
            } else {
                dl->AddLine(pt(bx+9,y+16),pt(bx+15,y+22),mint.packed(),3*u);
                dl->AddLine(pt(bx+15,y+22),pt(bx+28,y+9),mint.packed(),3*u);
            }
            if (!row) {
                a.centered(HudArt::Bold,11,{center,y-20},two(i+1),i==index?hue:fog);
                a.centered(HudArt::Bold,10,{center,y+132},std::string(c.worn&(1<<i)?"+ ":"")+rewards[i].weapon,c.worn&(1<<i)?mint:fog);
            } else a.centered(HudArt::Medium,10,{center,y+130},std::to_string((i+1)*400)+" XP",fog);
            a.rect({bx,y+145},{bw,4},hue.faded(available?1.f:.25f));
            dl->AddRect(pt(bx,y),pt(bx+bw,y+149),hue.faded(selected||over?1.f:.34f).packed(),0,0,u*(selected?3.f:1.f));
        }
    }
    if (!interactive)
        a.centered(HudArt::Medium,14,{w*.5f,997},"ARROW KEYS    /    APERÇU                 ESC   >   MATCH   >   BATTLE PASS    /    ÉQUIPER",fog);

}
