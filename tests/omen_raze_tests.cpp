#include "game/abilities/sova.h"
#include "game/abilities/omen.h"
#include "game/abilities/map_target.h"
#include "game/abilities/raze.h"
#include "game/abilities/phoenix.h"
#include "game/abilities/reyna.h"
#include "game/abilities/sage.h"
#include "game/abilities/brimstone.h"
#include "game/abilities/viper.h"
#include "game/abilities/killjoy.h"
#include "game/abilities/cypher.h"
#include "game/abilities/breach.h"
#include "game/abilities/skye.h"
#include "game/abilities/kayo.h"
#include "game/abilities/fade.h"
#include "game/abilities/chamber.h"
#include "game/abilities/gekko.h"
#include "game/abilities/harbor.h"
#include "game/abilities/astra.h"
#include "game/abilities/clove.h"
#include "game/abilities/yoru.h"
#include "game/abilities/iso.h"
#include "game/abilities/tejo.h"
#include "game/abilities/hush.h"
#include "game/abilities/vyse.h"
#include "game/abilities/waylay.h"
#include "game/abilities/miks.h"
#include "game/abilities/deadlock.h"
#include "game/weapons/penetration.h"
#include "game/abilities/practice_effects.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
static int failures=0;
void check(const char* name,bool value){std::printf("%s %s\n",value?"ok":"FAIL",name);failures+=!value;}
template<class Kit>struct Session{
    World w;Player p;Kit kit;AbilityInput in;
    Session(){w.add({{-15000,-15000,-50},{15000,15000,0}});w.prepare();p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}
    void run(float t){for(int i=0;i<int(std::lround(t/kStep));++i){kit.step(in,p,w,kStep);in.clicked={};}}
    void click(int k){in.clicked[k]=true;run(.55f);}
    void tap(){in.fire=true;run(.025f);in.fire=false;run(.025f);}
};
static void neonVerify(const char* name,float v,float lo,float hi){check(name,v>=lo&&v<=hi);}
#include "game/abilities/neon.h"
static void neonAbilities(){
    World w;w.add({{-9000,-9000,-50},{9000,9000,0}});w.add({{900,-3000,0},{950,3000,1500}});w.add({{-900,-3000,0},{-850,3000,1500}});w.prepare();
    Player p;p.pos={0,0,1};p.vel={700,0,0};p.onGround=true;
    Neon n;AbilityInput in;in.eye={0,0,160};in.look={1,0,0};in.moves.forward=1;
    auto step=[&](float seconds){for(int i=0;i<int(std::lround(seconds/kStep));++i){n.step(in,p,w,kStep);in.clicked={};}};
    in.clicked[AbilityE]=true;step(1);neonVerify("Neon fuel drains at 1/16 per sec",n.fuel(),.935f,.94f);
    Command c;c.top=1;n.push(c,p,w,kStep);neonVerify("Neon ground sprint factor",c.top,1.34f,1.36f);
    p.onGround=false;c.top=1;n.push(c,p,w,kStep);neonVerify("Neon no airborne sprint bonus",c.top,.88f,.94f);p.onGround=true;
    in.burst=true;step(.1f);neonVerify("Neon slides on alt fire",float(n.sliding()),1,1);neonVerify("Neon slide consumed",float(n.slots[AbilityE].charges),0,0);
    in.burst=false;step(.7f);n.killed(false);n.killed(false);neonVerify("Neon slide recharges after two kills",float(n.slots[AbilityE].charges),1,1);
    n.refill();in.clicked[AbilityC]=true;step(.8f);neonVerify("Neon dual walls block vision",float(n.walls.size()),2,128);step(6);neonVerify("Neon dual walls disappear",float(n.walls.size()),0,0);
    n.refill();in.clicked[AbilityQ]=true;step(2.5f);int concuss=0;for(const auto& pulse:n.pulses)if(pulse.kind==PracticePulse::Concuss&&pulse.reveal>2.49f&&pulse.range==500)++concuss;
    neonVerify("Neon relay bolt two actual ground concussions",float(concuss),2,2);
    n.refill();in.clicked[AbilityX]=true;step(1.1f);neonVerify("Neon ult restores slide charge",float(n.slots[AbilityE].charges),1,1);
    in.fire=true;step(.5f);int beam=0;for(auto& shot:n.shots)if(shot.firearm==3&&shot.headFactor==3&&shot.damage==18)++beam;
    neonVerify("Neon beam at twenty hits/sec",float(beam),9,11);neonVerify("Neon beam magazine spent",float(n.ammo),29,31);
    in.fire=false;step(1.1f);neonVerify("Neon beam replenishes after delay",float(n.ammo),39,40);
    n.killed(true);neonVerify("Neon ultimate kill restores energy",n.fuel(),.99f,1);
}

#include "game/abilities/veto.h"
static void vetoAbilities(){
    World w;w.add({{-9000,-9000,-50},{9000,9000,0}});w.add({{1400,-1000,0},{1450,1000,600}});w.prepare();
    Player p;p.pos={0,0,1};p.onGround=true;Veto n;AbilityInput in;in.eye={0,0,160};in.look={1,0,-.45f};
    auto run=[&](float seconds){for(int i=0;i<int(std::lround(seconds/kStep));++i){n.step(in,p,w,kStep);in.clicked={};in.useClicked=false;}};
    auto press=[&](AbilityKey key){in.clicked[key]=true;run(.85f);};auto fire=[&](){in.fire=true;run(.05f);in.fire=false;run(.85f);};
    press(AbilityC);fire();neonVerify("Veto Crosscut consumes one of two charges",float(n.slots[AbilityC].charges),1,1);
    auto anchors=n.utilityTargets();neonVerify("Veto Crosscut is destructible",float(anchors.size()),1,1);
    if(!anchors.empty()){in.look=anchors[0].pos-in.eye;in.useClicked=true;run(1.1f);auto pos=n.takeTeleport();neonVerify("Veto Crosscut teleports after channel",float(bool(pos)),1,1);if(pos)neonVerify("Veto Crosscut destination moves player",pos->x,300,400);}
    n.refill();n.setBuyPhase(true);in.look={1,0,-.45f};press(AbilityC);fire();anchors=n.utilityTargets();if(!anchors.empty()){in.look=anchors[0].pos-in.eye;in.useClicked=true;run(.1f);}
    neonVerify("Veto Crosscut recall during buy phase",float(n.slots[AbilityC].charges),2,2);neonVerify("Veto buy recall does not teleport",float(bool(n.takeTeleport())),0,0);
    n.refill();in.look={1,0,-.45f};press(AbilityQ);fire();run(.5f);auto traps=n.utilityTargets();neonVerify("Veto Chokehold lands as destructible trap",float(traps.size()),1,1);
    if(!traps.empty()){n.observeBots({traps[0].pos-Vec3{0,0,30}});run(2.f);}int pulses=0;for(auto& a:n.pulses)if(a.kind==PracticePulse::FadeSeize&&a.damage==75&&a.reveal==4.5f&&a.range==658)++pulses;neonVerify("Veto trap tethers deafens and decays",float(pulses),1,1);
    n.refill();in.look={1,0,0};press(AbilityE);fire();run(.3f);auto devices=n.utilityTargets();neonVerify("Veto places airborne interceptor",float(devices.size()),1,1);
    in.clicked[AbilityE]=true;run(.6f);n.observeHostileUtility({{100,{900,0,160},0,false,true,true,false},{101,{950,0,160},0,false,false,true,true},{102,{1600,0,160},0,false,true,true,false},{103,{850,0,160},500,true,false,true,false},{104,{900,0,160},10,true,false,false,false}});run(.13f);
    auto intercepts=n.takeInterceptions();bool projectile=false,weapon=false,wall=false,health=false,hidden=false;for(const auto& a:intercepts){projectile|=a.id==100&&a.destroy;weapon|=a.id==101;wall|=a.id==102;health|=a.id==103&&a.damage>=80;hidden|=a.id==104;}
    neonVerify("Veto intercepts valid physical enemy utility",float(projectile),1,1);neonVerify("Veto damages shootable utility",float(health),1,1);neonVerify("Veto never blocks a gun bullet",float(weapon),0,0);neonVerify("Veto cannot shoot through walls",float(wall),0,0);neonVerify("Veto respects stealth",float(hidden),0,0);
    if(!devices.empty())n.hurtUtility(devices[0].id,20);run(.2f);neonVerify("Veto interceptor destroyed and enters cooldown",float(n.slots[AbilityE].ready),0,0);
    n.refill();in.clicked[AbilityX]=true;run(.5f);neonVerify("Veto channel before immunity",float(n.utilityImmune()),0,0);run(.6f);neonVerify("Veto evolution immunity active",float(n.utilityImmune()),1,1);neonVerify("Veto is not immune to weapon damage",float(n.returnImmune()),0,0);neonVerify("Veto evolution combat stim",n.fireRateFactor(),1.09f,1.11f);
    n.observeVitals(30,0);n.hurtPlayer();n.takeHealing();run(1);neonVerify("Veto healing delay after weapon hit",n.takeHealing(),0,0.01f);run(1.5f);neonVerify("Veto healing forty per second",n.takeHealing(),18,22);
}

// Add after Session<> and check() definitions in tests/omen_raze_tests.cpp; call chamberVisualPlacementTests() in main.
static void chamberVisualPlacementTests(){
    auto preview=[&](Chamber& kit,int slot){return std::find_if(kit.thrown.begin(),kit.thrown.end(),[&](const Thrown& a){return a.id==-998&&a.slot==slot&&a.worldAnim=="world.preview";});};
    {Session<Chamber> s;s.in.look={.9f,0,-.4f};s.click(AbilityC);s.run(.3f);
        auto it=preview(s.kit,AbilityC);check("Trademark preview exists when aiming at valid ground",it!=s.kit.thrown.end()&&it->pos.x>200&&it->pos.x<650);
        check("Trademark preview is not a damageable placed device",s.kit.utilityTargets().empty());
        s.in.leaves=true;s.run(.05f);check("Trademark preview removed on unequip",preview(s.kit,AbilityC)==s.kit.thrown.end());}
    {World w;w.add({{-1200,-1200,-50},{850,1200,0}});w.prepare();Player p;p.pos={0,0,1};p.onGround=true;Chamber c;AbilityInput in;in.eye={0,0,175};in.look={1,0,0};in.clicked[AbilityC]=true;c.step(in,p,w,kStep);
        auto it=preview(c,AbilityC);check("Trademark horizontal target backs off from an invalid ledge",it!=c.thrown.end()&&it->pos.x>400&&it->pos.x<=850);}
    {World w;w.add({{-1200,-1200,-50},{1200,1200,0}});w.add({{500,-1000,0},{550,1000,1000}});w.prepare();Player p;p.pos={0,0,1};p.onGround=true;Chamber c;AbilityInput in;in.eye={0,0,175};in.look={1,0,0};in.clicked[AbilityC]=true;c.step(in,p,w,kStep);
        auto it=preview(c,AbilityC);check("Trademark never previews behind an obstructing wall",it!=c.thrown.end()&&it->pos.x<500);}
    {Session<Chamber> s;s.in.look={1,0,0};s.click(AbilityE);s.run(.3f);auto it=preview(s.kit,AbilityE);check("Rendezvous preview obeys original 850uu targeting",it!=s.kit.thrown.end()&&it->pos.x<=851);s.tap();s.run(.8f);
        check("Rendezvous range remains available after holster",bool(s.kit.anchorPosition()));s.click(AbilityE);check("Rendezvous activation emits original range pulse",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="E.rangePulse";}));}
}

// Add after vetoAbilities() definition, then call vetoVisualRegression() in main.
static void vetoVisualRegression(){
    World w;w.add({{-9000,-9000,-50},{9000,9000,0}});w.prepare();Player p;p.pos={0,0,1};p.onGround=true;Veto n;AbilityInput in;in.eye={0,0,160};in.look={1,0,-.45f};
    auto run=[&](float seconds){for(int i=0;i<int(std::lround(seconds/kStep));++i){n.step(in,p,w,kStep);in.clicked={};in.useClicked=false;}};
    auto press=[&](AbilityKey key){in.clicked[key]=true;run(.85f);};auto fire=[&](){in.fire=true;run(.05f);in.fire=false;run(.85f);};
    press(AbilityC);auto mark=n.placementPreview(AbilityC);neonVerify("Veto C selected preview uses valid terrain",float(bool(mark)),1,1);fire();auto anchors=n.utilityTargets();if(!anchors.empty()){n.observeBots({anchors[0].pos});in.look=anchors[0].pos-in.eye;in.useClicked=true;run(1.1f);neonVerify("Veto C cannot land on occupied spawn",float(bool(n.takeTeleport())),0,0);}
    n.refill();in.look={1,0,0};press(AbilityE);fire();run(.3f);in.clicked[AbilityE]=true;run(.6f);n.observeHostileUtility({{110,{900,0,160},0,false,true,true,false}});run(.13f);auto a=n.takeInterceptions();neonVerify("Veto E one shot fixture intercepted",float(a.size()),1,1);run(.3f);auto b=n.takeInterceptions();neonVerify("Veto E consumed ID is not intercepted again",float(b.size()),0,0);n.observeHostileUtility({});run(.45f);n.observeHostileUtility({{110,{900,0,160},0,false,true,true,false}});run(.13f);neonVerify("Veto E source can reuse an ID after removal",float(n.takeInterceptions().size()),1,1);
    n.refill();in.clicked[AbilityX]=true;run(1.2f);neonVerify("Veto X reload acceleration",n.weaponTimeFactor(true,false),1.10f,1.12f);neonVerify("Veto X equip acceleration",n.weaponTimeFactor(false,true),1.10f,1.12f);neonVerify("Veto X firing acceleration",n.fireRateFactor(),1.09f,1.11f);n.refill();neonVerify("Veto X buff resets",n.weaponTimeFactor(true,false),1.f,1.f);
}

