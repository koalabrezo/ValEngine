#include "game/team/nightfall.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
    float dist(Vec3 a, Vec3 b) { return std::sqrt(dot(a-b, a-b)); }
    float bearing(Vec3 a, Vec3 b) { return std::atan2(b.y-a.y, b.x-a.x); }
    constexpr Vec3 lift{0,0,65};
}

bool NightCareer::read(const std::filesystem::path& path) {
    std::error_code e;
    if (!std::filesystem::exists(path,e)) return !e;
    std::ifstream in(path);
    std::string header, extra;
    NightCareer c;
    if (!(in >> header >> c.xp >> c.best >> c.slain) || (header != "NIGHTFALL-1" && header != "NIGHTFALL-2" && header != "NIGHTFALL-3")
        || (header != "NIGHTFALL-1" && !(in >> c.worn)) || c.worn<0 || c.worn>1023
        || c.xp < 0 || c.xp > 1000000000 || c.best < 0 || c.best > 1000000 || c.slain < 0 || c.slain > 100000000) return false;
    if(header=="NIGHTFALL-3") {
        for(auto* v:{&c.clears,&c.titans,&c.headshots,&c.caches})
            if(!(in>>*v) || *v<0 || *v>100000000) return false;
        for(int& v:c.medals) if(!(in>>v) || v<0 || v>15) return false;
        for(int& v:c.skills) if(!(in>>v) || v<0 || v>10) return false;
        if(c.freePoints()<0) return false;
    }
    if(in>>extra) return false;
    *this = c;
    return true;
}

bool NightCareer::write(const std::filesystem::path& path) const {
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp);
    out << "NIGHTFALL-3 " << xp << ' ' << best << ' ' << slain << ' ' << worn << '\n';
    out << clears << ' ' << titans << ' ' << headshots << ' ' << caches << '\n';
    for(int mask:medals) out << mask << ' ';
    out << '\n';
    for(int value:skills) out << value << ' ';
    out << '\n';
    out.close();
    return out && settleFile(tmp,path);
}

Nightfall::Nightfall(const World& world, std::shared_ptr<const Ways> ways, Bots& bots, Player& human, float& life, std::filesystem::path path)
    : world_(world), ways_(std::move(ways)), bots_(bots), human_(human), life_(life), path_(std::move(path)) {
    saveError = badFile_ = !path_.empty() && !career.read(path_);
}

void Nightfall::save(bool force) {
    if (!dirty_ || path_.empty() || badFile_ || (!force && flush_ > 0)) return;
    saveError = dirty_ = !career.write(path_);
    flush_ = saveError ? 10.f : 2.f;
}

// Place a pad on connected, open ground in each district. Each has its own cache
// anchor and approaches. Sampling directions keeps any one corridor from dominating.
bool Nightfall::configure(Vec3 chest, const std::vector<Vec3>& sites) {
    relays.clear();
    gates_.clear();
    caches_.clear();
    const int first = ways_->nearest(chest), spawn = ways_->nearest(chest+Vec3{0,-225,0});
    if (first < 0 || spawn < 0) return false;
    start = ways_->at(spawn);
    std::vector<Vec3> wanted{chest+Vec3{525,825,0}};
    if (sites.size()>=2) {
        wanted.insert(wanted.end(),{sites[0],{1125,-5100,220},sites[1],{75,900,340}});
    } else wanted.push_back(chest+Vec3{-1250,1450,0});
    for (Vec3 near : wanted) {
        const auto openSpot = [&](Vec3 center, float minRange) {
            float best = 1400;
            int id = -1;
            for (int j=0;j<int(ways_->size());++j) {
                Vec3 p=ways_->at(j);
                const float d=dist(p,center);
                if (d>=best || ways_->around(j).size()<6 || (minRange && dist(p,near)<minRange)) continue;
                if (world_.deeper(p+Vec3{0,0,9},86,116).background>1) continue;
                best = d;
                id = j;
            }
            return id;
        };
        int id = openSpot(near,0);
        if (id<0) id=ways_->nearest(near);
        if (id<0 || ways_->route(spawn,id,32000).empty() || ways_->route(id,spawn,32000).empty()) return false;
        const Vec3 point = ways_->at(id);
        const int loot = relays.empty()?first:openSpot(point+Vec3{0,-410,0},240);
        caches_.push_back(loot>=0 ? ways_->at(loot) : point+Vec3{0,-225,0});
        relays.push_back({point});
        auto& lanes = gates_.emplace_back();
        for (int k=0;k<12;++k) {
            const float a = k*.5235988f;
            const Vec3 goal=point+Vec3{std::cos(a),std::sin(a),0}*2040;
            float best=1800;
            int gate=-1;
            for (int j=0;j<int(ways_->size());++j) {
                const Vec3 p=ways_->at(j);
                const float d=dist(p,goal);
                if (d>=best || dist(point,p)<1390 || ways_->around(j).size()<5) continue;
                if (std::any_of(lanes.begin(),lanes.end(),[&](Vec3 q){return dist(p,q)<550;})) continue;
                gate=j;
                best=d;
            }
            if (gate>=0 && !ways_->route(gate,id,6300).empty()) lanes.push_back(ways_->at(gate));
        }
        if (lanes.empty()) return false;
    }
    box=caches_.front();
    return true;
}

