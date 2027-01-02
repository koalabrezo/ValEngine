#include "game/team/nightfall.h"
#include <cstdio>
#include <fstream>
#include <set>

int main() {
    int errors = 0;
    const auto check = [&](bool ok, const char* text) {
        std::printf("%s %s\n",ok ? "ok" : "FAIL", text);
        errors += !ok;
    };
    World world;
    world.add(Box{{-3200,-1850,-50},{3200,3200,0}});
    world.prepare();
    auto ways = std::make_shared<Ways>();
    ways->find(world,{{}});
    Bots bots;
    Player me;
    float life = 150;
    Nightfall game(world,ways,bots,me,life,{});
    check(game.configure({}),"relay arena is connected");
    game.reset(7);
    me.pos = game.start;
    check(game.wait()==0 && !game.holds(),"combat is enabled during setup and the first wave");
    game.interact(true,true,.02f);
    check(game.rolling() && game.credits == 100,"open debits once");
    game.interact(true,true,.02f);
    std::set<BotGun> seen;
    for (int i=0;i<70;++i) {
        game.tick(.05f);
        seen.insert(game.display.gun);
    }
    check(seen.size()>=4 && game.offer && !game.rolling(),"carousel resolves");
    game.interact(true,true,.02f);
    check(!game.offer && game.equip && game.credits == 100,"take once");
    game.equip.reset();
    game.interact(true,true,.02f);
    check(!game.rolling(),"insufficient credits");
    for (int i=1;i<8 && !game.legendary;++i) {
        game.credits=1000;
        game.interact(true,true,.01f);
        game.tick(3.3f);
        game.interact(true,true,.01f);
        game.equip.reset();
    }
    check(game.legendary && game.draws <= 8,"legendary guarantee");
    game.reset(7);
    check(!game.legendary && game.credits == 1000 && !game.appear(0,{},{}),"restart clears run and grants preparation time");
    me.pos=game.relays[0].pos;
    game.relays[0].hp=10;
    game.interact(true,true,.6f);
    game.interact(false,false,.4f);
    check(game.relays[0].hp==10 && game.repair==0,"interrupted repair");
    game.interact(true,true,1.1f);
    check(game.relays[0].hp==45,"repair damaged relay");
    game.tick(14);
    bots.list.resize(1);
    auto& bot = bots.list.front();
    bot.life=0;
    check(game.appear(0,{},{}).has_value(),"first wave spawn");
    game.died(0);
    game.died(0);
    check(game.kills==1 && game.drops.size()==1 && game.career.xp==30,"no double reward");
    me.pos={};
    game.interact(true,true,.05f);
    check(game.equip && game.drops.empty(),"recover gun");
    for (int i=1;i<game.total;++i) {
        game.tick(1.6f);
        game.appear(0,{},{});
        game.died(0);
    }
    game.tick(.1f);
    check(game.wave==2 && game.rest>0 && game.career.best==1,"wave bonus and respite");
    check(game.zone==1 && game.trail.size()>=2,"route to a new district");
    game.tick(7.5f);
    check(game.appear(0,{},{}).has_value() && game.horde[0].hunter,"runner pursues the player between districts");
    game.died(0);
    game.tick(80);
    check(game.appear(0,{},{}).has_value(),"next wave");
    bot.j.pos=game.relays[game.zone].pos;
    game.relays[game.zone].hp=1;
    game.prepare(0,bot,.51f);
    check(game.finished && !game.killed && game.holds(),"loss of the active relay ends run");
    game.reset(7);
    game.playerDied();
    check(game.finished && game.killed && game.career.best==1 && game.kills==0,"death ends run but keeps best");
    game.career.xp=4000;
    check(game.career.tier()==10 && game.guarantee()==5 && game.cost()==750 && game.capacity()==130,"permanent pass perks");
    game.career.worn=32;
    const auto path = std::filesystem::current_path()/"nightfall-test.sav";
    NightCareer restored;
    check(game.career.write(path) && restored.read(path) && restored.xp==4000 && restored.best==1 && restored.worn==32,"save round trip");
    std::ofstream(path)<<"NIGHTFALL-1 -5";
    check(!restored.read(path) && restored.xp==4000,"reject partial save");
    std::filesystem::remove(path);
    // Exercise the district cycle including an active runner and the fifth-wave titan.
    World plaza;
    plaza.add(Box{{-3600,-12500,250},{6900,2300,300}});
    plaza.prepare();
    auto network=std::make_shared<Ways>();
    network->find(plaza,{{1800,-10500,300}});
    Nightfall tour(plaza,network,bots,me,life,{});
    if (tour.configure({1800,-10500,300},{{5500,-7300,300},{-2600,-7500,300}})) {
        tour.reset(11);
        bool titan=false, moved=true;
        for(int w=1;w<=5;++w) {
            me.pos=tour.relays[tour.zone].pos;
            tour.tick(90);
            const int count=tour.total;
            for (int j=0;j<count;++j) {
                tour.tick(1.7f);
                const auto spawn=tour.appear(0,{},{});
                if(!spawn) break;
                if(w==5 && !j) titan=tour.horde[0].kind==Nightfall::Kind::Titan;
                bot.life=0;
                bot.j.pos=*spawn;
                tour.died(0);
            }
            tour.tick(.1f);
            moved &= tour.zone==w%5 && tour.trail.size()>=2 && tour.rest>15;
        }
        check(moved && tour.wave==6 && tour.career.best==5,"full circuit of five separated sites");
        check(titan,"titan leads fifth wave");
    } else check(false,"configure five districts");
    // Upgrade profiles in memory, retaining the selected cosmetics and old XP.
    std::ofstream(path)<<"NIGHTFALL-2 14660 10 347 512";
    NightCareer legacy;
    check(legacy.read(path) && legacy.xp==14660 && legacy.worn==512 && legacy.freePoints()==3,"v2 carry-over");
    game.career=legacy;
    game.reset(3);
    check(game.spend(6) && game.spend(6) && game.spend(6) && !game.spend(0) && !game.spend(-1)
          && game.gunScale()>1.15f,"allocate only earned points");
    game.respec();
    check(game.career.freePoints()==3 && game.career.worn==512,"free respec preserves loadout");
    game.credits=10000;
    check(game.purchase(2) && game.credits==9100 && game.capacity()==150 && game.relays[1].hp==150,"fortification affects current run");
    check(game.purchase(2) && game.purchase(2) && !game.purchase(2) && game.capacity()==190,"machine cap");
    game.reset(4);
    check(game.capacity()==130 && game.gear[2]==0 && game.credits==1200,"gear resets");
    me.pos=game.start;
    game.relays[0].hp=30;
    check(game.power(0) && !game.power(0) && game.relays[0].hp==45 && game.incoming(100)<41,"shield and repair");
    game.tick(15);
    auto point=game.appear(0,{},me.pos);
    if(point) {
        bot.j.pos=me.pos+Vec3{180,0,0};
        bot.life=400;
        bot.alive=true;
        game.horde[0].maxHp=400;
        check(game.power(1) && game.horde[0].frost>0 && !game.power(1),"cryo cooldown");
        check(game.power(2) && bot.life==275 && !game.power(2),"pulse credit and cooldown");
        bot.alive=false;
    } else check(false,"ability encounter spawn");
    game.op=5;
    game.reset(4);
    game.tick(14);
    game.tick(4.1f);
    check(!game.fields.empty(),"storm telegraphs an attack");
    bots.shots.clear();
    me.pos.x+=500;
    game.tick(2);
    check(bots.shots.empty(),"dodge hazard");
    game.tick(6);
    game.tick(2);
    check(bots.shots.size()==1 && bots.shots[0].damage>0,"hazard fires once");
    game.op=2;
    game.reset(3);
    game.samples={me.pos};
    game.parcel=me.pos;
    game.tick(.1f);
    check(game.samplesTaken==1 && game.career.caches==1 && game.credits==1550,"recover crystal and supply cache");
    game.registerShot(true,true,false);
    game.registerShot(false,true,true);
    check(game.precise==1 && game.firearms==1,"contract weapon categories");
    game.wave=5;
    game.tick(20);
    game.cleared=game.total;
    game.tick(.1f);
    check(!game.won && !game.finished && game.wave==6,"extra wave for missing quota");
    game.career.xp=NightCareer::threshold(100);
    check(game.career.points()==100,"last mastery milestone");
    int waves=0;
    bool valid=true;
    for(int id=0;id<40;++id) for(int difficulty=0;difficulty<4;++difficulty) {
        game.op=id;
        game.grade=difficulty;
        game.reset(8);
        const int n=game.length(difficulty), quota=game.quota(id,difficulty);
        waves+=n;
        game.firearms=game.precise=game.samplesTaken=quota;
        for(int w=1;w<=n;++w) {
            me.pos=game.relays[game.zone].pos;
            game.tick(100);
            game.tick(10);
            game.cleared=game.total;
            game.tick(.02f);
            valid &= game.finished==(w==n);
        }
        valid &= game.won && game.firstWin && game.news().good && (game.career.medals[id] & (1<<difficulty));
    }
    check(valid && game.career.stars()==160 && waves==1760,"160 independent awards, 1760 minimum waves");
    game.op=0;
    game.grade=0;
    game.reset(5);
    game.tick(20);
    game.wave=5;
    game.intact=4;
    game.cleared=game.total;
    game.tick(.1f);
    check(game.won && !game.firstWin && game.career.stars()==160,"replay does not farm medals");
    check(game.career.write(path) && restored.read(path) && restored.stars()==160 && restored.worn==512,"v3 progression reload");
    std::ofstream(path)<<"NIGHTFALL-3 10000 10 77 512 0 0";
    check(!restored.read(path) && restored.stars()==160,"partial career leaves last good state untouched");
    std::filesystem::remove(path);
    return errors;
}
