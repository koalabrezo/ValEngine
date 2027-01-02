// Playlists: chains of drills and deathmatches across maps, playable from Play -> Playlists or Esc -> Match -> Playlist.
#include "app/app.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cstdio>

namespace {
    constexpr std::array<int, 7> kStepDurations{0, 30, 60, 90, 120, 180, 300};

    std::wstring wideOf(const std::string& s) {
        return {s.begin(), s.end()};
    }

    void copyLabel(char* to, size_t size, const std::string& from) {
        const size_t n = std::min(from.size(), size - 1);
        std::memcpy(to, from.data(), n);
        to[n] = '\0';
    }
}

std::filesystem::path App::playlistsFolder() const { return dataFolder.parent_path() / L"playlists"; }

const std::vector<SavedPlaylist>& App::playlistsList() {
    if (time - playlistsRead > 1 || playlistsRead == 0) {
        playlistsCache = savedPlaylists(playlistsFolder());
        playlistsRead = time;
    }
    return playlistsCache;
}

std::string App::stepTitle(const PlaylistStep& s) {
    if (s.deathmatch) return tr("Deathmatch");
    for (const SavedDrill& d : drillsOf(s.map))
        if (textOf(d.file.filename()) == s.drill) return d.title;
    std::string stem = s.drill;
    if (stem.ends_with(".drill")) stem.resize(stem.size() - 6);
    return stem;
}

void App::startPlaylist(const std::filesystem::path& file, size_t at) {
    Playlist p;
    if (!loadPlaylist(p, file) || p.steps.empty()) {
        playlistNotice = tr("This playlist has no steps yet.");
        playlistNoticeAt = time;
        return;
    }
    program.playlist.start(file, p, at);
    playPlaylistStep(program.playlist.index);
}

void App::playPlaylistStep(size_t index) {
    if (!program.playlist.jump(index)) return;
    const PlaylistStep* st = program.playlist.current();
    if (!st) return;

    const std::wstring targetMap = wideOf(st->map);
    std::error_code e;
    if (!std::filesystem::exists(dataFolder / (targetMap + L".map"), e)) {
        playlistNotice = tr("Map not added yet: ") + mapTitle(targetMap);
        playlistNoticeAt = time;
        return;
    }
    std::filesystem::path drillPath;
    if (!st->deathmatch) {
        drillPath = drillsFolder() / wideOf(st->drill);
        if (!std::filesystem::exists(drillPath, e)) {
            playlistNotice = tr("Drill file not found: ") + st->drill;
            playlistNoticeAt = time;
            return;
        }
    }

    playlistStepTold = false;
    playlistAliveTime = 0;
    const std::string msg = tr("Playlist \"") + program.playlist.playlist.title + "\" ("
        + std::to_string(program.playlist.index + 1) + "/" + std::to_string(program.playlist.playlist.steps.size()) + "): "
        + stepTitle(*st) + tr(" on ") + tr(mapTitle(targetMap))
        + (st->seconds > 0 ? " (" + formatPlaylistTime(st->seconds) + ")" : "");

    if (!level.isMenu && level.name == targetMap) {
        if (st->deathmatch) playDeathmatch();
        else playDrill(drillPath);
        chat.say(ChatLog::Channel::System, msg, time);
        ui.menuOpen = false;
        return;
    }
    go(targetMap, drillPath, st->deathmatch);
}

void App::stepPlaylistTimer() {
    const PlaylistStep* st = program.playlist.current();
    if (!st || st->seconds <= 0 || playlistStepTold) return;
    if (!playing() || editor || !alive || (drill && (drill->wait() > 0 || drill->holds() || drill->news().left > 0))) return;
    playlistAliveTime += dt;
    if (playlistAliveTime < double(st->seconds)) return;
    playlistStepTold = true;
    say(HudArt::ChatTick);
    const std::string nextHint = program.playlist.hasNext()
        ? tr("Press F9 (or Esc -> NEXT STEP) for the next one.")
        : tr("Last step of the playlist finished!");
    chat.say(ChatLog::Channel::System,
        tr("Playlist step ") + std::to_string(program.playlist.index + 1) + "/" + std::to_string(program.playlist.playlist.steps.size())
            + tr(" finished (") + formatPlaylistTime(st->seconds) + "). " + nextHint,
        time);
}