const char* Nightfall::zoneName() const {
    static const char* names[]{"COURTYARD","SITE A","MID","SITE B","PLAZA"};
    return names[zone];
}

void Nightfall::guide() {
    trail=ways_->walk(world_,human_.pos,relays[zone].pos,34000);
    reroute_=.6f;
}

DrillPlace Nightfall::place() const {
    DrillPlace p;
    p.start = start;
    p.yaw = bearing(start,box);
    p.heals = false;
    p.bots.living = slots;
    p.bots.respawn = 1.25f;
    p.bots.corpse = 1.2f;
    p.bots.shootBack = false;
    p.bots.infected = true;
    p.bots.guns = {BotGun::Classic};
    return p;
}

void Nightfall::reset(unsigned seed) {
    save(true);
    rng_.seed(seed);
    resetOperation();
    horde = {};
    for (auto& pad : relays) pad.hp = capacity(), pad.hit = 0;
    drops.clear();
    offer.reset();
    equip.reset();
    finished = legendary = killed = false;
    wave = 1;
    zone = hunters_ = 0;
    box=caches_.front();
    transfer_=nextHunter_=reroute_=0;
    trail.clear();
    preview=-1;
    lid=0;
    sent_ = total = cleared = kills = draws = earned = 0;
    wait_ = 0; // preparation is interactive, including gunfire
    rest = 13;
    gap_ = banner_ = spin_ = roll = glow = repair = age = noticeTime = 0;
    fixing = -1;
    credits = (career.tier() >= 1 ? 1200 : 1000)+45*skill(3);
    life_ = 150;
}

void Nightfall::say(std::string text) { notice = std::move(text); noticeTime = 2.4f; }

void Nightfall::grant(int xp) {
    const int was = career.level(), before=career.points();
    earned += xp;
    career.xp = std::min(1000000000, career.xp + xp);
    dirty_ = true;
    if(career.points()>before) say("+1 MAITRISE    /    ATELIER");
    else if (career.level() != was) say("LEVEL " + std::to_string(career.level()) + (was <= 10 ? "    /    PASS UNLOCKED" : ""));
}

void Nightfall::finish(bool dead) {
    if (finished) return;
    finished = true;
    killed = dead;
    save(true);
}
void Nightfall::playerDied() { finish(true); }
Drill::News Nightfall::news() const {
    if (!finished) return {};
    return {won ? "VICTOIRE" : killed ? "OVERRUN" : "RELAY LOST", "NIGHTFALL", won, banner_, 1};
}

bool Nightfall::reach(Vec3 a, Vec3 b, float radius) const {
    return dist(a,b) < radius && std::abs(a.z-b.z) < 95 && !world_.raycast(a+lift,b+lift,true).found;
}

Nightfall::Interaction Nightfall::nearby() const {
    if (finished) return {};
    const Vec3 from = human_.pos;
    if (relays[zone].hp < capacity() && reach(from,relays[zone].pos,190)) return {Action::Repair,zone};
    const bool atBox = reach(from,box,265);
    if (atBox && offer) return {Action::Take};
    float best = 165;
    Interaction nearest{atBox ? Action::Open : Action::None};
    for (int i=0; i<int(drops.size()); ++i)
        if (!drops[i].med && reach(from,drops[i].pos,best)) {
            nearest = {Action::Loot,i};
            best = dist(from,drops[i].pos);
        }
    return nearest;
}

