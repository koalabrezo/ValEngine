// The drills made in the editor: their list in the menu, going in and out of one, and the frame of the editor.
#include "app/app.h"
#include "game/ui/language.h"
#include "game/drills/drill_code.h"
#include "game/drills/fight_drill.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

// Only in a map of the game.
bool App::takesDrills() const {
    return level.hasMap && !level.isBackdrop && !level.isSkinsRange && !rhythm;
}

std::filesystem::path App::drillsFolder() const { return dataFolder.parent_path() / L"drills"; }

// The rules of the match change to those of what is open now: a drill, the editor or the map as it was.
void App::changeMatch(const DrillPlan* plan, const DrillPlace* place) {
    stopRoundSounds();
    if (!drillHome) drillHome = {level.start, level.startYaw};
    if (plan) {
        level.drill = place ? *place : plan->defense ? DefenseDrill::place(*plan) : AttackDrill::place(*plan);
        level.start = {};
        level.start.pos = plan->start + Vec3{0, 0, 1};
        level.startYaw = plan->yaw;
        drillTitle = plan->fullTitle();
    } else if (deathmatch()) {
        level.drill = Deathmatch::place();  // where one starts is for each match to say
        drillTitle = tr("Deathmatch");
    } else {
        level.drill.reset();
        level.start = drillHome->first;
        level.startYaw = drillHome->second;
    }
    mode = makeGameMode(level);
    bots.pilot = editor ? static_cast<BotPilot*>(&editor->rehearsal) : drill.get();
    Weapon::match.last = false;
    drillStreak = 0;
    stepTime = 0;
    backToStart();
    restartBots();
    if (weapon.ready()) weapon.reset();
    weapon.clearKills();
    bots.rules = editor ? editor->rehearsal.rules() : mode->botRules(settings, true);
}

void App::playDrill(const std::filesystem::path& file) {
    onlyFight.clear();
    DrillPlan plan;
    if (FightPlan fights; isFightPlan(file)) {
        if (!loadFights(fights, file)) return tellOfDrills(tr("Could not read this training mode."));
        plan.title = fights.title;
        plan.map = fights.map;
        plan.start = fights.fights[0].start;
        plan.yaw = fights.fights[0].yaw;
        const DrillPlace place = FightDrill::place(fights);
        drillFile = file;
        editor.reset();
        drill = std::make_unique<FightDrill>(std::move(fights), level.world(), ways.valid() ? ways.get() : nullptr);
        changeMatch(&plan, &place);
        chatDrill();
        ui.menuOpen = ui.shopOpen = false;
        return;
    }
    if (!loadPlan(plan, file)) return;
    drillFile = file;
    editor.reset();
    if (plan.defense) drill = std::make_unique<DefenseDrill>(plan, level.world(), ways.valid() ? ways.get() : nullptr);
    else drill = std::make_unique<AttackDrill>(plan, level.world(), ways.valid() ? ways.get() : nullptr);
    changeMatch(&plan);
    chatDrill();
    ui.menuOpen = ui.shopOpen = false;
}

void App::editDrill(const std::filesystem::path& file) {
    if (isFightPlan(file)) return tellOfDrills(tr("The editor does not open the training modes."));
    DrillPlan plan;
    if (!loadPlan(plan, file)) return;
    const Vec3 eye = camera.eye;
    const float side = yaw, up = pitch;
    drillFile = file;
    bots.pilot = nullptr;
    drill.reset();
    editor = std::make_unique<DrillEditor>(plan, file);
    editor->map = &level.map;
    changeMatch(&plan);
    // stays where the player was looking from
    editor->eye = test.hasCamera ? test.camera.eye : eye;
    yaw = test.hasCamera ? test.camera.yaw : side;
    pitch = test.hasCamera ? test.camera.tilt : up;
    ui.menuOpen = ui.shopOpen = false;
}

void App::newDrill(bool defense) {
    DrillPlan plan;
    plan.defense = defense;
    plan.title = defense ? tr("New defense drill") : tr("New attack drill");
    plan.map = textOf(level.name);
    plan.start = player.pos;
    plan.yaw = yaw;
    const auto file = newDrillFile(drillsFolder());
    if (!savePlan(plan, file)) {
        tellOfDrills(tr("Could not save it in the drills folder."));
        return;
    }
    editDrill(file);
}