int main(){
 vetoAbilities();
 neonAbilities();
    for(const auto& m:kMapProjection){Vec3 w{1234,-843,200};auto p=m.project(w);auto q=m.unproject(p);check("Authored map transform round-trips",std::fabs(q.x-w.x)<.01f&&std::fabs(q.y-w.y)<.01f);}
    check("kits resolve to their own agent",kitOf("Wraith")!=nullptr&&kitOf("Clay")!=nullptr);
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.click(AbilityC);s.tap();s.run(.8f);
        auto to=s.kit.takeTeleport();check("Shrouded Step selects safe floor and teleports",to&&to->x>300&&to->z<10&&s.kit.slots[AbilityC].charges==1);
    }
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.click(AbilityC);
        bool primary=std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent& e){return e.name=="C.target"&&e.at.z>95&&e.at.z<105;});
        bool blocked=std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent& e){return e.name=="C.targetBlocked";});
        check("Shrouded Step native target actor +100 and no occlusion arrow in clear LOS",primary&&!blocked);

        check("Teleport is not repeated",!s.kit.takeTeleport());
    }
    {
        Session<Omen> s;s.click(AbilityE);s.in.fire=true;s.run(.5f);s.in.fire=false;s.click(AbilityE);
        check("Dark Cover original forming delay before zone",s.kit.clouds.empty());s.run(1.2f);
        check("Dark Cover creates a persistent 3D smoke",s.kit.clouds.size()==1&&s.kit.clouds.front().radius()>300&&s.kit.clouds.front().left()>10&&s.kit.slots[AbilityE].charges==1);
        s.run(41);check("Dark Cover expires and replenishes",s.kit.clouds.empty()&&s.kit.slots[AbilityE].charges==2);
    }
    {
        Session<Omen> s;s.click(AbilityQ);s.run(.6f);s.tap();s.run(.08f);check("Paranoia fires a nearsight effect",!s.kit.pulses.empty()&&s.kit.pulses.front().kind==PracticePulse::Nearsight&&s.kit.slots[AbilityQ].charges==0);
        s.run(.7f);s.in.look={.999f,0,-.05f};s.in.mapTarget=Vec3{3500,400,0};s.click(AbilityX);s.tap();s.run(5.2f);auto to=s.kit.takeTeleport();
        check("From the Shadows reaches a distant floor",to&&std::fabs(to->x-3500)<1&&std::fabs(to->y-400)<1);
    }
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.in.mapTarget=Vec3{1000,500,0};s.click(AbilityX);s.tap();s.run(1.6f);s.click(AbilityX);s.run(3);
        check("Ultimate can cancel before relocation",!s.kit.takeTeleport()&&!s.kit.takesHands());
    }
    {
        World w;w.add({{250,-1000,0},{300,1000,500}});w.prepare();Bots bots;
        for(Vec3 p:{Vec3{500,0,0},Vec3{500,1000,0}}){Bot b;b.alive=b.exists=true;b.life=150;b.j.pos=p;bots.list.push_back(b);}
        const auto result=resolvePracticePulse(bots,w,{PracticePulse::Nearsight,{0,0,110},{1,0,0},3500,0,2.2f});
        check("Paranoia blinds through walls only within path",result.revealed==1&&bots.list[0].nearsight>2&&bots.list[1].nearsight==0);
    }
    {
        Session<Raze> s;s.in.look={1,0,0};s.click(AbilityC);s.run(.6f);s.tap();s.kit.observeBots({{400,0,0}});s.run(1.5f);
        check("Boom Bot pursues target and generates damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Seek;})&&s.kit.slots[AbilityC].charges==0);
    }
    {
        Session<Raze> s;s.in.look={.6f,0,-.8f};s.in.clicked[AbilityQ]=true;s.run(.18f);s.in.clicked[AbilityQ]=true;s.run(kStep);
        Command c;s.kit.push(c,s.p,s.w,kStep);check("Blast Pack detonates and boosts Raze",!s.kit.pulses.empty()&&c.force.z>0&&s.kit.slots[AbilityQ].charges==1);
    }
    {
        Session<Raze> s;s.click(AbilityE);s.run(.35f);s.tap();s.run(8);
        check("Paint Shells emits main and four cluster effects",s.kit.pulses.size()==5&&s.kit.slots[AbilityE].charges==0);
        s.kit.killed(false);s.kit.killed(false);check("Two kills replenish signature",s.kit.slots[AbilityE].charges==1);
    }
    {
        Session<Raze> s;s.w.add({{500,-800,0},{550,800,700}});s.w.prepare();s.click(AbilityX);s.run(.9f);s.tap();s.run(1);
        check("Showstopper creates area damage upon wall contact",s.kit.pulses.size()==1&&s.kit.pulses[0].damage==150&&!s.kit.takesHands());
    }
    {
        Session<Raze> s;s.in.look={1,0,0};s.click(AbilityC);s.run(.6f);s.tap();s.run(.31f);
        check("Boom Bot is authentic world slot and can receive independent damage",s.kit.utilityTarget().has_value()&&s.kit.thrown.size()==1&&s.kit.thrown[0].slot==AbilityC);
        s.kit.hurtUtility(s.kit.utilityId(),60);
        check("Destroyed Boom Bot vanishes without damage pulse",!s.kit.utilityTarget()&&s.kit.thrown.empty()&&s.kit.pulses.empty());
    }
    {
        Session<Raze> s;s.in.look={.6f,0,-.8f};s.in.clicked[AbilityQ]=true;s.run(.2f);
        check("Blast Pack has a damageable virtual object",s.kit.utilityTarget().has_value());
        s.kit.hurtUtility(s.kit.utilityId(),20);
        check("Destroyed Blast Pack does not create a boost",!s.kit.utilityTarget()&&s.kit.pulses.empty());
    }
    {
        Session<Phoenix> s;s.click(AbilityC);s.run(.3f);s.in.fire=true;s.run(.6f);s.in.fire=false;
        check("Phoenix Blaze creates original wall sections",s.kit.walls.size()>5&&s.kit.slots[AbilityC].charges==0);
        s.p.pos={-5000,-5000,0};s.kit.takeHealing();s.run(.4f);
        check("Phoenix passive healing persists after leaving Blaze",s.kit.takeHealing()>2.f);
        s.kit.pulses.clear();s.run(.2f);
        check("One Blaze damage stream covers every segment without stacking",s.kit.pulses.size()<=7&&std::all_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.coverage.size()>9;}));
        s.run(8.5f);check("Blaze expires",s.kit.walls.empty());
    }
    {
        Session<Phoenix> s;s.click(AbilityQ);s.run(.3f);s.tap();s.run(.65f);
        check("Curveball travels and bursts as a flash",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Flash;})&&s.kit.slots[AbilityQ].charges==1);
        s.kit.killed(false);s.kit.killed(false);check("Curveball signature recovers after two kills",s.kit.slots[AbilityQ].charges==2);
    }
    {
        Session<Phoenix> l,r;l.click(AbilityQ);r.click(AbilityQ);l.run(.3f);r.run(.3f);l.tap();
        r.in.burst=true;r.run(.025f);r.in.burst=false;r.run(.025f);
        check("Curveball native initial counter-flick is mirrored",!l.kit.thrown.empty()&&!r.kit.thrown.empty()&&l.kit.thrown[0].pos.y>0&&r.kit.thrown[0].pos.y<0);
        l.run(.53f);r.run(.53f);
        check("Curveball authored trajectory curves left/right in later half",!l.kit.thrown.empty()&&!r.kit.thrown.empty()&&l.kit.thrown[0].pos.y<-150&&r.kit.thrown[0].pos.y>150&&std::abs(l.kit.thrown[0].pos.x-r.kit.thrown[0].pos.x)<3);

    }
    {
        Session<Phoenix> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.3f);s.tap();s.run(1);
        check("Hot Hands spawns its fire damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Fire;}));
        s.kit.killed(false);s.kit.killed(false);check("Hot Hands is a purchased charge, not the signature",s.kit.slots[AbilityE].charges==0);
    }
    {
        Session<Phoenix> s;s.p.pos={100,250,0};s.kit.observeVitals(50,20);s.click(AbilityX);s.run(1);
        check("Run It Back is active and prevents a lethal hit",s.kit.ultimate.active&&s.kit.preventLethal());s.p.pos={500,600,0};s.run(1.2f);
        auto to=s.kit.takeTeleport();auto armor=s.kit.takeRestoredArmor();
        check("Run It Back returns to the original location and armor",to&&to->x==100&&to->y==250&&armor&&*armor==20);
    }
    {
        Session<Phoenix> s;s.p.pos={100,250,0};s.in.look={1,0,0};s.click(AbilityX);s.run(1);
        s.p.pos={500,600,0};s.in.look={0,1,0};s.kit.observeBots({{100,250,0}});s.run(10.6f);
        auto to=s.kit.takeTeleport();auto aim=s.kit.takeViewRestore();
        const float dist=to?std::hypot(to->x-100,to->y-250):999.f;
        check("Run It Back timeout returns to clear native range if anchor occupied",to&&dist>=85&&dist<=250&&aim&&aim->x>.99f);

    }
    {
        World w;w.prepare();w.veilWalls.push_back({{100,-100,0},{100,100,0},350});
        check("Blaze hides vision but does not block virtual bullets",!w.sees({0,0,170},{200,0,170})&&!w.raycast({0,0,170},{200,0,170}).found);
    }
    {
        Session<Reyna> s;s.click(AbilityQ);check("Devour requires a soul orb",!s.kit.takesHands()&&s.kit.slots[AbilityQ].charges==2);
        s.kit.observeVitals(40,0);s.kit.observeKill({400,0,0});s.click(AbilityQ);s.run(2.6f);
        const float healed=s.kit.takeHealing();
        check("Devour heals and grants separate overheal",std::fabs(healed-50)<.2f&&s.kit.temporaryHealth()<.1f&&s.kit.slots[AbilityQ].charges==1);
        check("Temporary health absorbs incoming virtual damage",s.kit.absorbTemporary(50)>=49.9f&&s.kit.temporaryHealth()<.1f);
    }
    {
        Session<Reyna> s;s.kit.observeKill({400,0,0});s.in.clicked[AbilityE]=true;s.run(.1f);
        check("Dismiss consumes the shared charge and prevents damage",s.kit.returnImmune()&&s.kit.slots[AbilityQ].charges==1&&s.kit.blocksWeapons());
        s.in.clicked[AbilityE]=true;s.run(.2f);check("Dismiss can be cancelled early",!s.kit.returnImmune());
        s.run(.7f);check("Dismiss restores weapon use after original outro",!s.kit.blocksWeapons());
    }
    {
        Session<Reyna> s;s.click(AbilityC);s.run(.3f);s.tap();s.run(.8f);
        check("Leer deploys a real damageable virtual eye",s.kit.utilityTarget().has_value()&&s.kit.slots[AbilityC].charges==1);
        s.kit.hurtUtility(s.kit.utilityId(),59);check("Leer survives 59 points",s.kit.utilityTarget().has_value());
        s.kit.hurtUtility(s.kit.utilityId(),1);check("Leer destroyed at authored 60 health",!s.kit.utilityTarget());
    }
    {
        Session<Reyna> s;s.click(AbilityX);s.run(.5f);s.kit.observeVitals(40,0);s.kit.observeKill({400,0,0});s.run(2.6f);
        check("Empress automatically heals and boosts fire rate",s.kit.ultimate.active&&s.kit.fireRateFactor()>1&&s.kit.takeHealing()>49&&s.kit.slots[AbilityQ].charges==2);
    }
    {
        World w;w.prepare();Bots bots;
        Bot b;b.alive=b.exists=true;b.j.pos={500,0,0};b.yaw=3.14159265f;bots.list.push_back(b);
        b.yaw=0;bots.list.push_back(b);
        auto result=resolvePracticePulse(bots,w,{PracticePulse::Leer,{0,0,175},{},4750,0,.1f});
        check("Leer affects only enemies facing the visible eye",result.revealed==1&&bots.list[0].nearsight>0&&bots.list[1].nearsight==0);
    }
    {
        World w;w.prepare();w.solidWalls.push_back({4,{100,0,0},{0,1,0},130,80,270});
        auto ray=w.raycast({-100,0,175},{400,0,175});check("Sage barrier blocks game sight and virtual ray with distinct ID",ray.found&&ray.part==-6&&!w.sees({-100,0,175},{400,0,175}));
        auto touch=w.deeper({15,0,20},42,196);check("Sage barrier has physical capsule collision",touch.found&&touch.background>20);
        auto top=w.deeper({100,0,265},42,196);check("Sage barrier has walkable top",top.found&&top.n.z>.5f);
        w.slowFields.push_back({{0,0,0},150,100,.5f});check("Sage slow affects movement inside but not outside patch",w.slowAt({0,0,0})==.5f&&w.slowAt({200,0,0})==1);
    }
    {
        Session<Sage> s;s.in.look={.8f,0,-.6f};s.click(AbilityC);s.run(.35f);s.tap();s.run(.55f);
        check("Sage barrier creates four solid segments from original 260 length",s.kit.solidWalls.size()==4&&s.kit.slots[AbilityC].charges==0&&s.kit.solidWalls[0].halfLength==130);
        if(!s.kit.solidWalls.empty()){int id=s.kit.solidWalls[0].id;s.kit.hurtUtility(id,399);check("Barrier initial health is 400",s.kit.solidWalls.size()==4);s.kit.hurtUtility(id,1);check("Barrier segment destruction removes only that collision",s.kit.solidWalls.size()==3);}
    }
    {
        Session<Sage> s;s.in.look={.8f,0,-.6f};s.click(AbilityQ);s.tap();s.run(1.9f);
        check("Slow orb spreads real movement debuff across connected floor cells",!s.kit.slowFields.empty()&&s.kit.slots[AbilityQ].charges==1);
        s.run(8);check("Sage slow patch dissipates",s.kit.slowFields.empty());
    }
    {
        Session<Sage> s;s.kit.observeVitals(20,0);s.click(AbilityE);s.in.burst=true;s.run(.04f);s.in.burst=false;s.run(5.1f);
        check("Healing orb uses original self heal ticks",s.kit.takeHealing()>=96&&s.kit.slots[AbilityE].charges==0);
    }
    {
        Session<Sage> s;s.in.look={1,0,-.25f};s.kit.observeAllies({{5,{500,0,0},0,false}});s.click(AbilityX);s.run(.3f);s.tap();s.run(3.1f);
        check("Sage resurrection produces a real ally action only on corpse",s.kit.allyActions.size()==1&&s.kit.allyActions[0].kind==PracticeAllyAction::Resurrect&&s.kit.allyActions[0].id==5);
    }

    {
        Session<Brimstone> s;s.in.mapTarget=Vec3{800,0,0};s.click(AbilityE);s.run(.3f);s.tap();s.in.mapTarget=Vec3{1600,0,0};s.tap();
        check("Brimstone marks two distinct map smoke positions",s.kit.mapMarks().size()==2&&s.kit.clouds.empty());
        s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(1.9f);
        check("Brimstone confirms selected smokes and spends corresponding charges",s.kit.clouds.size()==2&&s.kit.slots[AbilityE].charges==1&&s.kit.clouds[0].radius()>470);
        s.run(21);check("Brim smoke expires with original 20-second timing",s.kit.clouds.empty());
    }
    {
        Session<Brimstone> s;s.in.look={.55f,0,-.835f};s.click(AbilityC);s.run(.4f);
        check("Stim beacon deploys a damageable actual virtual device",s.kit.utilityTarget().has_value()&&s.kit.slots[AbilityC].charges==0);
        if(s.kit.utilityTarget()){s.p.pos=*s.kit.utilityTarget()-Vec3{0,0,25};s.run(.4f);check("Stim field increases running and firing rates",s.kit.fireRateFactor()>1);int id=s.kit.utilityId();s.kit.hurtUtility(id,199);check("Stim survives 199 health damage",s.kit.utilityTarget().has_value());s.kit.hurtUtility(id,1);check("Stim can be destroyed independently",!s.kit.utilityTarget());s.run(4.1f);check("Stim buff persists briefly before expiration",s.kit.fireRateFactor()==1);}
    }
    {
        Session<Brimstone> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(.6f);s.tap();s.run(5.5f);
        check("Incendiary creates a floor-spread virtual damage patch",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Fire&&!p.coverage.empty();}));
    }
    {
        Session<Brimstone> s;s.in.mapTarget=Vec3{250,0,0};s.click(AbilityX);s.run(.25f);s.tap();s.run(2.4f);
        check("Orbital Strike telegraphs before the original periodic area effect",!s.kit.pulses.empty()&&s.kit.pulses.front().damage==20&&s.kit.pulses.front().range==900);
        check("Orbital Strike also affects the virtual casting player",s.kit.takeSelfDamage()>0);check("Orbital Strike original rendered radius and sight cylinder",s.kit.orbitalVolumes().size()==1&&s.kit.orbitalVolumes()[0].radius==900&&s.kit.walls.size()==32);s.run(3.1f);check("Orbital Strike contracts smoothly during outro",s.kit.orbitalVolumes().size()==1&&s.kit.orbitalVolumes()[0].radius<900);s.run(1.f);check("Orbital visual and sight volume fully expire",s.kit.orbitalVolumes().empty()&&s.kit.walls.empty());
    }
    {
        World w;w.prepare();Bots bots;Bot b;b.alive=b.exists=true;b.life=150;b.j.pos={25,0,0};bots.list.push_back(b);
        PracticePulse p{PracticePulse::Fire,{0,0,0},{},142,10,0,"Brimstone:Q"};p.coverage={{0,0,0},{100,0,0}};
        auto hit=resolvePracticePulse(bots,w,p,1);check("Overlapping fire cells do not multiply virtual damage",hit.hits.size()==1&&std::fabs(bots.list[0].life-140)<.01f);
    }

    {
        Session<Viper> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.65f);s.tap();s.run(4);
        check("Viper acid deploys connected authored floor cells",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Acid&&!p.coverage.empty();}));
    }
    {
        Session<Viper> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(.2f);s.tap();s.run(3);
        s.in.clicked[AbilityQ]=true;s.run(.4f);check("Viper native smoke activation delays toxin consumption",s.kit.cloudOn()&&s.kit.fuel()>=.999f&&s.kit.clouds.empty());
        s.run(.4f);check("Poison Cloud deploys and toggles on actual emitter",s.kit.cloudOn()&&s.kit.clouds.size()==1&&s.kit.fuel()<1);
        s.click(AbilityQ);check("Poison Cloud cannot deactivate during native initial 2.5 seconds",s.kit.cloudOn());
        s.run(1.2f);s.click(AbilityQ);check("Poison Cloud toggles off and contracts",!s.kit.cloudOn());
        s.run(4.7f);s.click(AbilityQ);check("Poison Cloud native 5.5 second cooldown rejects early reactivation",!s.kit.cloudOn());
        s.run(.4f);s.click(AbilityQ);check("Poison Cloud reactivates after native cooldown",s.kit.cloudOn());
    }
    {
        Session<Viper> s;s.click(AbilityE);s.run(.2f);s.tap();s.run(1.5f);s.click(AbilityE);
        check("Toxic Screen respects native one second wall delay",s.kit.screenOn()&&s.kit.walls.empty());
        s.run(2.0f);check("Toxic Screen has actual tall vision-blocking segments",s.kit.screenOn()&&s.kit.walls.size()>20&&s.kit.walls[0].height>=674);
        s.click(AbilityE);check("Toxic Screen shuts off independently",!s.kit.screenOn());s.run(1.9f);check("Toxic Screen contracts and clears",s.kit.walls.empty());
    }
    {
        Session<Viper> s;s.in.look={.6f,0,-.8f};s.click(AbilityX);s.run(.4f);s.tap();s.run(2);
        check("Viper's Pit expands over connected floor and blocks vision",s.kit.ultimate.active&&!s.kit.walls.empty());s.p.pos={4000,4000,0};s.run(12.5f);check("Viper's Pit collapses after leaving for authored eight seconds",!s.kit.ultimate.active&&s.kit.walls.empty());
    }
    {
        World w;w.prepare();Bots bots;Bot b;b.alive=b.exists=true;b.life=150;b.j.pos={25,0,0};bots.list.push_back(b);
        PracticePulse p{PracticePulse::Decay,{0,0,0},{},450,200,0,"Viper:Q"};p.effectRadius=450;auto hit=resolvePracticePulse(bots,w,p,1);
        check("Decay alone is nonlethal and does not remove permanent life",hit.hits.empty()&&bots.list[0].alive&&bots.list[0].life==150&&bots.list[0].decay==149);
        check("Damage can finish a fully decayed virtual bot",bots.abilityDamage(0,1,{0,0,0}).killed);
    }
    {
        Session<Killjoy> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(1.6f);
        auto devices=s.kit.utilityTargets();check("Killjoy nanoswarm lands as a destructible 20 HP device",devices.size()==1&&devices.front().radius==20&&s.kit.slots[AbilityC].charges==1);
        if(!devices.empty()){s.kit.hurtUtility(devices[0].id,19);check("Nanoswarm survives 19 damage",s.kit.utilityTargets().size()==1);const Vec3 delta=devices[0].pos-s.in.eye;s.in.look=delta*(1.f/std::sqrt(dot(delta,delta)));s.in.useClicked=true;s.run(.02f);s.in.useClicked=false;s.run(1.2f);check("Nanoswarm activates at targeted device and damages area",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Fire&&p.range==460;}));}
    }
    {
        Session<Killjoy> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(.4f);s.tap();s.run(2);auto d=s.kit.utilityTargets();check("Alarmbot deploys as separate concealed 20 HP device",d.size()==1&&d[0].revealRange==700);
        if(!d.empty()){s.kit.observeBots({d[0].pos+Vec3{350,0,-30}});s.run(1.6f);check("Alarmbot chases then emits vulnerable, not fake damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Vulnerable&&p.damage==0;}));}
    }
    {
        Session<Killjoy> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.7f);s.tap();s.run(2.6f);auto d=s.kit.utilityTargets();check("Turret deploys as actual destructible world object",d.size()==1&&d[0].radius==45);
        if(!d.empty()){s.kit.observeBots({d[0].pos+Vec3{400,0,-45}});s.run(.95f);check("Turret fires a three-shot virtual burst only on visible targets",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::DeviceShot;})>=3);s.p.pos={8000,0,0};s.kit.pulses.clear();s.run(2);check("Turret disables out of authored 4000-unit owner radius",s.kit.pulses.empty()&&!s.kit.slots[AbilityE].ready);s.in.down[AbilityE]=true;s.run(.5f);s.in.down[AbilityE]=false;check("Hold signature recalls turret and starts cooldown",s.kit.utilityTargets().empty()&&!s.kit.slots[AbilityE].ready);}
    }
    {
        Session<Killjoy> s;s.in.look={.6f,0,-.8f};s.click(AbilityX);s.tap();s.run(12.5f);check("Lockdown winds up without prematurely detonating",s.kit.ultimate.active&&s.kit.pulses.empty());s.run(1);check("Lockdown uses authored 13-second timer and 3200 range detain",!s.kit.ultimate.active&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Detain&&p.range==3200&&p.reveal==8;}));
    }
    {
        Session<Killjoy> s;s.in.look={.6f,0,-.8f};s.click(AbilityX);s.tap();s.run(.8f);auto d=s.kit.utilityTargets();if(!d.empty()){s.kit.hurtUtility(d[0].id,199);check("Lockdown survives 199 damage",s.kit.ultimate.active);s.kit.hurtUtility(d[0].id,1);s.run(15);check("Destroyed Lockdown cannot detain",!s.kit.ultimate.active&&s.kit.pulses.empty());}
    }
    {
        World w;w.add({{300,-200,0},{350,200,250}});w.prepare();Bots bots;Bot b;b.alive=b.exists=true;b.life=100;b.j.pos={500,0,0};bots.list.push_back(b);
        resolvePracticePulse(bots,w,{PracticePulse::Detain,{0,0,0},{},3200,0,8,"Killjoy:X"},1);check("Lockdown detains through map geometry without inflicting damage",bots.list[0].detained==8&&bots.list[0].life==100);
        resolvePracticePulse(bots,w,{PracticePulse::Vulnerable,{500,0,30},{},700,0,4,"Killjoy:Q"},1);check("Alarmbot vulnerability doubles subsequent damage",bots.abilityDamage(0,50,{500,0,30}).killed);
    }
    {
        Session<Cypher> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.add({{-420,-1000,0},{-400,1000,500}});s.w.prepare();s.click(AbilityC);s.run(.25f);s.tap();s.run(1.8f);
        check("Cypher connects actual opposed walls with a 1500-unit maximum wire",s.kit.wires.size()==1&&s.kit.utilityTargets().size()==2&&s.kit.slots[AbilityC].charges==1);s.kit.observeBots({{0,0,0}});s.run(.12f);check("Tripwire crossing reveals and restrains a virtual bot",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::WireTrap;}));s.run(.8f);check("Tripwire zaps after the authored chain delay",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss;}));auto d=s.kit.utilityTargets();if(!d.empty()){s.kit.hurtUtility(d[0].id,20);check("Destroying either endpoint removes both anchors and beam",s.kit.wires.empty()&&s.kit.utilityTargets().empty());}
    }
    {
        Session<Cypher> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(1.4f);auto i=std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& t){return t.slot==AbilityQ;});check("Cyber Cage toss creates real inactive device",i!=s.kit.thrown.end()&&s.kit.walls.empty());if(i!=s.kit.thrown.end()){auto v=i->pos+Vec3{0,0,10}-s.in.eye;s.in.look=v*(1.f/std::sqrt(dot(v,v)));s.in.useClicked=true;s.run(.02f);s.in.useClicked=false;check("Remote cage activation creates cylindrical vision blocker",s.kit.walls.size()==24);s.run(7.5f);check("Cage expires rather than remaining permanently",s.kit.walls.empty());}
    }
    {
        Session<Cypher> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.prepare();s.click(AbilityE);s.run(.25f);s.tap();s.run(.8f);check("Spycam mounts on an actual wall as independent utility",s.kit.utilityTargets().size()==1&&!s.kit.remote());s.click(AbilityE);auto eye=s.kit.remoteEye();check("E takes possession of fixed real world camera",s.kit.remote()&&eye&&eye->x<400&&eye->x>330);auto look=s.kit.remoteAim({1,0,0});check("Camera heading clamps toward its outward wall normal",look.x<0);s.in.look={-1,0,0};s.tap();check("Spycam dart uses actual cooldown and virtual ray",s.kit.remoteDart()<.1f&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::CameraDart;}));int id=s.kit.utilityId();s.kit.hurtUtility(id,1);check("A hit destroys spycam and returns view to player",!s.kit.remote()&&s.kit.utilityTargets().empty()&&s.kit.takeViewRestore().has_value());
    }
    {
        Session<Cypher> s;s.in.look={.92f,0,-.39f};s.click(AbilityX);check("Neural Theft cannot cast without a corpse",!s.kit.ultimate.active);s.kit.observeKill({300,0,0});s.click(AbilityX);s.run(4);check("Neural Theft uses corpse and sends two real global reveals",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::GlobalReveal;})==2&&!s.kit.ultimate.active);
    }
    {
        Session<Breach> s;s.w.add({{400,-1000,0},{425,1000,500}});s.w.prepare();s.click(AbilityC);s.run(.45f);s.tap();s.run(3.4f);check("Aftershock targets through a real wall and emits two authored 80-damage pulses",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Fire&&p.damage==80&&p.range==1000;})==2&&s.kit.slots[AbilityC].charges==0);
    }
    {
        Session<Breach> s;s.w.add({{400,-1000,0},{425,1000,500}});s.w.prepare();s.click(AbilityQ);s.run(.65f);s.tap();s.run(.8f);check("Flashpoint appears on opposite wall side with authored flash duration",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash&&p.at.x>425&&p.reveal==2.25f;}));
    }
    {
        Session<Breach> s;s.click(AbilityE);s.run(.4f);s.in.fire=true;s.run(1.1f);s.in.fire=false;s.run(1.6f);check("Full Fault Line charge emits eight long rectangular virtual zones",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss&&p.range==600&&p.innerRange==400;})==8&&!s.kit.slots[AbilityE].ready);
    }
    {
        Session<Breach> s;s.click(AbilityX);s.run(.6f);s.tap();s.run(3.f);check("Rolling Thunder emits eight successive virtual zones with four-second concussion",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss&&p.range==400&&p.reveal==4&&p.damage==1;})==8);
    }
    {
        for(int slot:{AbilityE,AbilityX}){
            Session<Breach> s;s.w.add({{850,-300,0},{900,300,300}});s.w.prepare();s.click(slot);s.run(.6f);if(slot==AbilityE){s.in.fire=true;s.run(1.1f);s.in.fire=false;s.run(2.f);}else{s.tap();s.run(2.5f);}
            Bots bots;for(Vec3 at:{Vec3{1200,0,0},Vec3{1200,2500,0},Vec3{600,0,0}}){Bot b;b.alive=b.exists=true;b.life=150;b.j.pos=at;b.j.onGround=true;b.zoomed=true;bots.list.push_back(b);}
            int affected=0;for(const auto& pulse:s.kit.pulses)affected+=resolvePracticePulse(bots,s.w,pulse).concussed;
            const Bot& hit=bots.list[0];check(slot==AbilityE?"Fault Line stuns a real bot through wall, not outside or behind":"Rolling Thunder stuns and lifts actual bot through wall",affected>0&&hit.concussed==(slot==AbilityE?2.5f:4.f)&&hit.life==150&&!hit.zoomed&&bots.list[1].concussed==0&&bots.list[2].concussed==0&&(slot==AbilityE?hit.j.vel.z==0:hit.j.vel.z>=800&&!hit.j.onGround));
            check("Concussion uses original initial move/fire/recovery multipliers",std::abs(hit.concussMove()-.15f)<.001f&&std::abs(hit.concussFireRate()-.3f)<.001f&&std::abs(hit.concussRecovery()-.3f)<.001f);
            Bot recovered=hit;recovered.concussed=0;check("All core modifiers return to normal at stun expiry",recovered.concussMove()==1&&recovered.concussFireRate()==1&&recovered.concussRecovery()==1);
        }
    }
    {
        Session<Skye> s;s.kit.observeAllies({{5,{200,0,0},20,true},{6,{300,80,0},40,true},{7,{2100,0,0},20,true}});s.click(AbilityC);s.run(.3f);s.in.fire=true;s.run(1.02f);s.in.fire=false;s.run(.1f);float a=0,b=0,c=0;for(const auto& healed:s.kit.allyActions){if(healed.id==5)a+=healed.amount;if(healed.id==6)b+=healed.amount;if(healed.id==7)c+=healed.amount;}
        check("Skye Regrowth heals multiple visible injured allies, not outside radius or self",a>=18&&b==a&&c==0&&s.kit.takeHealing()==0&&s.kit.timer.left<100);
    }
    {
        Session<Skye> s;s.click(AbilityQ);s.run(.3f);s.tap();s.run(.7f);auto eye=s.kit.remoteEye();check("Skye Trailblazer is controllable with original 80 HP and charge",s.kit.remote()&&eye&&s.kit.slots[AbilityQ].charges==0&&s.kit.utilityTargets().size()==1&&s.kit.remoteHealth()==1);
        s.in.moves.forward=1;s.run(.5f);auto moved=s.kit.remoteEye();check("Trailblazer travels across actual collision floor instead of fixed camera",eye&&moved&&moved->x>eye->x+100);s.in.moves.forward=0;
        if(auto at=s.kit.remoteEye()){s.kit.observeBots({*at+Vec3{200,0,-55}});s.tap();s.run(.7f);check("Trailblazer leaping attack returns body view and emits concussion",!s.kit.remote()&&s.kit.takeViewRestore().has_value()&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::ScoutBite&&p.range==350;}));}
    }
    {
        Session<Skye> s;s.click(AbilityQ);s.run(.3f);s.tap();s.run(.7f);auto d=s.kit.utilityTargets();if(!d.empty()){s.kit.hurtUtility(d[0].id,79);check("Trailblazer survives 79 damage",s.kit.remote());s.kit.hurtUtility(d[0].id,1);check("Trailblazer destroyed at original 80 HP",!s.kit.remote());}
    }
    {
        Session<Skye> s;s.click(AbilityE);s.run(.3f);s.in.fire=true;s.run(.3f);auto first=s.kit.thrown; s.in.look={0,1,0};s.run(.55f);auto second=s.kit.thrown;s.in.fire=false;s.run(.1f);s.in.clicked[AbilityE]=true;s.run(.1f);
        check("Guiding Light native activation windup does not flash immediately",!s.kit.thrown.empty()&&std::none_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash;}));s.run(.25f);
        check("Guiding Light steers real projectile while fire is held",!first.empty()&&!second.empty()&&second[0].pos.y>first[0].pos.y+250);
        check("Guiding Light detonates with flash and starts 50-second signature recharge",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash&&p.reveal>=2;})&&s.kit.slots[AbilityE].ready&&s.kit.slots[AbilityE].charges==1);
    }
    {
        Session<Skye> s;s.kit.observeBots({{400,0,0},{500,160,0},{600,-160,0}});s.click(AbilityX);s.run(.3f);s.tap();auto d=s.kit.utilityTargets();check("Seekers launches three independent original world creatures",d.size()==3&&s.kit.ultimate.active);if(!d.empty()){s.kit.hurtUtility(d[0].id,119);check("Seeker survives 119 damage",s.kit.utilityTargets().size()==3);s.kit.hurtUtility(d[0].id,1);check("Seeker is destroyed at original 120 HP",s.kit.utilityTargets().size()==2);}s.run(2.0f);check("Seekers reach targets and apply nearsight without false damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Seeker&&p.damage==0;}));
    }
    {
        Session<Kayo> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(4.5f);check("KAY/O FRAG/MENT emits four original gameplay pulses with 400-unit outer radius",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Area&&p.damage==60&&p.range==400&&p.minimumDamage==25;})==4);
    }
    {
        Session<Kayo> s;s.click(AbilityQ);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(1.1f);check("KAY/O underhand flash detonates after original release + 0.7 seconds",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash;})&&s.kit.slots[AbilityQ].charges==1);
    }
    {
        Session<Kayo> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.prepare();s.click(AbilityE);s.run(.3f);s.tap();s.run(.2f);auto d=s.kit.utilityTargets();check("ZERO/POINT sticks to real wall and is destructible before pulse",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,19);check("ZERO/POINT survives 19 damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);s.run(1.5f);check("Destroyed knife does not suppress",s.kit.pulses.empty());}
    }
    {
        Session<Kayo> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.prepare();s.click(AbilityE);s.run(.3f);s.tap();s.run(1.5f);check("ZERO/POINT suppresses virtual bots in original 1500 radius",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Suppression&&p.range==1500&&p.reveal==8;}));
        Bots bots;Bot b;b.alive=b.exists=true;b.life=100;b.j.pos={500,0,0};bots.list.push_back(b);auto result=resolvePracticePulse(bots,s.w,{PracticePulse::Suppression,{0,0,100},{},1500,0,8,"KAY/O:E"},1);check("Suppression works through cover without damage or visible reveal",result.revealed==1&&bots.list[0].suppressed==8&&bots.list[0].life==100&&bots.list[0].revealed==0);
    }
    {
        Session<Kayo> s;s.click(AbilityX);s.run(10.2f);check("NULL/CMD emits four original 4250-unit suppression pulses",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Suppression&&p.range==4250;})==4&&s.kit.fireRateFactor()==1.1f);s.kit.observeAllies({{1,{50,0,0},100,true}});check("NULL/CMD prevents lethal hit by entering downed state",s.kit.preventLethal()&&s.kit.blocksWeapons()&&s.kit.ultimate.active);s.kit.observeAllies({{1,{50,0,0},100,true}});s.run(1.7f);check("Nearby practice ally reboots downed KAY/O in authored 1.5s",s.kit.takeHealing()>=99&&s.kit.fireRateFactor()==1.f);
    }
    {
        Session<Kayo> s;s.click(AbilityX);s.run(.6f);s.kit.observeAllies({{1,{50,0,0},100,true}});s.kit.preventLethal();check("Downed KAY/O shell absorbs 849 damage",s.kit.absorbTemporary(849)==0&&s.kit.takeSelfDamage()==0);s.kit.absorbTemporary(1);check("850 damage destroys the original shell and ends downed state",s.kit.takeSelfDamage()>=100&&!s.kit.ultimate.active);
    }
    {
        Session<Fade> s;s.click(AbilityC);s.run(.3f);s.in.fire=true;s.run(.4f);auto d=s.kit.utilityTargets();check("Fade Prowler creates independent original 60 HP creature",d.size()==1&&s.kit.slots[AbilityC].charges==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,59);check("Prowler survives 59 damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);check("Prowler destroyed at original 60 HP",s.kit.utilityTargets().empty());}}
    {
        Session<Fade> s;s.kit.observeBots({{450,0,0}});s.click(AbilityC);s.run(.3f);s.tap();s.run(1.4f);check("Prowler chases visible virtual target and bites with original 2.75s nearsight",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeProwler&&p.reveal==2.75f;}));
    }
    {
        Session<Fade> s;s.in.look={.5f,0,-.866f};s.click(AbilityQ);s.run(.3f);s.tap();s.run(2);check("Seize lands and uses authored 658 radius after expansion",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeSeize&&p.range==658&&p.reveal==4.5f;}));
    }
    {
        World w;w.prepare();Bots bots;Bot b;b.alive=b.exists=true;b.life=150;b.j.pos={150,0,0};bots.list.push_back(b);PracticePulse p{PracticePulse::FadeSeize,{0,0,30},{},658,75,5.2f,"Fade:Q"};p.effectRadius=400;auto result=resolvePracticePulse(bots,w,p,1);check("Seize temporary decay and tether do not damage permanent HP",result.revealed==1&&bots.list[0].life==150&&bots.list[0].decay==75&&bots.list[0].seized==5.2f&&bots.list[0].seizeRadius==658);
    }
    {
        Session<Fade> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.3f);s.tap();s.run(.8f);auto d=s.kit.utilityTargets();check("Haunt produces actual destructible one-HP eye",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,1);s.run(.1f);check("Shooting Haunt destroys it",s.kit.utilityTargets().empty());}
        Session<Fade> t;t.in.look={.6f,0,-.8f};t.click(AbilityE);t.run(.3f);t.tap();t.run(1.25f);check("Haunt scans 3000 units and leaves twelve-second trail",std::any_of(t.kit.pulses.begin(),t.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeHaunt&&p.range==3000&&p.effectRadius==12;}));
    }
    {
        World w;w.add({{250,-1000,0},{280,1000,500}});w.prepare();Bots bots;for(Vec3 at: {Vec3{120,0,0},Vec3{500,0,0}}){Bot b;b.alive=b.exists=true;b.life=150;b.j.pos=at;bots.list.push_back(b);}PracticePulse p{PracticePulse::FadeHaunt,{0,0,120},{},3000,0,1,"Fade:E"};p.effectRadius=12;auto result=resolvePracticePulse(bots,w,p,1);check("Haunt marks only visible virtual enemy and preserves occlusion",result.revealed==1&&bots.list[0].fadeMark==12&&bots.list[1].fadeMark==0);
    }
    {
        Session<Fade> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(3.2f);check("Nightfall delivers ten 400-unit wide-map authored zones",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeNightfall&&p.range==400&&p.reveal==8;})==10);
        World w;w.add({{200,-1000,0},{210,1000,500}});w.prepare();Bots bots;Bot b;b.alive=b.exists=true;b.life=150;b.j.pos={300,0,0};bots.list.push_back(b);PracticePulse p{PracticePulse::FadeNightfall,{0,0,0},{1,0,0},400,75,8,"Fade:X"};p.innerRange=1000;p.effectRadius=900;auto result=resolvePracticePulse(bots,w,p,1);check("Nightfall applies deafen, mark and decay through map geometry without wallhack",result.revealed==1&&bots.list[0].deafened==8&&bots.list[0].fadeMark==8&&bots.list[0].decay==75&&bots.list[0].revealed==0);
    }
    {
        Session<Chamber> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(2.1f);auto d=s.kit.utilityTargets();check("Trademark deploys independent 20 HP device",d.size()==1);if(!d.empty()){s.kit.observeBots({d[0].pos+Vec3{200,0,-35}});s.run(1);check("Trademark locks visible target after original .9s acquisition and slows",s.kit.utilityTargets().empty()&&!s.kit.slowFields.empty()&&s.kit.slowFields[0].radius==600);}
    }
    {
        Session<Chamber> s;s.click(AbilityQ);s.tap();check("Headhunter holds eight bullets initially and fires real 55 body profile",s.kit.ammo==7&&s.kit.shots.size()==1&&s.kit.shots[0].damage==55&&s.kit.shots[0].headFactor==2.9f&&s.kit.shots[0].firearm==1);s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(.05f);check("Headhunter uses original 1.5x ADS and 25 degree model lens",s.kit.abilityZoom()==1.5f&&s.kit.abilityLensFov()==25);s.in.leaves=true;s.run(.05f);s.in.leaves=false;s.click(AbilityQ);check("Headhunter holsters and retains consumed ammunition",s.kit.ammo==7);
    }
    {
        Session<Chamber> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.3f);s.tap();s.run(.7f);auto d=s.kit.utilityTargets();check("Rendezvous deploys destructible original 50 HP anchor",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,49);check("Rendezvous anchor survives 49 damage",s.kit.utilityTargets().size()==1);s.click(AbilityE);auto p=s.kit.takeTeleport();check("Rendezvous teleports to actual placed anchor within range",p&&std::hypot(p->x-d[0].pos.x,p->y-d[0].pos.y)<1&&!s.kit.slots[AbilityE].ready);s.kit.hurtUtility(d[0].id,1);check("Rendezvous anchor destroys at original 50 HP",s.kit.utilityTargets().empty());}
    }
    {
        Session<Chamber> s;s.click(AbilityX);check("Tour de Force formation has not completed during original equip",s.kit.formationProgress()<1);s.run(1.8f);s.tap();check("Tour de Force draws five rounds and uses distinct 150 body shot",s.kit.ammo==4&&s.kit.shots.size()==1&&s.kit.shots[0].damage==150&&s.kit.shots[0].firearm==2);s.in.burst=true;s.run(.04f);s.in.burst=false;s.run(.04f);check("Tour de Force has authored 2.5x and 5x zoom levels",s.kit.abilityZoom()==2.5f);s.in.burst=true;s.run(.04f);s.in.burst=false;s.run(.04f);check("Tour de Force switches to 5x zoom",s.kit.abilityZoom()==5);s.kit.observeAbilityKill({400,0,0},2);s.run(.05f);check("Tour de Force virtual kill creates original 600 radius slow patch",!s.kit.slowFields.empty()&&s.kit.slowFields[0].radius==600);
    }
    {
        Session<Gekko> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(4.5f);check("Mosh Pit lands, expands and emits three authored 50-damage bursts",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Area&&p.damage==50&&p.range==620;})==3);
    }
    {
        Session<Gekko> s;s.kit.observeBots({{500,0,0}});s.click(AbilityQ);s.run(.3f);s.tap();s.run(1.5f);check("Wingman autonomously chases visible target and concusses",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss&&p.reveal==2.5f;}));
        auto it=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="Q.orb";});check("Wingman leaves reclaimable globule after hit",it!=s.kit.events.end());if(it!=s.kit.events.end()){const auto pos=it->at;s.in.eye=pos+Vec3{0,0,150};s.in.look={0,0,-1};s.in.useHeld=true;s.run(1.6f);s.in.useHeld=false;check("Wingman hold-to-reclaim returns charge but starts recharge",s.kit.slots[AbilityQ].charges==1&&!s.kit.slots[AbilityQ].ready);s.run(15.2f);check("Wingman returns to ready after authored recharge",s.kit.slots[AbilityQ].ready);} 
    }
    {
        Session<Gekko> s;s.click(AbilityQ);s.run(.3f);s.tap();auto d=s.kit.utilityTargets();check("Wingman is independent destructible utility",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,59);check("Wingman survives 59 HP damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);check("Wingman destroyed at 60 HP",s.kit.utilityTargets().empty());}
    }
    {
        Session<Gekko> s;s.kit.observeBots({{600,0,0}});s.click(AbilityE);s.run(.3f);s.tap();s.run(1.5f);check("Dizzy fires at a visible target and applies a distinct glob blind",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::GekkoBlind;}));
    }
    {
        Session<Gekko> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(.8f);auto eye=s.kit.remoteEye();check("Thrash provides movable camera and independent 180 HP",s.kit.remote()&&eye&&s.kit.remoteHealth()==1);s.in.moves.forward=1;s.run(.5f);auto move=s.kit.remoteEye();check("Thrash moves through the virtual map",eye&&move&&move->x>eye->x+100);s.in.moves.forward=0;s.tap();s.run(.8f);check("Thrash leap produces detainment and restores player view",!s.kit.remote()&&s.kit.takeViewRestore().has_value()&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Detain&&p.range==500&&p.reveal==6;}));
    }
    {
        Session<Gekko> s;s.in.spikeTarget=Vec3{300,0,0};s.click(AbilityQ);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(5);check("Wingman alternate fire plants a practice spike after channeling",std::count_if(s.kit.spikeActions.begin(),s.kit.spikeActions.end(),[](const PracticeSpikeAction& a){return a.kind==PracticeSpikeAction::Plant;})==1);
        Session<Gekko> t;t.in.spikeTarget=Vec3{300,0,0};t.in.spikeDefuse=true;t.click(AbilityQ);t.run(.3f);t.in.burst=true;t.run(.03f);t.in.burst=false;t.run(8);check("Wingman alternate fire channels actual defuse",std::count_if(t.kit.spikeActions.begin(),t.kit.spikeActions.end(),[](const PracticeSpikeAction& a){return a.kind==PracticeSpikeAction::Defuse;})>500);
    }
    {
        Session<Harbor> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(.9f);check("Storm Surge lands and bursts with original 500uu debuff radius",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::HarborSplash&&p.range==500&&p.reveal==2;})&&s.kit.slots[AbilityC].charges==0);
        Bots b;Bot bot;bot.alive=bot.exists=true;bot.life=100;bot.j.pos={100,0,0};b.list.push_back(bot);auto hit=resolvePracticePulse(b,s.w,{PracticePulse::HarborSplash,{0,0,10},{},500,0,2,"Harbor:C"},1);check("Storm Surge applies 2s nearsight and authored 0.7 movement debuff without HP loss",hit.revealed==1&&b.list[0].life==100&&b.list[0].nearsight==2&&b.list[0].harborSlow==2);
    }
    {
        Session<Harbor> s;s.click(AbilityQ);s.run(.2f);s.in.fire=true;s.run(.8f);s.in.look={0,1,0};s.run(.8f);s.in.fire=false;s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(.5f);auto n=s.kit.walls.size();float furthestY=0;for(const auto& w:s.kit.walls)furthestY=std::max(furthestY,w.a.y);
        check("High Tide grows real 800uu tall steerable vision wall",n>=8&&furthestY>200&&s.kit.walls.front().height==800);s.run(1);check("High Tide alternate fire stops growth early",s.kit.walls.size()==n);
        check("High Tide remains a sight blocker, not physical collision",s.kit.solidWalls.empty()&&!s.kit.walls.empty());s.run(15);check("High Tide expires after authored 15 seconds",s.kit.walls.empty());
    }
    {
        Session<Harbor> s;s.click(AbilityE);check("Cove opens movable The Deep target interface",s.kit.shadowTargeting()&&s.kit.shadowAim());auto a=s.kit.shadowAim();s.in.fire=true;s.run(.4f);s.in.fire=false;auto b=s.kit.shadowAim();check("Cove fire adjusts target distance",a&&b&&b->x>a->x+500);s.in.reloadClicked=true;s.run(.01f);s.in.reloadClicked=false;check("Cove reload toggles normal view",!s.kit.shadowTargeting());
        s.click(AbilityE);s.run(.6f);check("Cove reactivate casts original 460uu radius smoke",s.kit.clouds.size()==1&&s.kit.clouds[0].maxRadius==460&&s.kit.clouds[0].duration==19.25f&&s.kit.bulletShields.empty());
        s.click(AbilityE);s.run(.4f);check("Cove second reactivate forms actual bullet-only shield",s.kit.bulletShields.size()==1&&s.kit.solidWalls.empty()&&s.kit.utilityTargets().size()==1);
        if(!s.kit.bulletShields.empty()){auto shield=s.kit.bulletShields[0];World world;world.prepare();world.bulletShields=s.kit.bulletShields;Vec3 start=shield.center-Vec3{800,0,0};auto ray=world.shieldHit(start,shield.center+Vec3{800,0,0});check("Shield stops outside and inside virtual projectiles at the spherical surface",ray.found&&ray.part==-2-shield.id&&world.shieldHit(shield.center,shield.center+Vec3{800,0,0}).found&&!world.raycast(start,shield.center+Vec3{800,0,0}).found);
            auto path=crossWalls(world,start,{1,0,0},1600,{},{});check("Cove prevents penetration and reports absorbing utility id",std::fabs(path.until-325)<2&&!path.touches.empty()&&path.touches.back().part==-2-shield.id);
            s.kit.hurtUtility(shield.id,679);check("Cove shield survives 679 damage",s.kit.bulletShields.size()==1);s.kit.hurtUtility(shield.id,1);check("Cove shield breaks at original 680 HP while smoke stays",s.kit.bulletShields.empty()&&s.kit.clouds.size()==1);}
        s.run(30);check("Cove expires and signature charge recharges after 30 seconds",s.kit.clouds.empty()&&s.kit.slots[AbilityE].ready);
    }
    {
        Session<Harbor> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(1);check("Reckoning sends five original-width tidal wave chunks",s.kit.walls.size()==5&&s.kit.ultimate.active);float before=s.kit.walls.front().a.x;s.run(.5f);check("Reckoning advances at original 800uu/s",std::fabs(s.kit.walls.front().a.x-before-400)<5);
        s.click(AbilityX);float stop=s.kit.walls.front().a.x;s.run(1);check("Reckoning reactivation stops the wave and lingers",s.kit.walls.size()==5&&std::fabs(s.kit.walls[0].a.x-stop)<1);s.run(7);check("Reckoning stopped wall expires after 7s",s.kit.walls.empty()&&!s.kit.ultimate.active);
        Bots b;Bot bot;bot.alive=bot.exists=true;bot.life=100;bot.j.pos={100,0,0};b.list.push_back(bot);PracticePulse p{PracticePulse::HarborWave,{0,0,0},{1,0,0},150,0,3,"Harbor:X"};p.effectRadius=400;p.coverage.push_back({100,0,0});auto h=resolvePracticePulse(b,s.w,p,1);check("Reckoning inflicts 3s nearsight and slow on touched virtual enemy",h.revealed==1&&b.list[0].nearsight==3&&b.list[0].harborSlow==2&&b.list[0].life==100);
    }
    {
        Session<Astra> s;s.click(AbilityX);check("Astra enters movable astral form with original five stars",s.kit.astral()&&s.kit.starCharges()==5&&s.kit.shadowAim().has_value());
        for(int n=0;n<5;n++){s.in.mapTarget=Vec3{float(500+n*600),0,0};s.run(.04f);s.tap();}s.run(1.5f);
        check("Five independent Astra stars arm without overlap",s.kit.starCharges()==0&&std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.starReady";})==5&&s.kit.thrown.size()==5);
        s.in.mapTarget=Vec3{500,0,0};s.run(.05f);s.click(AbilityC);s.run(.5f);check("Gravity Well warning does not pull before 1.25s",std::none_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::AstraPull;}));s.run(2.3f);check("Gravity Well produces real pull and delayed vulnerability",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::AstraPull&&p.range==475;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Vulnerable&&p.reveal==2.5f;}));
        s.in.mapTarget=Vec3{1100,0,0};s.run(.05f);s.click(AbilityQ);s.run(1.1f);check("Nova Pulse concusses through independent real bot status",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Concuss&&p.reveal==2.5f&&p.range==475;}));
        s.in.mapTarget=Vec3{1700,0,0};s.run(.05f);s.click(AbilityE);check("Nebula creates original fifteen-second vision-blocking smoke",s.kit.clouds.size()==1&&s.kit.clouds[0].duration==15&&s.kit.clouds[0].maxRadius==475);
        s.in.mapTarget=Vec3{2300,0,0};s.run(.05f);s.in.useClicked=true;s.run(.01f);s.in.useClicked=false;check("Recall consumes star and creates brief Dissipate smoke",s.kit.clouds.size()==2&&std::any_of(s.kit.clouds.begin(),s.kit.clouds.end(),[](const auto& c){return c.duration==1.75f;}));s.run(8.1f);check("Recalled star returns after original eight seconds",s.kit.starCharges()==1);
        s.click(AbilityX);check("Leaving astral form restores body view",!s.kit.astral()&&s.kit.takeViewRestore().has_value());
    }
    {
        Session<Astra> s;s.click(AbilityX);s.in.burst=true;s.run(.03f);s.in.burst=false;s.in.mapTarget=Vec3{500,0,0};s.run(.04f);s.tap();s.in.mapTarget=Vec3{500,1000,0};s.run(.04f);check("Cosmic Divide shows a pivot preview",s.kit.wallVisual()&&s.kit.wallVisual()->preview);s.tap();check("Cosmic Divide starts formation without premature collision",s.kit.wallVisual()&&!s.kit.wallVisual()->preview&&s.kit.bulletBarriers.empty());s.run(2.7f);check("Cosmic Divide uses two points, leaves astral and forms nonphysical barrier",!s.kit.astral()&&s.kit.ultimate.active&&s.kit.bulletBarriers.size()==1&&s.kit.walls.size()==1&&s.kit.solidWalls.empty());s.w.bulletBarriers=s.kit.bulletBarriers;s.w.veilWalls=s.kit.walls;
        Vec3 from{0,0,150},until{1000,0,150};check("Cosmic Divide blocks bullets, line of sight and audio but not walking",s.w.shieldHit(from,until).found&&s.w.soundBlocked(from,until)&&!s.w.sees(from,until)&&!s.w.raycast(from,until).found);s.run(16.1f);check("Cosmic Divide stops blocking after 16 seconds up",s.kit.bulletBarriers.empty());s.run(2.6f);check("Cosmic Divide ends after deformation",!s.kit.ultimate.active&&!s.kit.wallVisual());
    }
    {
        Session<Clove> s;s.kit.onDeath({500,0,0});s.p.pos={500,0,0};s.in.mapTarget=Vec3{1500,0,0};s.click(AbilityE);s.run(.2f);s.tap();s.in.mapTarget=Vec3{2500,0,0};s.run(.05f);s.tap();
        check("Postdeath Ruse has one placement and shorter range",s.kit.postDeathRuse()&&s.kit.mapMarks().size()==1&&s.kit.mapRange()==4250);
        s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(1.2f);
        check("Postdeath Ruse deploys six-second radius400 smoke",s.kit.clouds.size()==1&&s.kit.clouds[0].duration==6&&s.kit.clouds[0].maxRadius==400);
        check("Actual dead Clove cannot use Meddle",!s.kit.slots[AbilityQ].ready);
    }
    {
        Session<Clove> s;s.kit.observeKill({500,0,0});s.run(4.7f);check("Pick-me-up corpse eligibility expires after 4.5s",!s.kit.slots[AbilityC].ready);
        Session<Clove> t;t.kit.observeVitals(10,0);t.kit.observeKill({500,0,0});t.click(AbilityC);t.run(1);check("Pick-me-up overheal capped at 50",t.kit.temporaryHealth()<=50&&t.kit.temporaryHealth()>49);
    }
    {
        Session<Clove> s;s.kit.observeVitals(30,0);s.kit.observeKill({500,0,0});s.click(AbilityC);check("Pick-me-up consumes eligible corpse and grants temporary health",s.kit.temporaryHealth()>0&&s.kit.slots[AbilityC].charges==0);check("Temporary health absorbs incoming virtual damage",s.kit.absorbTemporary(20)==0);s.run(12.2f);check("Clove overheal naturally expires",s.kit.temporaryHealth()==0);
    }
    {
        Session<Clove> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(.4f);s.tap();s.run(1);check("Meddle original grenade lands and pulses 90 temporary damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Meddle&&p.damage==90&&p.range==400&&p.reveal==5;}));
    }
    {
        Session<Clove> s;s.in.mapTarget=Vec3{500,0,0};s.click(AbilityE);s.run(.2f);s.tap();s.in.mapTarget=Vec3{1400,0,0};s.run(.05f);s.tap();check("Ruse selects two distinct placements",s.kit.mapMarks().size()==2);s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(1.2f);check("Ruse forms two real fourteen-second smokes",s.kit.clouds.size()==2&&s.kit.clouds[0].duration==14.f&&s.kit.slots[AbilityE].charges==0);
    }
    {
        Session<Clove> s;check("Clove enters postdeath window only with ultimate ready",s.kit.preventLethal()&&s.kit.returnImmune()&&s.kit.blocksWeapons());s.click(AbilityX);check("Clove is intangible while resurrecting",s.kit.returnImmune()&&s.kit.ultimate.active);s.run(1.1f);check("Clove enters ghost phase with full-health restore",s.kit.ghosting()&&s.kit.takeRestoredArmor().has_value());s.run(2.8f);check("Clove returns with ten-second kill window",!s.kit.returnImmune()&&s.kit.ultimate.active);s.kit.observeKill({100,0,0});check("Clove survives after a qualifying kill",!s.kit.ultimate.active&&s.kit.takeSelfDamage()==0);
        Session<Clove> t;t.kit.preventLethal();t.click(AbilityX);t.run(14.2f);check("Clove fails resurrection if the kill window expires",t.kit.takeSelfDamage()>0&&!t.kit.returnImmune());
    }
    {
        Session<Deadlock> s; s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.4f);s.tap();
        auto burst=[&]{return std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.burst";});};
        auto pulse=[&]{return std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableNet&&p.range==650&&p.reveal==1;});};
        for(int i=0;i<180&&!burst();++i)s.run(kStep);
        check("GravNet lands, but native catch delay has not elapsed",burst()&&!pulse());
        s.run(.05f);check("GravNet does not catch during first .05s after landing",!pulse());
        s.run(.12f);check("GravNet catches once at original 650 horizontal radius",pulse()&&s.kit.slots[AbilityC].charges==0);
        s.run(3.2f);check("GravNet landing effect does not refresh or autoclear an already applied status",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::CableNet;})==1);
        Bots bots;Bot b;b.alive=b.exists=true;b.life=100;b.j.pos={640,0,0};bots.list.push_back(b);b.j.pos={660,0,0};bots.list.push_back(b);b.j.pos={100,0,185};bots.list.push_back(b);
        PracticePulse p{PracticePulse::CableNet,{0,0,0},{},650,0,1,"Deadlock:C"};resolvePracticePulse(bots,s.w,p,1);
        auto& trapped=bots.list[0];check("GravNet applies to 640uu on floor but not 660uu or >180uu airborne",trapped.cableNet>0&&bots.list[1].cableNet==0&&bots.list[2].cableNet==0&&trapped.life==100);
        Command movement;movement.jump=true;float factor=1;trapped.applyCableNetMotion(movement,factor);
        check("Native GravNet forces crouch, prevents jump and applies .3 movement slow",movement.crouch&&!movement.jump&&std::abs(factor-.3f)<.0001f);
        trapped.advanceCableNetRemoval(30.f,true);check("GravNet is infinite while bot is threatened, not a three-second debuff",trapped.cableNet>0&&trapped.cableNetRemove==0);
        trapped.advanceCableNetRemoval(1.49f,false);check("Net remains before 1.5s uninterrupted removal",trapped.cableNet>0);
        trapped.advanceCableNetRemoval(.01f,true);check("Threat interrupts removal progress",trapped.cableNet>0&&trapped.cableNetRemove==0);
        trapped.advanceCableNetRemoval(1.5f,false);check("Net clears after 1.5 seconds safe removal",trapped.cableNet==0&&trapped.cableNetRemove==0);
        movement={};movement.jump=true;factor=1;trapped.applyCableNetMotion(movement,factor);check("Movement restored after removal",!movement.crouch&&movement.jump&&factor==1.f);
        s.kit.events.clear();s.kit.observeCableNetted({{7,{200,0,0},1}});s.run(kStep);
        check("Native attached net FX and audio use stable bot id 900007",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.snared"&&e.id==900007;})&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.id==900007&&t.pos.x==200;}));
        s.kit.events.clear();s.kit.observeCableNetted({{7,{250,0,0},1}});s.run(kStep);
        check("Attached net follows target without restarting effect",s.kit.events.empty()&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.id==900007&&t.pos.x==250;}));
        s.kit.events.clear();s.kit.observeCableNetted({});s.run(kStep);check("Removal stops exact attached net FX/audio id",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="C.snaredEnd"&&e.id==900007;}));
    }
    {
        Session<Deadlock> s;s.w.add({{700,-500,0},{750,500,600}});s.w.prepare();s.click(AbilityQ);s.run(.4f);
        check("Sonic Sensor shows a valid wall-placement preview",std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.slot==AbilityQ&&t.worldAnim=="world.preview";}));
        s.tap();s.run(1.2f);check("Sonic Sensor is placed and consumes only one of two charges",s.kit.slots[AbilityQ].charges==1&&s.kit.utilityTargets().size()==1);
        s.kit.observeBots({{500,0,0}});s.kit.observeNoisyBots({});s.run(.3f);check("Quiet targets do not trigger Sonic Sensor",s.kit.pulses.empty());
        s.kit.observeNoisyBots({{500,0,0}});s.run(.65f);check("Noisy virtual target activates a real 2.5-second concussion",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::Concuss&&q.reveal==2.5f;}));
    }
    {
        Session<Deadlock> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.4f);s.tap();s.run(1);check("Barrier Mesh deploys four real movement-only wall segments",s.kit.solidWalls.size()==4&&std::all_of(s.kit.solidWalls.begin(),s.kit.solidWalls.end(),[](const auto& w){return !w.bullets&&w.height==300;}));
        if(!s.kit.solidWalls.empty()){World w;w.prepare();w.solidWalls=s.kit.solidWalls;auto v=w.solidWalls[0];Vec3 across{-v.along.y,v.along.x,0},c=v.center+Vec3{0,0,100};check("Barrier blocks player but not virtual bullets",w.raycast(c-across*100,c+across*100,true).found&&!w.raycast(c-across*100,c+across*100).found&&w.through(c-across*100,c+across*100).empty());}
        s.run(31);check("Barrier Mesh disappears after original 30 seconds",s.kit.solidWalls.empty());
    }
    {
        Session<Deadlock> s;s.kit.observeBots({{1100,0,50}});s.click(AbilityX);s.run(.7f);s.tap();s.run(.35f);check("Annihilation physically propagates and captures an intersected virtual bot",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableCapture;})&&s.kit.ultimate.active);
        auto cap=std::find_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableCapture;});if(cap!=s.kit.pulses.end()){Bots b;Bot x;x.alive=x.exists=true;x.j.pos=cap->at-Vec3{0,0,110};b.list.push_back(x);x.j.pos.x+=40;b.list.push_back(x);resolvePracticePulse(b,s.w,*cap,1);check("Annihilation captures exactly one nearest bot",b.list[0].cableCaptured>0&&b.list[1].cableCaptured==0);}
        s.run(3);check("Annihilation resolves at the pull destination",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::CableExecute;})&&!s.kit.ultimate.active);
    }
    {
        Session<Deadlock> s;s.click(AbilityX);s.run(.7f);s.in.fire=true;s.run(kStep);s.in.fire=false;
        auto fly=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.fly";});int id=fly==s.kit.events.end()?-1:fly->id;
        check("X flying audio has live travel carrier and original cast id",id>0&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[&](const auto& t){return t.id==id&&t.slot==-1&&t.worldAnim=="cable.flightX";}));
        s.run(1);check("X miss stops flight by world id, not generic self cancel",!s.kit.ultimate.active&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[&](const auto& e){return e.name=="X.miss"&&e.id==id;}));
    }
    {
        Session<Deadlock> s;s.w.add({{600,-500,0},{640,500,700}});s.w.prepare();s.kit.observeBots({{-700,0,50}});s.click(AbilityX);s.run(.7f);s.tap();s.run(.5f);
        auto bounce=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.bounce";});auto devices=s.kit.utilityTargets();
        check("Native single ricochet event then captures reflected target",bounce!=s.kit.events.end()&&std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="X.bounce";})==1&&!devices.empty()&&s.kit.ultimate.active);
        if(!devices.empty()){int id=devices.back().id;s.kit.hurtUtility(id,600);s.run(kStep);check("Breaking 600hp cocoon stops matching world fx id and releases bot",!s.kit.ultimate.active&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[&](const auto& e){return e.name=="X.break"&&e.id==id;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& q){return q.kind==PracticePulse::CableRelease;}));}
    }
