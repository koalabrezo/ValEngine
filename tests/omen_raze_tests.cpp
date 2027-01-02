#include "game/abilities/omen.h"
#include "game/abilities/raze.h"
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
        Session<Omen> s;s.click(AbilityQ);s.tap();check("Paranoia fires a nearsight effect",s.kit.pulses.size()==1&&s.kit.pulses.front().kind==PracticePulse::Nearsight&&s.kit.slots[AbilityQ].charges==0);
        s.in.look={.999f,0,-.05f};s.click(AbilityX);s.tap();s.run(3);auto to=s.kit.takeTeleport();
        check("From the Shadows reaches a distant floor",to&&to->x>2500);
    }
    {
        Session<Omen> s;s.in.look={.97f,0,-.25f};s.click(AbilityX);s.tap();s.in.burst=true;s.run(.1f);s.run(3);
        check("Ultimate can cancel before relocation",!s.kit.takeTeleport()&&!s.kit.takesHands());
    }
    {
        World w;w.add({{250,-1000,0},{300,1000,500}});w.prepare();Bots bots;
        for(Vec3 p:{Vec3{500,0,0},Vec3{500,1000,0}}){Bot b;b.alive=b.exists=true;b.life=150;b.j.pos=p;bots.list.push_back(b);}
        const auto result=resolvePracticePulse(bots,w,{PracticePulse::Nearsight,{0,0,110},{1,0,0},3500,0,2.2f});
        check("Paranoia blinds through walls only within path",result.revealed==1&&bots.list[0].nearsight>2&&bots.list[1].nearsight==0);
    }
    {
        Session<Raze> s;s.in.look={1,0,0};s.click(AbilityC);s.tap();s.kit.observeBots({{400,0,0}});s.run(1.5f);
        check("Boom Bot pursues target and generates damage",std::any_of(s.kit.pulses.begin(),s.kit.pulses.end(),[](auto p){return p.kind==PracticePulse::Seek;})&&s.kit.slots[AbilityC].charges==0);
    }
    {
        Session<Raze> s;s.in.look={.6f,0,-.8f};s.in.clicked[AbilityQ]=true;s.run(.14f);s.in.clicked[AbilityQ]=true;s.run(kStep);
        Command c;s.kit.push(c,s.p,s.w,kStep);check("Blast Pack detonates and boosts Raze",!s.kit.pulses.empty()&&c.force.z>0&&s.kit.slots[AbilityQ].charges==1);
    }
    {
        Session<Raze> s;s.click(AbilityE);s.tap();s.run(3);
        check("Paint Shells emits main and four cluster effects",s.kit.pulses.size()==5&&s.kit.slots[AbilityE].charges==0);
        s.kit.killed(false);s.kit.killed(false);check("Two kills replenish signature",s.kit.slots[AbilityE].charges==1);
    }
    {
        Session<Raze> s;s.w.add({{500,-800,0},{550,800,700}});s.w.prepare();s.click(AbilityX);s.tap();s.run(1);
        check("Showstopper creates area damage upon wall contact",s.kit.pulses.size()==1&&s.kit.pulses[0].damage==150&&!s.kit.takesHands());
    }
    std::printf("%d failure(s)\n",failures);return failures!=0;
}