void App::shareDrill(const std::filesystem::path& file) {
    if (isFightPlan(file)) return tellOfDrills(tr("A training mode is too big for a code: send its .drill file, from the drills folder."));
    DrillPlan plan;
    if (!loadPlan(plan, file)) return tellOfDrills(tr("Could not read this drill."));
    if (plan.spots.empty()) return tellOfDrills(tr("Mark where the bots may be before sharing it."));
    ImGui::SetClipboardText(writeDrillCode(plan).c_str());
    drillShared = file;
    drillSharedAt = time;
    tellOfDrills(tr("Code of \"") + plan.fullTitle() + tr("\" copied. Your friend copies it too and presses IMPORT DRILL CODE."));
}

std::pair<std::filesystem::path, bool> App::keepDrill(const DrillPlan& plan) {
    const std::string code = writeDrillCode(plan);
    for (const SavedDrill& d : savedDrills(drillsFolder(), plan.map))
        if (DrillPlan had; loadPlan(had, d.file) && writeDrillCode(had) == code) return {d.file, false};
    const auto file = newDrillFile(drillsFolder());
    if (!savePlan(plan, file)) return {};
    drillLists.clear();
    return {file, true};
}

const DrillPlan* App::importDrill() {
    const char* copied = ImGui::GetClipboardText();
    std::string why;
    std::error_code e;
    if (!copied || !*copied) why = "Copy a drill code first: it is taken from the clipboard.";
    else if (readDrillCode(copied, importedDrill, why)) {
        const std::string place = tr(mapTitle({importedDrill.map.begin(), importedDrill.map.end()}));
        const auto [file, isNew] = keepDrill(importedDrill);
        if (!file.empty() && !isNew) {
            tellOfDrills(tr("You already have \"") + importedDrill.fullTitle() + tr("\", in ") + place + ".");
            return &importedDrill;
        }
        if (isNew) {
            tellOfDrills((inChinese() ? "“" : "\"") + importedDrill.fullTitle() + tr("\" imported, in ") + place + ", " + (importedDrill.defense ? tr("DEFENSE.") : tr("ATTACK."))
                + (std::filesystem::exists(dataFolder / (importedDrill.map + ".map"), e) ? "" : tr(" Add that map to play it.")));
            return &importedDrill;
        }
        why = "Could not save it in the drills folder.";
    }
    tellOfDrills(tr(why));
    return nullptr;
}

void App::leaveDrill() {
    bots.pilot = nullptr;
    editor.reset();
    drill.reset();
    drillFile.clear();
    changeMatch(nullptr);
}

// The keys of the drills made here: from playing one to changing it and back.
void App::drillKeys() {
    const bool down = pressed[VK_F6] && !typed[VK_F6];  // not while somebody writes in the chat
    const bool changes = down && !std::exchange(drillKeyDown, down);
    drillKeyDown = down;
    if (drillFile.empty() || ui.shopOpen) return;
    if (editor && (changes || clicked[ActRestart])) playDrill(drillFile);
    else if (!editor && changes) editDrill(drillFile);
}

void App::editorFrame() {
    const float g = degreesPerCount(settings.sens, 1, 1) * .0174532925f;
    yaw = std::remainder(yaw + mouseX * g, 6.28318531f);
    pitch = std::clamp(pitch - mouseY * g, -1.553f, 1.553f);
    DrillEditor::Input in;
    in.dt = dt;
    in.yaw = yaw;
    in.pitch = pitch;
    in.forward = float(valid[ActForward]) - float(valid[ActBack]);
    in.side = float(valid[ActRight]) - float(valid[ActLeft]);
    in.up = float(valid[ActJump]) - float(valid[ActCrouch]);
    in.fast = valid[ActWalk];
    in.isDown = [this](int k) { return pressed[size_t(k)]; };
    if (!editor->sites && spikeView.isReady()) editor->sites = spikeView.sites(editor->plan.map);
    editor->update(in, level.world());
    bots.rules = editor->rehearsal.rules();
    // nobody sees who flies: for the bots the player is under the floor
    Player nobody;
    nobody.pos = editor->plan.start - Vec3{0, 0, 2000};
    stepTime += dt;
    for (; stepTime >= kStep; stepTime -= kStep)
        if (botsActive()) bots.step(level.world(), nobody, settings.mov);
    bots.shots.clear();
    hearSteps(editor->eye);
}