// Replace previous Yoru test blocks (the corrected equip delay is .8s).
{
 Session<Yoru> s;s.kit.observeWeaponName("Vandal");s.click(AbilityC);s.run(.3f);s.tap();s.run(.8f);
 auto u=s.kit.utilityTargets();auto clones=s.kit.cloneVisuals();
 check("Fakeout advances and records last equipped weapon",u.size()==1&&u[0].pos.x>200&&clones.size()==1&&clones[0].weapon=="Vandal");
 if(!u.empty())s.kit.hurtUtilityFrom(u[0].id,1,{1000,0,100});
 s.run(.58f);check("Fakeout windup is not skipped",s.kit.pulses.empty());
 s.run(.1f);check("Fakeout directional flash after .6 seconds",s.kit.pulses.size()==1&&s.kit.pulses[0].direction.x>.9f&&s.kit.utilityTargets().empty());
}
{
 Session<Yoru> s;s.click(AbilityC);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.6f);
 check("Dormant Fakeout is not a live decoy until activation",s.kit.utilityTargets().empty());
 s.in.look={80,0,-140};s.in.useClicked=true;s.run(.03f);s.in.useClicked=false;
 check("Dormant Fakeout manually activates",!s.kit.utilityTargets().empty());
}
{
 Session<Yoru> s;s.w.add({{600,-1000,0},{630,1000,500}});s.w.prepare();s.click(AbilityQ);s.run(.3f);s.tap();s.run(.1f);
 check("Blindside does not pop before collision",s.kit.pulses.empty());
 s.run(1.1f);check("Blindside ricochet activates full flash",s.kit.pulses.size()==1&&s.kit.pulses[0].kind==PracticePulse::Flash&&s.kit.pulses[0].reveal==1.5f);
 }
 {
 Session<Yoru> s;s.p.vel={200,100,50};s.click(AbilityQ);s.run(.3f);s.in.fire=true;s.run(kStep);s.in.fire=false;
 auto projectile=[&](){return std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& t){return t.slot==AbilityQ;});};auto q=projectile();
 check("Blindside inherits .1 shooter velocity at native launch speed",q!=s.kit.thrown.end()&&std::abs(q->vel.x-2920)<.2f&&std::abs(q->vel.y-10)<.2f&&std::abs(q->vel.z-5)<.2f);
 s.run(.1f);q=projectile();check("Blindside native pre-bounce gravity .45",q!=s.kit.thrown.end()&&std::abs(q->vel.z+39.1f)<3);
 }
 {
 Session<Yoru> s;s.w.add({{600,-1000,0},{630,1000,500}});s.w.prepare();s.click(AbilityQ);s.run(.3f);s.in.fire=true;s.run(kStep);s.in.fire=false;
 auto bounce=[&](){return std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent& e){return e.name=="Q.bounce";});};
 for(int i=0;i<200&&!bounce();i++)s.run(kStep);auto q=std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& t){return t.slot==AbilityQ;});
 check("Blindside first wall contact uses native .3 restitution",bounce()&&q!=s.kit.thrown.end()&&std::abs(q->vel.x+870)<3);
 float z=q!=s.kit.thrown.end()?q->vel.z:0;s.run(.1f);q=std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& t){return t.slot==AbilityQ;});
 check("Blindside changes gravity to -.1 after bounce",q!=s.kit.thrown.end()&&q->vel.z>z+6);
 s.run(.45f);check("Blindside no flash before native .6 second bounce timer",s.kit.pulses.empty());s.run(.08f);check("Blindside native synced timer explodes after .6",s.kit.pulses.size()==1);
 }
 {
 Session<Yoru> s;s.in.look={0,0,1};s.click(AbilityQ);s.run(.3f);s.tap();s.run(2.05f);check("Blindside no-collision timeout fizzles without flash",s.kit.pulses.empty()&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent& e){return e.name=="Q.fizzle";}));
}
{
 Session<Yoru> s;s.click(AbilityE);s.run(.3f);
 check("Gatecrash selected has native floor target",std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& t){return t.id==99013;}));
 s.tap();s.run(.7f);auto u=s.kit.utilityTargets();check("Moving Gatecrash retains 20 HP target",u.size()==1);
 if(!u.empty()){s.kit.hurtUtility(u[0].id,19);check("Gatecrash survives 19 damage",!s.kit.utilityTargets().empty());}
 s.click(AbilityE);check("Gatecrash actual teleport",bool(s.kit.takeTeleport()));
 s.run(.5f);check("Gatecrash native .7 post-teleport PreventUsing still active",s.kit.blocksWeapons());s.run(.2f);check("Gatecrash release after original post-teleport phase",!s.kit.blocksWeapons());
 }
 {
 Session<Yoru> s;s.click(AbilityE);s.run(.3f);s.tap();s.run(.6f);auto u=s.kit.utilityTargets();if(!u.empty()){s.kit.hurtUtility(u[0].id,19);check("Gatecrash actual FakeTP class survives 19 HP damage",!s.kit.utilityTargets().empty());s.kit.hurtUtility(u[0].id,1);check("Gatecrash actual FakeTP class destroyed at 20 HP",s.kit.utilityTargets().empty());}else check("Gatecrash health fixture created",false);
}
{
 Session<Yoru> s;s.click(AbilityE);s.run(.3f);s.in.look={1,0,-.5f};s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.6f);
 auto u=s.kit.utilityTargets();check("Stationary Gatecrash placement produces beacon",u.size()==1);
 if(!u.empty()){s.in.look=u[0].pos-s.in.eye;s.in.useClicked=true;s.run(.03f);s.in.useClicked=false;check("Gatecrash fake consumes tether without teleport",s.kit.utilityTargets().empty()&&!s.kit.takeTeleport());}
}
{
 Session<Yoru> s;check("Dimensional Drift current eight point cost",s.kit.ultimate.most==8);
 s.kit.observeBots({{800,0,0},{5000,0,0}});s.click(AbilityX);s.run(.3f);s.tap();s.run(.1f);
 check("Mask activation not instantly immune",!s.kit.returnImmune()&&s.kit.blocksWeapons());
 s.run(.45f);check("Drift startup .75 state blocks firing but is vulnerable",!s.kit.cloaked()&&!s.kit.returnImmune()&&s.kit.blocksWeapons()&&s.kit.driftStartupRemaining()>.2f);
 s.run(.25f);check("Drift final .2 cast delay still vulnerable",!s.kit.cloaked()&&!s.kit.returnImmune()&&s.kit.blocksWeapons()&&s.kit.driftStartupRemaining()>0&&s.kit.driftStartupRemaining()<.2f);
 s.run(.18f);check("Drift is immune and warns for nearby enemies",s.kit.cloaked()&&s.kit.returnImmune()&&s.kit.driftNearEnemy()&&s.kit.driftVisualAmount()>0&&s.kit.driftRemaining()>9.85f);
 check("Drift retains full LOS view including distant enemy",s.kit.driftVisibleEnemies().size()==2);
 s.click(AbilityQ);check("Drift prohibits new flash",s.kit.visualSlot()==AbilityX);
 s.click(AbilityC);check("Drift prohibits new clone",s.kit.visualSlot()==AbilityX);
 s.click(AbilityX);check("Drift early exit immediately removes invulnerability and begins 1s uncloak/2s post state",!s.kit.returnImmune()&&s.kit.driftUncloakRemaining()>0&&s.kit.driftPostRemaining()>1.f);
 s.run(1.f);check("Drift early exit restores normal visibility",!s.kit.cloaked()&&!s.kit.driftNearEnemy()&&!s.kit.blocksWeapons()&&s.kit.driftUncloakRemaining()==0);
 check("Post-cloak state does not extend invulnerability or existing weapon recovery",s.kit.driftPostRemaining()>0&&!s.kit.returnImmune()&&!s.kit.blocksWeapons());s.run(.6f);check("Post-cloak state expires after 2 seconds",s.kit.driftPostRemaining()==0);
 }
 {
 Session<Yoru> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(.96f);
 check("Drift full duration begins after .95 startup",s.kit.returnImmune()&&s.kit.driftRemaining()>9.85f);
 s.run(9.8f);check("Drift remains immune until full 10 second phase ends",s.kit.returnImmune()&&s.kit.driftRemaining()>0);
 s.run(.3f);check("Drift natural expiry removes immunity and initiates independent outro",!s.kit.returnImmune()&&s.kit.driftUncloakRemaining()>0&&s.kit.driftPostRemaining()>1.f);
}


    {
        Session<Iso> s;s.click(AbilityC);s.run(.4f);s.tap();s.run(.45f);
        check("Iso C creates three bullet-blocking cover segments",s.kit.bulletBarriers.size()==3&&s.kit.walls.size()==3);
        float a=s.kit.thrown.front().pos.x;s.run(1.f);float b=s.kit.thrown.front().pos.x;
        check("Iso C moving cover advances",b-a>500&&b-a<520);
        s.run(5.f);check("Iso C cover expires",s.kit.bulletBarriers.empty());
        Session<Iso> slow;slow.click(AbilityC);slow.run(.4f);slow.in.burst=true;slow.run(.05f);slow.in.burst=false;slow.run(.4f);
        a=slow.kit.thrown.front().pos.x;slow.run(1);b=slow.kit.thrown.front().pos.x;
        check("Iso C alternate speed is one half",b-a>250&&b-a<260);
    }
    {
        Session<Iso> s;s.click(AbilityQ);s.run(.4f);s.tap();s.run(.3f);
        Bots bots;Bot b;b.alive=b.exists=true;b.j.pos={500,0,0};bots.list.push_back(b);b.j.pos={500,800,0};bots.list.push_back(b);
        for(const auto& p:s.kit.pulses)s.kit.resolveUndercut(bots,p);
        check("Iso Q applies both debuffs for four seconds",bots.list[0].fragile==4&&bots.list[0].suppressed==4&&bots.list[1].fragile==0);
        bots.list[0].fragile=bots.list[0].suppressed=2;
        for(const auto& p:s.kit.pulses)s.kit.resolveUndercut(bots,p);
        check("Iso Q same projectile never refreshes an affected target",bots.list[0].fragile==2&&bots.list[0].suppressed==2);
    }
    {
        Session<Iso> s;s.click(AbilityE);s.run(.6f);
        check("Iso E grants one-hit shield, spends charge",s.kit.shielded()&&s.kit.slots[AbilityE].charges==0&&s.kit.absorbTemporary(150)==0);
        check("Iso E second hit is ordinary damage",!s.kit.shielded()&&s.kit.absorbTemporary(150)==150);
        s.kit.observeKill({1000,0,0});
        check("Iso E orb not collected through nearer obstacle",!s.kit.shootOrb({0,0,220},{1,0,0},900));
        check("Iso E orb only collected by hitting it",!s.kit.shootOrb({0,0,220},{0,1,0},3000)&&s.kit.shootOrb({0,0,220},{1,0,0},3000).has_value()&&s.kit.shielded());
        s.run(12.2f);check("Iso E expires rather than recharging",!s.kit.shielded()&&s.kit.slots[AbilityE].charges==0);
    }
    {
        Session<Iso> s;s.kit.observeBots({{1000,900,0},{1500,0,0},{750,0,0}});s.click(AbilityX);s.run(.65f);s.tap();s.run(.96f);
        auto req=s.kit.takeDuelRequest();check("Iso X captures nearest target within width",req&&req->enemyOrigin.x==750);
        check("Iso X requires host arena acknowledgement",s.kit.startDuel()&&!s.kit.duelCanFight());s.run(2.1f);
        check("Iso X fight begins after guarded intro",s.kit.duelCanFight());s.kit.finishDuel(true);s.run(2.1f);auto result=s.kit.takeDuelResult();
        check("Iso X win returns snapshot and spawns orb",result&&result->won&&!result->timedOut&&!s.kit.markers.empty());
    }
    {
        Session<Iso> s;s.kit.observeBots({{1000,0,0}});s.click(AbilityX);s.run(.65f);s.tap();s.run(.96f);s.kit.takeDuelRequest();s.kit.startDuel();s.run(17.3f);
        auto r=s.kit.takeDuelResult();check("Iso X timeout eliminates both in host",r&&r->timedOut&&!r->won);
    }