Nightfall::Prize Nightfall::randomGun(bool premium) {
    static constexpr BotGun guns[]{BotGun::Sheriff, BotGun::Ghost, BotGun::Stinger, BotGun::Bucky, BotGun::Spectre,
        BotGun::Bulldog, BotGun::Guardian, BotGun::Ares, BotGun::Judge, BotGun::Vandal, BotGun::Phantom, BotGun::Odin, BotGun::Operator};
    return {guns[premium ? 4 + rng_()%9 : rng_()%8]};
}

void Nightfall::interact(bool pressed, bool down, float dt) {
    const auto [what,i] = nearby();
    if (what != Action::Repair || !down || fixing != i) repair = 0, fixing = -1;
    if (what == Action::Repair && down) {
        fixing = i;
        repair += dt / (career.tier() >= 2 ? .75f : 1.f);
        if (repair >= 1) {
            repair = 0;
            auto& pad = relays[i];
            pad.hp = std::min(capacity(),pad.hp+35);
            say("RELAY    /    REPAIRED");
        }
    }
    if (!pressed || equip) return;
    if (what == Action::Open && !rolling()) {
        if (credits < cost()) { say("NEED " + std::to_string(cost()-credits) + " MORE CREDITS"); return; }
        credits -= cost();
        ++draws;
        roll = rollTime;
        spin_ = 0;
        display = randomGun(true);
    } else if (what == Action::Take) {
        equip = offer;
        if (equip->kunai) legendary = true;
        offer.reset();
    } else if (what == Action::Loot) {
        equip = drops[i].item;
        drops.erase(drops.begin()+i);
    }
}

void Nightfall::tick(float dt) {
    if (finished) { banner_ += dt; return; }
    age += dt;
    fieldTick(dt);
    lid=std::clamp(lid+dt*(open()?2.65f:-3.3f),0.f,1.f);
    flush_ -= dt;
    glow = std::max(0.f,glow-dt);
    noticeTime = std::max(0.f,noticeTime-dt);
    for (auto& pad : relays) pad.hit = std::max(0.f,pad.hit-dt);
    if (rolling()) {
        roll = std::max(0.f,roll-dt);
        if (roll <= 0) {
            if (!legendary && (draws >= guarantee() || rng_()%100 < 10)) display = {BotGun::Classic,true};
            else display = randomGun(true);
            offer = display;
            glow = 1;
            say(display.kunai ? "LEGENDARY    /    JETT KUNAI" : std::string("CACHE    /    ")+display.name());
        } else if ((spin_ -= dt) <= 0) {
            const auto prior = display.gun;
            do display = randomGun(true); while (display.gun == prior);
            const float p = 1-roll/rollTime;
            spin_ = .06f+.34f*p*p*p;
        }
    }
    std::erase_if(drops,[&](Drop& d) {
        if ((d.left -= dt) <= 0) return true;
        if (d.med && life_ > 0 && life_ < 150 && reach(human_.pos,d.pos,120+15.f*skill(4))) {
            life_ = std::min(150.f,life_+55);
            return true;
        }
        return false;
    });
    if ((reroute_-=dt)<=0) guide();
    if (transfer_>0 && !(open() && reach(human_.pos,box,350)) && (transfer_-=dt)<=0)
        box=caches_[zone];
    if (rest > 0) {
        nextHunter_ -= dt;
        if ((rest -= dt) > 0) return;
        rest = gap_ = 0;
        sent_ = cleared = 0;
        for (auto& s : horde) if (s.active) ++sent_;
        waveStarts();
        total = waveCount() + sent_;
        std::shuffle(gates_[zone].begin(), gates_[zone].end(), rng_);
        say(wave%5 ? "DEFEND THE RELAY" : "TITAN    /    HEAVY CONTACT");
    }
    gap_ -= dt;
    if (cleared >= total && total > 0 && life_ > 0) {
        const int bonus = relays[zone].hp >= 50 ? 400 : 200;
        credits += bonus;
        life_ = std::min(150.f, life_ + ((career.tier() >= 4 ? 65 : 45)+2.f*skill(9))/(strain()==5 ? 3 : 1));
        career.best = std::max(career.best,wave);
        say("WAVE CLEAR    /    +" + std::to_string(bonus) + " CR");
        grant(100 + (bonus == 400 ? 50 : 0));
        if(advanceOperation()) return;
        save(true);
        ++wave;
        nextZone();
        float length=0;
        for (size_t j=1;j<trail.size();++j) length+=dist(trail[j-1],trail[j]);
        rest = 13+std::clamp(length/415.f,6.f,55.f);
        transfer_=7;
        nextHunter_=6;
        hunters_=0;
        fixing=-1;
        repair=0;
    }
}