void App::playlistMatchSide() {
    if (!program.playlist.active()) return;
    const auto& run = program.playlist;
    const std::string badge = run.playlist.title + " (" + std::to_string(run.index + 1) + "/" + std::to_string(run.playlist.steps.size()) + ")";
    kit.sideGap(10);
    kit.sideText(badge);
    if (run.hasNext() && kit.side(tr("NEXT STEP"), MenuKit::Look::Green)) playPlaylistStep(run.index + 1);
    if (run.hasPrev() && kit.side(tr("PREVIOUS STEP"))) playPlaylistStep(run.index - 1);
    if (kit.side(tr("STOP PLAYLIST"))) {
        program.playlist.stop();
        playlistStepTold = false;
    }
}

void App::drawPlaylistEditor(const std::filesystem::path& file, bool inMatch) {
    if (loadedPlaylistFile != file) {
        loadedPlaylistFile = file;
        editingPlaylist = {};
        if (!file.empty()) loadPlaylist(editingPlaylist, file);
    }
    if (file.empty()) {
        kit.note(tr("Select a playlist on the left, or create a new one to chain drills across any maps."));
        return;
    }

    bool changed = false;
    kit.section(tr("PLAYLIST"));
    char titleBuf[64]{};
    copyLabel(titleBuf, sizeof titleBuf, editingPlaylist.title);
    if (kit.text(tr("Name"), titleBuf, sizeof titleBuf)) {
        editingPlaylist.title = titleBuf;
        changed = true;
    }
    changed |= kit.settled();

    const bool hasSteps = !editingPlaylist.steps.empty();
    const int topBtn = kit.buttons({tr("PLAY PLAYLIST"), tr("DELETE PLAYLIST")}, {}, hasSteps ? 0u : 1u);
    if (topBtn == 0 && hasSteps) {
        savePlaylist(editingPlaylist, editingPlaylistFile);
        playlistsRead = 0;
        startPlaylist(editingPlaylistFile, 0);
        return;
    }
    if (topBtn == 1) kit.ask("delete playlist");

    if (kit.confirm("delete playlist", tr("DELETE PLAYLIST"),
            tr("Delete \"") + editingPlaylist.title + tr("\" for good?"), tr("DELETE"))) {
        std::error_code e;
        if (program.playlist.file == editingPlaylistFile) program.playlist.stop();
        std::filesystem::remove(editingPlaylistFile, e);
        editingPlaylistFile.clear();
        loadedPlaylistFile.clear();
        editingPlaylist = {};
        playlistsRead = 0;
        return;
    }

    // Current match quick-add button when opened from Esc in a drill or deathmatch
    if (inMatch && !level.isMenu && (deathmatch() || !drillFile.empty())) {
        const std::string curLabel = deathmatch() ? tr("ADD CURRENT DEATHMATCH") : tr("ADD CURRENT DRILL");
        const std::string curDetail = (deathmatch() ? tr("Deathmatch") : drillTitle) + tr(" on ") + levelTitle();
        const int quick = kit.actions(curLabel, curDetail, {tr("ADD 60s"), tr("ADD")});
        if (quick >= 0) {
            PlaylistStep st;
            st.map = textOf(level.name);
            st.deathmatch = deathmatch() != nullptr;
            if (!st.deathmatch) st.drill = textOf(drillFile.filename());
            st.seconds = quick == 0 ? 60 : 0;
            editingPlaylist.steps.push_back(std::move(st));
            changed = true;
        }
    }

    kit.section(tr("STEPS"));
    if (editingPlaylist.steps.empty()) {
        kit.note(tr("No steps yet. Add drills or Deathmatch below."));
    } else {
        int playIdx = -1, upIdx = -1, downIdx = -1, timerIdx = -1, removeIdx = -1;
        for (size_t i = 0; i < editingPlaylist.steps.size(); i++) {
            const PlaylistStep& s = editingPlaylist.steps[i];
            ImGui::PushID(int(i));
            const bool isActive = program.playlist.active() && program.playlist.file == editingPlaylistFile && program.playlist.index == i;
            const std::string label = (isActive ? "> " : "") + std::to_string(i + 1) + ". " + stepTitle(s);
            const std::string dur = s.seconds > 0 ? " · " + formatPlaylistTime(s.seconds) : "";
            const std::string detail = tr(mapTitle(wideOf(s.map))) + dur;
            unsigned off = 0;
            if (i == 0) off |= (1u << 1);
            if (i + 1 >= editingPlaylist.steps.size()) off |= (1u << 2);
            const int btn = kit.actions(label, detail, {tr("PLAY"), tr("UP"), tr("DOWN"), tr("TIME"), tr("REMOVE")}, off);
            if (btn == 0) playIdx = int(i);
            else if (btn == 1) upIdx = int(i);
            else if (btn == 2) downIdx = int(i);
            else if (btn == 3) timerIdx = int(i);
            else if (btn == 4) removeIdx = int(i);
            ImGui::PopID();
        }
        if (upIdx > 0) {
            std::swap(editingPlaylist.steps[size_t(upIdx)], editingPlaylist.steps[size_t(upIdx - 1)]);
            changed = true;
        } else if (downIdx >= 0 && size_t(downIdx + 1) < editingPlaylist.steps.size()) {
            std::swap(editingPlaylist.steps[size_t(downIdx)], editingPlaylist.steps[size_t(downIdx + 1)]);
            changed = true;
        } else if (timerIdx >= 0) {
            int& sec = editingPlaylist.steps[size_t(timerIdx)].seconds;
            const auto it = std::find(kStepDurations.begin(), kStepDurations.end(), sec);
            sec = it == kStepDurations.end() ? 60 : kStepDurations[(size_t(it - kStepDurations.begin()) + 1) % kStepDurations.size()];
            changed = true;
        } else if (removeIdx >= 0) {
            editingPlaylist.steps.erase(editingPlaylist.steps.begin() + removeIdx);
            changed = true;
        } else if (playIdx >= 0) {
            savePlaylist(editingPlaylist, editingPlaylistFile);
            playlistsRead = 0;
            startPlaylist(editingPlaylistFile, size_t(playIdx));
            return;
        }
    }

    // Add step picker (any installed map + its drills or Deathmatch)
    kit.section(tr("ADD STEP"));
    std::vector<std::string> mapFiles, mapLabels;
    std::error_code e;
    for (const auto& [m, title] : gameMaps())
        if (std::filesystem::exists(dataFolder / (m + L".map"), e)) {
            mapFiles.push_back(textOf(m));
            mapLabels.push_back(tr(title));
        }
    for (const auto& f : std::filesystem::directory_iterator(dataFolder, e)) {
        const std::wstring stem = f.path().stem().wstring();
        if (f.path().extension() != L".map" || stem == L"Sky" || stem == L"Menu" || stem == L"Skins" || stem == L"Rhythm") continue;
        const std::string s = textOf(stem);
        if (std::find(mapFiles.begin(), mapFiles.end(), s) == mapFiles.end()) {
            mapFiles.push_back(s);
            mapLabels.push_back(tr(mapTitle(stem)));
        }
    }
    if (!mapFiles.empty()) {
        playlistAddMap = std::clamp(playlistAddMap, 0, int(mapFiles.size()) - 1);
        kit.dropdown(tr("Map"), playlistAddMap, mapLabels);
        const std::string& pickedMap = mapFiles[size_t(playlistAddMap)];

        const std::vector<SavedDrill>& mapDrills = drillsOf(pickedMap);
        std::vector<std::string> stepLabels{tr("Deathmatch")};
        for (const SavedDrill& d : mapDrills)
            if (d.spots > 0) stepLabels.push_back((d.defense ? "[DEF] " : "[ATK] ") + d.title);
        playlistAddDrill = std::clamp(playlistAddDrill, 0, int(stepLabels.size()) - 1);
        kit.dropdown(tr("Drill or Mode"), playlistAddDrill, stepLabels);

        std::vector<std::string> durLabels;
        for (const int s : kStepDurations) durLabels.push_back(s == 0 ? tr("No limit") : formatPlaylistTime(s));
        playlistAddDur = std::clamp(playlistAddDur, 0, int(kStepDurations.size()) - 1);
        kit.dropdown(tr("Step Timer"), playlistAddDur, durLabels,
            tr("Notifies you in chat when the timer ends (handy for endless defense drills)."));

        if (kit.buttons({tr("ADD TO PLAYLIST")}) == 0) {
            PlaylistStep st;
            st.map = pickedMap;
            st.seconds = kStepDurations[size_t(playlistAddDur)];
            if (playlistAddDrill == 0) {
                st.deathmatch = true;
            } else {
                int idx = 1;
                for (const SavedDrill& d : mapDrills) {
                    if (d.spots == 0) continue;
                    if (idx++ == playlistAddDrill) {
                        st.drill = textOf(d.file.filename());
                        break;
                    }
                }
            }
            if (st.deathmatch || !st.drill.empty()) {
                editingPlaylist.steps.push_back(std::move(st));
                changed = true;
            }
        }
    }

    if (changed) {
        savePlaylist(editingPlaylist, editingPlaylistFile);
        playlistsRead = 0;
        if (program.playlist.file == editingPlaylistFile) {
            const size_t cur = std::min(program.playlist.index, editingPlaylist.steps.empty() ? size_t(0) : editingPlaylist.steps.size() - 1);
            program.playlist.playlist = editingPlaylist;
            program.playlist.index = cur;
        }
    }
    if (!playlistNotice.empty() && time - playlistNoticeAt < 6) kit.note(playlistNotice);
}