// How a number of a row is written.
static std::string numberOf(float v, const char* unit) {
    char text[32];
    std::snprintf(text, sizeof text, "%g%s", std::round(v * 100) / 100, unit);
    return text;
}

// What is kept of each training mode: only what is not as the mode was made.
void App::fightRows(FightDrill& fights) {
    const std::string& title = fights.plan().title;
    FightChanges now = settings.modes[title];
    // draws a row: of a switch, off and on are what the mode was made with
    const auto rule = [&](FightRule r, const std::string& made, const auto& row) {
        const float before = fights.made(r);
        float v = fights.rule(r);
        if (now[r]) kit.changed(made);
        const bool moved = row(v);
        if (kit.undone()) now[r].reset();
        else if (moved && std::fabs(v - before) < .001f) now[r].reset();
        else if (moved) now[r] = v;
    };
    const auto onOff = [&](FightRule r, const char* name, const char* hint) {
        rule(r, tr(fights.made(r) > 0 ? "On" : "Off"), [&](float& v) { return kit.onOff(name, v, hint); });
    };
    const auto pair = [&](FightRule r, const char* name, const char* zero, const char* one) {
        rule(r, fights.made(r) > 0 ? one : zero, [&](float& v) { return kit.pair(name, v, zero, one); });
    };
    const auto slider = [&](FightRule r, const char* name, int decimals, const char* unit, const char* hint) {
        const FightRuleInfo& k = kFightRules[size_t(r)];
        rule(r, numberOf(fights.made(r), unit), [&](float& v) { return kit.slider(name, v, k.least, k.most, decimals, hint, nullptr, unit); });
    };
    const std::string scope = trWith("Only %s, on every map", {title});
    kit.section(tr("SPAWNS"), scope.c_str());
    onOff(FightRule::Hidden, tr("Bots Can't Spawn in Sight"),
        tr("A bot never appears where you can see it. Its start moves to a hidden spot near its way, or it waits until there is one."));
    kit.section(tr("FLOW"), scope.c_str());
    slider(FightRule::Pace, tr("Pace"), 0, "%", tr("How fast the bots of a fight come, one after the other. 100% is how the mode was made."));
    slider(FightRule::Gap, tr("Delay Between Fights"), 1, " s", tr("From the last kill of a fight to the start of the next one."));
    slider(FightRule::Ready, tr("Time to Get Ready"), 1, " s", tr("At the start of each fight, before any bot comes out. The ones that hold a place are already there."));
    if (fights.rule(FightRule::Ready) > 0) {
        kit.inside(true);
        onOff(FightRule::Freeze, tr("Stand Still Until Then"), tr("You can aim but not walk until the time to get ready is over."));
        kit.inside(false);
    }
    pair(FightRule::InOrder, tr("Order of the Fights"), tr("Shuffled"), tr("In Order"));
    pair(FightRule::NextAfterDeath, tr("After You Die"), tr("Same Fight"), tr("Next Fight"));
    onOff(FightRule::Learn, tr("Lost Fights Come Back Sooner"), tr("A fight you lost comes again a few fights after you win it, and not only once all the others have."));
    if (now.count()) settings.modes[title] = now;
    else settings.modes.erase(title);
    tellFights();
}

// The part of the map it starts in, out of its name: "Opening: A Long vs A Site" is of A.
static std::string areaOf(std::string name) {
    for (const char* before : {"Opening: ", "Mid round: "})
        if (name.starts_with(before)) name.erase(0, std::strlen(before));
    const std::string first = name.substr(0, name.find(' '));
    for (const char* area : {"A", "B", "C", "MID"})
        if (first == area || (first == "Mid" && area[0] == 'M')) return area;
    return "OTHERS";
}

static std::string detailOf(const FightChoice& c) {
    if (c.groups > 1) return trCount("%d fights", c.groups);
    const std::string bots = c.varies && c.bots > 1 ? trCount("up to %d bots", c.bots) : trCount(c.bots == 1 ? "%d bot" : "%d bots", c.bots);
    return c.waves > 1 ? trCount("%d waves, ", c.waves) + bots : bots;
}