std::optional<Vec3> Nightfall::appear(size_t i, const std::vector<Bot>& bots, const Vec3&) {
    if (finished) return {};
    if (rest > 0) {
        if (wave==1 || nextHunter_>0 || rest<4 || hunters_>=std::min(5,1+wave/2)) return {};
        nextHunter_=1;
        const int playerNode=ways_->nearest(human_.pos);
        if (playerNode<0) return {};
        for (int k=0;k<100;++k) {
            const int node=int(rng_()%ways_->size());
            const Vec3 gate=ways_->at(node);
            const float gap=dist(gate,human_.pos);
            if (gap<850 || gap>1850 || ways_->route(node,playerNode,3200).empty()) continue;
            auto& s=horde[i];
            s={};
            s.active=s.hunter=true;
            s.last=gate;
            s.kind=Kind::Runner;
            ++hunters_;
            nextHunter_=4;
            return gate;
        }
        return {};
    }
    if (gap_ > 0 || sent_ >= total) return {};
    const auto& lanes=gates_[zone];
    for (size_t j=0; j<lanes.size(); ++j) {
        const auto gate = lanes[(size_t(sent_)+j)%lanes.size()];
        if (dist(gate,human_.pos) < 550 || std::any_of(bots.begin(),bots.end(),[&](const Bot& b){return b.alive && dist(b.j.pos,gate)<140;})) continue;
        Spawn& s = horde[i];
        s = {};
        s.active = true;
        s.last = gate;
        const int n=waveCount()-(total-sent_);
        s.hunter = strain()!=2 && (sent_%3==2 || strain()==0);
        const bool major=wave%5==0 || (op>=0 && wave==length(grade)) ||
                         ((strain()==4 || strain()==7) && wave%3==0);
        if(major && n<(strain()==4 ? 2 : 1)) s.kind=Kind::Titan;
        else if(((strain()==3 || strain()==7) && n%5==1) || (wave>=8 && n%13==6)) s.kind=Kind::Medic;
        else if((strain()==6 && n%5==1) || (wave>=6 && n%11==4)) s.kind=Kind::Spitter;
        else if(((strain()==0 || strain()==7) && n%2==0) ||
            (wave>=2 && rng_()%100<unsigned(std::min(50,15+wave*3)))) s.kind=Kind::Runner;
        gap_ = std::max(.28f,1.22f-.077f*wave-.035f*rank);
        ++sent_;
        return gate;
    }
    return {};
}

void Nightfall::died(size_t i) {
    Spawn& s = horde[i];
    if (finished || !s.active) return;
    s.active = false;
    if (rest<=0) ++cleared;
    const auto& b = bots_.list[i];
    if (b.life > 0) return; // lost off the map
    ++kills;
    career.slain=std::min(100000000,career.slain+1);
    const bool titan = s.kind == Kind::Titan;
    for(auto& timer:timers) timer=std::max(0.f,timer-.2f*gear[5]);
    if(titan) {
        ++career.titans;
        if(relic(4)) timers={};
        life_=std::min(150.f,life_+4*skill(8));
        credits+=50*skill(8);
    }
    credits+=5*skill(7);
    credits += (titan ? 650 : 125) + (career.tier() >= 3 ? 15 : 0);
    grant(titan ? 150 : s.kind == Kind::Runner ? 40 : 30);
    const Vec3 from = b.j.pos + lift;
    const auto floor = world_.raycast(from,from-Vec3{0,0,300},true);
    const Vec3 p = floor.found ? from-Vec3{0,0,300*floor.t} : b.j.pos;
    if(strain()==6) hazard(p,185,1.6f);
    if(objective()==2 && (kills%3==1 || titan)) samples.push_back(p);
    if (titan || kills%3==1) drops.push_back({p,randomGun(titan),career.tier() >= 8 ? 35.f : 25.f,false});
    else if (strain()!=5 && kills%3==0) drops.push_back({p,{},13,true});
    if (drops.size() > 30) drops.erase(drops.begin());
}