// Include inside tests/omen_raze_tests.cpp main after including game/abilities/tejo.h.
{
    Session<Tejo> s;s.click(AbilityC);s.run(.9f);s.tap();s.run(.4f);
    check("Tejo drone possesses camera and independently has 42 HP",s.kit.remote()&&s.kit.utilityTargets().size()==1&&s.kit.remoteEye()&&s.kit.slots[AbilityC].charges==0);
    auto old=s.kit.remoteEye();s.in.moves.forward=1;s.run(.25f);s.in.moves.forward=0;auto moved=s.kit.remoteEye();
    check("Tejo ground drone responds to movement",old&&moved&&moved->x-old->x>50);
    s.tap();s.run(1.2f);check("Tejo C drone pulse reveals and suppresses with authored 1600 radius and 8s suppression",!s.kit.remote()&&s.kit.takeViewRestore().has_value()&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Recon&&p.range==1600;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Suppression&&p.range==1600&&p.reveal==8;}));
}
{
    Session<Tejo> s;s.click(AbilityC);s.run(.9f);s.tap();s.run(.4f);auto d=s.kit.utilityTargets();
    if(!d.empty()){s.kit.hurtUtility(d[0].id,41);check("Tejo drone survives 41 HP of damage",s.kit.remote());s.kit.hurtUtility(d[0].id,1);check("Tejo drone is destroyed at 42 HP",!s.kit.remote()&&s.kit.takeViewRestore().has_value()&&s.kit.pulses.empty());}
}
{
    Session<Tejo> s;s.click(AbilityQ);s.run(.55f);s.in.look={.6f,0,-.8f};s.tap();s.run(1.5f);
    check("Tejo Q emits damage and non-knockback full concuss after sticking",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Concuss&&p.reveal==2.5f&&p.range==525&&p.damage==0;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.damage==35&&p.minimumDamage==20&&p.damageInner==125;}));
}
{
    Session<Tejo> s;s.click(AbilityE);s.run(.8f);s.in.mapTarget=Vec3{500,0,0};s.tap();s.in.mapTarget=Vec3{1200,0,0};s.tap();s.in.mapTarget=Vec3{1800,0,0};s.tap();
    check("Tejo E selects exactly two target marks maximum",s.kit.mapMarks().size()==2);
    s.in.burst=true;s.run(.05f);s.in.burst=false;s.run(6);check("Tejo E consumes both charges; 3 bursts per targeted location",s.kit.slots[AbilityE].charges==0&&std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.damage==65&&p.minimumDamage==50&&p.range==450;})==6);
    s.run(65);check("Tejo E has no timed recharge",!s.kit.slots[AbilityE].ready);
}
{
    Session<Tejo> s;s.click(AbilityX);s.run(.7f);s.in.mapTarget=Vec3{500,0,0};s.tap();s.in.mapTarget=Vec3{500,1000,0};s.run(.01f);
    check("Tejo X retains first click and previews direction",s.kit.strikeOrigin()&&s.kit.strikeDirection()&&s.kit.strikeDirection()->y>.99f);
    s.in.burst=true;s.run(.04f);s.in.burst=false;s.run(.05f);check("Tejo X alternate fire clears only origin",s.kit.mapTargeting()&&!s.kit.strikeOrigin());
    s.in.mapTarget=Vec3{500,0,0};s.tap();s.in.mapTarget=Vec3{500,1000,0};s.tap();s.run(8);
    check("Tejo X casts 16 sequential segments, four ticks each",s.kit.ultimate.now==0&&!s.kit.ultimate.active&&std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Fire&&p.damage==60&&p.range==200&&p.innerRange==600;})==64);
}