void App::fightsPage(const FightDrill& fights) {
    const FightPlan& plan = fights.plan();
    const std::string key = leftOutKey(plan.title, plan.map);
    std::map<std::string, std::vector<FightChoice>> areas;
    int all = 0, picked = 0;
    for (FightChoice& c : plan.choices()) areas[areaOf(c.name)].push_back(std::move(c)), all++;
    const auto count = [&](const std::vector<FightChoice>& some) {
        return int(std::count_if(some.begin(), some.end(), [&](const FightChoice& c) { return !leavesOut.contains(c.name); }));
    };
    const auto total = [&] {
        int n = 0;
        for (const auto& [area, some] : areas) n += count(some);
        return n;
    };
    // whoever comes back after leaving none finds what was there before
    if (const int frame = ImGui::GetFrameCount(); frame - std::exchange(fightsSeen, frame) > 1) {
        const auto kept = settings.leftOut.find(key);
        leavesOut = kept == settings.leftOut.end() ? std::set<std::string>{} : kept->second;
        if (!total()) leavesOut.clear();
    }
    picked = total();
    const auto pickAll = [&](const std::vector<FightChoice>& some, bool on) {
        for (const FightChoice& c : some)
            if (on) leavesOut.erase(c.name);
            else leavesOut.insert(c.name);
    };

    const bool one = !onlyFight.empty();
    std::string only = onlyFight;
    kit.sideTitle(tr("TRAINING"), one ? tr("ONLY ONE FIGHT") : trWith("%s OF %s FIGHTS", {std::to_string(picked), std::to_string(all)}));
    if (one) {
        const std::string mine = picked == all ? tr("BACK TO ALL FIGHTS") : trCount(picked == 1 ? "BACK TO MY %d FIGHT" : "BACK TO MY %d FIGHTS", picked);
        if (kit.side(mine.c_str(), MenuKit::Look::Green)) only.clear();
        kit.sideText(trWith("%s comes again and again, won or lost.", {onlyFight}) + (picked == all ? "" : tr(" The fights you picked are kept.")));
    } else {
        if (kit.side(tr("SELECT ALL"), MenuKit::Look::Plain, picked < all)) leavesOut.clear();
        if (kit.side(tr("SELECT NONE"), MenuKit::Look::Plain, picked > 0))
            for (const auto& [area, some] : areas) pickAll(some, false);
        std::string map = tr(mapTitle(level.name));
        if (inEnglish())
            for (size_t i = 1; i < map.size(); i++)
                if (map[i - 1] != ' ') map[i] = char(std::tolower(static_cast<unsigned char>(map[i])));
        kit.sideText(picked ? trWith("Click a fight to pick it or leave it out. Your choice is kept for %s on %s.", {plan.title, map})
                            : tr("Pick at least one. If you leave with none, your last choice comes back."));
    }

    const std::string playing = plan.choiceOf(fights.current());
    bool starts = false;
    kit.beginList("fights", MenuKit::kUnderSubtabs);
    // another mode of this map, without leaving it
    std::vector<const SavedDrill*> others;
    std::vector<std::string> names;
    int which = 0;
    for (const SavedDrill& d : drillsOf(plan.map)) {
        if (!d.fights || !d.spots) continue;
        if (d.file == drillFile) which = int(others.size());
        others.push_back(&d);
        names.push_back(tr(d.name));
    }
    std::filesystem::path other;
    if (others.size() > 1 && kit.dropdown(tr("Mode"), which, names, tr("Another training mode, on this same map.")) && others[size_t(which)]->file != drillFile) other = others[size_t(which)]->file;
    for (const char* area : {"A", "B", "C", "MID", "OTHERS"}) {
        const auto found = areas.find(area);
        if (found == areas.end()) continue;
        auto& some = found->second;
        std::sort(some.begin(), some.end(), [](const FightChoice& a, const FightChoice& b) { return a.name < b.name; });
        const int n = count(some), size = int(some.size());
        ImGui::PushID(area);
        const int button = kit.sectionOfPicks(tr(area), trWith("%s of %s", {std::to_string(n), std::to_string(size)}), n == size ? 0 : n ? -1 : 1, !one);
        if (button >= 0) pickAll(some, button == 0);
        for (int i = 0; i < size; i++) {
            const FightChoice& c = some[size_t(i)];
            MenuKit::Pick p;
            p.on = !leavesOut.contains(c.name);
            p.locked = one;
            p.only = c.name == onlyFight;
            const int part = kit.pick(c.name, detailOf(c), c.name == playing ? tr("PLAYING") : "", p, i % 2, i + 1 == size);
            if (part == 0) pickAll({c}, !p.on);
            else if (part == 1 && p.only) only.clear();
            else if (part == 1) only = c.name, starts = true;
        }
        ImGui::PopID();
    }
    kit.endList();

    if (total()) {
        if (leavesOut.empty()) settings.leftOut.erase(key);
        else settings.leftOut[key] = leavesOut;
    }
    onlyFight = only;
    tellFights();
    if (!other.empty()) return playDrill(other);  // the one drawn here is gone
    if (starts) restartMatch();
}

