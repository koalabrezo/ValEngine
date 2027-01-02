#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace {
    using N=Nightfall;
    using H=HudArt;
    const HudColor snow{.94f,.97f,1}, fog{.67f,.77f,.8f}, ink{.014f,.035f,.055f,.93f};
    const HudColor jade{.37f,1,.77f}, honey{1,.79f,.38f}, cyan{.43f,.81f,1}, ruby{1,.32f,.36f}, violet{.79f,.61f,1};
    const HudColor ore[]{ {.91f,.6f,.37f}, {.77f,.87f,.95f}, honey, violet };
    const HudColor bands[]{jade,cyan,honey,violet,ruby,{1,.56f,.31f},{.78f,.98f,.38f},{.61f,.72f,1}};
    std::string num(int n) { return std::to_string(n); }
    std::string pad(int n) { return (n<10?"0":"")+num(n); }
    std::string keyLabel(const Keys& keys,Action action) {
        const auto& it=keys.t[action];
        return keyName(it[0]?it[0]:it[1]);
    }
    void textFit(H& art, H::Face font,float size, float x,float y,float maxWidth,const std::string& msg,HudColor color) {
        const float k=std::min(1.f,maxWidth/std::max(1.f,art.measure(font,size,msg).x));
        art.text(font,size*k,{x,y},msg,color);
    }
    void rule(H& art, float x,float y,float width, float height, HudColor from, HudColor to) {
        const float u=art.unit();
        art.list()->AddRectFilledMultiColor({x*u,y*u},{(x+width)*u,(y+height)*u},
            from.packed(),to.packed(),to.packed(),from.packed());
    }
    void sigil(H& a,float x,float y,float radius,int kind,HudColor color) {
        auto* dl=a.list();
        const float u=a.unit();
        const int n=3+kind%6;
        const float turn=kind%2?.3f:0;
        const auto polar=[&](float t,float r){return ImVec2{(x+radius*r*std::sin(t))*u,(y-radius*r*std::cos(t))*u};};
        for(int i=0;i<n;++i) {
            const float t=turn+6.283185f*i/n;
            const auto peak=polar(t,1), left=polar(t-2.7f/n,.59f), right=polar(t+2.7f/n,.59f);
            dl->AddTriangleFilled(peak,left,right,color.faded(.23f).packed());
            dl->AddLine(left,peak,color.packed(),2*u);
            dl->AddLine(peak,right,color.packed(),2*u);
        }
        dl->AddCircle({x*u,y*u},radius*.39f*u,color.packed(),n,1.6f*u);
        a.diamond({x,y},radius*.18f,color,true);
    }
}

