// What the page of the workshop needs of the application: the drills and the songs of this computer, and where what is downloaded goes.
#include "app/app.h"
#include "game/drills/drill_code.h"
#include "game/ui/language.h"
#include "workshop/shared.h"
#include <shellapi.h>
#include <shlobj.h>
#include <fstream>
#include <iterator>
#include <thread>

namespace {
    std::string readSong(const std::filesystem::path& file) {
        std::error_code e;
        if (const auto size = std::filesystem::file_size(file, e); e || size > workshop::kLongestSong) return "";
        std::ifstream in(file, std::ios::binary);
        return workshop::sharedSong({std::istreambuf_iterator<char>(in), {}}, "video.mp4");
    }

    // The folder in the explorer of Windows, with these files already selected, ready to be dropped somewhere.
    void openSelected(const std::filesystem::path& folder, const std::vector<std::string>& files) {
        std::thread([=] {
            if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return;
            std::vector<PIDLIST_ABSOLUTE> all;
            std::vector<PCUITEMID_CHILD> names;
            const PIDLIST_ABSOLUTE home = ILCreateFromPathW(folder.c_str());
            for (const std::string& f : files)
                if (const auto id = ILCreateFromPathW((folder / f).c_str())) all.push_back(id), names.push_back(ILFindLastID(id));
            if (!home || all.empty() || FAILED(SHOpenFolderAndSelectItems(home, UINT(all.size()), names.data(), 0)))
                ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            for (const auto id : all) ILFree(id);
            ILFree(home);
            CoUninitialize();
        }).detach();
    }

    // The links of websites: Windows opens the launcher with them, only for this user.
    constexpr wchar_t kProtocol[] = L"Software\\Classes\\valengine";

    std::wstring commandOf(const std::filesystem::path& launcher) { return L"\"" + launcher.wstring() + L"\" \"%1\""; }

    bool opensWith(const std::filesystem::path& launcher) {
        wchar_t now[1024]{};
        DWORD size = sizeof now;
        return RegGetValueW(HKEY_CURRENT_USER, (std::wstring(kProtocol) + L"\\shell\\open\\command").c_str(), nullptr, RRF_RT_REG_SZ, nullptr, now, &size) == ERROR_SUCCESS
            && commandOf(launcher) == now;
    }

    void openWith(const std::filesystem::path& launcher, bool on) {
        if (!on) {
            RegDeleteTreeW(HKEY_CURRENT_USER, kProtocol);
            return;
        }
        const auto write = [](const std::wstring& key, const wchar_t* name, const std::wstring& text) {
            RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, text.c_str(), DWORD((text.size() + 1) * sizeof(wchar_t)));
        };
        write(kProtocol, nullptr, L"URL:ValEngine");
        write(kProtocol, L"URL Protocol", L"");
        write(std::wstring(kProtocol) + L"\\shell\\open\\command", nullptr, commandOf(launcher));
    }
}

// Without the internet: that only starts when the page opens.
std::shared_ptr<workshop::Library> App::library() {
    if (!program.library) {
        const auto root = dataFolder.parent_path();
        program.library = std::make_shared<workshop::Library>(root / L"workshop", root / L"local" / L"workshop.json", isInProject());
    }
    return program.library;
}

// The game of who develops, or a test: lists of this computer may be added.
bool App::isInProject() const { return test.on || options.exe.parent_path().filename() != L"play"; }

// The launcher leaves here the link of a website, also while the game is open.
void App::pollLink() {
    if (program.library) program.library->playing(rhythm ? rhythm->file() : std::filesystem::path());
    if (time - linkAt < 1) return;
    linkAt = time;
    const auto file = dataFolder.parent_path() / L"local" / L"workshop.link";
    std::error_code e;
    if (!std::filesystem::exists(file, e)) return;
    std::string text;
    std::getline(std::ifstream(file), text);
    std::filesystem::remove(file, e);
    const auto link = workshop::readLink(text, isInProject());
    if (!link || (rhythm && rhythm->isEditing()) || editor) return;
    if (!program.workshop) program.workshop = std::make_unique<WorkshopPage>(library());
    program.workshop->show(*link);
    ui.shopOpen = false;
    ui.menuOpen = true;
    page = WorkshopTab;
}