void App::fightSide(const FightDrill& fights) {
    const std::string& title = fights.plan().title;
    const auto own = settings.modes.find(title);
    const int n = own == settings.modes.end() ? 0 : own->second.count();
    const std::string big = upperCase(title);
    const std::string reset = trWith("RESET %s", {big});
    if (kit.side(reset.c_str(), MenuKit::Look::Plain, n > 0)) {
        settings.modes.erase(title);
        tellFights();
    }
    kit.sideText(!n ? trWith("%s is as it was made. What you change here is kept for the next time you play it.", {title})
        : n == 1 ? trWith("1 setting of %s is changed. This puts it back to how the mode was made. The ones for all modes stay.", {title})
                 : trWith("%s settings of %s are changed. This puts them back to how the mode was made. The ones for all modes stay.", {std::to_string(n), title}));
}

// What whoever plays chooses, in any drill.
void App::drillRows() {
    static const Settings kMade;
    const auto* fights = dynamic_cast<FightDrill*>(drill.get());
    const bool rush = fights && fights->plan().reach > 0;  // its bots never shoot
    const char* scope = fights ? tr("All modes") : nullptr;
    const auto onOff = [&](const char* name, float Settings::* field, const char* hint = nullptr) {
        if ((settings.*field > 0) != (kMade.*field > 0)) kit.changed(tr(kMade.*field > 0 ? "On" : "Off"));
        kit.onOff(name, settings.*field, hint);
        if (kit.undone()) settings.*field = kMade.*field;
    };
    // first: the number of the first option
    const auto list = [&](const char* name, float Settings::* field, const std::vector<std::string>& options, int first = 0, const char* hint = nullptr) {
        if (settings.*field != kMade.*field) kit.changed(options[size_t(int(kMade.*field) - first)]);
        int now = int(settings.*field) - first;
        if (kit.dropdown(name, now, options, hint)) settings.*field = float(now + first);
        if (kit.undone()) settings.*field = kMade.*field;
    };
    std::vector<std::string> ranks, guns{tr("Random")};
    for (const RankSkill& r : kRanks) ranks.push_back(tr(r.name));
    for (int g = 0; g < kBotGuns; g++) guns.push_back(tr(gunName(BotGun(g))));
    kit.section(tr("BOTS"), scope);
    if (rush) {
        kit.absent(tr("Difficulty of the Bots"), tr("Not in this mode: it is how well they shoot"));
        kit.absent(tr("Bots Shoot Back"), tr("Not in this mode: they run at you instead"));
        kit.absent(tr("Weapon"), tr("Not in this mode: they run at you instead"));
    } else {
        list(tr("Difficulty of the Bots"), &Settings::botsRank, ranks);
        onOff(tr("Bots Shoot Back"), &Settings::botsShoot);
        if (fights) list(tr("Weapon"), &Settings::botsGun, guns, -1);
    }
    onOff(tr("Armor"), &Settings::botsArmor);
    onOff(tr("Headshot Only"), &Settings::headshotOnly, tr("Only headshots deal damage to bots."));
    onOff(tr("Show Hitboxes"), &Settings::botsHitboxes);
    kit.section(tr("PLAYER"), scope);
    list(tr("Ammo"), &Settings::drillAmmo, {tr("Endless magazine"), tr("Endless, with reloading"), tr("As in a match")});
    list(tr("Heal on Kill"), &Settings::healOnKill, {tr("By mode"), tr("On"), tr("Off")}, 0,
        fights ? tr("By mode: each fight starts with all your life, and a kill gives none back.") : tr("By mode: defense drills heal on each kill and attack drills do not."));
    onOff(tr("Infinite Abilities"), &Settings::endlessAbilities, tr("Off, abilities are spent and recharge as they do in a match. On, they never run out."));
    if (!fights) return;
    const auto& all = fights->plan().fights;
    if (std::any_of(all.begin(), all.end(), [](const Fight& f) { return !f.trail.empty(); }))
        onOff(tr("Show Guide Line"), &Settings::guideLine, tr("The green line on the floor, with the way to go."));
    else kit.absent(tr("Show Guide Line"), tr("This mode has none"));
    onOff(tr("Show Fight Name"), &Settings::fightName, tr("What the fight is called, at the top of the screen."));
    tellFights();
}

