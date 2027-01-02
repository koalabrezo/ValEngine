// The menu over the match, which is also the main menu: the bar with its pages, and the page of the match itself. Each other page has
// a file of its own.
#include "app/app.h"
#include <algorithm>
#include <cctype>
#include <iterator>

void App::say(MenuKit::Cue cue) {
    if (test.on) cuesSaid += std::to_string(int(cue)) + ' ';
    if (const size_t k = size_t(cue - HudArt::MenuHover); cue >= HudArt::MenuHover && k < program.menuSounds.size()) program.menuSound.play(program.menuSounds[k]);
}

void App::menuSounds() {
    if (!program.menuSounds.empty()) program.menuSound.update(test.on ? test.volume : settings.volume);
    if (!level.isMenu && ui.menuOpen != menuWasOpen) say(ui.menuOpen ? HudArt::PanelOpen : HudArt::PanelClose);
    const bool shops = ui.shopOpen && !ui.menuOpen;
    if (shops != shopWasOpen) say(shops ? HudArt::ShopOpen : HudArt::ShopClose);
    menuWasOpen = ui.menuOpen;
    shopWasOpen = shops;
}

void App::drawMenu() {
    struct Entry {
        const char* name;
        int page;
        void (App::*draw)();
    };
    static constexpr Entry kEntries[]{{"MATCH", MatchPage, &App::matchPage}, {"COLLECTION", CollectionPage, &App::collectionPage},
        {"GENERAL", GeneralPage, &App::generalPage}, {"CONTROLS", ControlsPage, &App::controlsPage}, {"CROSSHAIR", CrosshairPage, &App::crosshairPage},
        {"VIDEO", VideoPage, &App::videoPage}, {"AUDIO", AudioPage, &App::audioPage},
        {"CHEATS", CheatsPage, &App::cheatsPage}};
    const bool playing = level.isMenu && page == MatchPage;
    kit.begin("menu", 0);  // the room is behind it; over a match, some of the match is still seen
    showcase.coverWanted = kMenuCover;
    showcase.room.aside = showcase.room.panels = showcase.room.platform = 0;
    std::vector<const char*> names;
    for (const Entry& e : kEntries) names.push_back(e.page == MatchPage && level.isMenu ? "PLAY" : e.name);
    if (kit.tabs(names, page)) ui.captureAction = -1;
    std::string where = "BACK";  // in the Collection, it says what is open
    if (page == CollectionPage) where = shelf.agents ? "AGENT" : shelf.weapon.empty() ? "COLLECTION" : shelf.weapon == kKnife ? "MELEE" : shelf.weapon;
    for (char& c : where) c = char(std::toupper(static_cast<unsigned char>(c)));
    const bool inside = page == CollectionPage && (!shelf.weapon.empty() || shelf.agents);
    if (!playing && kit.back(where.c_str())) {
        if (inside) {
            shelf.weapon.clear();
            shelf.agents = false;
        } else if (level.isMenu) page = MatchPage;
        else ui.menuOpen = false;
    }
    const auto closes = [&] {
        if (level.isMenu) page = MatchPage;
        else ui.menuOpen = false;
    };
    // apart from the page: it stays where it is when the page changes
    if (!playing && !inside
        && kit.bottom(level.isMenu ? "BACK TO PLAY" : page == MatchPage ? "RESUME" : page == CollectionPage ? "CLOSE COLLECTION" : "CLOSE SETTINGS", 0, MenuKit::Look::Main)) closes();

    // what was seen goes away before what was chosen comes
    constexpr double kLeaves = .07;
    const View wanted{page, subpage, shelf};
    if (time - seenAt > .1 || wanted.key() == seen.key() || (leftAt >= 0 && time - leftAt >= kLeaves)) {
        if (wanted.key() == seen.key() && leftAt >= 0) keepsSubtabs = false;
        seen = wanted;
        leftAt = -1;
    } else if (leftAt < 0) {
        leftAt = time;
        keepsSubtabs = wanted.whole() == seen.whole();
    }
    seenAt = time;
    const bool leaves = leftAt >= 0;
    if (leaves) {
        page = seen.page;
        subpage = seen.subpage;
        shelf = seen.shelf;
    }
    const int current = page;
    if (page != CollectionPage || (shelf.weapon.empty() && !shelf.agents)) showcase.behindWanted.clear();
    kit.body(seen.key(), false, leaves ? float((time - leftAt) / kLeaves) : 0, keepsSubtabs);
    if (leaves) ImGui::BeginDisabled();
    (this->*(level.isMenu && page == MatchPage ? &App::playPage : kEntries[current].draw))();
    if (leaves) {
        ImGui::EndDisabled();
        page = wanted.page;
        subpage = wanted.subpage;
        shelf = wanted.shelf;
    } else if (kit.picked() >= 0) subpage[size_t(current)] = kit.picked();
    if (const std::string now = readingLine(); !now.empty())
        kit.art.text(HudArt::Regular, 9, {24, 1050}, now, MenuKit::cream(.5f));
    kit.end();
}

