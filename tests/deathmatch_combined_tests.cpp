#include "game/deathmatch/deathmatch.h"
#include "game/modes/game_mode.h"
#include "game/maps/level.h"
#include "game/settings/settings.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <map>
#include <algorithm>
static BotSkeleton skeleton(){BotSkeleton e;e.names={"Root"};e.parents={-1};e.boxes={{0,Body,{0,0,100},{0,0,130},20},{0,Head,{0,0,165},{0,0,165},12}};const Bone o{{},{},{1,1,1}};for(auto& body:e.base)body={o};e.add("Idle_LB",{0,1,{0},{{{o}},{{o}}}});return e;}
struct Metrics{float distance=0,moving=0,crouch=0,fighting=0,unknown=0,firstSight=-1,firstShot=-1;int shots=0,kills=0,changes=0;Vec3 start{};bool started=false;};
void bag(Metrics& a,const Bots& b,float t,std::map<size_t,std::pair<Vec3,bool>>& previous){
 for(size_t i=0;i<b.list.size();i++){const auto& x=b.list[i];auto prior=previous.find(i);if(x.alive&&x.exists){if(!a.started){a.started=true;a.start=x.j.pos;}if(prior!=previous.end()&&prior->second.second){Vec3 delta=x.j.pos-prior->second.first;float dist=std::hypot(delta.x,delta.y);if(dist<60)a.distance+=dist;}
 if(horizontalSpeed(x.j)>35)a.moving+=kStep;if(x.j.height<175)a.crouch+=kStep;if(x.fights())a.fighting+=kStep;if(!x.seesPlayer&&x.aware)a.unknown+=kStep;if(a.firstSight<0&&x.seesPlayer&&x.aware)a.firstSight=t;}
 previous[i]={x.j.pos,x.alive&&x.exists};}
 if(a.firstShot<0&&!b.shots.empty())a.firstShot=t;a.shots+=int(b.shots.size());a.kills+=int(b.kills.size());
}
std::vector<FreeStart> arenaStarts(){std::vector<FreeStart> r;for(int x=0;x<7;x++)for(int y=0;y<5;y++)r.push_back({{-2700.f+900*x,-1800.f+900*y,0},{0,1.5f,3},(x+y)%2==0});return r;}
void build(World& w){w.add({{-3500,-2600,-50},{3500,2600,0}});for(int x=0;x<3;x++)for(int y=0;y<3;y++){float px=-2000+1800*x,py=-1400+1300*y;w.add({{px,py,0},{px+600,py+60,400}});w.add({{px,py,0},{px+60,py+500,400}});}w.prepare();}
Metrics measureDm(int rank,bool shoots,const World& w,const std::shared_ptr<const Ways>& nav){Deathmatch game(arenaStarts(),w,nav,40);Bots bots;bots.pilot=&game;bots.init(skeleton(),{});Level level;level.drill=Deathmatch::place();auto mode=makeGameMode(level);Settings settings;settings.botsRank=float(rank);settings.deathmatchBotsShoot=shoots?1.f:0.f;settings.botsShoot=0;bots.rules=mode->botRules(settings,true);bots.rules.playerOut=true;game.setRank(rank);bots.reset(17);game.reset(17);Player p;p.pos={0,0,-5000};MovementSettings mov;Metrics a;std::map<size_t,std::pair<Vec3,bool>> previous;
 for(int i=0;i<int(24/kStep);i++){bots.step(w,p,mov);bag(a,bots,float(i)*kStep,previous);bots.kills.clear();bots.shots.clear();bots.steps.clear();}return a;}

