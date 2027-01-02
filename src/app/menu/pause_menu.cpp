// The menu over the match, which is also the main menu: the bar with its pages, and the page of the match itself. Each other page has
// a file of its own.
#include "app/app.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>

void App::say(MenuKit::Cue cue) {
    if (test.on) cuesSaid += std::to_string(int(cue)) + ' ';
    if (const size_t k = size_t(cue - HudArt::MenuHover); cue >= HudArt::MenuHover && k < program.menuSounds.size()) program.menuSound.play(program.menuSounds[k]);
}

void App::menuSounds() {
    program.menuSound.volumes(settings.effectsVolume, settings.speechVolume);
    program.menuSound.mono(settings.mono());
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
    static constexpr Entry kEntries[]{{trLater("MATCH"), MatchPage, &App::matchPage}, {trLater("COLLECTION"), CollectionPage, &App::collectionPage},
        {trLater("GENERAL"), GeneralPage, &App::generalPage}, {trLater("CONTROLS"), ControlsPage, &App::controlsPage}, {trLater("CROSSHAIR"), CrosshairPage, &App::crosshairPage},
        {trLater("VIDEO"), VideoPage, &App::videoPage}, {trLater("AUDIO"), AudioPage, &App::audioPage}, {trLater("CHEATS"), CheatsPage, &App::cheatsPage}, {trLater("MODS"), ModsPage, &App::modsPage}};
    const bool playing = level.isMenu && page == MatchPage;
    kit.begin("menu", 0);  // the room is behind it; over a match, some of the match is still seen
    showcase.coverWanted = kMenuCover;
    showcase.room.aside = showcase.room.panels = showcase.room.platform = 0;
    std::vector<const char*> names;
    // The room used to preview the interface has no collection or game assets.
    std::vector<int> pages;
    int selected = 0;
    for (const Entry& e : kEntries) {
        if (options.preview && e.page == CollectionPage) continue;
        if (page == e.page) selected = int(names.size());
        pages.push_back(e.page);
        names.push_back(e.page == MatchPage && level.isMenu ? tr("PLAY") : tr(e.name));
    }
    if (kit.tabs(names, selected)) {
        page = pages[size_t(selected)];
        ui.captureAction = -1;
    }
    std::string where = tr("BACK");  // in the Collection, it says what is open
    if (page == CollectionPage) where = shelf.agents ? tr("AGENT") : shelf.weapon.empty() ? tr("COLLECTION") : shelf.weapon == kKnife ? tr("MELEE") : tr(shelf.weapon);
    where = upperCase(where);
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
        && kit.bottom(level.isMenu ? tr("BACK TO PLAY") : page == MatchPage ? tr("RESUME") : page == CollectionPage ? tr("CLOSE COLLECTION") : tr("CLOSE SETTINGS"), 0, MenuKit::Look::Main)) closes();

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

