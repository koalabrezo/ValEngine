// What goes into the chat: what is being read from the game, how each match went, and what failed. Each thing is told once, when it
// changes, whatever the mode; whoever adds something to say calls chat.say from anywhere.
#include "app/app.h"
#include "game/ui/language.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {
    using Channel = ChatLog::Channel;
    constexpr double kLongFrame = .05;  // seconds: a stop one feels
    constexpr double kBetweenStops = 10;  // seconds between two lines about it
    constexpr double kTickAgain = 10, kTickFirst = 3;  // seconds, as in ThreadedChatMessageDisplayBoxV2

    template <class... A> std::string line(const char* how, A... a) {
        char b[256];
        std::snprintf(b, sizeof b, how, a...);
        return b;
    }

    std::string minutes(double seconds) { return line("%d:%02d", int(seconds) / 60, int(seconds) % 60); }

    int percent(int part, int all) { return all ? 100 * part / all : 0; }
}

void App::startChat() {
    chat.keepIn(test.on ? test.folder / L"chat.txt" : dataFolder / L"chat.log");
    chat.say(Channel::System, "ValEngine " + options.version + tr(" on ") + (inEnglish() ? mapName(level.name) : levelTitle()), time);
    chatCommands.registerCommand("help", "", "ValEngine", tr("List available commands, or /help <name>"));
    chatCommands.registerCommand("mods", "", "ValEngine", tr("List active mods and their commands"));
    chatCommands.registerCommand("restart", "", "ValEngine", tr("Restart the current drill or match"));
    chatCommands.registerCommand("clear", "", "ValEngine", tr("Clear the chat window"));
}

void App::chatDrill() {
    const char* kAmmo[]{tr("endless magazine"), tr("endless ammo, with reloading"), tr("ammo as in a match")};
    chat.say(Channel::Match, drillTitle + ", " + tr(kRanks[size_t(settings.botsRank)].name) + tr(" bots, ") + kAmmo[std::clamp(int(settings.drillAmmo), 0, 2)], time);
}

// The numbers since the round, or the match, began.
std::string App::chatNumbers(double seconds) const {
    const Scoreboard &s = scoreboard, &b = chatFrom.board;
    const int kills = s.kills - b.kills, hits = s.hits - b.hits;
    return line(tr("%d %s, %d%% accuracy, %d%% HS, "), kills, kills == 1 ? tr("kill") : tr("kills"), percent(hits, s.shots - b.shots), percent(s.head - b.head, hits))
        + minutes(seconds);
}

// Before the numbers go back to zero, and when the game closes.
void App::chatMatch() {
    chatFrom = {};
    if (rhythm || (scoreboard.shots == 0 && scoreboard.kills == 0)) return;
    chat.say(Channel::Match, tr("Match over: ") + chatNumbers(matchTime) + (deaths ? line(", %d %s", deaths, deaths == 1 ? tr("death") : tr("deaths")) : ""), time);
}

void App::chatDeath(const BotShot& b) {
    const char* kWhere[]{tr("head"), tr("body"), tr("legs")};
    chat.say(Channel::Match, tr("Killed by ") + fighter(b.agent).name + tr(" with the ") + tr(gunName(b.gun))
        + line(tr(": %d to the %s, %dm"), int(std::lround(b.damage)), kWhere[b.region == Head ? 0 : b.region == Leg ? 2 : 1], int(std::lround(b.dist / 100))), time);
}

void App::updateChat() {
    chatReaders();
    chatErrors();
    chatRounds();
    if (std::exchange(chatUpdate, updateReady()) != chatUpdate && chatUpdate)
        chat.say(Channel::System, tr("A new version is ready: Esc, then Update and restart"), time);
    if (hasSound && gameHud.art.ready() && chat.last() != chatHeard) {
        if ((chatOpen || chatPopups()) && elapsed() > kTickFirst && time - chatTick > kTickAgain) {
            sound.play(gameHud.art.sounds[HudArt::ChatTick]);
            chatTick = time;
        }
        chatHeard = chat.last();
    }
}

