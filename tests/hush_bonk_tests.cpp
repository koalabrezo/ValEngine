#include "game/abilities/hush.h"
#include "game/bots/bots.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
int failed=0;void check(bool pass,const char* text){std::printf("%s %s\n",pass?"PASS":"FAIL",text);failed+=!pass;}
BotSkeleton skeleton(){BotSkeleton e;e.names={"Root"};e.parents={-1};e.boxes={{0,Body,{0,0,100},{0,0,130},20},{0,Head,{0,0,165},{0,0,165},12},{0,Leg,{0,0,20},{0,0,70},12}};Bone o{{},{},{1,1,1}};for(auto& b:e.base)b={o};e.add("Idle_LB",{0,1,{0},{{{o}},{{o}}}});return e;}
World world(bool wall=false){World w;w.add({{-3000,-3000,-50},{3000,3000,0}});if(wall)w.add({{44,-250,0},{75,250,400}});w.prepare();return w;}
Bot bot(Vec3 p,bool pull=true){Bot b;b.alive=b.exists=true;b.life=150;b.mode=StandStill;b.j.pos=b.ant.pos=p;b.j.vel={300,0,0};b.j.onGround=true;b.j.groundZ=0;b.hushPull=pull?.5f:0;b.hushCenter={500,0,100};return b;}
void init(Bots& b,bool pull=true){b.init(skeleton(),{});b.rules.living=2;b.rules.mode=StandStill;b.rules.shootBack=false;b.list.push_back(bot({0,0,0},pull));}
int main(){
 auto open=world();auto mapWall=world(true);MovementSettings mv;Player man;man.pos={86,0,0};man.onGround=true;
 {Player p;p.pos={0,0,0};p.vel={300,0,0};p.onGround=true;Command c;std::vector<OtherBody> bodies{{man.pos,196}};stepMovement(p,c,mv,open,kStep,&bodies);check(p.bodyWall.x<0&&p.wall.x==0,"native capsule/body collision reports lost horizontal speed distinctly");stepMovement(p,c,mv,open,kStep,nullptr);check(p.bodyWall.x==0&&p.bodyWall.y==0,"body collision output resets next step");}
 {Player p;p.pos={0,0,0};p.vel={300,0,0};p.onGround=true;stepMovement(p,Command{},mv,mapWall,kStep,nullptr);check(p.wall.x<0&&p.bodyWall.x==0,"native wall collision remains separate");}
 {Bots b;init(b);b.step(open,man,mv);auto& v=b.list[0];check(v.j.bodyWall.x<0&&v.j.wall.x==0&&v.hushCollided&&v.concussed>=1.49f,"pulled bot strikes real local player and concusses 1.5s");const float first=v.concussed;b.step(open,man,mv);check(v.concussed<first,"same collision cannot refresh concuss");}
 {Bots b;init(b);b.list.push_back(bot({86,0,0},false));b.list[1].j.vel={};man.pos={1000,1000,0};b.step(open,man,mv);check(b.list[0].hushCollided&&b.list[0].concussed>=1.49f&&b.list[0].j.bodyWall.x<0,"pulled bot strikes another real simulated bot and concusses");check(b.list[1].concussed==0,"nonpulled obstacle bot is not punished automatically");}
 {Bots b;init(b);man.pos={1000,1000,0};b.step(mapWall,man,mv);check(b.list[0].j.wall.x<0&&b.list[0].j.bodyWall.x==0&&b.list[0].concussed>=1.49f,"pulled bot strikes real map wall with same concuss");}
 {Bots b;init(b);man.pos={1000,1000,0};b.step(open,man,mv);check(b.list[0].concussed==0&&!b.list[0].hushCollided,"unobstructed pull never concusses");}
 {Bots b;init(b,false);man.pos={86,0,0};b.step(open,man,mv);check(b.list[0].j.bodyWall.x<0&&b.list[0].concussed==0,"regular movement body collision never applies Hush concuss");}
 {Bots b;init(b);man.pos={-84.5f,0,0};b.list[0].j.vel={-300,0,0};b.step(open,man,mv);std::printf("opposite contact %.3f concuss %.3f\n",b.list[0].j.bodyWall.x,b.list[0].concussed);check(b.list[0].j.bodyWall.x>0&&b.list[0].concussed==0,"collision opposite pull direction is not Hush bonk");}
 // Real E cast and local movement, overhand projectile lands against a farValue wall.
 {World scene;scene.add({{-3000,-3000,-50},{3000,3000,0}});scene.add({{320,-250,0},{350,250,400}});scene.prepare();Player p;p.pos={0,0,0};p.onGround=true;AbilityInput in;in.eye={0,0,175};in.look={1,0,0};Hush h;
 auto run=[&](float seconds){for(int i=0;i<int(std::lround(seconds/kStep));++i){h.step(in,p,scene,kStep);in.clicked={};}};
 in.clicked[AbilityE]=true;run(.6f);in.fire=true;run(.02f);in.fire=false;for(int i=0;i<200&&std::none_of(h.events.begin(),h.events.end(),[](auto& e){return e.name=="E.pulled";});++i)run(kStep);
 check(std::any_of(h.events.begin(),h.events.end(),[](auto& e){return e.name=="E.pulled";}),"native caster enters own Displacement pull");
 p.vel={300,0,0};std::vector<OtherBody> bodies{{{86,0,0},196}};Command c;h.push(c,p,scene,kStep);stepMovement(p,c,mv,scene,kStep,&bodies);h.step(in,p,scene,kStep);
 check(p.bodyWall.x<0&&h.selfConcussRemaining()>=1.49f,"actual caster capsule collision while pulled applies self concuss");Command slowed;slowed.jump=true;h.push(slowed,p,scene,kStep);check(slowed.top<.2f&&!slowed.jump&&h.weaponTimeFactor(false,false)<.31f&&h.weaponTimeFactor(true,false)==1.f,"self concuss uses movement/fire curves, no generic reload penalty");h.drop();check(h.selfConcussRemaining()==0&&h.weaponTimeFactor(false,false)==1,"reset clears self concuss");}
 std::printf("%d failures\n",failed);return failed!=0;
}