void App::nightConsole(HudArt& a) {
    auto& g=*night();
    const auto& c=g.career;
    const float w=a.width(), left=std::max(40.f,(w-1740.f)/2), width=w-2*left;
    const float right=w-left;
    a.rect({0,98},{w,875},ink);
    a.cover(a.find("mode:Ascent"),{0,169},{w,800},{.36f,.51f,.69f,.5f},1.08f);
    rule(a,0,169,w,805,ink.faded(.97f),ink.faded(.58f));
    const std::string tabs[]{"OPÉRATIONS","ATELIER","MAÎTRISES   /   "+num(c.freePoints()),"PASS DE COMBAT"};
    const float tab=width/5;
    for(int i=0;i<4;i++) {
        const float x=left+tab*i;
        bool over=false;
        if(kit.zone(("console"+num(i)).c_str(),{x,105},{tab-6,54},&over)) consoleTab=i;
        const bool on=consoleTab==i;
        a.rect({x,105},{tab-6,54},jade.faded(on?.16f:over?.1f:.026f));
        if(on) a.rect({x,156},{tab-6,3},jade);
        a.centered(H::Bold,14,{x+tab/2-3,131},tabs[i],on?jade:snow);
    }
    if(kit.button("RETOUR AU MENU",{left+tab*4,105},{tab,54})) showPass=false;
    if(consoleTab==3) return nightPass(a,true);
    const auto top=[&](const std::string& label,const std::string& info,const std::string& score,HudColor color) {
        a.text(H::Bold,12,{left,196},"NIGHTFALL      /      ASCENT      +      02",color);
        a.text(H::Title,38,{left-1,219},label,snow);
        textFit(a,H::Medium,14,left,285,width*.79f,info,fog);
        a.centered(H::Title,28,{right-130,242},score,color);
    };
    if(consoleTab==0) {
        top("OPÉRATIONS","Choisis une case et une difficulté. Termine les vagues et remplis l'objectif pour obtenir la médaille.",num(c.stars())+" / 160",honey);
        const float board=width*.53f, tag=board*.22f, step=(board-tag)/5;
        int id=pickedOp;
        for(int j=0;j<5;j++) a.centered(H::Bold,12,{left+tag+step*(j+.5f),345},N::orders[j].name,fog);
        for(int i=0;i<8;i++) {
            const float y=369.f+i*70;
            const auto tint=bands[i];
            a.rect({left,y},{tag-6,63},tint.faded(.12f));
            sigil(a,left+24,y+31,16,i,tint);
            textFit(a,H::Bold,12,left+49,y+20,tag-58,N::strains[i].name,tint);
            for(int j=0;j<5;++j) {
                const int k=i*5+j;
                const float x=left+tag+step*j;
                bool over=false;
                if(kit.zone(("mission"+num(k)).c_str(),{x,y},{step-6,63},&over)) pickedOp=id=k;
                const bool on=pickedOp==k;
                a.rect({x,y},{step-6,63},tint.faded(on?.38f:over?.24f:.075f));
                if(on) {
                    kit.border({x,y},{step-6,63},tint);
                    a.rect({x,y},{4,63},tint);
                }
                const float mid=x+step*.5f-3;
                a.centered(H::Title,17,{mid,y+21},pad(k+1),on?tint:snow);
                for(int d=0;d<4;++d) {
                    const bool have=c.medals[k]&(1<<d);
                    a.diamond({mid+(d-1.5f)*14,y+46},4.6f,have?ore[d]:fog.faded(.4f),have);
                }
            }
        }
        const float x=left+board+28, size=right-x;
        const auto& row=N::strains[id/5];
        const auto& order=N::orders[id%5];
        const auto tint=bands[id/5];
        a.rect({x,332},{size,590},ink.faded(.86f));
        rule(a,x,332,size,118,tint.faded(.2f),tint.faded(.04f));
        a.rect({x,332},{size,3},tint);
        sigil(a,right-68,391,44,id/5,tint);
        const float tx=x+26, wide=size-52;
        a.text(H::Bold,12,{tx,350},"OPÉRATION   "+pad(id+1),tint);
        textFit(a,H::Title,29,tx,375,wide-86,std::string(row.name)+"   /   "+order.name,snow);
        textFit(a,H::Medium,15,tx,466,wide,row.rule,snow);
        for(int d=0;d<4;++d) {
            const float dw=wide/4, bx=tx+dw*d;
            if(kit.button(N::difficulties[d],{bx,517},{dw-5,46},pickedGrade==d?MenuKit::Look::Main:MenuKit::Look::Plain)) pickedGrade=d;
        }
        const int tier=pickedGrade;
        a.text(H::Bold,14,{tx,588},num(N::length(tier))+" VAGUES     +     OBJECTIF   /   "+num(N::quota(id,tier)),ore[tier]);
        textFit(a,H::Medium,15,tx,625,wide,order.rule,snow);
        textFit(a,H::Medium,13,tx,659,wide,"Si le quota manque, continue jusqu'à la prochaine vague réussie.",fog);
        const bool done=c.medals[id]&(1<<tier);
        a.text(H::Bold,13,{tx,706},done?"MÉDAILLE OBTENUE     /     REJOUABLE":"PREMIÈRE VICTOIRE     /     +"+num(N::bounty(tier))+" XP",done?jade:honey);
        textFit(a,H::Medium,12,tx,768,wide,"Lancer une partie remplace la tentative en cours. L'XP reste acquise.",fog);
        const bool launch=kit.button("LANCER L'OPÉRATION",{tx,813},{wide*.61f-8,63},MenuKit::Look::Green);
        const bool endless=kit.button("SURVIE INFINIE",{tx+wide*.61f,813},{wide*.39f,63});
        if(launch || endless) {
            g.op=launch?id:-1;
            g.grade=launch?tier:0;
            showPass=false;
            if(test.on) test.menu=false;
            restartMatch();
        }
        return;
    }
    if(consoleTab==1) {
        top("ATELIER DE SURVIE","Achats valables pour la partie en cours. Trois améliorations par machine. La partie est en pause.",num(g.credits)+" CR",honey);
        const float span=width/3;
        for(int i=0;i<6;++i) {
            const auto tint=bands[i];
            const float x=left+(i%3)*span,y=336.f+(i/3)*205;
            const float wide=span-15;
            const int rank=g.gear[i];
            a.rect({x,y},{wide,188},ink);
            rule(a,x,y,wide,188,tint.faded(.17f),tint.faded(.015f));
            a.rect({x,y},{3,188},tint);
            sigil(a,x+49,y+50,29,i,tint);
            textFit(a,H::Title,23,x+95,y+25,wide-128,N::machines[i].name,snow);
            textFit(a,H::Medium,14,x+23,y+85,wide-44,N::machines[i].rule,fog);
            for(int k=0;k<3;++k) a.rect({x+24+42.f*k,y+148},{37,7},k<rank?tint:snow.faded(.17f));
            const bool can=rank<3 && !g.finished && g.credits>=g.price(i);
            const auto priceLabel=rank==3?std::string("MAX"):num(g.price(i))+" CR";
            if(kit.button((priceLabel+"##machine"+num(i)).c_str(),{x+wide-195,y+126},{172,48},can?MenuKit::Look::Green:MenuKit::Look::Plain,can)) g.purchase(i);
        }
        const char* names[]{"AEGIS","GEL","IMPULSION"};
        const char* desc[]{"5 s de protection et réparation du relais.","Immobilise les infectés en vue.","Frappe tous les ennemis proches en vue."};
        for(int i=0;i<3;i++) {
            const float x=left+i*span;
            const auto label=keyLabel(settings.keys,Action(ActAbilityC+i));
            a.rect({x,772},{span-15,146},ink.faded(.8f));
            a.diamond({x+48,821},25,bands[i].faded(.33f),true);
            a.centered(H::Bold,14,{x+48,821},label,snow);
            a.text(H::Title,20,{x+90,796},names[i],bands[i]);
            textFit(a,H::Medium,14,x+22,868,span-55,desc[i],snow);
            a.text(H::Bold,11,{x+90,835},"RECHARGE   /   "+num(int(std::ceil(g.cooldown(i))))+" s",fog);
        }
        return;
    }

    const int points=c.points();
    const std::string next=points==100?"Toutes les maîtrises sont acquises.":"Prochain point dans "+num(NightCareer::threshold(points+1)-c.xp)+" XP.";
    top("MAÎTRISES",next+"  Les points sont permanents et tu peux les redistribuer gratuitement.",num(c.freePoints())+" PTS",jade);
    const float board=width*.55f, gap=board/2;
    for(int i=0;i<10;++i) {
        const float x=left+(i%2)*gap,y=337.f+93*(i/2);
        const auto color=bands[i%8];
        bool over=false;
        if(kit.zone(("branch"+num(i)).c_str(),{x,y},{gap-11,83},&over)) pickedSkill=i;
        a.rect({x,y},{gap-11,83},color.faded(pickedSkill==i?.29f:over?.18f:.09f));
        if(pickedSkill==i) kit.border({x,y},{gap-11,83},color);
        sigil(a,x+39,y+40,24,i,color);
        textFit(a,H::Bold,15,x+79,y+14,gap-172,N::branches[i].name,snow);
        a.centered(H::Bold,13,{x+gap-58,y+25},num(g.skill(i))+" / 10",color);
        const float s=(gap-112)/10;
        for(int k=0;k<10;++k) a.rect({x+79+k*s,y+56},{s-4,6},k<g.skill(i)?color:fog.faded(.22f));
    }
    const auto& skill=N::branches[pickedSkill];
    textFit(a,H::Medium,16,left,819,board-16,std::string(skill.name)+"    /    "+skill.rule,jade);
    if(kit.button("INVESTIR 1 POINT",{left,866},{gap-11,57},MenuKit::Look::Green,c.freePoints()>0 && g.skill(pickedSkill)<10)) g.spend(pickedSkill);
    if(kit.button("REDISTRIBUER LES POINTS",{left+gap,866},{gap-11,57},MenuKit::Look::Plain,c.freePoints()<points)) g.respec();
    const float x=left+board+20, wide=right-x;
    a.rect({x,337},{wide,586},ink.faded(.87f));
    textFit(a,H::Bold,14,x+23,356,wide-46,"RELIQUES    /    "+num(c.stars())+" MÉDAILLES    /    ACTIVES DÈS LA PARTIE SUIVANTE",honey);
    for(int i=0;i<8;i++) {
        const float y=404+64.f*i;
        const auto tint=g.relic(i)?honey:fog;
        a.diamond({x+46,y+22},21,tint.faded(.24f),true);
        a.centered(H::Bold,11,{x+46,y+22},num(N::medalCost[i]),tint);
        a.text(H::Bold,13,{x+86,y-2},N::relics[i].name,tint);
        textFit(a,H::Medium,12,x+86,y+23,wide-116,N::relics[i].rule,snow);
    }
}