// What is being made in the editor.
void App::planRows() {
    DrillPlan& plan = editor->plan;
    bool changed = false;
    kit.beginList("plan", MenuKit::kUnderSubtabs);
    kit.section(tr("DRILL"));
    char title[64]{};
    copyLabel(title, plan.title);
    if (kit.text(tr("Name"), title, sizeof title, "", plan.defense ? tr("Name it after the place you hold: each defense drill is of a single one.") : nullptr)) plan.title = title;
    changed |= kit.settled();
    std::vector<std::string> regions = regionsOf(plan.map), names;
    regions.emplace_back();  // others
    for (const std::string& r : regions) names.push_back(tr(siteTitle(r)));
    int region = int(std::find(regions.begin(), regions.end(), plan.site) - regions.begin());
    if (kit.dropdown(tr("Region"), region, names, tr("The part of the map it trains, under which it is listed. OTHERS is for anything else."))) {
        plan.site = regions[size_t(region)];
        changed = true;
    }
    if (plan.defense) {
        kit.slider(tr("Bots at Once"), plan.atOnce, 1, DrillPlan::kMostAtOnce);
        changed |= kit.settled();
        kit.slider(tr("Seconds Between One and the Next"), plan.gap, 0, 10, 1, nullptr, nullptr, " s");
        changed |= kit.settled();
        if (plan.spike) {
            kit.slider(tr("Bots Each Round"), plan.enemies, 1, DrillPlan::kMostEnemies);
            changed |= kit.settled();
        }
    } else {
        // the one that was moved pushes the other
        const auto [least, most] = plan.bots();
        const std::string hint = tr("Of the places marked, how many have a bot in a round. Now it is ") + std::to_string(least) + tr(" to ") + std::to_string(most) + tr(" bots, of ")
            + std::to_string(plan.spots.size()) + tr(" places, and never more than ") + std::to_string(DrillPlan::kMostBots) + ".";
        if (kit.slider(tr("Places With a Bot Each Round: At Least"), plan.few, 5, 100, hint.c_str(), nullptr, "%")) plan.many = std::max(plan.few, plan.many);
        changed |= kit.settled();
        if (kit.slider(tr("Places With a Bot Each Round: At Most"), plan.many, 5, 100, nullptr, nullptr, "%")) plan.few = std::min(plan.few, plan.many);
        changed |= kit.settled();
        if (!plan.spike) {
            changed |= kit.onOff(tr("Bots Stand Still"), plan.still);
            kit.slider(tr("Time"), plan.seconds, 0, 180, nullptr, tr("No limit"), " s");
            changed |= kit.settled();
        }
    }
    if (plan.spike) {
        kit.slider(tr("Seconds Until the Spike Explodes"), plan.spike->seconds, DrillPlan::kLeastFuse, Spike::kFuse, 0,
            plan.defense ? tr("It is theirs: you win only by getting there and defusing it, even with everybody dead.")
                         : tr("It is yours: hold it until it explodes, or kill them all. They come to defuse it."), nullptr, " s");
        changed |= kit.settled();
    }
    if (changed) {
        editor->save();
        drillTitle = plan.fullTitle();
    }
    std::string note = plan.defense ? tr("Mark as many paths as you want: each bot takes one of them.") : tr("Mark as many places as you want: each round draws some of them.");
    if (plan.defense && !plan.spike) note += tr(" They keep coming, always at this pace, until you leave.");
    if (!plan.spike) note += tr(" In the map, G plants the spike where you point, on a bomb site.");
    kit.note(note + tr(" Everything is saved as you go."));
    kit.endList();
}