void App::go(const std::wstring& map, const std::filesystem::path& toPlay, bool toDeathmatch) {
    if (editor) editor->save();
    if (map != L"Menu") say(HudArt::MapEntered);  // it goes on while the place opens
    program.next = Program::Next{map, toPlay, toDeathmatch};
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
    const float width = 760, height = 392;
    const float x = kit.center() - width / 2, y = 344;
    kit.art.rect({x, y}, {width, height}, {0.09f, 0.13f, 0.17f, .98f});
    kit.border({x, y}, {width, height}, MenuKit::cream(.32f));
    kit.art.rect({x, y}, {width, 3}, MenuKit::cream());
    kit.middle(HudArt::Medium, 20, {kit.center(), y + 42}, "DRILL RETRY", MenuKit::cream());
    kit.middle(HudArt::Regular, 13, {kit.center(), y + 72}, drillTitle, MenuKit::cream(.75f));

    const bool ask = settings.drillDeathRetry < 1;
    const RetrySeed preferred = settings.drillDeathRetry < 2 ? RetrySeed::Same : RetrySeed::New;
    std::optional<RetrySeed> retry;
    constexpr float row = 52, buttonWidth = 285;
    if (ask) {
        if (kit.button("SAME SEED", {kit.center() - buttonWidth - 10, y + 105}, {buttonWidth, row}, MenuKit::Look::Main))
            retry = RetrySeed::Same;
        if (kit.button("NEW SEED", {kit.center() + 10, y + 105}, {buttonWidth, row}))
            retry = RetrySeed::New;
    } else if (kit.button(preferred == RetrySeed::Same ? "RETRY WITH SAME SEED" : "RETRY WITH NEW SEED",
        {kit.center() - buttonWidth / 2, y + 105}, {buttonWidth, row}, MenuKit::Look::Main)) retry = preferred;

    bool next = kit.button("NEXT DRILL", {kit.center() - buttonWidth - 10, y + 171}, {buttonWidth, row});
    bool random = kit.button("RANDOM MAP + DRILL", {kit.center() + 10, y + 171}, {buttonWidth, row},
        MenuKit::Look::Plain, settings.offerMapChangeOnDeath > 0);

    const double tick = now();
    if (settings.drillAutoAdvance > 0 && !roundAutoPaused) roundAutoRemaining = std::max(0.0, roundAutoRemaining - std::max(0.0, tick - roundAutoLast));
    roundAutoLast = tick;
    int automatic = std::clamp(int(settings.drillAutoAdvance), 0, 2);
    kit.middle(HudArt::Regular, 11, {kit.center(), y + 249}, "AUTO ADVANCE", MenuKit::cream(.65f));
    constexpr const char* modes[] = {"OFF", "SAME MAP", "RANDOM MAP"};
    for (int i = 0; i < 3; ++i) {
        if (kit.lit(modes[i], {x + 74 + float(i) * 148, y + 267}, {140, 42}, automatic == i)) {
            automatic = i;
            settings.drillAutoAdvance = float(i);
            roundAutoRemaining = settings.drillAdvanceSeconds;
            roundAutoPaused = false;
            randomDrillMissing = false;
        }
    }
    if (automatic > 0) {
        const float unit = kit.art.unit(), cx = (x + 602) * unit, cy = (y + 287) * unit, r = 21 * unit;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddCircle({cx, cy}, r, IM_COL32(100, 113, 122, 150), 48, 3 * unit);
        const float fraction = float(std::clamp(roundAutoRemaining / std::max(1.f, settings.drillAdvanceSeconds), 0.0, 1.0));
        if (fraction > 0) {
            draw->PathArcTo({cx, cy}, r, -1.5707963f, -1.5707963f + 6.2831853f * fraction, 48);
            draw->PathStroke(IM_COL32(104, 239, 214, 255), false, 3 * unit);
        }
        kit.middle(HudArt::Medium, 12, {x + 602, y + 287}, std::to_string(int(std::ceil(roundAutoRemaining))), MenuKit::cream());
        if (kit.button(roundAutoPaused ? "RESUME" : "PAUSE", {x + 640, y + 267}, {96, 42})) roundAutoPaused = !roundAutoPaused;
        if (!roundAutoPaused && roundAutoRemaining <= 0 && !retry && !next && !random && !ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            next = automatic == 1;
            random = automatic == 2;
        }
    }

    if (randomDrillMissing)
        kit.middle(HudArt::Regular, 11, {kit.center(), y + 350}, "No other playable drill found. Auto advance paused.", MenuKit::cream(.8f));
    else
        kit.middle(HudArt::Regular, 11, {kit.center(), y + 350}, automatic == 0 ? "Auto advance is off." : "Choose a retry or pause the countdown.", MenuKit::cream(.65f));
    const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape);
    kit.end();

    if (retry || escape) {
        const RetrySeed choice = retry.value_or(preferred);
        if (test.on && test.action == "retry-menu-applied")
            std::ofstream(test.folder / L"retry-choice.txt") << (choice == RetrySeed::Same ? "same" : "new") << '\n';
        stopRoundSounds();
        respawn(choice);
        roundChoiceOpen = ui.menuOpen = false;
    } else if (next || random) {
        const bool went = next ? goToNextDrill() : goToRandomDrill();
        if (went) roundChoiceOpen = ui.menuOpen = false;
        else { randomDrillMissing = true; roundAutoPaused = true; roundAutoRemaining = settings.drillAdvanceSeconds; }
    }
}
// The column on the left: what is being played and the ways out of it.
void App::matchSide() {
    const std::string title = upperCase(drill || editor ? drillTitle : levelTitle());
    kit.sideTitle(editor ? tr("EDITING") : tr("PLAYING"), title);
    if (!editor && kit.side(tr("RESTART"))) restartMatch();
    if(canEditCustomDuel()&&kit.side(tr("CUSTOM 1V1"),MenuKit::Look::Green))openCustomDuelEditor(false);
    if (!options.preview && kit.side(tr("CHANGE MODE"))) go(L"Menu");
    if (kit.side(tr("QUIT GAME"))) kit.ask("quit");
    if (!options.preview) updateButton(true);
    kit.sideGap(18);
    if (kit.confirm("quit", tr("QUIT GAME"), tr("Close ValEngine? Your settings and your weapons are saved."), tr("QUIT"))) ui.quit = true;
}