void App::nightOverlay(HudArt& a) {
    const auto& g=*night();
    const float w=a.width(), mid=w*.5f;
    const auto key=[&](Action action){return "["+keyLabel(settings.keys,action)+"]";};
    const std::string names[]{"AEGIS","GEL","IMPULSION"};
    const float dx=std::min(161.f,(w-785)/3);
    for(int i=0;i<3;i++) {
        const float x=mid+(i-1)*dx;
        const auto tint=bands[i];
        const float timer=g.timers[i];
        const std::string msg=key(Action(ActAbilityC+i))+"  "+names[i]+(timer>0?"  "+num(int(std::ceil(timer)))+"s":"");
        a.rect({x-dx/2+3,861},{dx-6,37},ink.faded(.76f));
        a.rect({x-dx/2+3,898},{(dx-6)*std::clamp(1-timer/g.cooldown(i),0.f,1.f),3},tint);
        a.centered(H::Bold,std::min(12.f,.085f*dx),{x,879},msg,timer>0?fog:tint);
    }
    const auto hint=key(ActShop)+"   ATELIER"+(g.career.freePoints()?"   /   "+num(g.career.freePoints())+" PTS":"");
    a.text(H::Bold,11,{49,898},hint,honey,ink);
    if(g.op>=0) {
        const auto color=bands[g.strain()];
        rule(a,w-407,210,370,95,ink.faded(.52f),ink);
        a.rect({w-40,210},{3,95},color);
        a.text(H::Bold,12,{w-389,225},std::string(N::strains[g.strain()].name)+"   /   "+N::difficulties[g.grade]+"     "+num(g.wave)+" / "+num(N::length(g.grade)),color,ink);
        textFit(a,H::Medium,13,w-389,259,336,std::string(N::orders[g.objective()].name)+"    "+num(g.progress())+" / "+num(N::quota(g.op,g.grade)),snow);
    }
    if(g.ward>0) a.centered(H::Bold,13,{mid,797},"BOUCLIER    /    "+num(int(std::ceil(g.ward)))+"s",jade,ink);
    float danger=10;
    for(const auto& f:g.fields) if(f.type==N::Field::Acid && dot(player.pos-f.pos,player.pos-f.pos)<f.size*f.size)
        danger=std::min(danger,f.left);
    if(danger<9) {
        a.centered(H::Title,23,{mid,413},"ACIDE    /    ESQUIVE",ruby,ink);
        a.rect({mid-87,438},{174,4},ink);
        a.rect({mid-87,438},{174*std::min(1.f,danger/1.5f),4},ruby);
    }
}
