#include "game/team/nightfall.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>

const std::array<Nightfall::Mission,8> Nightfall::strains{{
    {"MEUTE","Un infecté sur deux est un coureur. Les chasseurs te traquent jusque dans les ruelles."},
    {"DÉLUGE","Des frappes acides ciblent ta position. Quitte les cercles rouges."},
    {"SIÈGE","Les infectés visent le relais. Il subit 45 % de dégâts en plus."},
    {"RUCHE","Les soigneurs régénèrent les infectés proches toutes les 4 secondes."},
    {"JUMEAUX","Deux Titans par vague majeure. Le premier arrive dès la vague 3."},
    {"FAMINE","Aucun soin au sol. Reprise de vie entre les vagues divisée par trois."},
    {"CONTAGION","Des cracheurs et des mares acides à chaque mort. Garde tes distances."},
    {"ÉCLIPSE","Tempête, soigneurs et coureurs. Un Titan toutes les trois vagues."}
}};
const std::array<Nightfall::Mission,5> Nightfall::orders{{
    {"Rempart","Termine des vagues avec au moins 60 % du relais."},
    {"Balistique","Élimine des infectés à l'arme à feu."},
    {"Collecte","Traverse les cristaux violets laissés par les infectés."},
    {"Ancrage","Reste à moins de 6 m du relais pendant les combats (s)."},
    {"Précision","Élimine des infectés d'un tir ou d'un kunai en pleine tête."}
}};
const std::array<Nightfall::Mission,10> Nightfall::branches{{
    {"Permafrost","+0.15 s de gel par rang."},
    {"Condensateur","+12 dégâts par rang sur l'impulsion."},
    {"Maintenance","+3 PV par rang au relais lors du bouclier."},
    {"Intendance","+45 crédits de départ par rang."},
    {"Magnétisme","+15 cm par rang pour capter soins et cristaux."},
    {"Circuit court","-0.4 s par rang sur les trois pouvoirs."},
    {"Calibre","+2 % de dégâts par rang aux armes à feu."},
    {"Primes","+5 crédits par élimination et par rang."},
    {"Chasseur","+4 PV et +50 crédits par rang à chaque Titan abattu."},
    {"Convalescence","+2 PV par rang entre les vagues."}
}};
const std::array<Nightfall::Mission,6> Nightfall::machines{{
    {"Forge","+25 % de dégâts aux armes à feu"},
    {"Blindage","-7 % de dégâts subis"},
    {"Fortification","+20 PV à tous les relais et a leur maximum"},
    {"Cryogénie","+2 m de portée pour le gel"},
    {"Haute tension","+60 dégâts sur l'impulsion"},
    {"Recyclage","-0.2 s de recharge par élimination"}
}};
const std::array<Nightfall::Mission,8> Nightfall::relics{{
    {"Étincelle","Les caches de trajet rechargent tes trois pouvoirs."},
    {"Ralliement","Chaque nouvelle défense restaure 15 PV au relais."},
    {"Vampire","Une élimination en pleine tête te rend 3 PV."},
    {"Foudre","L'impulsion gagne 3 m de portée."},
    {"Rémanence","Un Titan abattu recharge tous tes pouvoirs."},
    {"Stase","L'impulsion gagne 30 % de dégâts sur les cibles gelées."},
    {"Refuge","Le bouclier te rend aussi 30 PV."},
    {"Phénix","Survis à un coup fatal par partie avec 75 PV."}
}};

