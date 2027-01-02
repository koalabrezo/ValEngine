#include "game/drills/custom_duel.h"
#include <cmath>
#include <cstdio>
#include <limits>
int main(){
 int bad=0;auto check=[&](const char* n,bool ok){std::printf("%s %s\n",ok?"ok":"FAIL",n);bad+=!ok;};
 auto samePosition=[](Vec3 a,Vec3 b,float eps=.01f){return dot(a-b,a-b)<=eps*eps;};
 World w;w.add({{-900,-800,-50},{1350,800,0}}); // normal floor with a nearby cliff
 w.add({{350,300,0},{650,650,400}});             // tall solid, cannot spawn on top
 w.add({{850,-700,40},{1250,-350,65}});         // low ceiling/solid around top
 w.prepare();std::vector<FallZone> zones{FallZone::fromBox({{500,-250,-20},{800,0,400}})};
 DuelConfig c{{0,0,3},{1050,150,3},0,3.14f,true,3,true,650};check("Authored radius valid",validateDuelConfig(c,w,zones).empty());
 auto pool=duelSpawnCandidates(c,w,nullptr,zones);check("Several safe alternatives on real floor geometry",pool.size()>=4);
 bool safe=true;for(Vec3 p:pool){auto trial=c;trial.botStart=p;safe&=std::hypot(p.x-c.botStart.x,p.y-c.botStart.y)<=c.botSpawnRadius+.1f&&std::abs(p.z-c.botStart.z)<=90.f&&validateDuelConfig(trial,w,zones).empty()&&canDuelNavigate(trial,w,nullptr)&&p.x<1321; }
 check("All alternatives stay within radius, supported floor, collision, fall, and reachability",safe);
 auto samePool=duelSpawnCandidates(c,w,nullptr,zones);bool deterministic=pool.size()==samePool.size();for(size_t i=0;i<pool.size()&&deterministic;i++)deterministic&=samePosition(pool[i],samePool[i]);check("Geometry sampler deterministic",deterministic);
 CustomDuel duel(c,w,{},zones),repeat(c,w,{},zones);duel.reset(31);repeat.reset(31);
 bool same=true,distinct=true,inside=true,center=true;Vec3 previous{};
 for(int i=0;i<20;i++){auto a=duel.appear(0,{},c.playerStart),b=repeat.appear(0,{},c.playerStart);if(!a||!b){same=inside=false;break;}same&=samePosition(*a,*b);inside&=std::any_of(pool.begin(),pool.end(),[&](Vec3 p){return samePosition(p,*a);});center&=samePosition(duel.config().botStart,c.botStart)&&samePosition(duel.actualBotStart(),*a);if(i)distinct&=!samePosition(previous,*a);previous=*a;duel.playerDied();repeat.playerDied();duel.tick(1.1f);repeat.tick(1.1f);duel.playerBack();repeat.playerBack();}
 check("Actual rounds choose certified alternative points",inside);check("Identical seed yields identical sequence of rounds",same);check("No consecutive repeat with more than one certified point",distinct);check("Authored center remains unchanged by actual spawn",center);
 c.botSpawnRadius=0;CustomDuel fixed(c,w,{},zones);fixed.reset(9);auto fixedPos=fixed.appear(0,{},c.playerStart);check("Zero radius exactly preserves fixed authored spawn",fixedPos&&samePosition(*fixedPos,c.botStart)&&fixed.spawnCandidateCount()==0);
 c.botSpawnRadius=-1;check("Negative radius rejected",!validateDuelConfig(c,w,zones).empty());c.botSpawnRadius=2001;check("Above maximum rejected",!validateDuelConfig(c,w,zones).empty());c.botSpawnRadius=std::numeric_limits<float>::quiet_NaN();check("NaN radius rejected",!validateDuelConfig(c,w,zones).empty());c.botSpawnRadius=2000;check("Maximum 20m radius valid",validateDuelConfig(c,w,zones).empty());
 c.botSpawnRadius=450;std::swap(c.playerStart,c.botStart);std::swap(c.playerYaw,c.botYaw);CustomDuel swapped(c,w,{},zones);auto swappedPos=swapped.appear(0,{},c.playerStart);check("Swap preserves circle centered on new authored opponent",swappedPos&&std::hypot(swappedPos->x-c.botStart.x,swappedPos->y-c.botStart.y)<=450&&swapped.config().botSpawnRadius==450&&samePosition(swapped.config().botStart,c.botStart));
 World tiny;tiny.add({{-350,-350,-50},{350,350,0}});tiny.add({{990,-10,-50},{1010,10,0}});tiny.prepare();DuelConfig f{{0,0,3},{1000,0,3},0,3.14f,true,3,true,300};CustomDuel fallback(f,tiny);auto point=fallback.appear(0,{},f.playerStart);check("No supported alternatives falls back to authored center",fallback.spawnCandidateCount()==0&&point&&samePosition(*point,f.botStart));
 std::printf("%d failures\n",bad);return bad?1:0;
}
