// What goes into the chat: what is being read from the game, how each match went, and what failed. Each thing is told once, when it
// changes, whatever the mode; whoever adds something to say calls chat.say from anywhere.
#include "app/app.h"
#include "app/i18n/i18n.h"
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
    const std::string place = i18n::isChinese() ? (level.isMenu ? i18n::text("MAIN MENU") : i18n::text(mapTitle(level.name))) : textOf(level.name);
    chat.say(Channel::System, i18n::format("chat.start", {{"version", options.version}, {"map", place}}), time);
}

void App::chatDrill() {
    static constexpr const char* kAmmo[]{"chat.ammo.endless_mag", "chat.ammo.endless_reserve", "chat.ammo.match"};
    chat.say(Channel::Match, i18n::format("chat.drill", {{"title", drillTitle}, {"rank", i18n::text(kRanks[size_t(settings.botsRank)].name)},
        {"ammo", i18n::tr(kAmmo[std::clamp(int(settings.drillAmmo), 0, 2)])}}), time);
}

// The numbers since the round, or the match, began.
std::string App::chatNumbers(double seconds) const {
    const Scoreboard &s = scoreboard, &b = chatFrom.board;
    const int kills = s.kills - b.kills, hits = s.hits - b.hits;
    return i18n::format(kills == 1 ? "chat.numbers.one" : "chat.numbers.many", {{"kills", std::to_string(kills)},
        {"accuracy", std::to_string(percent(hits, s.shots - b.shots))}, {"hs", std::to_string(percent(s.head - b.head, hits))}, {"time", minutes(seconds)}});
}

// Before the numbers go back to zero, and when the game closes.
void App::chatMatch() {
    chatFrom = {};
    if (rhythm || (scoreboard.shots == 0 && scoreboard.kills == 0)) return;
    const std::string extra = deaths ? i18n::format(deaths == 1 ? "chat.death.one" : "chat.death.many", {{"n", std::to_string(deaths)}}) : "";
    chat.say(Channel::Match, i18n::format("chat.match_over", {{"numbers", chatNumbers(matchTime)}, {"deaths", extra}}), time);
}

void App::chatDeath(const BotShot& b) {
    static constexpr const char* kWhere[]{"head", "body", "legs"};
    chat.say(Channel::Match, i18n::format("chat.killed", {{"agent", i18n::text(fighter(b.agent).name)}, {"gun", i18n::text(gunName(b.gun))},
        {"damage", std::to_string(int(std::lround(b.damage)))}, {"region", i18n::text(kWhere[b.region == Head ? 0 : b.region == Leg ? 2 : 1])},
        {"dist", std::to_string(int(std::lround(b.dist / 100)))}}), time);
}

void App::updateChat() {
    chatReaders();
    chatErrors();
    chatRounds();
    if (std::exchange(chatUpdate, updateReady()) != chatUpdate && chatUpdate)
        chat.say(Channel::System, i18n::text("chat.update_ready"), time);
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
            j = {chat.say(Channel::System, i18n::format("chat.reading", {{"name", name}}), time, true), time, name};
        } else if (reading && time - j.told > .5) {
            j.told = time;
            for (size_t k = r.log().size(); k--;)
                if (const std::string l = screenLogLine(r.log()[k]); !l.empty()) {
                    const size_t from = l.find("] ") + 2;
                    chat.change(j.line, Channel::System, i18n::format("chat.reading_step", {{"name", j.name}, {"step", l.substr(from, l.find(": ", from) - from)}}), time, true);
                    break;
                }
        } else if (!reading && j.line) {
            const bool good = r.result() == 1;
            chat.change(j.line, good ? Channel::System : Channel::Error, good ? i18n::format("chat.ready_in", {{"name", j.name}, {"time", minutes(time - j.since)}})
                : i18n::format("chat.read_failed", {{"name", j.name}, {"why", r.failure().empty() ? i18n::text("it stopped") : r.failure()}}), time, false);
            if (!good && &r == &reader) chatSkinFailed = time;
            j = {};
        }
    };
    follow("hud", readingHud, hudReader, i18n::text("the interface"));
    follow("knife", readingKnife, knifeReader, i18n::text("the knife"));
    follow("hands", readingHands, handsReader, i18n::text("the hands"));
    follow("agents", readingAgents, agentsReader, i18n::text("the agents"));
    follow("impacts", readingImpacts, impactsReader, i18n::text("the bullet marks"));
    follow("surfaces", readingSurfaces, surfacesReader, i18n::text("the steps"));
    follow("voices", readingVoices, voicesReader, i18n::text("the voices"));
    follow("banners", readingBanners, bannerReader, i18n::text("the kill banners"));
    follow("stats", readingStats, statsReader, i18n::text("the weapon numbers"));
    follow("sky", readingSky, skyReader, i18n::text("the sky"));
    follow("spike", readingSpike, spikeReader, i18n::text("the spike"));
    follow("abilities", readingAbilities, abilitiesReader, i18n::text("the abilities"));
    const std::string weapon = i18n::text(request.weapon);
    const std::string skin = request.skinName.empty() ? i18n::format("chat.skin_name", {{"weapon", weapon}})
        : i18n::format("chat.skin_variant", {{"skin", request.skinName}, {"weapon", weapon}});
    follow("skin", request.reading, reader, skin);

    // what an update changed
    ChatJob& again = chatJobs["refresh"];
    if (const std::string news = refresher.news(); !news.empty()) {
        const std::string now = i18n::format("chat.updating", {{"news", news}});
        if (!again.line) again = {chat.say(Channel::System, now, time, true), time, "", time};
        else if (time - again.told > .5) {
            again.told = time;
            chat.change(again.line, Channel::System, now, time, true);
        }
    } else if (again.line) {
        const int failed = refresher.failures() - std::exchange(refreshFailures, refresher.failures());
        chat.change(again.line, failed ? Channel::Warning : Channel::System, failed ? i18n::format("chat.refresh_failed", {{"n", std::to_string(failed)}, {"why", refresher.failure()}})
            : i18n::format("chat.refresh_ready", {{"time", minutes(time - again.since)}}), time, false);
        again = {};
    }

    // all the skins at once
    const Progress& p = extraction;
    if (extracting == 0) {
        const std::string now = p.total ? i18n::format("chat.skins.progress", {{"done", std::to_string(p.doneCount)}, {"total", std::to_string(p.total)}})
            + (p.seconds > 60 ? i18n::format("chat.skins.minutes", {{"minutes", std::to_string(p.seconds / 60)}}) : "") : i18n::text("chat.skins.reading");
        if (!chatSkins) chatSkins = chat.say(Channel::System, now, time, true);
        else chat.change(chatSkins, Channel::System, now, time, true);
    } else if (chatSkins) {
        const std::string count = i18n::format("chat.skins.count", {{"done", std::to_string(p.doneCount)}, {"total", std::to_string(p.total)}});
        chat.change(std::exchange(chatSkins, 0), extracting == 1 && !p.failures ? Channel::System : Channel::Warning,
            extracting == 1 ? i18n::format("chat.skins.done", {{"count", count}, {"failed", p.failures ? i18n::format("chat.skins.failed", {{"n", std::to_string(p.failures)}}) : ""}})
            : i18n::format("chat.skins.stopped", {{"count", count}}), time, false);
    }
}

