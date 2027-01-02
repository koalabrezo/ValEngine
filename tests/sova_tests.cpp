#include "game/abilities/sova.h"
#include "game/abilities/practice_effects.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
static int failures=0;
static void check(const char* name,bool value){std::printf("%s %s\n",value?"ok":"FAIL",name); failures+=!value;}
struct Session {
    World w; Player p; Sova s; AbilityInput in;
    Session(){w.add({{-9000,-9000,-50},{9000,9000,0}});w.add({{1000,-3000,0},{1050,3000,1000}});w.add({{-1000,-3000,0},{-950,3000,1000}});w.prepare();p.onGround=true;in.eye={0,0,175};in.look={1,0,0};}
    void run(float t){for(int i=0;i<int(std::lround(t/kStep));++i){s.step(in,p,w,kStep);in.clicked={};}}
    void select(AbilityKey k){in.clicked[k]=true;run(.95f);}
    void tap(){in.fire=true;run(.02f);in.fire=false;run(.02f);}
    int pulses(PracticePulse::Kind k){return int(std::count_if(s.pulses.begin(),s.pulses.end(),[&](const auto& p){return p.kind==k;}));}
};
int main(){
    check("Hunter resolves to a functional Sova kit",kitOf("Hunter")!=nullptr);
    {
        Session m;m.select(AbilityE);m.in.fire=true;m.run(.8f);m.in.fire=false;m.run(.4f);
        check("Recon bolt becomes an independently damageable object",m.s.utilityTarget().has_value());
        const int id=m.s.utilityId();m.s.hurtUtility(id,20);m.run(3);
        check("Destroying reconnaissance before its first ping prevents the scan",!m.s.utilityTarget()&&m.pulses(PracticePulse::Recon)==0);
    }
    {
        Session m;m.select(AbilityE);m.in.fire=true;m.run(.8f);m.in.fire=false;m.run(3.8f);
        check("Recon bolt sticks and emits exactly two sonar waves",std::count_if(m.s.events.begin(),m.s.events.end(),[](const AbilityEvent& e){return e.name=="E.pulse";})==2);
        check("Sonar wave expands using original spread duration",m.pulses(PracticePulse::Recon)>100);
        check("Recon charge spent and starts cooldown",m.s.slots[AbilityE].charges==0);
        m.run(50);check("Recon recharges",m.s.slots[AbilityE].charges==1);
    }
    {
        Session m;m.select(AbilityQ);m.in.burst=true;m.run(.02f);m.in.burst=false;m.run(.02f);m.in.fire=true;m.run(.5f);m.in.fire=false;m.run(3);
        check("Shock fires a single damaging burst after bounce",m.pulses(PracticePulse::Shock)==1);
        check("Shock consumes one of two charges",m.s.slots[AbilityQ].charges==1);
        const auto q=std::find_if(m.s.pulses.begin(),m.s.pulses.end(),[](const auto& p){return p.kind==PracticePulse::Shock;});
        check("Shock bounced before detonating",q!=m.s.pulses.end()&&q->at.x<900);
    }
    {
        Session m;m.select(AbilityC);m.tap();check("Drone plays original deployment before possession",!m.s.remote()&&m.s.blocksWeapons());m.run(.20f);check("Drone enters remote camera",m.s.remote()&&m.s.remoteEye().has_value());
        const auto before=m.s.remoteEye();m.in.moves.forward=1;m.run(.5f);const auto after=m.s.remoteEye();
        check("Drone responds to movement",before&&after&&after->x>before->x+50);
        m.tap();check("Drone dart emits a tag event",m.pulses(PracticePulse::Dart)==1);
        m.s.hurtUtility(60);check("Drone health is independent of owner",m.s.remote()&&std::abs(m.s.remoteHealth()-.40f)<.01f);
        m.s.hurtUtility(40);check("Destroyed drone ends possession",!m.s.remote());
        Session owner;owner.select(AbilityC);owner.tap();owner.run(.20f);owner.s.hurtPlayer();check("Taking damage exits drone",!owner.s.remote());
    }
    {
        Session m;m.select(AbilityX);
        for(int i=0;i<3;i++){m.tap();m.run(1.05f);if(i<2)m.run(1.15f);}
        check("Hunter's Fury emits three wall-crossing simulated blasts",m.pulses(PracticePulse::Fury)==3);
        check("Ultimate retains original recovery after third blast",m.s.takesHands());m.run(1.1f);check("Ultimate ends after recovery",!m.s.takesHands());
    }
    {
        Session m;m.s.endless=true;m.select(AbilityQ);m.tap();m.run(2.5f);check("Unlimited abilities preserve charges",m.s.slots[AbilityQ].charges==2);
    }
    {
        World w; w.add({{150,-300,0},{170,300,300}}); w.prepare();
        Bots bots;
        for (Vec3 x : {Vec3{100,0,0},Vec3{240,0,0},Vec3{100,800,0}}) {
            Bot b; b.alive=b.exists=true;b.life=150;b.j.pos=x;bots.list.push_back(b);
        }
        const auto recon=resolvePracticePulse(bots,w,{PracticePulse::Recon,{0,0,110},{},300,0,.75f});
        check("Recon marks only a bot in range and line of sight",recon.revealed==1&&bots.list[0].revealed>0&&bots.list[1].revealed==0&&bots.list[2].revealed==0);
        const auto shock=resolvePracticePulse(bots,w,{PracticePulse::Shock,{0,0,110},{},400,75,0});
        check("Shock applies real damage and respects cover",shock.hits.size()==1&&bots.list[0].life==75&&bots.list[1].life==150);
        const auto fury=resolvePracticePulse(bots,w,{PracticePulse::Fury,{0,0,110},{1,0,0},6600,80,1});
        check("Fury hits two virtual targets through cover and leaves off-axis bot alone",fury.hits.size()==2&&!bots.list[0].alive&&bots.list[1].life==70&&bots.list[2].life==150);
    }
    std::printf("%d failure(s)\n",failures);return failures!=0;
}