int NightCareer::stars() const {
    int k=0;
    for (int mask:medals) k+=std::popcount(unsigned(mask));
    return k;
}
int NightCareer::points() const {
    int n=0;
    while (n<100 && xp>=threshold(n+1)) ++n;
    return n;
}
int NightCareer::freePoints() const {
    return points()-std::accumulate(skills.begin(),skills.end(),0);
}
bool Nightfall::spend(int branch) {
    if (branch<0 || branch>=10 || skill(branch)>=10 || career.freePoints()<=0) return false;
    ++career.skills[branch];
    dirty_=true;
    save(true);
    return true;
}
void Nightfall::respec() {
    career.skills={};
    dirty_=true;
    save(true);
}
int Nightfall::price(int i) const {
    static constexpr int base[]{1250,1100,900,650,850,1000};
    return base[i]*(gear[i]+1);
}
bool Nightfall::purchase(int i) {
    if(finished || i<0 || i>=6 || gear[i]>=3 || credits<price(i)) return false;
    credits-=price(i);
    ++gear[i];
    if(i==2) for(auto& pad:relays) pad.hp=std::min(capacity(),pad.hp+20);
    return true;
}
float Nightfall::gunScale() const {
    return 1.f+(career.tier()>=5?.1f:0)+.25f*gear[0]+.02f*skill(6);
}
float Nightfall::incoming(float amount) {
    amount*=(1.f-.07f*gear[1])*(ward>0?.4f:1.f);
    if(amount>=life_ && relic(7) && secondWind_>0) {
        secondWind_=0;
        life_=75;
        ward=4;
        say("PHENIX    /    +75 PV");
        return 0;
    }
    return amount;
}
void Nightfall::registerShot(bool head, bool fatal, bool gun) {
    if(!fatal || finished) return;
    if(gun) ++firearms;
    if(head) {
        ++precise;
        career.headshots=std::min(100000000,career.headshots+1);
        if(relic(2)) life_=std::min(150.f,life_+3);
        dirty_=true;
    }
}
int Nightfall::quota(int op,int grade) {
    const int n=length(grade);
    switch(op%5) {
    case 0: return n/2+1;
    case 1: return (n+6)*n/2;
    case 2: return n+grade*3;
    case 3: return n*8;
    default: return n*2+grade*4;
    }
}
int Nightfall::progress() const {
    switch(objective()) {
    case 0: return intact;
    case 1: return firearms;
    case 2: return samplesTaken;
    case 3: return int(guardTime);
    case 4: return precise;
    default: return 0;
    }
}
std::string Nightfall::goalText() const {
    if(op<0) return "SURVIE";
    return std::string(strains[strain()].name)+"   /   "+orders[objective()].name+"   "+
        std::to_string(progress())+" / "+std::to_string(quota(op,grade))+"     +     "+std::to_string(length(grade))+" vagues";
}
void Nightfall::resetOperation() {
    if(op<0 || op>=40 || grade<0 || grade>=4) op=-1, grade=0;
    won=firstWin=false;
    ward=storm_=guardTime=0;
    intact=firearms=samplesTaken=precise=0;
    secondWind_=1;
    seals_=career.stars();
    fields.clear();
    samples.clear();
    parcel.reset();
    gear={};
    timers={};
}
void Nightfall::waveStarts() {
    storm_=4;
    if(relic(1)) relays[zone].hp=std::min(capacity(),relays[zone].hp+15);
}
bool Nightfall::advanceOperation() {
    career.clears=std::min(100000000,career.clears+1);
    if(relays[zone].hp>=capacity()*.6f) ++intact;
    fields.clear();
    samples.clear();
    parcel.reset();
    if(op<0 || wave<length(grade) || progress()<quota(op,grade)) return false;
    won=true;
    firstWin=(career.medals[op] & (1<<grade))==0;
    if(firstWin) {
        career.medals[op]|=1<<grade;
        grant(bounty(grade));
    }
    finish(false);
    return true;
}
void Nightfall::nextZone() {
    // All eight circuits start at the box. Rotate the last four districts without repeats.
    static constexpr int circuits[][5]={{0,1,2,3,4},{0,3,2,1,4},{0,4,3,2,1},{0,1,4,3,2},
        {0,3,4,1,2},{0,2,1,4,3},{0,2,3,4,1},{0,4,1,2,3}};
    if(relays.size()!=5) zone=(zone+1)%int(relays.size());
    else zone=circuits[op<0 ? ((wave-1)/5)%8 : (strain()+objective()+grade)%8][(wave-1)%5];
    guide();
    if(trail.size()>=3) parcel=trail[trail.size()/2];
    else if(trail.size()==2) {
        const int node=ways_->nearest((trail[0]+trail[1])*.5f);
        if(node>=0) parcel=ways_->at(node);
    }
}

