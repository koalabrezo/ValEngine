#pragma once
#include "game/drills/drill.h"
#include "game/drills/walker.h"
#include "game/maps/ways.h"
#include <filesystem>

// Only career milestones cross run boundaries. The arena, wallet and equipment reset together.
struct NightCareer {
    int xp = 0, best = 0, slain = 0, worn = 0;
    std::array<int,40> medals{};
    std::array<int,10> skills{};
    int clears = 0, titans = 0, headshots = 0, caches = 0;
    int stars() const;
    static constexpr int threshold(int n) { return n==0 ? 0 : 4000 + 3000*n + 130*n*(n-1); }
    int points() const;
    int freePoints() const;
    static constexpr int step = 400;
    static constexpr const char* perks[] = {
        "Salvage   /   +200 starting credits", "Field kit   /   25% faster repairs",
        "Bounty   /   +15 credits per kill", "Medic   /   +20 life between waves",
        "Overclock   /   +10% weapon damage", "Broker   /   -150 chest cost",
        "Engineer   /   +30 relay capacity", "Scavenger   /   +10s weapon drops",
        "Tempest   /   kunai reload in 4s", "Oracle   /   legendary by draw 5"
    };
    int level() const { return 1 + xp / step; }
    int tier() const { return std::min(10, level() - 1); }
    bool read(const std::filesystem::path& path);
    bool write(const std::filesystem::path& path) const;
};

class Nightfall final : public Drill {
public:
    static constexpr int slots = 12;
    static constexpr float rollTime = 3.2f;
    enum class Kind { Husk, Runner, Titan, Spitter, Medic };
    enum class Action { None, Open, Take, Repair, Loot };
    struct Prize {
        BotGun gun = BotGun::Classic;
        bool kunai = false;
        const char* name() const { return kunai ? "JETT  /  KUNAI" : gunName(gun); }
    };
    struct Drop { Vec3 pos; Prize item; float left; bool med; };
    struct Relay { Vec3 pos; float hp = 100, hit = 0; };
    struct Spawn {
        SpikeRun route;
        Vec3 last;
        float retry = 0, cooldown = .4f, still = 0, wind = 0, maxHp = 0;
        float spell = 3, frost = 0, link = 0;
        int target = -2;
        Kind kind = Kind::Husk;
        bool walking = false, active = false, hunter = false;
    };
    struct Interaction { Action action = Action::None; int index = 0; };
    Nightfall(const World&, std::shared_ptr<const Ways>, Bots&, Player&, float&, std::filesystem::path);
    bool configure(Vec3 chest, const std::vector<Vec3>& sites = {});
    int zone = 0, preview = -1, navKey = 0;
    float lid = 0;
    std::vector<Vec3> trail;
    const char* zoneName() const;
    void outfit(int mask) { career.worn=mask; dirty_=true; save(true); }
    DrillPlace place() const;
    void reset(unsigned seed) override;
    void playerBack() override {}
    void playerDied() override;
    Command steer(Command c) const override { return holds() ? Command{} : c; }
    void confine(Player&) override {}
    int number() const override { return kills; }
    std::vector<std::pair<const char*, std::string>> columns() const override { return {}; }
    bool over() const override { return false; }
    bool holds() const override { return finished; }
    std::optional<std::pair<int,int>> score() const override { return {}; }
    std::optional<float> clock() const override { return {}; }
    int remaining() const override { return rest > 0 ? -1 : total - cleared; }
    News news() const override;
    void tick(float dt) override;
    std::optional<Vec3> appear(size_t, const std::vector<Bot>&, const Vec3&) override;
    void prepare(size_t, Bot&, float dt) override;
    Command drive(size_t, const Bot&, float dt) override;
    bool arrived(size_t, const Bot&) override;
    void died(size_t) override;