void App::matchPage() {
    if(duelEditor.editing()||customDuelConfig()){customDuelPage();return;}
    matchSide();
    if (!hasWeapons) return;
    const char* own = rhythm ? tr("SONGS") : editor ? tr("DRILL") : takesDrills() ? tr("ATTACK") : level.isSkinsRange ? tr("BOTS") : nullptr;
    std::vector<const char*> names;
    if (own) names.push_back(own);
    const bool hasOptions = takesDrills() && !editor;
    if (hasOptions) names.insert(names.end(), {tr("DEFENSE"), tr("DEATHMATCH"), tr("OPTIONS")});
    names.push_back(tr("SKIN TEST"));
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, int(names.size()) - 1);
    kit.subtabs(names, sub);
    if (sub == int(names.size()) - 1) return skinTestRows();
    if (sub == 2) return deathmatchPage();
    if (sub == 3) {
        kit.beginList("options", MenuKit::kUnderSubtabs);
        kit.section(tr("DRILLS"));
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
    if(deathmatchContext())return deathmatchCheatsPage();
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
    if(!level.isMenu&&botsActive()&&alive){
        int allyMode=bots.practiceAlly?(bots.practiceAlly->alive?1:2):0;
        if(kit.dropdown("Practice Ally",allyMode,{"Off","Injured teammate","Downed teammate"})){
            if(!allyMode)bots.practiceAlly.reset();
            else makePracticeAlly(allyMode==2);
        }
    }
    bool noFire = settings.botsShoot <= 0;
    if (kit.onOff("Disable Bot Fire", noFire)) settings.botsShoot = noFire ? 0.f : 1.f;
    kit.onOff("Show Hitboxes", settings.botsHitboxes);
    keyRow(ActRevealBots);
    kit.endList();
}

void App::abilityRow() {
    kit.onOff(tr("Infinite Abilities"), settings.endlessAbilities,
        tr("Off, abilities are spent and recharge as they do in a match. On, they never run out."));
}

void App::rangeRows() {
    kit.section(tr("BOTS"));
    std::vector<std::string> guns{tr("Random")};
    for (int g = 0; g < kBotGuns; g++) guns.push_back(tr(gunName(BotGun(g))));
    int gun = int(settings.botsGun) + 1;
    if (kit.dropdown(tr("Weapon"), gun, guns)) {
        settings.botsGun = float(gun - 1);
        restartBots();
    }
    kit.onOff(tr("Armor"), settings.botsArmor);
    kit.onOff(tr("Headshot Only"), settings.headshotOnly, tr("Only headshots deal damage to bots."));
    kit.onOff(tr("Show Hitboxes"), settings.botsHitboxes);
    abilityRow();
}

// What some skins react to, without playing a whole match.
void App::skinTestRows() {
    auto& q = Weapon::match;
    Weapon& inHand = hand == 2 ? knife : weapon;
    kit.beginList("skin test", MenuKit::kUnderSubtabs);
    kit.section(tr("KILLS"));
    kit.onOff(tr("Loop Kills From 1 to 5"), settings.loopKills, tr("After the ace, the next kill is the first again. Off: the kills keep counting up."));
    if (inHand.ready())
        if (const int which = kit.actions(tr("Simulate a kill with what is in the hand"), "", {tr("KILL"), tr("HEADSHOT"), tr("RESET")}); which == 2) weapon.clearKills();
        else if (which >= 0) {
            ui.menuOpen = false;
            q.victim = botRenderer.agents.anyPortrait();
            celebrateKill(inHand, which == 1);
        }
    kit.section(tr("MATCH STATE THAT SOME SKINS REACT TO"));
    kit.onOff(tr("MVP: Leading in Kills"), q.mvp);
    kit.onOff(tr("Round Has Started"), q.started);
    kit.onOff(tr("Next Kill Is the Last of the Round"), q.last);
    kit.slider(tr("Kills in the Match"), q.total, 0, 40);
    kit.slider(tr("Kills This Round"), q.inRound, 0, 10);
    kit.endList();
}