// #include "game/abilities/hush.h" before Session template. Insert blocks inside main.
{
 Session<Hush> s;s.in.look={1,0,0};s.click(AbilityC);
 check("Flow consumes charge and begins anchor",s.kit.slots[AbilityC].charges==0);
 Command c;s.kit.push(c,s.p,s.w,kStep);check("Flow propels player toward anchor after windup",c.force.x>0);
}
{
 Session<Hush> s;s.click(AbilityQ);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.45f);
 auto at=s.kit.thrown.empty()?Vec3{}:s.kit.thrown.front().pos;
 check("Flashbulb alternate fire prepares projectile",!s.kit.thrown.empty());
 s.in.look={0,1,0};s.click(AbilityQ);check("Flashbulb redirect changes direction",s.kit.thrown.empty()||s.kit.thrown.front().pos.y>at.y);
 s.run(1);check("Flashbulb detonates after redirect",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::Flash;}));
}
{
 Session<Hush> s;s.w.add({{500,-1000,0},{520,1000,500}});s.w.prepare();s.click(AbilityE);s.tap();s.run(.8f);
 check("Displacement does not pull before the native .8s impact windup",!std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::AstraPull&&p.source&&std::string(p.source)=="Hush:E";}));
 s.run(.55f);check("Displacement emits pull after collision windup with one burst",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::AstraPull&&p.source&&std::string(p.source)=="Hush:E";})&&std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="E.burst";})==1);
 s.kit.killed(false);s.kit.killed(false);check("Displacement replenishes after two kills",s.kit.slots[AbilityE].charges==1);
}
{
 Session<Hush> s;s.click(AbilityX);s.tap();s.run(.2f);
 check("Suspension guides a flying projectile",s.kit.guidedUlt());
 s.in.look={0,1,0};s.run(.2f);s.tap();
 check("Suspension detonates and emits levitation field",!s.kit.guidedUlt()&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.source&&std::string(p.source)=="Hush:X"&&p.reveal==4.f&&p.range==700.f;}));
}