void App::go(const std::wstring& map, const std::filesystem::path& toPlay) {
    if (editor) editor->save();
    if (map != L"Menu") say(HudArt::MapEntered);  // it goes on while the place opens
    program.next = Program::Next{map, toPlay};
    ui.quit = true;
}

void App::restartMatch() {
    backToStart();
    stepTime = 0;
    ui.menuOpen = false;
    if (weapon.ready()) weapon.reset();
    if (rhythm) rhythm->restart();
    weapon.clearKills();
    restartBots();
}

void App::drawRoundChoice() {
    kit.begin("round retry", .54f);
    const float width = 720, height = 300;
    const float x = kit.center() - width / 2, y = 390;
    kit.art.rect({x, y}, {width, height}, {0.09f, 0.13f, 0.17f, .98f});
    kit.border({x, y}, {width, height}, MenuKit::cream(.32f));
    kit.art.rect({x, y}, {width, 3}, MenuKit::cream());
    kit.middle(HudArt::Medium, 20, {kit.center(), y + 48}, "DRILL RETRY", MenuKit::cream());
    kit.middle(HudArt::Regular, 13, {kit.center(), y + 81}, drillTitle, MenuKit::cream(.75f));

    const bool ask = settings.drillDeathRetry < 1;
    const RetrySeed preferred = settings.drillDeathRetry < 2 ? RetrySeed::Same : RetrySeed::New;
    std::optional<RetrySeed> retry;
    constexpr float row = 56, buttonWidth = 265;
    if (ask) {
        if (kit.button("SAME SEED", {kit.center() - buttonWidth - 10, y + 123}, {buttonWidth, row}, MenuKit::Look::Main))
            retry = RetrySeed::Same;
        if (kit.button("NEW SEED", {kit.center() + 10, y + 123}, {buttonWidth, row}))
            retry = RetrySeed::New;
    } else if (kit.button(preferred == RetrySeed::Same ? "RETRY WITH SAME SEED" : "RETRY WITH NEW SEED",
        {kit.center() - buttonWidth / 2, y + 123}, {buttonWidth, row}, MenuKit::Look::Main)) {
        retry = preferred;
    }

    const bool confirmingMap = ImGui::IsPopupOpen("random drill");
    const bool askMap = settings.offerMapChangeOnDeath > 0
        && kit.button("RANDOM MAP + DRILL", {kit.center() - buttonWidth / 2, y + 201}, {buttonWidth, row});
    if (askMap) kit.ask("random drill");
    if (kit.confirm("random drill", "RANDOM MAP + DRILL", "Start a random drill on another installed map?", "START RANDOM DRILL")) {
        randomDrillMissing = !goToRandomDrill();
        if (!randomDrillMissing) roundChoiceOpen = false;
    } else if (!askMap && !confirmingMap && (retry || ImGui::IsKeyPressed(ImGuiKey_Escape))) {
        const RetrySeed choice = retry.value_or(preferred);
        if (test.on && test.action == "retry-menu-applied")
            std::ofstream(test.folder / L"retry-choice.txt") << (choice == RetrySeed::Same ? "same" : "new") << '\n';
        stopRoundSounds();
        respawn(choice);
        roundChoiceOpen = ui.menuOpen = false;
    }
    if (randomDrillMissing)
        kit.middle(HudArt::Regular, 11, {kit.center(), y + 279}, "No other installed map has a playable drill.", MenuKit::cream(.8f));
    kit.end();
}

// The column on the left: what is being played and the ways out of it.
void App::matchSide() {
    std::string title = drill || editor ? drillTitle : rhythm ? "Rhythm" : level.isSkinsRange ? "Skins range" : textOf(level.name);
    for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
    kit.sideTitle(editor ? "EDITING" : "PLAYING", title);
    if (!editor && kit.side("RESTART")) restartMatch();
    if (kit.side("CHANGE MODE")) go(L"Menu");
    if (kit.side("QUIT GAME")) kit.ask("quit");
    updateButton(true);
    kit.sideGap(18);
    if (kit.confirm("quit", "QUIT GAME", "Close ValEngine? Your settings and your weapons are saved.", "QUIT")) ui.quit = true;
}