int main(int argc,char** argv){
 int bad=0;auto check=[&](const char* n,bool ok){std::printf("%s %s\n",ok?"ok":"FAIL",n);bad+=!ok;};
 Settings s;Level level;level.drill=Deathmatch::place();auto mode=makeGameMode(level);
 s.drillAmmo=0;s.endlessAbilities=1;s.invulnerable=1;s.botsShoot=0;s.botsHitboxes=1;s.unlimitedDrillTime=1;
 check("New DM defaults stay vanilla despite global practice cheats",s.deathmatchAbilities==0&&s.deathmatchEndlessAbilities==0&&s.deathmatchInvulnerable==0&&s.deathmatchAmmo==2&&s.deathmatchBotsShoot==1&&s.deathmatchHitboxes==0&&s.deathmatchUnlimitedTime==0);
 auto rules=mode->botRules(s,true);check("Vanilla DM remains 13 FFA bots with firing and armor",rules.living==13&&rules.everyone&&rules.shootBack&&rules.armor);
 check("Vanilla DM ignores global infinite ammo",!mode->endlessMagazine(s)&&!mode->endlessReserve(s));
 s.deathmatchAmmo=1;check("Independent DM reserve cheat keeps reload",!mode->endlessMagazine(s)&&mode->endlessReserve(s));
 s.deathmatchAmmo=0;check("Independent DM no-reload cheat uses native Ammo mode",mode->endlessMagazine(s)&&mode->endlessReserve(s));
 s.deathmatchBotsShoot=0;check("Independent DM fire cheat stops bots without changing FFA rules",!mode->botRules(s,true).shootBack&&mode->botRules(s,true).everyone&&mode->botRules(s,true).living==13);
 level.drill=DrillPlace{};auto ordinary=makeGameMode(level);check("Ordinary drill retains global cheat selection",ordinary->endlessMagazine(s)&&ordinary->endlessReserve(s)&&!ordinary->botRules(s,true).shootBack);
 s.deathmatchAbilities=1;s.deathmatchEndlessAbilities=1;s.deathmatchInvulnerable=1;s.deathmatchHitboxes=1;s.deathmatchUnlimitedTime=1;
 check("DM toggles leave shared practice fields unchanged",s.endlessAbilities==1&&s.invulnerable==1&&s.drillAmmo==0&&s.botsShoot==0&&s.botsHitboxes==1);
 const auto dir=std::filesystem::path(argc>1?argv[1]:".");
 const auto path=dir/"dm-test-settings.ini";auto old=dir/"dm-old-test-settings.ini";
 check("Save DM separate options",saveSettings(s,path));Settings loaded;
 check("Read persisted independent options",loadSettings(loaded,path)&&loaded.deathmatchAbilities==1&&loaded.deathmatchAmmo==0&&loaded.deathmatchBotsShoot==0&&loaded.deathmatchUnlimitedTime==1&&loaded.deathmatchHitboxes==1);
 std::ofstream(old)<<"drill_ammo=0\ninvulnerable=1\nendless_abilities=1\n";Settings migrated;
 check("Old settings without DM keys keep vanilla defaults",loadSettings(migrated,old)&&migrated.drillAmmo==0&&migrated.invulnerable==1&&migrated.deathmatchAmmo==2&&migrated.deathmatchAbilities==0&&migrated.deathmatchInvulnerable==0);
 World w;w.add({{-15000,-15000,-50},{15000,15000,0}});w.prepare();std::vector<FreeStart> starts;for(int i=0;i<14;++i)starts.push_back({{100.f+i*900.f,0,3},{0},true});
 Deathmatch dm(starts,w,std::make_shared<Ways>(),40);dm.skipCountdown();dm.tick(12.f);const float before=*dm.clock();
 check("Vanilla DM countdown runs",std::abs(before-528)<.01);
 dm.setUnlimitedTime(true);dm.tick(1000.f);check("Unlimited clock freezes remaining time without ending match",!dm.ended()&&std::abs(*dm.clock()-before)<.01);
 dm.setUnlimitedTime(false);dm.tick(5.f);check("Disabling unlimited resumes remaining clock",std::abs(*dm.clock()-(before-5))<.01&&!dm.ended());
 const auto botStart=dm.appear(0,{},{});Bots bots;bots.pilot=&dm;Bot b;b.j.pos=*botStart;b.life=150;b.exists=b.alive=true;b.safe=0;bots.list.push_back(b);
 auto hit=bots.abilityDamage(0,300.f,{0,0,3});
 check("Native ability lethality credits exactly one standard DM kill",hit.killed&&dm.fighter(0).kills==1&&dm.fighter(1).deaths==1&&dm.packs().size()==1);
 bots.abilityDamage(0,300.f,{0,0,3});check("Duplicate lethal cannot double score",dm.fighter(0).kills==1&&dm.fighter(1).deaths==1);
 dm.killedBy(1);dm.playerDied();check("Normal DM death awards enemy fighter and drops pack",dm.fighter(0).deaths==1&&dm.fighter(2).kills==1&&dm.packs().size()==2);
 dm.tick(Deathmatch::kRespawn+.1f);check("Standard DM automatic respawn remains eligible",dm.mayReturn());dm.comeBack();check("Respawn preserves score and standard protection/shop",!dm.isDown()&&dm.isSafe()&&dm.mayBuy()&&dm.fighter(0).kills==1);
 dm.usedAbility();check("Offensive ability releases protected spawn/shop without fake gun noise",!dm.isSafe()&&!dm.mayBuy());
 Deathmatch goal(starts,w,std::make_shared<Ways>(),1);goal.skipCountdown();goal.setUnlimitedTime(true);auto pos=goal.appear(0,{},{});Bots one;one.pilot=&goal;Bot t;t.j.pos=*pos;t.life=150;t.exists=t.alive=true;one.list.push_back(t);one.abilityDamage(0,200.f,{0,0,3});check("Unlimited time still ends at ordinary kill goal",goal.ended()&&goal.fighter(0).kills==1);
 World arena;build(arena);auto nav=std::make_shared<Ways>();nav->find(arena,{arenaStarts()[0].feet});
 auto iron=measureDm(0,true,arena,nav),radiant=measureDm(8,true,arena,nav),quiet=measureDm(8,false,arena,nav);
 check("Combined DM rank patch preserves native movement and firing",iron.started&&radiant.started&&iron.distance>100&&radiant.distance>100&&iron.shots>0&&radiant.shots>0);
 check("Rank changes actual combined DM movement over same seed",std::abs(iron.distance-radiant.distance)>50);
 check("DM independent no-shoot rule disables bot-v-bot fire without freezing native navigation",quiet.started&&quiet.distance>100&&quiet.shots==0&&quiet.kills==0);
 std::printf("metrics Iron %.1f cm / %d shots; Radiant %.1f cm / %d shots; Radiant no-fire %.1f cm / %d shots\n",iron.distance,iron.shots,radiant.distance,radiant.shots,quiet.distance,quiet.shots);
 std::printf("%d failures\n",bad);return bad?1:0;
}

