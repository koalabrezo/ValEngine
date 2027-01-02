#include "game/drills/custom_duel.h"
#include "game/modes/game_mode.h"
#include "game/modes/ranks.h"
#include "game/maps/level.h"
#include <cstdio>
#include <cmath>
int main(){
    int failed=0;auto check=[&](const char* name,bool ok){std::printf("%s %s\n",ok?"ok":"FAIL",name);failed+=!ok;};
    Level level;level.blocksWorld.add({{-2000,-2000,-50},{2000,2000,0}});level.blocksWorld.prepare();Settings settings;settings.botsRank=3;
    DuelConfig config{{0,0,1},{600,0,1},0,3.14f,true};
    check("Legacy aggregate inherits rank",config.botRank==-1);
    check("Valid inherited difficulty",validateDuelConfig(config,level.world(),{}).empty());
    config.botRank=-2;check("Reject invalid negative rank",!validateDuelConfig(config,level.world(),{}).empty());
    config.botRank=9;check("Reject invalid high rank",!validateDuelConfig(config,level.world(),{}).empty());
    config.botRank=0;level.drill=CustomDuel::place(config);auto iron=makeGameMode(level)->botRules(settings,true);
    config.botRank=8;level.drill=CustomDuel::place(config);auto radiantMode=makeGameMode(level);auto radiant=radiantMode->botRules(settings,true);
    check("Native rank affects actual reaction",iron.reaction>radiant.reaction*3);
    check("Native rank affects actual aim error",iron.error>radiant.error*4);
    check("Native rank affects actual head aim",radiant.head>iron.head);
    check("Native rank affects actual recoil control",radiant.control>iron.control);
    check("Opponent count unchanged",iron.living==1&&radiant.living==1);
    check("Settings not modified by rank selection",settings.botsRank==3);
    settings.botsRank=0;auto unchanged=radiantMode->botRules(settings,true);
    check("Active duel difficulty independent of global rank",std::abs(unchanged.error-radiant.error)<.001f&&std::abs(unchanged.reaction-radiant.reaction)<.001f);
    level.drill=DrillPlace{};auto normal=makeGameMode(level);auto old=normal->botRules(settings,true);settings.botsRank=8;auto advanced=normal->botRules(settings,true);
    check("Ordinary drills still inherit live global rank",old.reaction>advanced.reaction);
    check("Iron and Radiant rank both validate",validateDuelConfig(config,level.world(),{}).empty());
        config.botMoves=false;CustomDuel stationary(config,level.world());auto spawn=stationary.appear(0,{},config.playerStart);stationary.tick(1.1f);Bot dummy;dummy.j.pos=config.botStart;dummy.j.onGround=true;dummy.seesPlayer=dummy.aware=true;dummy.yaw=1.5f;dummy.nShot=3;dummy.wait=.4f;dummy.shooting=false;stationary.prepare(0,dummy,.02f);
    auto c=stationary.drive(0,dummy,.02f);check("Stationary command has no voluntary movement",c.forward==0&&c.side==0&&!c.jump&&!c.jumpHeld);
    check("Stationary bot still prepares to fight",!dummy.dozes&&!dummy.holdsFire);
    check("Stationary bot starts at authored spawn",spawn&&spawn->x==config.botStart.x);
    stationary.playerDied();stationary.tick(1.1f);stationary.playerBack();auto respawn=stationary.appear(0,{},config.playerStart);
    check("Stationary rank and spawn survive round reset",respawn&&respawn->x==config.botStart.x&&!stationary.config().botMoves&&stationary.config().botRank==8);
    config.botMoves=true;CustomDuel moving(config,level.world());moving.appear(0,{},config.playerStart);moving.tick(1.1f);dummy.yaw=3.14f;dummy.seesPlayer=dummy.aware=true;moving.prepare(0,dummy,.02f);
    bool didMove=false;for(int i=0;i<500;++i){auto d=moving.drive(0,dummy,.02f);didMove|=d.forward!=0||d.side!=0||d.jump;}
    check("Moving native policy can issue movement while fighting",didMove);
    std::swap(config.botStart,config.playerStart);std::swap(config.botYaw,config.playerYaw);CustomDuel swapped(config,level.world());
    check("Swapped same-map config validates and spawns opponent on prior player point",validateDuelConfig(config,level.world(),{}).empty()&&swapped.appear(0,{},config.playerStart)->x==0);
    check("Swapping preserves selected difficulty and movement",swapped.config().botRank==8&&swapped.config().botMoves);
    std::printf("%d failures\n",failed);return failed?1:0;
}