// One line for each reading, from its start to how it ended.
void App::chatReaders() {
    const auto follow = [&](const char* what, bool reading, const GameReader& r, const std::string& name) {
        ChatJob& j = chatJobs[what];
        if (reading && !j.line) {
            j = {chat.say(Channel::System, tr("Reading ") + name + tr(" from your VALORANT"), time, true), time, name};
        } else if (reading && time - j.told > .5) {
            j.told = time;
            for (size_t k = r.log().size(); k--;)
                if (const std::string l = screenLogLine(r.log()[k]); !l.empty()) {
                    const size_t from = l.find("] ") + 2;
                    chat.change(j.line, Channel::System, tr("Reading ") + j.name + ": " + l.substr(from, l.find(": ", from) - from), time, true);
                    break;
                }
        } else if (!reading && j.line) {
            const bool good = r.result() == 1;
            chat.change(j.line, good ? Channel::System : Channel::Error, good ? tr("Ready: ") + j.name + tr(", in ") + minutes(time - j.since)
                : tr("Could not read ") + j.name + ": " + (r.failure().empty() ? tr("it stopped") : r.failure()), time, false);
            if (!good && &r == &reader) chatSkinFailed = time;
            j = {};
        }
    };
    follow("hud", readingHud, hudReader, tr("the interface"));
    follow("knife", readingKnife, knifeReader, tr("the knife"));
    follow("hands", readingHands, handsReader, tr("the hands"));
    follow("agents", readingAgents, agentsReader, tr("the agents"));
    follow("impacts", readingImpacts, impactsReader, tr("the bullet marks"));
    follow("surfaces", readingSurfaces, surfacesReader, tr("the steps"));
    follow("voices", readingVoices, voicesReader, tr("the voices"));
    follow("banners", readingBanners, bannerReader, tr("the kill banners"));
    follow("stats", readingStats, statsReader, tr("the weapon numbers"));
    follow("sky", readingSky, skyReader, tr("the sky"));
    follow("spike", readingSpike, spikeReader, tr("the spike"));
    follow("abilities", readingAbilities, abilitiesReader, tr("the abilities"));
    const Skin* pending = request.color.empty() ? nullptr : findSkin(request.weapon, request.color);
    follow("skin", request.reading, reader, pending ? pending->displayName() + " (" + tr(request.weapon) + ")" : tr("the ") + tr(request.weapon));

    // the maps added in the main menu
    ChatJob& added = chatJobs["map"];
    const std::string adding = mapReads.now().empty() ? "" : mapTitle(mapReads.now());
    if (added.line && added.name != adding) {
        std::string why;
        for (const auto& [map, title] : gameMaps())
            if (title == added.name) why = mapReads.failure(map);
        chat.change(added.line, why.empty() ? Channel::System : Channel::Error, why.empty() ? tr("Ready: ") + added.name + tr(", in ") + minutes(time - added.since)
            : tr("Could not read ") + added.name + ": " + tr(why), time, false);
        added = {};
    }
    if (!adding.empty() && !added.line) added = {chat.say(Channel::System, tr("Reading ") + adding + tr(" from your VALORANT"), time, true), time, adding};

    // what an update changed
    ChatJob& again = chatJobs["refresh"];
    if (const std::string news = refresher.news(); !news.empty()) {
        if (!again.line) again = {chat.say(Channel::System, tr("Updating what comes from your VALORANT: ") + news, time, true), time, "", time};
        else if (time - again.told > .5) {
            again.told = time;
            chat.change(again.line, Channel::System, tr("Updating what comes from your VALORANT: ") + news, time, true);
        }
    } else if (again.line) {
        const int failed = refresher.failures() - std::exchange(refreshFailures, refresher.failures());
        chat.change(again.line, failed ? Channel::Warning : Channel::System, failed ? line(tr("%d files could not be updated, and stay as they were: "), failed) + refresher.failure()
            : tr("Ready: what this version changed, in ") + minutes(time - again.since), time, false);
        again = {};
    }

    // all the skins at once
    const Progress& p = extraction;
    if (extracting == 0) {
        const std::string now = p.total ? line(tr("Reading all skins: %d of %d"), p.doneCount, p.total) + (p.seconds > 60 ? line(tr(", %d min left"), p.seconds / 60) : "")
            : tr("Reading all skins");
        if (!chatSkins) chatSkins = chat.say(Channel::System, now, time, true);
        else chat.change(chatSkins, Channel::System, now, time, true);
    } else if (chatSkins) {
        const std::string count = line(tr("%d of %d skins"), p.doneCount, p.total);
        chat.change(std::exchange(chatSkins, 0), extracting == 1 && !p.failures ? Channel::System : Channel::Warning,
            extracting == 1 ? tr("Ready: ") + count + (p.failures ? line(tr(", %d failed (extraction.log)"), p.failures) : "") : tr("Stopped reading: ") + count, time, false);
    }
}