void Nightfall::prepare(size_t i, Bot& b, float dt) {
    Spawn& s = horde[i];
    const bool titan = s.kind == Kind::Titan, fast = s.kind == Kind::Runner;
    b.dozes = b.holdsFire = true;
    b.motion.infected = true;
    b.speedScale = std::clamp(.52f+.026f*wave+.022f*rank,.48f,.94f)*(titan ? .78f : fast ? 1.45f : 1.f);
    if (!s.maxHp) {
        const float base = 62.f+13*std::min(wave,50)+5*rank;
        s.maxHp = b.life = base * (titan ? 5.f : fast ? .78f : 1.f);
    }
    if (finished) return;
    s.link=std::max(0.f,s.link-dt);
    if(s.frost>0) {
        s.frost=std::max(0.f,s.frost-dt);
        s.walking=false;
        s.still=s.retry=s.wind=b.motion.lunge=0;
        return;
    }
    spell(s,b,dt);
    s.cooldown -= dt;
    s.retry -= dt;
    if (dist(b.j.pos,s.last)>65) s.still=0, s.last=b.j.pos;
    else s.still += dt;
    int target = s.hunter ? -1 : zone;
    const float distance = dist(b.j.pos,human_.pos);
    if (distance < 270 || (strain()!=2 && distance < (fast ? 1800 : 850) && world_.sees(b.j.pos+lift,human_.pos+lift))) target = -1;
    const Vec3 goal = target < 0 ? human_.pos : relays[target].pos;
    const bool hit = reach(b.j.pos,goal,target < 0 ? 145.f : 158.f);
    if (s.target != target) s.retry = s.wind = 0, s.target = target;
    if (hit) {
        s.walking = false;
        s.still = s.retry = 0;
        b.faces = bearing(b.j.pos,goal);
        if (s.cooldown <= 0) {
            s.wind += dt;
            if (s.wind >= .32f) {
                s.wind = 0;
                s.cooldown = fast ? .54f : 1.04f;
                const float harm = (15.f+rank*1.6f+std::min(wave,25))*(titan ? 2 : 1);
                if (target < 0) {
                    BotShot hitPlayer;
                    hitPlayer.from = b.j.pos+lift;
                    hitPlayer.who = int(i);
                    hitPlayer.agent = b.agent;
                    hitPlayer.damage = harm;
                    bots_.shots.push_back(hitPlayer);
                } else {
                    auto& pad = relays[target];
                    pad.hp = std::max(0.f,pad.hp-harm*.28f*(strain()==2?1.45f:1.f));
                    pad.hit = .6f;
                    if (pad.hp<=0) finish(false);
                }
            }
        }
    } else {
        s.wind = 0;
        if (s.retry <= 0 || (s.walking && (s.route.stuck() || s.route.there()))) {
            auto path = ways_->walk(world_,b.j.pos,goal,24000);
            s.walking = !path.empty() && s.route.begin(std::move(path),bearing(b.j.pos,goal));
            s.retry = target < 0 ? .43f : 2.6f;
        }
        b.faces = s.walking ? s.route.faces(b.j.pos) : bearing(b.j.pos,goal);
    }
    b.motion.lunge = s.wind/.32f;
    b.nods = -.15f+.09f*std::sin(b.motion.time*5);
}

Command Nightfall::drive(size_t i, const Bot& b, float dt) {
    auto& s = horde[i];
    if (finished || !s.walking) return {};
    return s.route.move(b,dt);
}

bool Nightfall::arrived(size_t i, const Bot&) {
    // Requeue a stranded spawn, without granting a kill or ending the wave early.
    if (finished || horde[i].still < 7) return false;
    horde[i].active = false;
    if (rest<=0) --sent_;
    return true;
}