void App::chatErrors() {
    const std::pair<const char*, const std::string*> all[]{{"Weapon", &weaponError}, {"Knife", &knifeError}, {"Bots", &botsError}, {"Bullet marks", &impactsError},
        {"Kill banner", &bannerError}, {"Interface", &hudError}, {"Spike", &spikeError}, {"Abilities", &abilitiesError}, {"Sound", &soundError}};
    for (const auto& [name, error] : all)
        if (std::string& before = chatTold[name]; before != *error) {
            before = *error;
            if (!before.empty()) chat.say(Channel::Error, i18n::format("chat.component_error", {{"name", i18n::text(name)}, {"error", i18n::text(before)}}), time);
        }
    // the notices of the weapons window; how a reading ended was already said
    if (std::string& before = chatTold["notice"]; before != weaponNotice) {
        before = weaponNotice;
        const bool failed = before.starts_with("The read failed") || before == i18n::text("The read failed. See the log below.");
        if (failed && time != chatSkinFailed) chat.say(Channel::Error, i18n::format("chat.read_failed_error", {{"why", reader.failure()}}), time);
        else if (!failed && !before.empty())
            chat.say(before.starts_with("Could not") || before.starts_with("The read") || before.starts_with("无法使用") || before.starts_with("未找到") ? Channel::Error : Channel::System, i18n::text(before), time);
    }
    // what is slow while opening, or right after a menu, is expected
    if (!playing() || ui.shopOpen || elapsed() < 5) chatCalm = time;
    if (frameGap > kLongFrame && time - chatCalm > 1 && time - chatStopped > kBetweenStops) {
        chatStopped = time;
        const Vec3 p = player.pos;
        chat.say(Channel::Warning, i18n::format("chat.frame_stop", {{"ms", std::to_string(int(std::lround(frameGap * 1000)))}, {"x", std::to_string(int(p.x))},
            {"y", std::to_string(int(p.y))}, {"z", std::to_string(int(p.z))}}), time);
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
            const std::string part = score ? " " + std::to_string(score->first) + "-" + std::to_string(score->second) : "";
            chat.say(Channel::Match, i18n::format(drill->news().good ? "chat.round_won" : "chat.round_lost", {{"score", part}, {"numbers", chatNumbers(matchTime - chatFrom.at)}}), time);
        }
    }
    if (rhythm)
        if (const bool ended = rhythm->ended(); std::exchange(chatFrom.songEnded, ended) != ended && ended) {
            const RhythmStage::Standing s = rhythm->standing();
            char accuracy[24];
            std::snprintf(accuracy, sizeof accuracy, "%.1f", s.accuracy * 100);
            chat.say(Channel::Match, i18n::format("chat.song_summary", {{"title", s.title}, {"score", std::to_string(s.score)}, {"accuracy", accuracy},
                {"best", std::to_string(s.bestCombo)}, {"misses", std::to_string(s.misses)}}), time);
        }
}

// Whether the chat has its place: over the game, but not over a menu or the editor of drills.
bool App::chatShows() const { return gameHud.art.ready() && !ui.menuOpen && !editor && !(rhythm && rhythm->isEditing()); }

// Whether new messages come up: as in the game, not without the HUD.
bool App::chatPopups() const { return settings.showHud > 0 && settings.showChat > 0; }

void App::hudChat() {
    const auto& keys = settings.keys.t[ActChat];
    gameHud.drawChat(chat, chatOpen, chatPopups(), i18n::format("chat.hud_hint", {{"key", i18n::text(keyName(keys[0] ? keys[0] : keys[1]))}}));
}