// Main menu: PLAY -> PLAYLISTS
void App::playlistsPage() {
    const auto& all = playlistsList();
    if (editingPlaylistFile.empty() && !all.empty()) editingPlaylistFile = all.front().file;
    if (kit.side(tr("NEW PLAYLIST"), MenuKit::Look::Green)) {
        Playlist fresh;
        fresh.title = tr("New playlist");
        const auto file = newPlaylistFile(playlistsFolder(), fresh.title);
        if (savePlaylist(fresh, file)) {
            editingPlaylistFile = file;
            loadedPlaylistFile = file;
            editingPlaylist = fresh;
            playlistsRead = 0;
        }
    }
    kit.sideGap(12);
    for (const SavedPlaylist& sp : all) {
        ImGui::PushID(textOf(sp.file.filename()).c_str());
        const bool picked = sp.file == editingPlaylistFile;
        const std::string label = sp.title + " (" + std::to_string(sp.steps) + ")";
        if (kit.side(label.c_str(), picked ? MenuKit::Look::Main : MenuKit::Look::Plain)) editingPlaylistFile = sp.file;
        ImGui::PopID();
    }
    if (all.empty()) kit.sideText(tr("No playlists yet. Create one to run drills across different maps in order."));

    kit.beginList("playlists_main", MenuKit::kUnderSubtabs);
    drawPlaylistEditor(editingPlaylistFile, false);
    kit.endList();
}