void App::chatErrors() {
    const std::pair<const char*, const std::string*> all[]{{"Weapon", &weaponError}, {"Knife", &knifeError}, {"Bots", &botsError}, {"Bullet marks", &impactsError},
        {"Kill banner", &bannerError}, {"Interface", &hudError}, {"Spike", &spikeError}, {"Deathmatch", &deathmatchError}, {"Abilities", &abilitiesError}, {"Sound", &soundError}};
    for (const auto& [name, error] : all)
        if (std::string& before = chatTold[name]; before != *error) {
            before = *error;
            if (!before.empty()) chat.say(Channel::Error, std::string(tr(name)) + ": " + tr(before), time);
        }
    // the notices of the weapons window; how a reading ended was already said
    if (std::string& before = chatTold["notice"]; before != weaponNotice) {
        before = weaponNotice;
        const bool failed = before == tr("The read failed. See the log below.");
        if (failed && time != chatSkinFailed) chat.say(Channel::Error, tr("The read failed: ") + reader.failure(), time);
        else if (!failed && !before.empty())
            chat.say(before.starts_with(tr("Could not use it: ")) || before.starts_with(tr("Could not use these hands: "))
                    || before == tr("The read finished without creating the file.") ? Channel::Error : Channel::System, before, time);
    }
    // what is slow while opening, or right after a menu, is expected
    if (!playing() || ui.shopOpen || elapsed() < 5) chatCalm = time;
    if (frameGap > kLongFrame && time - chatCalm > 1 && time - chatStopped > kBetweenStops) {
        chatStopped = time;
        const Vec3 p = player.pos;
        chat.say(Channel::Warning, line(tr("The game stopped for %d ms, at %d %d %d"), int(std::lround(frameGap * 1000)), int(p.x), int(p.y), int(p.z)), time);
    }
}

void App::chatRounds() {
    if (drill) {
        const bool waits = drill->wait() > 0;
        if (std::exchange(chatFrom.waits, waits) && !waits) {
            chatFrom.board = scoreboard;
            chatFrom.at = matchTime;
        }
        const std::string news = drill->news().text;
        if (std::exchange(chatFrom.news, news) != news && !news.empty()) {
            const auto score = drill->score();
            if (deathmatch()) chat.say(Channel::Match, drillTitle + ": " + tr(news) + ", " + chatNumbers(matchTime - chatFrom.at), time);
            else chat.say(Channel::Match, std::string(drill->news().good ? tr("Round won") : tr("Round lost")) + (score ? line(" %d-%d", score->first, score->second) : "") + ": " + chatNumbers(matchTime - chatFrom.at), time);
        }
    }
    if (rhythm)
        if (const bool ended = rhythm->ended(); std::exchange(chatFrom.songEnded, ended) != ended && ended) {
            const RhythmStage::Standing s = rhythm->standing();
            chat.say(Channel::Match, s.title + line(tr(": %d points, %.1f%% accuracy, best combo %d, %d missed"), s.score, s.accuracy * 100, s.bestCombo, s.misses), time);
        }
}

// Whether the chat has its place: over the game, but not over a menu or the editor of drills.
bool App::chatShows() const { return gameHud.art.ready() && !ui.menuOpen && !editor && !(rhythm && rhythm->isEditing()); }

// Whether new messages come up: as in the game, not without the HUD.
bool App::chatPopups() const { return settings.showHud > 0 && settings.showChat > 0; }