namespace {
    constexpr Vec3 eye{0,0,65};
    float range(Vec3 a,Vec3 b) { return std::sqrt(dot(a-b,a-b)); }
}
float Nightfall::cooldown(int which) const {
    static constexpr float base[]{27,19,23};
    return base[which]-.4f*skill(5);
}
bool Nightfall::power(int which) {
    if(which<0 || which>2 || finished || life_<=0 || timers[which]>0) return false;
    timers[which]=cooldown(which);
    const Vec3 at=human_.pos;
    if(which==0) {
        ward=5;
        auto& pad=relays[zone];
        pad.hp=std::min(capacity(),pad.hp+15+3*skill(2));
        if(relic(6)) life_=std::min(150.f,life_+30);
        fields.push_back({Field::Ward,pad.pos,165,5,5});
        say("AEGIS    /    BOUCLIER + RELAIS");
        return true;
    }
    const bool freeze=which==1;
    const float radius=freeze?860.f+200*gear[3]:680.f+(relic(3)?300:0);
    fields.push_back({freeze?Field::Frost:Field::Pulse,at,radius,.68f,.68f});
    int count=0;
    for(size_t i=0;i<bots_.list.size() && i<horde.size();++i) {
        auto& b=bots_.list[i];
        auto& s=horde[i];
        if(!b.alive || !s.active || range(b.j.pos,at)>radius || !world_.sees(at+eye,b.j.pos+eye)) continue;
        ++count;
        if(freeze) s.frost=(2.8f+.15f*skill(0))*(s.kind==Kind::Titan?.5f:1.f);
        else bots_.impact(b,(125.f+12*skill(1)+60*gear[4])*(s.frost>0 && relic(5)?1.3f:1.f),b.j.pos-at);
    }
    say(std::string(freeze?"GEL    /    ":"IMPULSION    /    ")+std::to_string(count)+(count==1?" CIBLE":" CIBLES"));
    return true;
}
void Nightfall::hazard(Vec3 point,float radius,float delay) {
    if(fields.size()<40) fields.push_back({Field::Acid,point,radius,delay,delay});
}
void Nightfall::fieldTick(float dt) {
    ward=std::max(0.f,ward-dt);
    for(auto& timer:timers) timer=std::max(0.f,timer-dt);
    const auto at=human_.pos;
    if(parcel && reach(at,*parcel,195)) {
        parcel.reset();
        ++career.caches;
        credits+=350;
        grant(60);
        if(relic(0)) timers={};
        say(relic(0)?"RAVITAILLEMENT    /    +350 CR   +   POUVOIRS":"RAVITAILLEMENT    /    +350 CR   +60 XP");
    }
    std::erase_if(samples,[&](Vec3 p) {
        if(!reach(at,p,170+15.f*skill(4))) return false;
        ++samplesTaken;
        grant(40);
        say("CRISTAL    /    +40 XP");
        return true;
    });
    std::erase_if(fields,[&](Field& f){
        if((f.left-=dt)>0) return false;
        if(f.type==Field::Acid && range(at,f.pos)<f.size && world_.sees(at+eye,f.pos+eye)) {
            BotShot shot;
            shot.from=f.pos+eye;
            shot.damage=22.f+rank+3*grade;
            // Keep a valid direction even when the player did not move.
            shot.from.x+=5;
            shot.who=0;
            bots_.shots.push_back(shot);
        }
        return true;
    });
    if(rest<=0) {
        if(range(at,relays[zone].pos)<600) guardTime+=dt;
        if((strain()==1 || strain()==7) && (storm_-=dt)<=0) {
            hazard(at,260,1.55f);
            storm_=5.4f-.45f*grade;
        }
    }
}
void Nightfall::spell(Spawn& s,Bot& b,float dt) {
    if((s.spell-=dt)>0) return;
    if(s.kind==Kind::Medic) {
        s.spell=4;
        for(size_t i=0;i<bots_.list.size() && i<horde.size();++i) {
            auto& ally=bots_.list[i];
            if(!ally.alive || &ally==&b || horde[i].maxHp<=0 || range(b.j.pos,ally.j.pos)>750 ||
               !world_.sees(b.j.pos+eye,ally.j.pos+eye)) continue;
            ally.life=std::min(horde[i].maxHp,ally.life+40+wave);
            horde[i].link=.55f;
        }
        fields.push_back({Field::Heal,b.j.pos,750,.55f,.55f});
    } else if(s.kind==Kind::Spitter || (s.kind==Kind::Titan && (wave>=10 || op>=0))) {
        const bool titan=s.kind==Kind::Titan;
        s.spell=.35f;
        if(range(b.j.pos,human_.pos)>2100 || !world_.sees(b.j.pos+eye,human_.pos+eye)) return;
        s.spell=titan?5:4.5f;
        hazard(human_.pos,titan?300.f:205.f,titan?1.8f:1.35f);
        if(titan) {
            const Vec3 d=human_.pos-b.j.pos;
            const Vec3 side=Vec3{d.y,-d.x,0}*(390.f/std::max(1.f,std::sqrt(d.x*d.x+d.y*d.y)));
            for(float sign:{-1.f,1.f}) {
                const auto p=human_.pos+side*sign;
                if(world_.sees(human_.pos+eye,p+eye)) hazard(p,185,2.1f);
            }
        }
    } else s.spell=5;
}
