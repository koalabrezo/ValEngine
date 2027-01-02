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
int main(){
    for(const auto& m:kMapProjection){Vec3 w{1234,-843,200};auto p=m.project(w);auto q=m.unproject(p);check("Authored map transform round-trips",std::fabs(q.x-w.x)<.01f&&std::fabs(q.y-w.y)<.01f);}
    check("kits resolve to their own agent",kitOf("Wraith")!=nullptr&&kitOf("Clay")!=nullptr);
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.click(AbilityC);s.tap();s.run(.8f);
        auto to=s.kit.takeTeleport();check("Shrouded Step selects safe floor and teleports",to&&to->x>300&&to->z<10&&s.kit.slots[AbilityC].charges==1);
        check("Teleport is not repeated",!s.kit.takeTeleport());
    }
    {
        Session<Omen> s;s.click(AbilityE);s.in.fire=true;s.run(.5f);s.in.fire=false;s.click(AbilityE);
        check("Dark Cover creates a persistent 3D smoke",s.kit.clouds.size()==1&&s.kit.clouds.front().radius()>300&&s.kit.clouds.front().left()>10&&s.kit.slots[AbilityE].charges==1);
        s.run(31);check("Dark Cover expires and replenishes",s.kit.clouds.empty()&&s.kit.slots[AbilityE].charges==2);
    }
    {
        Session<Omen> s;s.click(AbilityQ);s.run(.6f);s.tap();s.run(.08f);check("Paranoia fires a nearsight effect",!s.kit.pulses.empty()&&s.kit.pulses.front().kind==PracticePulse::Nearsight&&s.kit.slots[AbilityQ].charges==0);
        s.run(.7f);s.in.look={.999f,0,-.05f};s.in.mapTarget=Vec3{3500,400,0};s.click(AbilityX);s.tap();s.run(4.2f);auto to=s.kit.takeTeleport();
        check("From the Shadows reaches a distant floor",to&&std::fabs(to->x-3500)<1&&std::fabs(to->y-400)<1);
    }
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.in.mapTarget=Vec3{1000,500,0};s.click(AbilityX);s.tap();s.in.burst=true;s.run(.1f);s.run(3);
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
        Session<Raze> s;s.click(AbilityE);s.run(.35f);s.tap();s.run(4);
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
        s.run(8.5f);check("Blaze expires",s.kit.walls.empty());
    }
    {
        Session<Phoenix> s;s.click(AbilityQ);s.run(.3f);s.tap();s.run(.65f);
        check("Curveball travels and bursts as a flash",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Flash;})&&s.kit.slots[AbilityQ].charges==1);
    }
    {
        Session<Phoenix> s;s.in.look={.6f,0,-.8f};s.click(AbilityE);s.run(.3f);s.tap();s.run(1);
        check("Hot Hands spawns its fire damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Fire;}));
        s.kit.killed(false);s.kit.killed(false);check("Hot Hands recovers after two kills",s.kit.slots[AbilityE].charges==1);
    }
    {
        Session<Phoenix> s;s.p.pos={100,250,0};s.kit.observeVitals(50,20);s.click(AbilityX);s.run(1);
        check("Run It Back is active and prevents a lethal hit",s.kit.ultimate.active&&s.kit.preventLethal());s.p.pos={500,600,0};s.run(1.2f);
        auto to=s.kit.takeTeleport();auto armor=s.kit.takeRestoredArmor();
        check("Run It Back returns to the original location and armor",to&&to->x==100&&to->y==250&&armor&&*armor==20);
    }
    {
        World w;w.prepare();w.veilWalls.push_back({{100,-100,0},{100,100,0},350});
        check("Blaze hides vision but does not block virtual bullets",!w.sees({0,0,170},{200,0,170})&&!w.raycast({0,0,170},{200,0,170}).found);
    }
    {
        Session<Reyna> s;s.click(AbilityQ);check("Devour requires a soul orb",!s.kit.takesHands()&&s.kit.slots[AbilityQ].charges==2);
        s.kit.observeVitals(40,0);s.kit.observeKill({400,0,0});s.click(AbilityQ);s.run(2.6f);
        const float healed=s.kit.takeHealing();
        check("Devour heals and grants separate overheal",std::fabs(healed-60)<.1f&&s.kit.temporaryHealth()>39&&s.kit.slots[AbilityQ].charges==1);
        check("Temporary health absorbs incoming virtual damage",s.kit.absorbTemporary(50)>9&&s.kit.temporaryHealth()==0);
    }
    {
        Session<Reyna> s;s.kit.observeKill({400,0,0});s.in.clicked[AbilityE]=true;s.run(.1f);
        check("Dismiss consumes the shared charge and prevents damage",s.kit.returnImmune()&&s.kit.slots[AbilityQ].charges==1&&s.kit.blocksWeapons());
        s.in.clicked[AbilityE]=true;s.run(.2f);check("Dismiss can be cancelled early",!s.kit.returnImmune());
        s.run(.7f);check("Dismiss restores weapon use after original outro",!s.kit.blocksWeapons());
    }
    {
        Session<Reyna> s;s.click(AbilityC);s.run(.3f);s.tap();s.run(.55f);
        check("Leer deploys a real damageable virtual eye",s.kit.utilityTarget().has_value()&&s.kit.slots[AbilityC].charges==1);
        s.kit.hurtUtility(s.kit.utilityId(),59);check("Leer survives 59 points",s.kit.utilityTarget().has_value());
        s.kit.hurtUtility(s.kit.utilityId(),1);check("Leer destroyed at authored 60 health",!s.kit.utilityTarget());
    }
    {
        Session<Reyna> s;s.click(AbilityX);s.run(.5f);s.kit.observeVitals(40,0);s.kit.observeKill({400,0,0});s.run(2.6f);
        check("Empress automatically heals and boosts fire rate",s.kit.ultimate.active&&s.kit.fireRateFactor()>1&&s.kit.takeHealing()>59&&s.kit.slots[AbilityQ].charges==2);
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
        Session<Sage> s;s.in.look={.8f,0,-.6f};s.click(AbilityC);s.run(.25f);s.tap();s.run(.55f);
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
        check("Orbital Strike telegraphs before the original periodic area effect",!s.kit.pulses.empty()&&s.kit.pulses.front().damage==20&&s.kit.pulses.front().range==850);
        check("Orbital Strike also affects the virtual casting player",s.kit.takeSelfDamage()>0);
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
        s.click(AbilityQ);s.run(.7f);check("Poison Cloud deploys and toggles on actual emitter",s.kit.cloudOn()&&s.kit.clouds.size()==1&&s.kit.fuel()<1);
        s.click(AbilityQ);check("Poison Cloud toggles off",!s.kit.cloudOn()&&s.kit.clouds.empty());s.run(5.2f);check("Viper fuel recharges when smoke is inactive",s.kit.fuel()>.99f);
    }
    {
        Session<Viper> s;s.click(AbilityE);s.run(.2f);s.tap();s.run(1.5f);s.click(AbilityE);s.run(.75f);
        check("Toxic Screen has actual tall vision-blocking segments",s.kit.screenOn()&&s.kit.walls.size()>20&&s.kit.walls[0].height>=674);
        s.click(AbilityE);check("Toxic Screen shuts off independently",!s.kit.screenOn()&&s.kit.walls.empty());
    }
    {
        Session<Viper> s;s.in.look={.6f,0,-.8f};s.click(AbilityX);s.run(.4f);s.tap();s.run(2);
        check("Viper's Pit expands over connected floor and blocks vision",s.kit.ultimate.active&&!s.kit.walls.empty());s.p.pos={4000,4000,0};s.run(8.2f);check("Viper's Pit collapses after leaving for authored eight seconds",!s.kit.ultimate.active&&s.kit.walls.empty());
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
        if(!devices.empty()){s.kit.hurtUtility(devices[0].id,19);check("Nanoswarm survives 19 damage",s.kit.utilityTargets().size()==1);const Vec3 delta=devices[0].pos-s.in.eye;s.in.look=delta*(1.f/std::sqrt(dot(delta,delta)));s.in.useClicked=true;s.run(.02f);s.in.useClicked=false;s.run(.9f);check("Nanoswarm activates at targeted device and damages area",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Fire&&p.range==525;}));}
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
        Session<Breach> s;s.click(AbilityE);s.run(.4f);s.in.fire=true;s.run(1.1f);s.in.fire=false;s.run(1.6f);check("Full Fault Line charge emits eight long rectangular virtual zones",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss&&p.range==500&&p.innerRange==400;})==8&&!s.kit.slots[AbilityE].ready);
    }
    {
        Session<Breach> s;s.click(AbilityX);s.run(.15f);s.tap();s.run(2.3f);check("Rolling Thunder emits eight successive virtual zones with four-second concussion",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Concuss&&p.range==400&&p.reveal==4&&p.damage==1;})==8);
    }
    {
        for(int slot:{AbilityE,AbilityX}){
            Session<Breach> s;s.w.add({{300,-300,0},{350,300,300}});s.w.prepare();s.click(slot);s.run(.6f);if(slot==AbilityE){s.in.fire=true;s.run(1.1f);s.in.fire=false;s.run(2.f);}else{s.tap();s.run(2.5f);}
            Bots bots;for(Vec3 at:{Vec3{600,0,0},Vec3{600,2500,0},Vec3{-600,0,0}}){Bot b;b.alive=b.exists=true;b.life=150;b.j.pos=at;b.j.onGround=true;b.zoomed=true;bots.list.push_back(b);}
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
        Session<Skye> s;s.click(AbilityE);s.run(.3f);s.in.fire=true;s.run(.3f);auto first=s.kit.thrown; s.in.look={0,1,0};s.run(.55f);auto second=s.kit.thrown;s.in.fire=false;s.run(.1f);s.click(AbilityE);
        check("Guiding Light steers real projectile while fire is held",!first.empty()&&!second.empty()&&second[0].pos.y>first[0].pos.y+250);
        check("Guiding Light detonates with flash and starts 50-second signature recharge",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash&&p.reveal>=2;})&&!s.kit.slots[AbilityE].ready);
    }
    {
        Session<Skye> s;s.kit.observeBots({{400,0,0},{500,160,0},{600,-160,0}});s.click(AbilityX);s.run(.3f);s.tap();auto d=s.kit.utilityTargets();check("Seekers launches three independent original world creatures",d.size()==3&&s.kit.ultimate.active);if(!d.empty()){s.kit.hurtUtility(d[0].id,119);check("Seeker survives 119 damage",s.kit.utilityTargets().size()==3);s.kit.hurtUtility(d[0].id,1);check("Seeker is destroyed at original 120 HP",s.kit.utilityTargets().size()==2);}s.run(2.0f);check("Seekers reach targets and apply nearsight without false damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Seeker&&p.damage==0;}));
    }
    {
        Session<Kayo> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(2.8f);check("KAY/O FRAG/MENT emits two original scheduled pulses with 400-unit outer radius",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Area&&p.damage==60&&p.range==400&&p.minimumDamage==25;})==2);
    }
    {
        Session<Kayo> s;s.click(AbilityQ);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(.8f);check("KAY/O underhand flash detonates after the original 0.7 seconds",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Flash;})&&s.kit.slots[AbilityQ].charges==1);
    }
    {
        Session<Kayo> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.prepare();s.click(AbilityE);s.run(.3f);s.tap();s.run(.2f);auto d=s.kit.utilityTargets();check("ZERO/POINT sticks to real wall and is destructible before pulse",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,19);check("ZERO/POINT survives 19 damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);s.run(1.5f);check("Destroyed knife does not suppress",s.kit.pulses.empty());}
    }
    {
        Session<Kayo> s;s.w.add({{400,-1000,0},{420,1000,500}});s.w.prepare();s.click(AbilityE);s.run(.3f);s.tap();s.run(1.5f);check("ZERO/POINT suppresses virtual bots in original 1500 radius",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Suppression&&p.range==1500&&p.reveal==8;}));
        Bots bots;Bot b;b.alive=b.exists=true;b.life=100;b.j.pos={500,0,0};bots.list.push_back(b);auto result=resolvePracticePulse(bots,s.w,{PracticePulse::Suppression,{0,0,100},{},1500,0,8,"KAY/O:E"},1);check("Suppression works through cover without damage or visible reveal",result.revealed==1&&bots.list[0].suppressed==8&&bots.list[0].life==100&&bots.list[0].revealed==0);
    }
    {
        Session<Kayo> s;s.click(AbilityX);s.run(10);check("NULL/CMD emits four original 4250-unit suppression pulses",std::count_if(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Suppression&&p.range==4250;})==4&&s.kit.fireRateFactor()==1.1f);check("NULL/CMD prevents lethal hit by entering downed state",s.kit.preventLethal()&&s.kit.blocksWeapons()&&s.kit.ultimate.active);s.kit.observeAllies({{1,{50,0,0},100,true}});s.run(1.7f);check("Nearby practice ally reboots downed KAY/O in authored 1.5s",s.kit.takeHealing()==100&&!s.kit.ultimate.active);
    }
    {
        Session<Kayo> s;s.click(AbilityX);s.run(.5f);s.kit.preventLethal();check("Downed KAY/O shell absorbs 849 damage",s.kit.absorbTemporary(849)==0&&s.kit.takeSelfDamage()==0);s.kit.absorbTemporary(1);check("850 damage destroys the original shell and ends downed state",s.kit.takeSelfDamage()>=100&&!s.kit.ultimate.active);
    }
    {
        Session<Fade> s;s.click(AbilityC);s.run(.3f);s.in.fire=true;s.run(.4f);auto d=s.kit.utilityTargets();check("Fade Prowler creates independent original 60 HP creature",d.size()==1&&s.kit.slots[AbilityC].charges==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,59);check("Prowler survives 59 damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);check("Prowler destroyed at original 60 HP",s.kit.utilityTargets().empty());}}
    {
        Session<Fade> s;s.kit.observeBots({{450,0,0}});s.click(AbilityC);s.run(.3f);s.tap();s.run(1.4f);check("Prowler chases visible virtual target and bites with original 2.75s nearsight",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeProwler&&p.reveal==2.75f;}));
    }
    {
        Session<Fade> s;s.in.look={.5f,0,-.866f};s.click(AbilityQ);s.run(.3f);s.tap();s.run(2);check("Seize lands and uses authored 658 radius after expansion",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::FadeSeize&&p.range==658&&p.reveal==5.2f;}));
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
        auto it=std::find_if(s.kit.events.begin(),s.kit.events.end(),[](const auto& e){return e.name=="Q.orb";});check("Wingman leaves reclaimable globule after hit",it!=s.kit.events.end());if(it!=s.kit.events.end()){const auto pos=it->at;s.in.eye=pos+Vec3{0,0,150};s.in.look={0,0,-1};s.in.useHeld=true;s.run(1.1f);s.in.useHeld=false;check("Wingman hold-to-reclaim returns charge but starts recharge",s.kit.slots[AbilityQ].charges==1&&!s.kit.slots[AbilityQ].ready);s.run(10.2f);check("Wingman returns to ready after authored recharge",s.kit.slots[AbilityQ].ready);} 
    }
    {
        Session<Gekko> s;s.click(AbilityQ);s.run(.3f);s.tap();auto d=s.kit.utilityTargets();check("Wingman is independent destructible utility",d.size()==1);if(!d.empty()){s.kit.hurtUtility(d[0].id,59);check("Wingman survives 59 HP damage",s.kit.utilityTargets().size()==1);s.kit.hurtUtility(d[0].id,1);check("Wingman destroyed at 60 HP",s.kit.utilityTargets().empty());}
    }
    {
        Session<Gekko> s;s.kit.observeBots({{600,0,0}});s.click(AbilityE);s.run(.3f);s.tap();s.run(1.5f);check("Dizzy fires at a visible target and applies a distinct glob blind",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::GekkoBlind;}));
    }
    {
        Session<Gekko> s;s.click(AbilityX);s.run(.3f);s.tap();s.run(.8f);auto eye=s.kit.remoteEye();check("Thrash provides movable camera and independent 180 HP",s.kit.remote()&&eye&&s.kit.remoteHealth()==1);s.in.moves.forward=1;s.run(.5f);auto move=s.kit.remoteEye();check("Thrash moves through the virtual map",eye&&move&&move->x>eye->x+100);s.in.moves.forward=0;s.tap();s.run(.8f);check("Thrash leap produces detainment and restores player view",!s.kit.remote()&&s.kit.takeViewRestore().has_value()&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::Detain&&p.range==800;}));
    }
    {
        Session<Gekko> s;s.in.spikeTarget=Vec3{300,0,0};s.click(AbilityQ);s.run(.3f);s.in.burst=true;s.run(.03f);s.in.burst=false;s.run(5);check("Wingman alternate fire plants a practice spike after channeling",std::count_if(s.kit.spikeActions.begin(),s.kit.spikeActions.end(),[](const PracticeSpikeAction& a){return a.kind==PracticeSpikeAction::Plant;})==1);
        Session<Gekko> t;t.in.spikeTarget=Vec3{300,0,0};t.in.spikeDefuse=true;t.click(AbilityQ);t.run(.3f);t.in.burst=true;t.run(.03f);t.in.burst=false;t.run(8);check("Wingman alternate fire channels actual defuse",std::count_if(t.kit.spikeActions.begin(),t.kit.spikeActions.end(),[](const PracticeSpikeAction& a){return a.kind==PracticeSpikeAction::Defuse;})>500);
    }
    {
        Session<Harbor> s;s.in.look={.6f,0,-.8f};s.click(AbilityC);s.run(.3f);s.tap();s.run(.7f);check("Storm Surge lands and bursts with original 500uu debuff radius",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const PracticePulse& p){return p.kind==PracticePulse::HarborSplash&&p.range==500&&p.reveal==2;})&&s.kit.slots[AbilityC].charges==0);
        Bots b;Bot bot;bot.alive=bot.exists=true;bot.life=100;bot.j.pos={100,0,0};b.list.push_back(bot);auto hit=resolvePracticePulse(b,s.w,{PracticePulse::HarborSplash,{0,0,10},{},500,0,2,"Harbor:C"},1);check("Storm Surge applies 2s nearsight and authored 0.7 movement debuff without HP loss",hit.revealed==1&&b.list[0].life==100&&b.list[0].nearsight==2&&b.list[0].harborSlow==2);
    }
    {
        Session<Harbor> s;s.click(AbilityQ);s.run(.2f);s.in.fire=true;s.run(.8f);s.in.look={0,1,0};s.run(.8f);s.in.fire=false;s.in.burst=true;s.run(.05f);s.in.burst=false;auto n=s.kit.walls.size();float furthestY=0;for(const auto& w:s.kit.walls)furthestY=std::max(furthestY,w.a.y);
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
        s.in.mapTarget=Vec3{500,0,0};s.run(.05f);s.click(AbilityC);s.run(2.1f);check("Gravity Well produces real pull and delayed vulnerability",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::AstraPull&&p.range==475;})&&std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Vulnerable&&p.reveal==2.5f;}));
        s.in.mapTarget=Vec3{1100,0,0};s.run(.05f);s.click(AbilityQ);s.run(1.1f);check("Nova Pulse concusses through independent real bot status",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Concuss&&p.reveal==2.5f&&p.range==525;}));
        s.in.mapTarget=Vec3{1700,0,0};s.run(.05f);s.click(AbilityE);check("Nebula creates original fifteen-second vision-blocking smoke",s.kit.clouds.size()==1&&s.kit.clouds[0].duration==15&&s.kit.clouds[0].maxRadius==475);
        s.in.mapTarget=Vec3{2300,0,0};s.run(.05f);s.in.useClicked=true;s.run(.01f);s.in.useClicked=false;check("Recall consumes star and creates brief Dissipate smoke",s.kit.clouds.size()==2&&std::any_of(s.kit.clouds.begin(),s.kit.clouds.end(),[](const auto& c){return c.duration==1.75f;}));s.run(8.1f);check("Recalled star returns after original eight seconds",s.kit.starCharges()==1);
        s.click(AbilityX);check("Leaving astral form restores body view",!s.kit.astral()&&s.kit.takeViewRestore().has_value());
    }
    {
        Session<Astra> s;s.click(AbilityX);s.in.burst=true;s.run(.03f);s.in.burst=false;s.in.mapTarget=Vec3{500,0,0};s.run(.04f);s.tap();s.in.mapTarget=Vec3{500,1000,0};s.run(.04f);s.tap();check("Cosmic Divide uses two points, leaves astral and forms nonphysical barrier",!s.kit.astral()&&s.kit.ultimate.active&&s.kit.bulletBarriers.size()==1&&s.kit.walls.size()==1&&s.kit.solidWalls.empty());s.w.bulletBarriers=s.kit.bulletBarriers;s.w.veilWalls=s.kit.walls;
        Vec3 from{0,0,150},until{1000,0,150};check("Cosmic Divide blocks bullets, line of sight and audio but not walking",s.w.shieldHit(from,until).found&&s.w.soundBlocked(from,until)&&!s.w.sees(from,until)&&!s.w.raycast(from,until).found);s.run(16.1f);check("Cosmic Divide expires after 16 seconds",s.kit.bulletBarriers.empty()&&!s.kit.ultimate.active);
    }
    std::printf("%d failure(s)\n",failures);return failures!=0;
}
