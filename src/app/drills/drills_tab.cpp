// The drills made in the editor: their list in the menu, going in and out of one, and the frame of the editor.
#include "app/app.h"
#include "game/drills/drill_code.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cstdio>

// Only in a map of the game.
bool App::takesDrills() const {
    return level.hasMap && !level.isBackdrop && !level.isSkinsRange && !rhythm;
}

std::filesystem::path App::drillsFolder() const { return dataFolder.parent_path() / L"drills"; }

// The rules of the match change to those of what is open now: a drill, the editor or the map as it was.
void App::changeMatch(const DrillPlan* plan) {
    stopRoundSounds();
    if (!drillHome) drillHome = {level.start, level.startYaw};
    if (plan) {
        level.drill = plan->defense ? DefenseDrill::place(*plan) : AttackDrill::place(*plan);
        level.start = {};
        level.start.pos = plan->start + Vec3{0, 0, 1};
        level.startYaw = plan->yaw;
        drillTitle = plan->fullTitle();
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
    DrillPlan plan;
    if (!loadPlan(plan, file)) return;
    drillFile = file;
    editor.reset();
    // Do not block the menu on navigation for the entire map. A local graph
    // includes every marked position and route, even on isolated platforms.
    std::shared_ptr<const Ways> navigation;
    if (ways.valid() && ways.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        navigation = ways.get();
    else {
        std::vector<Vec3> starts{plan.start};
        for (const auto& s : plan.alternateStarts) starts.push_back(s.pos);
        if (plan.spike) starts.push_back(plan.spike->pos);
        for (const DrillSpot& spot : plan.spots) starts.push_back(spot.pos);
        for (const DrillSpot& spot : plan.spots) {
            if (spot.opens) starts.push_back(*spot.opens);
            starts.insert(starts.end(), spot.path.begin(), spot.path.end());
        }
        auto nearby = std::make_shared<Ways>();
        nearby->find(level.world(), starts, 750);
        navigation = std::move(nearby);
    }
    if (plan.defense) drill = std::make_unique<DefenseDrill>(plan, level.world(), navigation);
    else drill = std::make_unique<AttackDrill>(plan, level.world(), navigation);
    drill->setUnlimitedTime(settings.unlimitedDrillTime > 0);
    changeMatch(&plan);
    chatDrill();
    ui.menuOpen = ui.shopOpen = false;
}

void App::editDrill(const std::filesystem::path& file) {
    DrillPlan plan;
    if (!loadPlan(plan, file)) return;
    const Vec3 eye = camera.eye;
    const float side = yaw, up = pitch;
    drillFile = file;
    bots.pilot = nullptr;
    drill.reset();
    editor = std::make_unique<DrillEditor>(plan, file);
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
    plan.title = defense ? "New defense drill" : "New attack drill";
    plan.map = textOf(level.name);
    plan.start = player.pos;
    plan.yaw = yaw;
    const auto file = newDrillFile(drillsFolder());
    if (!savePlan(plan, file)) {
        tellOfDrills("Could not save it in the drills folder.");
        return;
    }
    editDrill(file);
}

void App::shareDrill(const std::filesystem::path& file) {
    DrillPlan plan;
    if (!loadPlan(plan, file)) return tellOfDrills("Could not read this drill.");
    if (plan.spots.empty()) return tellOfDrills("Mark where the bots may be before sharing it.");
    ImGui::SetClipboardText(writeDrillCode(plan).c_str());
    drillShared = file;
    drillSharedAt = time;
    tellOfDrills("Code of \"" + plan.fullTitle() + "\" copied. Your friend copies it too and presses IMPORT DRILL CODE.");
}

const DrillPlan* App::importDrill() {
    const char* copied = ImGui::GetClipboardText();
    std::string why;
    std::error_code e;
    if (!copied || !*copied) why = "Copy a drill code first: it is taken from the clipboard.";
    else if (readDrillCode(copied, importedDrill, why)) {
        const std::string place = mapTitle({importedDrill.map.begin(), importedDrill.map.end()}), code = writeDrillCode(importedDrill);
        for (const SavedDrill& d : savedDrills(drillsFolder(), importedDrill.map))
            if (DrillPlan had; loadPlan(had, d.file) && writeDrillCode(had) == code) {
                tellOfDrills("You already have \"" + d.title + "\", in " + place + ".");
                return &importedDrill;
            }
        if (savePlan(importedDrill, newDrillFile(drillsFolder()))) {
            drillLists.clear();
            tellOfDrills("\"" + importedDrill.fullTitle() + "\" imported, in " + place + ", " + (importedDrill.defense ? "DEFENSE." : "ATTACK.")
                + (std::filesystem::exists(dataFolder / (importedDrill.map + ".map"), e) ? "" : " It shows up when you have that map."));
            return &importedDrill;
        }
        why = "Could not save it in the drills folder.";
    }
    tellOfDrills(why);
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
    const bool changes = pressed[VK_F6] && !std::exchange(drillKeyDown, pressed[VK_F6]);
    drillKeyDown = pressed[VK_F6];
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

// What whoever plays chooses, in any drill.
void App::drillRows() {
    std::vector<std::string> ranks;
    for (const RankSkill& r : kRanks) ranks.push_back(r.name);
    int rank = int(settings.botsRank);
    if (kit.dropdown("Difficulty of the Bots", rank, ranks)) settings.botsRank = float(rank);
    kit.onOff("Armor", settings.botsArmor);
    int retry = std::clamp(int(settings.drillDeathRetry), 0, 2);
    if (kit.dropdown("After Drill Death", retry, {"Ask", "Same Seed", "New Seed"}))
        settings.drillDeathRetry = float(retry);
    int autoAdvance = std::clamp(int(settings.drillAutoAdvance), 0, 2);
    if (kit.dropdown("Auto Advance After Death", autoAdvance, {"Off", "Next Drill - Same Map", "Random Map + Drill"}))
        settings.drillAutoAdvance = float(autoAdvance);
    kit.slider("Auto Advance Delay", settings.drillAdvanceSeconds, 1, 10, 0, nullptr, nullptr, "s");
    kit.onOff("Offer Random Map on Death", settings.offerMapChangeOnDeath,
        "After dying, offer to play a random drill on another installed map.");
}

// What is being made in the editor.
void App::planRows() {
    DrillPlan& plan = editor->plan;
    bool changed = false;
    kit.beginList("plan", MenuKit::kUnderSubtabs);
    kit.section("DRILL");
    char title[64]{};
    std::snprintf(title, sizeof title, "%s", plan.title.c_str());
    if (kit.text("Name", title, sizeof title, "", plan.defense ? "Name it after the place you hold: each defense drill is of a single one." : nullptr)) plan.title = title;
    changed |= kit.settled();
    std::vector<std::string> regions = regionsOf(plan.map), names;
    regions.emplace_back();  // others
    for (const std::string& r : regions) names.push_back(siteTitle(r));
    int region = int(std::find(regions.begin(), regions.end(), plan.site) - regions.begin());
    if (kit.dropdown("Region", region, names, "The part of the map it trains, under which it is listed. OTHERS is for anything else.")) {
        plan.site = regions[size_t(region)];
        changed = true;
    }
    if (plan.defense) {
        kit.slider("Bots at Once", plan.atOnce, 1, DrillPlan::kMostAtOnce);
        changed |= kit.settled();
        kit.slider("Seconds Between One and the Next", plan.gap, 0, 10, 1, nullptr, nullptr, " s");
        changed |= kit.settled();
        if (plan.spike) {
            kit.slider("Bots Each Round", plan.enemies, 1, DrillPlan::kMostEnemies);
            changed |= kit.settled();
        }
    } else {
        // the one that was moved pushes the other
        const auto [least, most] = plan.bots();
        const std::string hint = "Of the places marked, how many have a bot in a round. Now it is " + std::to_string(least) + " to " + std::to_string(most) + " bots, of "
            + std::to_string(plan.spots.size()) + " places, and never more than " + std::to_string(DrillPlan::kMostBots) + ".";
        if (kit.slider("Places With a Bot Each Round: At Least", plan.few, 5, 100, hint.c_str(), nullptr, "%")) plan.many = std::max(plan.few, plan.many);
        changed |= kit.settled();
        if (kit.slider("Places With a Bot Each Round: At Most", plan.many, 5, 100, nullptr, nullptr, "%")) plan.few = std::min(plan.few, plan.many);
        changed |= kit.settled();
        if (!plan.spike) {
            kit.slider("Time", plan.seconds, 0, 180, nullptr, "No limit", " s");
            changed |= kit.settled();
        }
    }
    if (plan.spike) {
        kit.slider("Seconds Until the Spike Explodes", plan.spike->seconds, DrillPlan::kLeastFuse, Spike::kFuse, 0,
            plan.defense ? "It is theirs: you win only by getting there and defusing it, even with everybody dead."
                         : "It is yours: hold it until it explodes, or kill them all. They come to defuse it.", nullptr, " s");
        changed |= kit.settled();
    }
    if (changed) {
        editor->save();
        drillTitle = plan.fullTitle();
    }
    std::string note = plan.defense ? "Mark as many paths as you want: each bot takes one of them." : "Mark as many places as you want: each round draws some of them.";
    if (plan.defense && !plan.spike) note += " They keep coming, always at this pace, until you leave.";
    if (!plan.spike) note += " In the map, G plants the spike where you point, on a bomb site.";
    kit.note(note + " Everything is saved as you go.");
    kit.endList();
}

const std::vector<SavedDrill>& App::drillsOf(const std::string& map) {
    DrillList& list = drillLists[map];
    if (time - list.read > 1 || list.read == 0) list = {savedDrills(drillsFolder(), map), time};
    return list.drills;
}

void App::drillsPage() {
    if (editor) {
        if (kit.side("BACK TO EDITING")) ui.menuOpen = false;
        if (kit.side("PLAY THE DRILL")) {
            editor->save();
            return playDrill(drillFile);
        }
        if (kit.side("LEAVE THE EDITOR")) {
            editor->save();
            return leaveDrill();
        }
        if (kit.side("COPY DRILL CODE")) {
            editor->save();
            shareDrill(drillFile);
        }
        if (drillNoticeShows()) kit.sideText(drillNotice);
        return planRows();
    }
    if (drill) {
        if (kit.side("EDIT THIS DRILL")) return editDrill(drillFile);
        if (kit.side("COPY DRILL CODE")) shareDrill(drillFile);
        if (kit.side("LEAVE THE DRILL")) {
            leaveDrill();
            ui.menuOpen = false;
            return;
        }
        kit.sideText(keyName(settings.keys.first(ActRestart)) + " starts it again and F6 goes to the editor.");
    } else {
        const bool defense = subpage[MatchPage] == 1;
        if (kit.side(defense ? "NEW DEFENSE DRILL" : "NEW ATTACK DRILL")) return newDrill(defense);
        if (kit.side("IMPORT DRILL CODE"))
            if (const DrillPlan* fresh = importDrill(); fresh && fresh->map == textOf(level.name)) subpage[MatchPage] = fresh->defense;
        kit.sideText("A new drill starts where you are standing. SHARE copies the code of a drill, and IMPORT adds the one you copied from a friend.");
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
        if (d.defense != defense) continue;
        if (const std::string now = siteTitle(d.site); !any || now != site) kit.section((site = now).c_str());
        any = true;
        ImGui::PushID(textOf(d.file.filename()).c_str());
        const std::string detail = std::to_string(d.spots) + (defense ? " path" : " place") + (d.spots == 1 ? "" : "s");
        const int button = kit.actions(d.name, detail, {"PLAY", "EDIT", "SHARE", "DELETE"}, d.spots ? 0 : 5);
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
        kit.section(defense ? "DEFENSE" : "ATTACK");
        kit.note("None yet. Make one with the button on the left: fly over the map and click where each bot may be.");
    }
    kit.endList();
    const auto doomed = std::find_if(all.begin(), all.end(), [&](const SavedDrill& d) { return d.file == drillToDelete; });
    if (kit.confirm("delete drill", "DELETE DRILL", "Delete \"" + (doomed == all.end() ? std::string() : doomed->title) + "\" for good?", "DELETE") && !drillToDelete.empty()) {
        std::error_code e;
        if (drillFile == drillToDelete) leaveDrill();
        std::filesystem::remove(drillToDelete, e);
        drillToDelete.clear();
        drillLists.clear();
    }
    if (!plays.empty()) playDrill(plays);
    else if (!edits.empty()) editDrill(edits);
}