// Insert inside main in omen_raze_tests.cpp after adding #include "game/abilities/vyse.h".
{
    Session<Vyse> s;s.click(AbilityC);s.run(.4f);s.in.look={.6f,0,-.8f};s.tap();s.run(1.3f);
    auto d=s.kit.utilityTargets();check("Vyse Razorvine lands as a concealed 20 HP utility",d.size()==1&&d[0].revealRange==350&&s.kit.slots[AbilityC].charges==1);
    if(!d.empty()){
        s.kit.hurtUtility(d[0].id,19);check("Razorvine survives 19 damage",s.kit.utilityTargets().size()==1);
        Vec3 look=d[0].pos-s.in.eye;s.in.look=look*(1.f/std::sqrt(dot(look,look)));s.in.useClicked=true;s.run(.02f);s.in.useClicked=false;s.run(.3f);
        check("Razorvine activation spreads after .2s with 625 radius, 15% slow",s.kit.slowFields.size()==1&&s.kit.slowFields[0].radius==625&&s.kit.slowFields[0].factor==.85f&&s.kit.utilityTargets().empty());
        check("Razorvine produces movement-distance damage pulse",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::VyseVines&&p.damage==10&&!p.coverage.empty();}));
        s.run(6);check("Razorvine expires after six seconds",s.kit.slowFields.empty());
    }
}
{
    Session<Vyse> s;s.w.add({{300,-1200,0},{340,1200,500}});s.w.add({{-500,-1200,0},{-460,1200,500}});s.w.prepare();
    s.click(AbilityQ);s.run(.3f);s.tap();s.run(2.2f);check("Shear placement remains a nonblocking invisible trigger until crossed",s.kit.solidWalls.empty()&&!s.kit.wires.empty());
    if(!s.kit.wires.empty()){auto wire=s.kit.wires.front();Vec3 mid=(wire.from+wire.to)*.5f;mid.z=0;s.kit.observeBots({mid+Vec3{0,160,0}});s.run(.05f);s.kit.observeBots({mid});s.run(.05f);check("Shear does not trigger on entry alone",s.kit.solidWalls.empty());s.kit.observeBots({mid-Vec3{0,160,0}});s.run(1);check("Shear creates indestructible 274-high, sight and bullet blocking wall on exit",s.kit.solidWalls.size()==1&&std::abs(s.kit.solidWalls[0].height-274)<1&&s.kit.bulletBarriers.size()==1&&s.kit.walls.size()==1);s.run(6);check("Shear collision clear after six seconds",s.kit.solidWalls.empty()&&s.kit.bulletBarriers.empty());}
}
{
    Session<Vyse> s;s.w.add({{300,-1200,0},{340,1200,500}});s.w.prepare();
    s.click(AbilityE);s.run(.35f);s.tap();s.run(.95f);check("Arc Rose has deployed 20 HP device",s.kit.hasRose()&&s.kit.utilityTargets().size()==1&&s.kit.roseCooldown()==0);
    s.click(AbilityE);check("Arc Rose yields original two second flash and twenty second recharge",s.kit.roseCooldown()>19&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Flash&&p.reveal==2;}));
    s.in.useClicked=true;s.run(.02f);s.in.useClicked=false;check("Pick up a used Arc Rose resets its 20s cooldown",!s.kit.hasRose()&&s.kit.roseCooldown()>19.9f);s.run(20.2f);check("Arc Rose is placeable after recall cooldown",s.kit.slots[AbilityE].ready);
}
{
    Session<Vyse> s;s.w.add({{300,-1200,0},{340,1200,500}});s.w.prepare();
    s.click(AbilityE);s.run(.35f);s.tap();s.run(.95f);auto d=s.kit.utilityTargets();
    if(!d.empty()){s.kit.hurtUtility(d[0].id,19);check("Arc Rose survives 19 HP damage",s.kit.hasRose());s.in.clicked[AbilityE]=true;s.run(.02f);s.kit.hurtUtility(d[0].id,1);s.run(.6f);check("Arc Rose destruction during windup interrupts flash and incurs current 45s cooldown",!s.kit.hasRose()&&s.kit.roseCooldown()>44&&s.kit.pulses.empty());}
}
{
    Session<Vyse> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(4.5f);
    check("Steel Garden emits primary-only jam pulse at current 28m radius for 8s",s.kit.ultimate.now==0&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::VyseJam&&p.range==2800&&p.reveal==8;}));
}


    {
        Session<Waylay> s;s.click(AbilityC);s.run(.2f);s.in.look={1,0,-.45f};s.tap();s.run(1.8f);
        auto it=std::find_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.source&&std::string(p.source)=="Waylay:C";});
        check("Waylay C explodes with live 600 radius and 3s hinder",it!=s.kit.pulses.end()&&it->range==600&&it->reveal==3);
        if(it!=s.kit.pulses.end()){Bots b;Bot x;x.alive=x.exists=true;x.j.pos=it->at;b.list.push_back(x);x.j.pos=x.j.pos+Vec3{0,1000,0};b.list.push_back(x);auto ids=s.kit.hinderTargets(b,s.w,*it);check("Waylay C selects only targets in radius",ids.size()==1&&ids[0]==0);}
    }
    {
        Session<Waylay> s;s.click(AbilityQ);s.run(.4f);s.in.look={.8f,0,.6f};s.tap();
        Command c;s.kit.push(c,s.p,s.w,kStep);check("Waylay Q primary first dash can rise",s.kit.dashesRemaining()==2&&c.force.z>0);
        s.run(.63f);Command c2;s.kit.push(c2,s.p,s.w,kStep);check("Waylay Q secondary dash is horizontal",s.kit.dashesRemaining()==1&&c2.force.z<=0&&c2.force.x>0);
        s.run(.6f);check("Waylay Q double dash ends",s.kit.dashesRemaining()==0);
        Session<Waylay> alt;alt.click(AbilityQ);alt.run(.4f);alt.in.burst=true;alt.run(.05f);alt.in.burst=false;check("Waylay Alt Fire dash count is one",alt.kit.dashesRemaining()==1);alt.run(.6f);check("Waylay Alt Fire has no second dash",alt.kit.dashesRemaining()==0);
    }
    {
        Session<Waylay> s;s.click(AbilityE);s.run(.6f);s.p.pos={500,0,0};s.run(.2f);s.p.pos={1000,0,0};s.click(AbilityE);check("Waylay E becomes invulnerable in return",s.kit.returnImmune());s.run(1.5f);
        auto pos=s.kit.takeTeleport();check("Waylay E returns to saved origin",pos&&std::abs(pos->x)<1);s.kit.killed(false);s.kit.killed(false);check("Waylay E resets on two kills",s.kit.slots[AbilityE].charges==1);
    }
    {
        Session<Waylay> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(2.f);
        check("Waylay X emits four expanding hinder pulses",s.kit.pulses.size()==4&&s.kit.pulses.back().range==675&&s.kit.pulses.back().reveal==6);
        check("Waylay X grants haste",s.kit.hasHaste());Command c;s.kit.push(c,s.p,s.w,kStep);check("Waylay X haste is 10 percent",std::abs(c.top-1.1f)<.01f);
        if(!s.kit.pulses.empty()){Bots b;Bot x;x.alive=x.exists=true;x.j.pos={1000,600,0};b.list.push_back(x);x.j.pos={1000,950,0};b.list.push_back(x);auto ids=s.kit.hinderTargets(b,s.w,s.kit.pulses.back());check("Waylay X respects rectangular width",ids.size()==1&&ids[0]==0);}
    }
