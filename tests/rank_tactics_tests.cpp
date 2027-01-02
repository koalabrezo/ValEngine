#include "game/bots/rank_tactics.h"
#include "game/modes/ranks.h"
#include "game/drills/instincts.h"
#include "game/player/movement.h"
#include <cstdio>
#include <cmath>
int bad=0;void check(bool b,const char*n){std::printf("%s %s\n",b?"PASS":"FAIL",n);bad+=!b;}
struct Session{World w;Bot b;Instincts i;std::mt19937 rng{17};MovementSettings mov{};Session(int rank){w.add({{-1500,-1500,-50},{1500,1500,0}});w.prepare();i.begin(rng);b.tacticsRank=rank;b.j.pos={0,0,2};b.j.onGround=true;b.j.height=196;b.yaw=0;b.nShot=4;b.wait=.17f;b.aware=b.seesPlayer=b.knew=true;b.guess={1000,0,0};b.life=150;}Command c(){return i.fight(b,w,false,kStep);}float walk(float seconds){float sum=0;for(int n=0;n<std::lround(seconds/kStep);n++){auto cmd=c();auto old=b.j.pos;stepMovement(b.j,cmd,mov,w,kStep);sum+=std::hypot(b.j.pos.x-old.x,b.j.pos.y-old.y);}return sum;}};
int main(){
 BotRules iron{},dia{},rad{},gold{},invalid{};applyRank(iron,0);applyRank(dia,5);applyRank(rad,8);applyRank(gold,3);applyRank(invalid,100);
 check(iron.tacticsRank==0&&dia.tacticsRank==5&&rad.tacticsRank==8&&gold.tacticsRank==3&&invalid.tacticsRank==8,"rank propagated and invalid rank bounded");
 check(rankTactics(0).blendStill==80&&rankTactics(5).blendStill==34&&rankTactics(8).blendStill==16,"blended 0/5/8 changes stationary vs moving distribution");
 check(rankTactics(0).peekPause>rankTactics(5).peekPause&&rankTactics(5).peekPause>rankTactics(8).peekPause,"0/5/8 distinct peek cadence");
 check(rankTactics(0).notice>rankTactics(5).notice&&rankTactics(5).notice>rankTactics(8).notice&&rankTactics(8).notice>.5f,"bounded awareness delays");
 Session a(0),d(5),r(8);check(std::abs(a.c().side)==0&&std::abs(d.c().side)>0&&std::abs(r.c().side)>0,"same contact yields different movement");
 float movedA=a.walk(.75),movedD=d.walk(.75),movedR=r.walk(.75);check(movedA<1&&movedD>10&&movedR>10,"physical displacement, not aim");
 std::printf("same .17s wait, distance cm Iron/Diamond/Radiant: %.2f %.2f %.2f\n",movedA,movedD,movedR);
 Session p(0),q(5),z(8);p.b.wait=q.b.wait=z.b.wait=.35f;float x=p.walk(1.1),y=q.walk(1.1),v=z.walk(1.1);check(x+10<y&&x+10<v,"low-tier slower physical movement");std::printf("same .35s wait, distance cm: %.2f %.2f %.2f\n",x,y,v);
 Session g(3);g.b.wait=.02f;check(g.c().side==0,"settles before next shot");g.b.wait=.3;g.b.shooting=true;check(g.c().side==0,"no strafe while firing");g.b.shooting=false;check(g.i.fight(g.b,g.w,true,kStep).crouch&&g.i.fight(g.b,g.w,true,kStep).side==0,"authored crouch remains stationary");
 Session h(8);h.b.nShot=0;check(h.c().side==0,"no movement advantage before first shot");
 Session wall(8);wall.w.add({{-1000,45,0},{1000,90,200}});wall.w.add({{-1000,-90,0},{1000,-45,200}});wall.w.prepare();wall.b.j.pos={0,0,2};bool clear=false;for(int n=0;n<30;n++)if(wall.c().side==0)clear=true;check(clear,"obstructed geometry can stop movement");
 Session open(8);open.b.wait=.35f;open.b.life=150;float side=0;for(int n=0;n<32;n++)side=open.c().side;check(side!=0,"open movement side exists");const float coverSide=-side;
 auto cover=[&](int rank,bool sees){Session s(rank);s.b.wait=.35f;s.b.life=40;s.b.seesPlayer=sees;s.b.knew=true;s.w.add({{150,coverSide>0?15.f:-130.f,0},{210,coverSide>0?130.f:-15.f,250}});s.w.prepare();float result=0;for(int n=0;n<32;n++)result=s.c().side;return result;};
 const float radi=cover(8,true),unknown=cover(8,false);check(radi*coverSide>0,"visible wounded high-tier seeks accessible nearby cover");check(unknown*side>0,"unseen opponent not used for cover decision");std::printf("%d failures\n",bad);return bad!=0;}