    Interaction nearby() const;
    void interact(bool pressed, bool down, float dt);
    int cost() const { return career.tier() >= 6 ? 750 : 900; }
    float capacity() const { return (career.tier() >= 7 ? 130.f : 100.f)+gear[2]*20; }
    int guarantee() const { return career.tier() >= 10 ? 5 : 8; }
    bool rolling() const { return roll > 0; }
    bool open() const { return rolling() || offer.has_value(); }
    void save(bool force);
    NightCareer career;

    // Operation = one strain and one contract. Each clearance is scored separately.
    struct Mission { const char* name; const char* rule; };
    static const std::array<Mission,8> strains;
    static const std::array<Mission,5> orders;
    static const std::array<Mission,10> branches;
    static const std::array<Mission,6> machines;
    static const std::array<Mission,8> relics;
    static constexpr const char* difficulties[] = {"BRONZE","ARGENT","OR","OBSIDIENNE"};
    static constexpr int medalCost[] = {1,5,12,24,40,70,110,160};
    static constexpr int length(int grade) { return 5+4*grade; }
    static int quota(int op, int grade);
    static int bounty(int grade) { return 1000+grade*750; }
    int op = -1, grade = 0;
    int strain() const { return op<0 ? -1 : op/5; }
    int objective() const { return op<0 ? -1 : op%5; }
    int progress() const;
    int skill(int i) const { return career.skills[i]; }
    bool relic(int i) const { return seals_>=medalCost[i]; }
    bool spend(int branch);
    void respec();
    bool purchase(int i);
    int price(int i) const;
    void registerShot(bool head, bool fatal, bool gun);
    float gunScale() const;
    float incoming(float amount);
    bool power(int which);
    float cooldown(int which) const;
    struct Field {
        enum Type { Acid, Frost, Pulse, Ward, Heal };
        Type type;
        Vec3 pos;
        float size, left, duration;
    };
    std::vector<Field> fields;
    std::vector<Vec3> samples;
    std::optional<Vec3> parcel;
    std::array<float,3> timers{};
    std::array<int,6> gear{};
    float ward=0, guardTime=0;
    int intact=0, firearms=0, samplesTaken=0, precise=0;
    bool won=false, firstWin=false;
    int waveCount() const { return 5 + 2*std::min(wave,45) + rank/4 + (op>=0 ? 2*grade : 0); }
    std::string goalText() const;

    Vec3 box, start;
    std::vector<Relay> relays;
    std::array<Spawn,slots> horde;
    std::vector<Drop> drops;
    std::optional<Prize> offer, equip;
    Prize display;
    bool finished = false, killed = false, legendary = false, saveError = false;
    int wave = 1, total = 0, cleared = 0, kills = 0, credits = 0, earned = 0, rank = 3, draws = 0;
    float rest = 0, roll = 0, glow = 0, repair = 0, age = 0, noticeTime = 0;
    int fixing = -1;
    std::string notice;
private:
    const World& world_;
    std::shared_ptr<const Ways> ways_;
    Bots& bots_;
    Player& human_;
    float& life_;
    std::filesystem::path path_;
    std::vector<std::vector<Vec3>> gates_;
    std::vector<Vec3> caches_;
    int seals_=0;
    float storm_=0, secondWind_=0;
    void resetOperation();
    void waveStarts();
    bool advanceOperation();
    void fieldTick(float dt);
    void hazard(Vec3 point, float radius, float delay);
    void spell(Spawn& s, Bot& b, float dt);
    void nextZone();
    float reroute_ = 0, transfer_ = 0, nextHunter_ = 0;
    int hunters_ = 0;
    void guide();
    std::mt19937 rng_;
    int sent_ = 0;
    bool dirty_ = false, badFile_ = false;
    float gap_ = 0, banner_ = 0, spin_ = 0, flush_ = 0;
    void finish(bool dead);
    void grant(int xp);
    void say(std::string text);
    bool reach(Vec3 from, Vec3 point, float radius) const;
    Prize randomGun(bool premium);
};