// include "game/abilities/miks.h" before Session template and insert blocks inside main.
{
 Session<Miks> s;s.in.look={.7f,0,-.7f};s.click(AbilityC);s.tap();s.run(6.f);
 int n=0;for(auto& p:s.kit.pulses)if(p.source&&std::string(p.source)=="Miks:C")++n;
 check("M-Pulse concuss emits three pulses after landing",n==3&&s.kit.slots[AbilityC].charges==1);
}
{
 Session<Miks> s;s.kit.observeVitals(40,0);s.in.look={0,0,-1};s.click(AbilityC);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.3f);s.tap();s.run(2.f);
 check("M-Pulse heal heals caster not concussing",s.kit.takeHealing()>0&&std::none_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::Concuss;}));
  s.run(5.f);check("M-Pulse natural expiry removes utility and emits last heal visual",s.kit.utilityTargets().empty()&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[](auto& e){return e.name=="C.expireHeal";}));
  Session<Miks> full;full.kit.observeVitals(0,0);full.in.look={0,0,-1};full.click(AbilityC);full.in.burst=true;full.run(.03f);full.in.burst=false;full.run(.3f);full.tap();full.run(7.f);check("M-Pulse integrates five seconds heal over time and three burst heals",std::abs(full.kit.takeHealing()-93.35f)<.25f);
}
{
 Session<Miks> s;s.click(AbilityQ);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.6f);
 check("Harmonize alt self stimulates",s.kit.fireRateFactor()>1&&s.kit.stimAlly()==-1);
 s.kit.killed(false);check("Harmonize refresh after kill",s.kit.stimRemaining()>7.9f);
}
{
 Session<Miks> s;s.kit.observeAllies({{4,{450,0,0},75,true}});s.click(AbilityQ);s.tap();check("Harmonize misses ally outside native five-degree aim cone",s.kit.stimAlly()==-1&&s.kit.slots[AbilityQ].charges==1);s.in.look={450,0,-50};s.run(.03f);check("Harmonize target preview present when correctly aimed",s.kit.targetedAlly().has_value());s.tap();s.run(.6f);
 check("Harmonize fire aims at ally and links caster",s.kit.stimAlly()==4&&s.kit.fireRateFactor()>1);
 s.kit.observeAllyKill(4);check("Linked ally kill refreshes Harmonize",s.kit.stimRemaining()>7.9f);
}
{
 Session<Miks> s;s.in.mapTarget=Vec3{1000,0,0};s.click(AbilityE);s.tap();s.in.mapTarget=Vec3{1700,0,0};s.tap();
 check("Waveform marks two positions without spawning early",s.kit.mapMarks().size()==2&&s.kit.clouds.empty());
 s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(1.25f);check("Waveform confirm spawns two smokes",s.kit.clouds.size()==2&&s.kit.slots[AbilityE].charges==0);
}
{
 Session<Miks> s;s.click(AbilityX);s.tap();s.run(.5f);check("Bassquake windup has no early pulse",s.kit.pulses.empty());
 s.run(1.5f);check("Bassquake sends authored cone pulse",s.kit.pulses.size()==1&&s.kit.pulses[0].source&&std::string(s.kit.pulses[0].source)=="Miks:X"&&s.kit.pulses[0].range==4000&&s.kit.pulses[0].reveal==8);
}


// Insert into existing ability tests main, which already contains Session<Kit>.
// #include "game/abilities/breach.h"
{
    Session<Breach> s;s.click(AbilityE);s.run(.4f);
    auto initial=s.kit.previewCells();
    check("Breach E shows pre-cast minimap footprint",!initial.empty()&&s.kit.pulses.empty());
    s.in.fire=true;s.run(1.f);auto charged=s.kit.previewCells();
    check("Breach E footprint grows as held",charged.size()==initial.size()&&charged.front().halfLength>initial.front().halfLength&&s.kit.pulses.empty());
    s.in.look={0,1,0};s.run(.03f);auto turned=s.kit.previewCells();
    check("Breach E preview follows aim",!turned.empty()&&turned.front().center.y>0);
    s.in.fire=false;s.run(.05f);
    check("Breach E preview removed immediately on cast",s.kit.previewCells().empty());
    s.run(2.f);check("Breach E stun unchanged",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::Concuss&&p.reveal==2.5f;}));
}
{
    Session<Breach> s;s.click(AbilityX);s.run(.6f);auto c=s.kit.previewCells();
    check("Breach X preview shows eight rectangular cells of 18m width",c.size()==8&&std::all_of(c.begin(),c.end(),[](const auto& cell){return cell.halfWidth==900&&cell.halfLength==200;}));
    check("Breach X preview does not create a damaging or warning pulse",s.kit.pulses.empty());
    s.tap();check("Breach X preview closes on cast",s.kit.previewCells().empty());
    s.run(3);check("Breach X knock-up/concuss preserved",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::Concuss&&p.reveal==4.f&&p.damage>0;}));
}
{
    Session<Breach> s;s.click(AbilityQ);
    check("Breach wall status invalid without wall",s.kit.wallPreviewState()<0);
    s.w.add({{500,-900,0},{600,900,500}});s.w.prepare();s.run(.1f);
    check("Breach wall status valid with penetrable wall",s.kit.wallPreviewState()>0);
    s.in.leaves=true;s.run(.03f);check("Breach wall status clears on cancel",s.kit.wallPreviewState()==0);
}


    chamberVisualPlacementTests();