void App::matchPage() {
    matchSide();
    if (!hasWeapons) return;
    const char* own = rhythm ? "SONGS" : editor ? "DRILL" : takesDrills() ? "ATTACK" : level.isSkinsRange ? "BOTS" : nullptr;
    std::vector<const char*> names;
    if (own) names.push_back(own);
    const bool hasOptions = takesDrills() && !editor;
    if (hasOptions) names.insert(names.end(), {"DEFENSE", "OPTIONS"});
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, std::max(0, int(names.size()) - 1));
    if (!names.empty()) kit.subtabs(names, sub);
    if (hasOptions && sub == 2) {
        kit.beginList("options", MenuKit::kUnderSubtabs);
        kit.section("DRILLS");
        drillRows();
        return kit.endList();
    }
    if (rhythm) {
        if (rhythm->drawSongs(kit, settings)) ui.menuOpen = false;
        return;
    }
    if (takesDrills()) return drillsPage();
    kit.beginList("match", MenuKit::kUnderSubtabs);
    rangeRows();
    kit.endList();
}

void App::cheatsPage() {
    const bool canTestSkin = !level.isMenu && hasWeapons;
    int& sub = subpage[CheatsPage];
    if (canTestSkin) kit.subtabs({"PRACTICE", "SKIN TEST"}, sub);
    else sub = 0;
    if (sub == 1) return skinTestRows();
    const bool canReveal = !level.isMenu && alive && !editor && !rhythm && botsActive()
        && std::any_of(bots.list.begin(), bots.list.end(), [](const Bot& bot) { return bot.alive; });
    if (canReveal && kit.side("REVEAL BOTS NOW") && revealBots()) ui.menuOpen = false;
    kit.beginList("cheats", canTestSkin ? MenuKit::kUnderSubtabs : MenuKit::kTop);
    kit.section("PLAYER");
    kit.onOff("Invulnerability", settings.invulnerable, "Prevents damage from enemy fire and spike explosions.");
    if (kit.onOff("Unlimited Round Time", settings.unlimitedDrillTime,
        "Stops drill round timeouts. A planted spike keeps its own timer.") && drill)
        drill->setUnlimitedTime(settings.unlimitedDrillTime > 0);
    bool reserve = settings.drillAmmo == 1;
    if (kit.onOff("Infinite Ammo (With Reload)", reserve, "Spare ammunition never runs out. Reload as usual."))
        settings.drillAmmo = reserve ? 1.f : 2.f;
    bool magazine = settings.drillAmmo == 0;
    if (kit.onOff("Infinite Ammo (No Reload)", magazine, "Keep firing without reloading."))
        settings.drillAmmo = magazine ? 0.f : 2.f;
    kit.onOff("Infinite Abilities", settings.endlessAbilities,
        "Off, abilities are spent and recharge as they do in a match. On, they never run out.");
    kit.section("BOTS");
    bool noFire = settings.botsShoot <= 0;
    if (kit.onOff("Disable Bot Fire", noFire)) settings.botsShoot = noFire ? 0.f : 1.f;
    kit.onOff("Show Hitboxes", settings.botsHitboxes);
    keyRow(ActRevealBots);
    kit.endList();
}

void App::rangeRows() {
    kit.section("BOTS");
    std::vector<std::string> guns{"Random"};
    for (int g = 0; g < kBotGuns; g++) guns.push_back(gunName(BotGun(g)));
    int gun = int(settings.botsGun) + 1;
    if (kit.dropdown("Weapon", gun, guns)) {
        settings.botsGun = float(gun - 1);
        restartBots();
    }
    kit.onOff("Armor", settings.botsArmor);
}

// What some skins react to, without playing a whole match.
void App::skinTestRows() {
    auto& q = Weapon::match;
    Weapon& inHand = hand == 2 ? knife : weapon;
    kit.beginList("skin test", MenuKit::kUnderSubtabs);
    kit.section("KILLS");
    kit.onOff("Loop Kills From 1 to 5", settings.loopKills, "After the ace, the next kill is the first again. Off: the kills keep counting up.");
    if (inHand.ready())
        if (const int which = kit.actions("Simulate a kill with what is in the hand", "", {"KILL", "HEADSHOT", "RESET"}); which == 2) weapon.clearKills();
        else if (which >= 0) {
            ui.menuOpen = false;
            q.victim = botRenderer.agents.anyPortrait();
            celebrateKill(inHand, which == 1);
        }
    kit.section("MATCH STATE THAT SOME SKINS REACT TO");
    kit.onOff("MVP: Leading in Kills", q.mvp);
    kit.onOff("Round Has Started", q.started);
    kit.onOff("Next Kill Is the Last of the Round", q.last);
    kit.slider("Kills in the Match", q.total, 0, 40);
    kit.slider("Kills This Round", q.inRound, 0, 10);
    kit.endList();
}