std::vector<WorkshopPage::Thing> App::workshopThings() const {
    std::vector<WorkshopPage::Thing> all;
    for (const auto& [map, name] : mapTitles())
        for (const SavedDrill& d : savedDrills(drillsFolder(), map))
            if (d.spots) all.push_back({workshop::Kind::Drill, d.file, d.title, name + (d.defense ? tr(", DEFENSE: ") : tr(", ATTACK: ")) + d.title});
    std::error_code e;
    if (workshop::withSongs)
        for (std::filesystem::recursive_directory_iterator f(songsFolder(), std::filesystem::directory_options::skip_permission_denied, e), end; !e && f != end; f.increment(e)) {
            if (f->path().extension() != L".beatmap") continue;
            Beatmap m;
            std::string error;
            std::error_code gone;
            if (!loadBeatmap(f->path(), m, error) || m.orbs.empty() || !std::filesystem::exists(m.video, gone)) continue;
            all.push_back({workshop::Kind::Song, f->path(), m.title, tr("SONG: ") + m.title});
        }
    const auto root = dataFolder.parent_path();
    for (auto& t : all) {
        const auto key = t.file.lexically_relative(root).generic_u8string();
        t.key.assign(key.begin(), key.end());
    }
    return all;
}

std::string App::packForWorkshop(const WorkshopPage::Thing& thing, workshop::Draft& draft) const {
    if (thing.kind == workshop::Kind::Song) {
        Beatmap m;
        std::string error;
        if (!loadBeatmap(thing.file, m, error)) return error;
        draft.video = m.video;
        draft.song = readSong(thing.file);
        return draft.song.empty() ? tr("Could not read this song.") : "";
    }
    DrillPlan plan;
    if (!loadPlan(plan, thing.file) || plan.spots.empty()) return tr("Could not read this drill.");
    draft.map = plan.map;
    draft.defense = plan.defense;
    draft.parts = int(plan.spots.size());
    draft.code = writeDrillCode(plan);
    return "";
}

// A drill is kept with the ones of the player. A new version takes the place of the one before, unless the player changed it: then it goes beside it.
void App::keepDrills() {
    if (program.library->revision() == drillsSeen) return;
    drillsSeen = program.library->revision();
    for (const auto& e : program.library->view().entries) {
        if (e.item.kind != workshop::Kind::Drill || e.has == e.item.code) continue;
        DrillPlan plan, had, before;
        std::string why;
        if (!readDrillCode(e.item.code, plan, why)) continue;
        const bool same = !e.own && !e.drill.empty() && loadPlan(had, drillsFolder() / e.drill) && readDrillCode(e.has, before, why) && writeDrillCode(had) == writeDrillCode(before);
        if (same && savePlan(plan, drillsFolder() / e.drill)) {
            drillLists.clear();
            program.library->keptDrill(e.item.key(), e.drill, false);
        } else if (const auto [file, isNew] = keepDrill(plan); !file.empty()) program.library->keptDrill(e.item.key(), file.filename().string(), !isNew);
    }
}

void App::workshopPage() {
    if (!program.workshop) program.workshop = std::make_unique<WorkshopPage>(library());
    keepDrills();
    const auto root = dataFolder.parent_path(), launcher = root / L"ValEngine.exe";
    std::error_code error;
    WorkshopPage::Local local;
    local.device = renderer.dev();
    local.window = window;
    local.pictures = test.pictures;
    local.maps = mapTitles();
    local.folder = root / L"my workshop";
    local.memory = root / L"local" / L"published.json";
    if (std::filesystem::exists(launcher, error)) local.opens = !test.on && opensWith(launcher);
    local.opensLinks = [&](bool on) { if (!test.on) openWith(launcher, on); };
    local.things = [this] { return workshopThings(); };
    local.pack = [this](const WorkshopPage::Thing& t, workshop::Draft& d) { return packForWorkshop(t, d); };
    local.plays = [&](const workshop::Library::Entry& e) -> std::string {
        std::error_code gone;
        if (e.item.kind == workshop::Kind::Song) return "";
        if (!std::filesystem::exists(dataFolder / (e.item.map + ".map"), gone)) return tr("It is saved, and can be played when you have its map, ") + mapTitle({e.item.map.begin(), e.item.map.end()}) + ".";
        return !e.drill.empty() && std::filesystem::exists(drillsFolder() / e.drill, gone) ? "" : tr("You deleted this drill. Unsubscribe and subscribe again to get it back.");
    };
    local.play = [this](const workshop::Library::Entry& e) {
        if (e.item.kind == workshop::Kind::Song) {
            const auto song = program.library->songOf(e);
            if (!rhythm) return go(L"Rhythm", song);
            rhythm->play(song);
            ui.menuOpen = false;
            return;
        }
        if (takesDrills() && textOf(level.name) == e.item.map) return playDrill(drillsFolder() / e.drill);
        go({e.item.map.begin(), e.item.map.end()}, drillsFolder() / e.drill);
    };
    local.browser = [this](const std::string& address) {
        if (!ui.unattended) ShellExecuteW(nullptr, L"open", std::wstring(address.begin(), address.end()).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    local.explorer = [this](const std::filesystem::path& folder, const std::vector<std::string>& files) {
        if (!ui.unattended) openSelected(folder, files);
    };
    ImGui::PushID("workshop");  // its PLAY is not the one of the bar
    program.workshop->draw(kit, local, subpage[WorkshopTab]);
    ImGui::PopID();
}
