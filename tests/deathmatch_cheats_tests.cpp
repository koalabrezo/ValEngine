#include "game/deathmatch/deathmatch.h"
#include "game/modes/game_mode.h"
#include "game/maps/level.h"
#include "game/settings/settings.h"
#include <cstdio>
#include <cmath>
#include <fstream>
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
 std::printf("%d failures\n",bad);return bad?1:0;
}
