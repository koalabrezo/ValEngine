#include "game/drills/custom_duel.h"
#include <cstdio>
#include <cmath>
#include <limits>
#include <chrono>
int main(){
 int failed=0;auto check=[&](const char* n,bool ok){std::printf("%s %s\n",ok?"ok":"FAIL",n);failed+=!ok;};
 auto nearValue=[](Vec3 a,Vec3 b,float epsilon=.01f){return dot(a-b,a-b)<=epsilon*epsilon;};
 World w;w.add({{-10000,-10000,-50},{10000,10000,0}});w.add({{900,350,0},{1400,850,450}});w.prepare();
 DuelConfig c{{0,0,3},{500,0,3},-.9f,.8f,false,0,false,700,DuelBotSpawnMode::Points};
 for(int y=0;y<20;++y)for(int x=0;x<20;++x)c.botSpawnPoints.push_back({{900.f+x*180,-1800.f-y*180,3},.01f*float(x+y)});
 c.botSpawnPoints.push_back({{930,500,453},1.25f});
 c.botSpawnPoints.push_back({c.botStart,2}); // duplicate
 c.botSpawnPoints.push_back({{510,0,3},2});  // nearValue duplicate
 c.botSpawnPoints.push_back({c.playerStart,0});
 c.botSpawnPoints.push_back({{300,0,900},0});
 c.botSpawnPoints.push_back({{900,350,3},0});
 c.botSpawnPoints.push_back({{300,500,3},std::numeric_limits<float>::quiet_NaN()});
 auto t=std::chrono::steady_clock::now();CustomDuel a(c,w),b(c,w);auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();std::printf("candidate count=%zu invalid=%zu paired-construction-ms=%.3f\n",a.spawnCandidateCount(),a.invalidSpawnPointCount(),ms);
 check("Unlimited authored vector preserves over 400 valid points",a.spawnCandidateCount()==402);
 check("Duplicates, overlapping player, no floor, solid and invalid yaw rejected",a.invalidSpawnPointCount()==6);
 check("Elevated explicit spawn independently valid",validateDuelBotSpawn(c,c.botSpawnPoints[400],w,{}).empty());
 a.reset(123);b.reset(123);bool seq=true,notRepeat=true,facing=true,unchanged=true,sawHeight=false;Vec3 prev{};
 for(int i=0;i<2000;++i){
   auto p=a.appear(0,{},c.playerStart),q=b.appear(0,{},c.playerStart);if(!p||!q){seq=false;break;}
   seq&=nearValue(*p,*q)&&std::abs(a.actualBotYaw()-b.actualBotYaw())<.001f;
   if(i)notRepeat&=!nearValue(*p,prev);
   prev=*p;sawHeight|=p->z>400;
   Bot bot;bot.j.pos=*p;bot.j.onGround=true;a.prepare(0,bot,.02f);
   facing&=std::abs(bot.yaw-a.actualBotYaw())<.001f;
   unchanged&=nearValue(a.config().botStart,c.botStart)&&a.config().botYaw==c.botYaw&&a.config().botSpawnPoints.size()==407;
   a.playerDied();b.playerDied();a.tick(1.1f);b.tick(1.1f);a.playerBack();b.playerBack();
 }
 check("Same seeded rounds reproducible for 2000 point selections",seq);
 check("No immediate repeated point across random rounds",notRepeat);
 check("Real bot preparation uses individual authored yaw",facing);
 check("Independent elevated floor selected by native round",sawHeight);
 check("Author center, primary yaw and unlimited extras preserved",unchanged);
 DuelConfig fixed=c;fixed.botSpawnMode=DuelBotSpawnMode::Fixed;CustomDuel fx(fixed,w);auto p=fx.appear(0,{},fixed.playerStart);
 check("Explicit fixed ignores saved nonzero circle and points",p&&nearValue(*p,fixed.botStart)&&fx.spawnCandidateCount()==0&&fx.actualBotYaw()==fixed.botYaw);
 DuelConfig circle=c;circle.botSpawnMode=DuelBotSpawnMode::Circle;CustomDuel cir(circle,w);p=cir.appear(0,{},circle.playerStart);
 check("Explicit circle ignores authored alternatives",p&&cir.spawnCandidateCount()>0&&std::hypot(p->x-circle.botStart.x,p->y-circle.botStart.y)<=700.1f&&cir.actualBotYaw()==circle.botYaw);
 circle.botSpawnMode=DuelBotSpawnMode::Automatic;CustomDuel legacy(circle,w);check("Legacy radius-only config remains circle",legacy.spawnCandidateCount()==cir.spawnCandidateCount());
 DuelConfig fallback=c;fallback.botSpawnPoints={{fallback.playerStart,0},{fallback.botStart,1},{{123,123,900},0}};CustomDuel one(fallback,w);p=one.appear(0,{},fallback.playerStart);
 check("All rejected extras fallback to valid authored primary",one.spawnCandidateCount()==1&&one.invalidSpawnPointCount()==3&&p&&nearValue(*p,fallback.botStart));
 DuelConfig swap=c;std::swap(swap.playerStart,swap.botStart);std::swap(swap.playerYaw,swap.botYaw);CustomDuel switched(swap,w);
 check("Swap primary pair keeps extras and selected mode",nearValue(switched.config().botStart,c.playerStart)&&switched.config().botYaw==c.playerYaw&&switched.config().botSpawnPoints.size()==c.botSpawnPoints.size()&&switched.config().botSpawnMode==DuelBotSpawnMode::Points);
 check("Swap revalidates against new player",switched.invalidSpawnPointCount()>=1);
 c.botSpawnMode=static_cast<DuelBotSpawnMode>(99);check("Unknown explicit mode rejected",!validateDuelConfig(c,w,{}).empty());
 std::printf("%d failures\n",failed);return failed?1:0;
}