void App::stepChatInput() {
    constexpr size_t kMaxDraft = 160;
    if (!ui.chatChars.empty()) {
        for (size_t i = 0; i < ui.chatChars.size();) {
            size_t next = i + 1;
            while (next < ui.chatChars.size() && (static_cast<unsigned char>(ui.chatChars[next]) & 0xC0) == 0x80) next++;
            if (chatDraft.size() + (next - i) <= kMaxDraft) chatDraft.append(ui.chatChars, i, next - i);
            i = next;
        }
        ui.chatChars.clear();
        chatSuggestIndex = 0;
        chatSuggestMoved = false;
    }
    const auto keys = std::exchange(ui.chatKeys, {});
    for (const UiState::ChatKey k : keys) {
        if (k == UiState::ChatKey::Back) {
            ChatCommands::popUtf8Char(chatDraft);
            chatSuggestIndex = 0;
            chatSuggestMoved = false;
        } else if (k == UiState::ChatKey::Up) {
            const auto sugg = chatCommands.suggest(chatDraft);
            if (!sugg.empty()) {
                const int n = int(sugg.size());
                chatSuggestIndex = (std::clamp(chatSuggestIndex, 0, n - 1) - 1 + n) % n;
                chatSuggestMoved = true;
            } else {
                chatDraft = chatCommands.historyPrev(chatDraft);
                chatSuggestIndex = 0;
                chatSuggestMoved = false;
            }
        } else if (k == UiState::ChatKey::Down) {
            const auto sugg = chatCommands.suggest(chatDraft);
            if (!sugg.empty()) {
                const int n = int(sugg.size());
                chatSuggestIndex = (std::clamp(chatSuggestIndex, 0, n - 1) + 1) % n;
                chatSuggestMoved = true;
            } else {
                chatDraft = chatCommands.historyNext();
                chatSuggestIndex = 0;
                chatSuggestMoved = false;
            }
        } else if (k == UiState::ChatKey::Tab) {
            const auto sugg = chatCommands.suggest(chatDraft);
            if (!sugg.empty()) {
                const int idx = std::clamp(chatSuggestIndex, 0, int(sugg.size()) - 1);
                chatDraft = "/" + sugg[size_t(idx)].token + " ";
                chatSuggestIndex = 0;
                chatSuggestMoved = false;
            }
        } else if (k == UiState::ChatKey::Escape) {
            chatDraft.clear();
            chatSuggestIndex = 0;
            chatSuggestMoved = false;
            chatCommands.resetHistoryCursor();
            chatOpen = false;
            ui.chatTyping = false;
            return;
        } else if (k == UiState::ChatKey::Enter) {
            const auto sugg = chatCommands.suggest(chatDraft);
            std::string submitted = std::exchange(chatDraft, {});
            const bool moved = std::exchange(chatSuggestMoved, false);
            const int idx = std::exchange(chatSuggestIndex, 0);
            chatCommands.resetHistoryCursor();
            if (submitted.find_first_not_of(" \t\r\n") == std::string::npos) {
                chatOpen = false;
                ui.chatTyping = false;
                return;
            }
            if (!sugg.empty()) {
                const ParsedCommand parsed = ChatCommands::parse(submitted);
                const bool exact = parsed.valid && !chatCommands.matching(parsed).empty();
                if (moved || !exact) submitted = "/" + sugg[size_t(std::clamp(idx, 0, int(sugg.size()) - 1))].token;
            }
            submitChat(submitted);
            return;
        }
    }
}

void App::submitChat(const std::string& raw) {
    chatCommands.pushHistory(raw);
    const ParsedCommand parsed = ChatCommands::parse(raw);
    if (!parsed.isCommand) {
        chat.say(Channel::System, std::string(tr("Me")) + ": " + raw, time);
        chatOpen = false;
        ui.chatTyping = false;
        return;
    }
    if (!parsed.valid) {
        chat.say(Channel::Warning, tr("Invalid command. Type /help for available commands."), time);
        return;
    }

    const auto matches = chatCommands.matching(parsed);
    if (matches.empty()) {
        chat.say(Channel::Warning, tr("Unknown command: /") + parsed.name + tr(". Type /help for available commands."), time);
        return;
    }

    bool keepOpen = false;
    for (const ChatCommand& cmd : matches) {
        if (cmd.ownerId.empty()) {
            if (cmd.name == "help") {
                keepOpen = true;
                const auto all = chatCommands.list(parsed.args);
                if (all.empty()) {
                    chat.say(Channel::Warning, tr("No matching commands found."), time);
                } else {
                    for (const ChatCommand& c : all) {
                        const std::string prefix = c.ownerId.empty() ? "/" + c.name : "/" + c.name + " [" + c.ownerName + "]";
                        chat.say(Channel::System, c.about.empty() ? prefix : prefix + " - " + c.about, time);
                    }
                }
            } else if (cmd.name == "mods") {
                keepOpen = true;
                int active = 0;
                for (const auto& [id, live] : mods.live) {
                    if (!live.script || !live.script->runs()) continue;
                    active++;
                    std::string cmds;
                    for (const ChatCommand& c : chatCommands.list())
                        if (c.ownerId == id) cmds += (cmds.empty() ? "/" : ", /") + c.name;
                    chat.say(Channel::System, live.script->file.name + (cmds.empty() ? "" : ": " + cmds), time);
                }
                if (!active) chat.say(Channel::System, tr("No active mods."), time);
            } else if (cmd.name == "clear") {
                chat.clear();
            } else if (cmd.name == "restart") {
                restartMatch();
            }
        } else if (const auto it = mods.live.find(cmd.ownerId); it != mods.live.end() && it->second.script && it->second.script->runs()) {
            it->second.script->runCommand(cmd.name, parsed.args);
        }
    }
    if (!keepOpen) {
        chatOpen = false;
        ui.chatTyping = false;
    }
}

void App::hudChat() {
    const auto sugg = chatOpen ? chatCommands.suggest(chatDraft) : std::vector<ChatSuggestion>{};
    const int idx = sugg.empty() ? 0 : std::clamp(chatSuggestIndex, 0, int(sugg.size()) - 1);
    gameHud.drawChat(chat, chatOpen, chatPopups(), tr("Type /help for commands..."), chatDraft, sugg, idx);
}