const std::vector<SavedDrill>& App::drillsOf(const std::string& map) {
    DrillList& list = drillLists[map];
    if (time - list.read > 1 || list.read == 0) list = {savedDrills(drillsFolder(), map), time};
    return list.drills;
}

void App::drillsPage() {
    if (editor) {
        if (kit.side(tr("BACK TO EDITING"))) ui.menuOpen = false;
        if (kit.side(tr("PLAY THE DRILL"))) {
            editor->save();
            return playDrill(drillFile);
        }
        if (kit.side(tr("LEAVE THE EDITOR"))) {
            editor->save();
            return leaveDrill();
        }
        if (kit.side(tr("COPY DRILL CODE"))) {
            editor->save();
            shareDrill(drillFile);
        }
        if (drillNoticeShows()) kit.sideText(drillNotice);
        return planRows();
    }
    if (drill && !deathmatch()) {
        const bool edits = !dynamic_cast<FightDrill*>(drill.get());  // the editor does not open the training modes
        if (edits && kit.side(tr("EDIT THIS DRILL"))) return editDrill(drillFile);
        if (edits && kit.side(tr("COPY DRILL CODE"))) shareDrill(drillFile);
        if (kit.side(tr("LEAVE THE DRILL"))) {
            leaveDrill();
            ui.menuOpen = false;
            return;
        }
        kit.sideText(tr(keyName(settings.keys.t[ActRestart][0])) + (edits ? tr(" starts it again and F6 goes to the editor.") : tr(" starts it again.")));
    } else {
        const bool defense = subpage[MatchPage] == 1;
        if (kit.side(defense ? tr("NEW DEFENSE DRILL") : tr("NEW ATTACK DRILL"))) return newDrill(defense);
        if (kit.side(tr("IMPORT DRILL CODE")))
            if (const DrillPlan* fresh = importDrill(); fresh && fresh->map == textOf(level.name)) subpage[MatchPage] = fresh->defense;
        kit.sideText(tr("A new drill starts where you are standing. SHARE copies the code of a drill, and IMPORT adds the one you copied from a friend."));
    }
    if (drillNoticeShows()) kit.sideText(drillNotice);
    drillList(subpage[MatchPage] == 1);
}

// The ones of a side, in a section for each site.
void App::drillList(bool defense) {
    const std::vector<SavedDrill>& all = drillsOf(textOf(level.name));
    std::filesystem::path plays, edits;
    kit.beginList(defense ? "defense" : "attack", MenuKit::kUnderSubtabs);
    std::string site;
    bool any = false;
    for (const SavedDrill& d : all) {
        if (d.defense != defense || d.fights) continue;
        if (const std::string now = siteTitle(d.site); !any || now != site) kit.section(tr((site = now).c_str()));
        any = true;
        ImGui::PushID(textOf(d.file.filename()).c_str());
        const std::string detail = std::to_string(d.spots) + (defense ? trPlural(" path", d.spots) : trPlural(" place", d.spots));
        const int button = kit.actions(d.name, detail, {tr("PLAY"), tr("EDIT"), tr("SHARE"), tr("DELETE")}, d.spots ? 0 : 5);
        if (button == 0) plays = d.file;
        else if (button == 1) edits = d.file;
        else if (button == 2) shareDrill(d.file);
        else if (button == 3) {
            drillToDelete = d.file;
            kit.ask("delete drill");
        }
        ImGui::PopID();
    }
    if (!any) {
        kit.section(defense ? tr("DEFENSE") : tr("ATTACK"));
        kit.note(drill ? tr("None yet. Leave this drill to make one.") : tr("None yet. Make one with the button on the left: fly over the map and click where each bot may be."));
    }
    kit.endList();
    const auto doomed = std::find_if(all.begin(), all.end(), [&](const SavedDrill& d) { return d.file == drillToDelete; });
    if (kit.confirm("delete drill", tr("DELETE DRILL"), tr("Delete \"") + (doomed == all.end() ? std::string() : doomed->title) + tr("\" for good?"), tr("DELETE")) && !drillToDelete.empty()) {
        std::error_code e;
        if (drillFile == drillToDelete) leaveDrill();
        std::filesystem::remove(drillToDelete, e);
        drillToDelete.clear();
        drillLists.clear();
    }
    if (!plays.empty()) playDrill(plays);
    else if (!edits.empty()) editDrill(edits);
}