// Pause menu: Esc -> MATCH -> PLAYLIST
void App::matchPlaylistPage() {
    const auto& all = playlistsList();
    if (editingPlaylistFile.empty()) {
        if (program.playlist.active() && !program.playlist.file.empty()) editingPlaylistFile = program.playlist.file;
        else if (!all.empty()) editingPlaylistFile = all.front().file;
    }

    kit.beginList("playlists_match", MenuKit::kUnderSubtabs);
    if (program.playlist.active()) {
        kit.section(tr("ACTIVE PLAYLIST"));
        const auto& run = program.playlist;
        for (size_t i = 0; i < run.playlist.steps.size(); i++) {
            const PlaylistStep& s = run.playlist.steps[i];
            ImGui::PushID(int(1000 + i));
            const bool here = i == run.index;
            const std::string name = (here ? "> " : "") + std::to_string(i + 1) + ". " + stepTitle(s);
            const std::string detail = tr(mapTitle(wideOf(s.map))) + (s.seconds > 0 ? " · " + formatPlaylistTime(s.seconds) : "");
            if (kit.actions(name, detail, {here ? tr("RESTART") : tr("PLAY")}) == 0) {
                if (here) restartMatch();
                else playPlaylistStep(i);
                ImGui::PopID();
                kit.endList();
                return;
            }
            ImGui::PopID();
        }
    }

    kit.section(tr("SAVED PLAYLISTS"));
    if (all.empty()) {
        kit.note(tr("No saved playlists yet."));
    } else {
        std::vector<std::string> names;
        int picked = 0;
        for (size_t i = 0; i < all.size(); i++) {
            names.push_back(all[i].title + " (" + std::to_string(all[i].steps) + ")");
            if (all[i].file == editingPlaylistFile) picked = int(i);
        }
        if (kit.dropdown(tr("Playlist"), picked, names)) editingPlaylistFile = all[size_t(picked)].file;
    }

    if (kit.buttons({tr("NEW PLAYLIST")}) == 0) {
        Playlist fresh;
        fresh.title = tr("New playlist");
        const auto file = newPlaylistFile(playlistsFolder(), fresh.title);
        if (savePlaylist(fresh, file)) {
            editingPlaylistFile = file;
            loadedPlaylistFile = file;
            editingPlaylist = fresh;
            playlistsRead = 0;
        }
    }

    if (!editingPlaylistFile.empty()) drawPlaylistEditor(editingPlaylistFile, true);
    kit.endList();
}