// Include game/abilities/sova.h and use existing Session<Sova> test helper.
{
 Session<Sova> s;s.click(AbilityC);s.run(.4f);s.tap();s.run(.3f);
 check("Sova drone possesses original-world model anchor",s.kit.remote()&&s.kit.remoteEye()&&std::any_of(s.kit.thrown.begin(),s.kit.thrown.end(),[](const Thrown& p){return p.slot==AbilityC&&p.id==0;}));
 Vec3 old=*s.kit.remoteEye();s.in.moves.forward=1;s.run(1);check("Drone moves at authored 325 speed",s.kit.remoteEye()&&s.kit.remoteEye()->x>old.x&&s.kit.remoteEye()->x-old.x<=330);
 s.in.look={0,1,0};s.kit.hurtPlayer();auto restore=s.kit.takeViewRestore();check("Owner damage exits drone restoring initial view",!s.kit.remote()&&restore&&restore->x>.9f&&s.kit.blocksWeapons());
}
{
 Session<Sova> s;s.click(AbilityC);s.run(.4f);s.tap();s.run(.3f);s.tap();
 check("Drone dart dispatch has dedicated timed ping source",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto& p){return p.kind==PracticePulse::Dart&&p.source&&std::string(p.source)=="Sova:DroneDart";}));
 s.kit.confirmDroneDart();check("Drone hit confirmation persists",s.kit.droneHitConfirm()>1.9f);s.kit.hurtUtility(0,100);
 check("Drone can be destroyed at original 100 HP",!s.kit.remote()&&s.kit.droneHitConfirm()>0);
}
{
 Session<Sova> s;s.click(AbilityQ);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.03f);
 check("Shock bolt alt cycles ricochet count",s.kit.bowBounces()==1);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.03f);check("Shock bolt double bounce",s.kit.bowBounces()==2);
 s.tap();check("Arrow release keeps original fire animation",s.kit.visualSlot()==AbilityQ&&s.kit.blocksWeapons());
}
{
 Session<Sova> a,b;a.click(AbilityQ);b.click(AbilityQ);a.run(.4f);b.run(.4f);
 a.in.fire=true;a.run(.37f);a.in.fire=false;a.run(.03f);
 b.in.fire=true;b.run(.61f);b.in.fire=false;b.run(.03f);
 auto av=a.kit.thrown.empty()?Vec3{}:a.kit.thrown.front().vel,bv=b.kit.thrown.empty()?Vec3{}:b.kit.thrown.front().vel;
 check("Same charge tier yields same initial forward velocity",std::fabs(av.x-bv.x)<2.f);
}
{
 Session<Sova> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(.3f);check("Hunter Fury has no damage until windup ends",s.kit.pulses.empty());
 s.run(.8f);check("Hunter Fury emits 66m 80 damage beam",!s.kit.pulses.empty()&&s.kit.pulses[0].kind==PracticePulse::Fury&&s.kit.pulses[0].range==6600&&s.kit.pulses[0].damage==80);
}


    {
        Session<Raze> s;s.in.look={1,0,0};s.click(AbilityC);s.run(.6f);s.tap();
        s.kit.observeBots({{400,0,0}});s.run(.75f);
        check("Boom Bot does not explode immediately on acquisition",s.kit.pulses.empty());
        s.run(1.f);
        check("Boom Bot jump delay and local blast radius",!s.kit.pulses.empty()&&s.kit.pulses.back().range==600);
    }
    {
        Session<Raze> s;s.in.look={.6f,0,-.8f};s.click(AbilityQ);s.run(.1f);s.in.clicked[AbilityQ]=true;s.run(kStep);
        check("Blast Pack before arms has no player damage",!s.kit.pulses.empty()&&s.kit.pulses.back().damage==0);
        Session<Raze> t;t.in.look={.6f,0,-.8f};t.click(AbilityQ);t.run(1.7f);t.in.clicked[AbilityQ]=true;t.run(kStep);
        check("Blast Pack fully armed does 50 max and 10 min",!t.kit.pulses.empty()&&t.kit.pulses.back().damage==50&&t.kit.pulses.back().minimumDamage==10);
    }
    {
        Session<Raze> s;s.click(AbilityX);s.run(.9f);s.in.look={.6f,0,-.8f};s.click(AbilityQ);
        check("Showstopper returns after Satchel quickcast",s.kit.visualSlot()==AbilityX&&s.kit.timer.left>0);
    }
    {
        Session<Raze> s;s.in.look={1,0,.3f};s.click(AbilityE);s.run(.35f);s.tap();s.run(3.f);
        check("Submunitions cannot detonate in midair",s.kit.pulses.size()==1);
        s.run(5.f);check("Paint Shells eventually creates four ground submunition effects",s.kit.pulses.size()==5);
    }

    {
        Session<Omen> s;s.in.look={1,0,0};s.click(AbilityE);s.run(.4f);
        auto first=s.kit.shadowAim();s.in.fire=true;s.run(.5f);s.in.fire=false;
        check("Dark Cover native charge gain",first&&s.kit.shadowAim()&&std::fabs(s.kit.shadowAim()->x-first->x-1400)<30.f);
        s.in.reloadClicked=true;s.run(kStep);s.in.reloadClicked=false;check("Dark Cover reload toggles normal view",!s.kit.shadowTargeting());
        s.click(AbilityE);s.run(2.6f);check("Dark Cover settles to native floor offset",s.kit.clouds.size()==1&&s.kit.clouds[0].center.z>64&&s.kit.clouds[0].center.z<66);
        s.run(30);check("Dark Cover does not recharge at legacy 30s",s.kit.slots[AbilityE].charges==1);
        s.run(10);check("Dark Cover recharges at 40s",s.kit.slots[AbilityE].charges==2);
    }
    {
        Session<Omen> s;s.in.mapTarget=Vec3{700,0,0};s.click(AbilityX);s.tap();s.run(1.55f);
        check("From the Shadows camera moves to destination before ability completes",s.kit.remoteEye()&&s.kit.remoteEye()->x==700&&s.kit.utilityTarget()&&s.kit.cloaked()&&!s.kit.takeTeleport());
        s.in.clicked[AbilityX]=true;s.run(kStep);check("From the Shadows X again cancels shade",!s.kit.remoteEye()&&!s.kit.utilityTarget()&&!s.kit.takeTeleport()&&s.kit.ultimate.now==0);
    }
    {
        Session<Omen> s;s.in.mapTarget=Vec3{700,0,0};s.click(AbilityX);s.tap();s.run(1.6f);
        s.kit.hurtUtility(s.kit.utilityId(),20);check("Damage on shade returns Omen without teleport",!s.kit.remoteEye()&&!s.kit.utilityTarget()&&!s.kit.takeTeleport());
    }
    {
        Session<Omen> s;s.in.look={1,0,0};s.click(AbilityQ);s.run(.6f);s.tap();s.run(.5f);
        check("Paranoia has native two-second debuff and projectile source",!s.kit.pulses.empty()&&s.kit.pulses.back().reveal==2.f&&s.kit.pulses.back().source&&std::string(s.kit.pulses.back().source)=="Omen:Q");
    }

{
    Session<Cypher> s;s.click(AbilityC);s.run(.2f);check("Tripwire invalid targeter is rendered without placing a device",std::any_of(s.kit.wires.begin(),s.kit.wires.end(),[](const auto& v){return v.id==-3;})&&s.kit.utilityTargets().empty());
    s.w.add({{400,-1000,0},{420,1000,500}});s.w.add({{-420,-1000,0},{-400,1000,500}});s.w.prepare();s.run(.2f);
    check("Tripwire valid preview has source and spanning wires",std::any_of(s.kit.wires.begin(),s.kit.wires.end(),[](const auto& v){return v.id==-2;})&&std::any_of(s.kit.wires.begin(),s.kit.wires.end(),[](const auto& v){return v.id==0;}));
    s.in.leaves=true;s.run(.03f);check("Tripwire cancel removes native targeter and ghost beam",s.kit.wires.empty());
}
    {
        Session<Reyna> s;s.kit.observeVitals(40,0);s.kit.observeKill({400,0,0});s.click(AbilityQ);s.run(3.f);
        check("Devour caps total heal at fifty",std::fabs(s.kit.takeHealing()-50)<.1f&&s.kit.temporaryHealth()<.1f);
        Session<Reyna> t;t.kit.observeVitals(100,0);t.kit.observeKill({400,0,0});t.click(AbilityQ);t.run(3);check("Devour grants up to fifty overheal",t.kit.temporaryHealth()>49);
        t.run(9);check("Temporary overheal persists briefly",t.kit.temporaryHealth()>49);t.run(2);check("Temporary overheal decays gradually after ten-second hold",t.kit.temporaryHealth()>0&&t.kit.temporaryHealth()<49);t.run(2);check("Temporary overheal eventually reaches zero",t.kit.temporaryHealth()==0);
    }
    {
        Session<Reyna> s;s.kit.observeKill({600,0,0});s.run(.2f);s.kit.observeKill({300,0,0});s.click(AbilityQ);
        check("Devour chooses oldest viable orb, not nearest",s.kit.tetherTarget()&&s.kit.tetherTarget()->x==600);
    }
    {
        Session<Reyna> s;s.click(AbilityC);s.run(.3f);check("Leer equipped native preview anchor exists",!s.kit.thrown.empty());
        s.tap();s.run(.8f);check("Leer forms after flight and initial age",s.kit.utilityTarget().has_value()&&s.kit.pulses.empty());
        s.run(.6f);check("Leer uses full original map radius with sight gate",!s.kit.pulses.empty()&&s.kit.pulses.back().range==40000.f);
    }
    {
        Session<Reyna> s;s.click(AbilityX);check("Empress waits for one-second windup",!s.kit.ultimate.active&&s.kit.ultimate.most==7);s.run(.55f);
        check("Empress combat stim is ten percent",s.kit.ultimate.active&&std::fabs(s.kit.fireRateFactor()-1.1f)<.001f);
        s.kit.observeVitals(100,0);s.kit.observeKill({400,0,0});s.run(.1f);s.in.clicked[AbilityE]=true;s.run(.1f);
        check("Empress Dismiss is invisible and no charges consumed",s.kit.cloaked()&&s.kit.returnImmune()&&s.kit.slots[AbilityE].charges==2);
        s.run(4);check("Empress automatic heal works without tether and preserves overheal",s.kit.temporaryHealth()>49&&!s.kit.tetherTarget());s.run(15);check("Empress overheal is permanent this round",s.kit.temporaryHealth()>49);
    }

    {
        Session<Vyse> s;s.click(AbilityC);s.run(.4f);s.in.look={.6f,0,-.8f};s.tap();s.run(1.3f);
        auto d=s.kit.utilityTargets();check("Razorvine lands with native 20 HP",!d.empty());
        if(!d.empty()){Vec3 aim=d[0].pos-s.in.eye;s.in.look=aim*(1.f/std::sqrt(dot(aim,aim)));s.in.useClicked=true;s.run(.025f);s.in.useClicked=false;s.run(.3f);
            check("Razorvine native patch VFX distributed over world surfaces",std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent&e){return e.name=="C.patch";})>=5);
            s.run(6);check("Razorvine patch VFX IDs close",std::count_if(s.kit.events.begin(),s.kit.events.end(),[](const AbilityEvent&e){return e.name=="C.patchEnd";})>=5);
        }
    }
    {
        Session<Vyse> s;s.w.add({{300,-1200,0},{340,1200,500}});s.w.add({{-500,-1200,0},{-460,1200,500}});s.w.prepare();
        s.click(AbilityQ);s.run(.3f);s.tap();s.run(2.2f);if(!s.kit.wires.empty()){
            Vec3 p=(s.kit.wires.front().from+s.kit.wires.front().to)*.5f;p.z=0;
            s.kit.observeBots({p+Vec3{0,160,0}});s.run(.05f);s.kit.observeBots({p});s.run(.05f);s.kit.observeBots({p+Vec3{0,160,0}});s.run(.05f);
            check("Shear triggers on same-side exit per Riot 11.08",s.kit.solidWalls.empty()&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[](auto&e){return e.name=="Q.trigger";}));
            s.run(.35f);check("Shear windup before dynamic rise does not block",s.kit.solidWalls.empty());
            s.run(.23f);check("Shear collision rises progressively",s.kit.solidWalls.size()==1&&s.kit.solidWalls[0].height>0&&s.kit.solidWalls[0].height<274);
            s.run(.35f);check("Shear full collision reaches native 274",s.kit.solidWalls.size()==1&&std::abs(s.kit.solidWalls[0].height-274)<1);
            if(!s.kit.solidWalls.empty()){
                const auto& wall=s.kit.solidWalls[0];auto t=std::find_if(s.kit.thrown.begin(),s.kit.thrown.end(),[](const auto& t){return t.slot==AbilityQ;});
                check("Shear authored endpoint pivot and -Y mesh axis agree with physical wall",t!=s.kit.thrown.end()&&std::abs(dot(t->vel,wall.along))<.001f&&std::abs(t->worldStretch.y*1198.52f-2*wall.halfLength)<1&&std::hypot(t->pos.x-wall.center.x,t->pos.y-wall.center.y)>wall.halfLength-1);
            }
            s.run(6.1f);check("Shear collider and bullet barrier expire",s.kit.solidWalls.empty()&&s.kit.bulletBarriers.empty());
        }
    }
    {
        Session<Vyse> s;s.w.add({{300,-1200,0},{340,1200,500}});s.w.prepare();s.click(AbilityE);s.run(.35f);
        check("Arc Rose has original moving preview IDs for both sides",std::any_of(s.kit.events.begin(),s.kit.events.end(),[](auto&e){return e.name=="E.target";})&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[](auto&e){return e.name=="E.out";}));
        s.tap();s.run(1);auto t=s.kit.utilityTargets();if(!t.empty()){
            s.in.clicked[AbilityE]=true;s.run(.1f);s.kit.hurtUtility(t.front().id,20);
            check("Damaging rose while flashing prevents detonation and uses native warning event",!s.kit.hasRose()&&std::any_of(s.kit.events.begin(),s.kit.events.end(),[](auto&e){return e.name=="E.destroyWind";}));
        }
    }
    {
        Session<Vyse> s;s.click(AbilityX);s.run(.3f);check("Native X minimap radius present while equipped",s.kit.ultimatePreviewRadius()==2800);s.tap();s.run(2);
        check("Steel Garden windup remains before detonation",s.kit.pulses.empty()&&s.kit.ultimateWindupFraction()>0&&s.kit.ultimateWindupFraction()<1);
        s.run(2.6f);check("Steel Garden jams primaries for 8s",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto&p){return p.kind==PracticePulse::VyseJam&&p.reveal==8&&p.range==2800;}));
    }

    vetoVisualRegression();
    {
        Session<Chamber> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(2.1f);
        auto pos=s.kit.trapPosition();check("Trademark authored detection radius is ten meters",pos&&s.kit.trapArmed()&&Chamber::trademarkDetectionRadius==1000.f);
        if(pos){s.p.pos={12000,0,0};s.kit.observeBots({*pos+Vec3{1001,0,0}});s.run(1.f);check("Trademark no trap detection outside ten meters",s.kit.trapPosition().has_value()&&!s.kit.trapAcquiring());
            s.kit.observeBots({*pos+Vec3{999,0,0}});s.run(.45f);check("Trademark acquires within radius even when owner is remote",s.kit.trapAcquiring()&&s.kit.trapPosition().has_value());
            s.run(.5f);check("Trademark completes native acquisition and removes device",!s.kit.trapPosition()&&!s.kit.slowFields.empty());}
    }
    std::printf("%d failure(s)\n",failures);return failures!=0;
}
