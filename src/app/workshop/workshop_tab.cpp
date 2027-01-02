// What the page of the workshop needs of the application: the drills of this computer, and where what is chosen goes.
#include "app/app.h"
#include "game/drills/drill_code.h"
#include "game/ui/language.h"
#include <shellapi.h>

// What was chosen of the workshop. It is a file of this computer: the internet is only used by its page.
workshop::Library& App::library() {
    if (!program.library) {
        const auto folder = dataFolder.parent_path() / L"local", file = folder / L"workshop.json";
        program.library = test.workshop.empty() ? std::make_shared<workshop::Library>(folder, file) : std::make_shared<workshop::Library>(folder, file, test.workshop, true);
    }
    return *program.library;
}

const App::Origin* App::originOf(const std::string& map, const std::filesystem::path& file) {
    drillsOf(map);
    const auto& all = drillLists[map].origins;
    const auto i = all.find(file.filename().string());
    return i == all.end() ? nullptr : &i->second;
}

// A drill is kept with the ones of the player. A new version takes the place of the one before, unless the player changed it: then it goes beside it.
void App::keepDrills() {
    if (program.library->revision() == drillsSeen) return;
    drillsSeen = program.library->revision();
    for (const auto& e : program.library->view().entries) {
        if (e.has == e.item.code) continue;
        DrillPlan plan, had;
        std::string why;
        if (!readDrillCode(e.item.code, plan, why)) continue;
        const bool same = !e.own && !e.drill.empty() && loadPlan(had, drillsFolder() / e.drill) && isAsKept(e, had);
        if (same && savePlan(plan, drillsFolder() / e.drill)) {
            drillLists.clear();
            program.library->keptDrill(e.item.id, e.drill, false);
        } else if (const auto [file, isNew] = keepDrill(plan); !file.empty()) program.library->keptDrill(e.item.id, file.filename().string(), !isNew);
    }
}

void App::workshopPage() {
    library();
    if (!program.workshop) program.workshop = std::make_unique<WorkshopPage>(program.library, std::make_unique<DrillPhotos>(renderer.dev(), options.exe, dataFolder, dataFolder.parent_path() / L"local" / L"photos"));
    keepDrills();
    WorkshopPage::Local local;
    local.maps = mapTitles();
    local.drills = [this] {
        std::vector<WorkshopPage::Mine> all;
        for (const auto& [map, name] : mapTitles())
            for (const SavedDrill& d : savedDrills(drillsFolder(), map))
                if (DrillPlan plan; d.spots && loadPlan(plan, d.file)) all.push_back({d.file.filename().string(), plan.fullTitle(), map, writeDrillCode(plan), plan.defense});
        return all;
    };
    local.plays = [this](const workshop::Library::Entry& e) -> std::string {
        std::error_code gone;
        if (!std::filesystem::exists(dataFolder / (e.item.map + ".map"), gone)) return tr("It is saved, and can be played when you have its map, ") + mapTitle({e.item.map.begin(), e.item.map.end()}) + ".";
        return !e.drill.empty() && std::filesystem::exists(drillsFolder() / e.drill, gone) ? "" : tr("You deleted this drill. Unsubscribe and subscribe again to get it back.");
    };
    local.edited = [this](const workshop::Library::Entry& e) {
        const Origin* const origin = originOf(e.item.map, e.drill);
        return origin && !origin->isExact;
    };
    local.play = [this](const workshop::Library::Entry& e) {
        if (takesDrills() && textOf(level.name) == e.item.map) return playDrill(drillsFolder() / e.drill);
        go({e.item.map.begin(), e.item.map.end()}, drillsFolder() / e.drill);
    };
    local.browser = [this](const std::string& address) {
        if (!ui.unattended) ShellExecuteW(nullptr, L"open", std::wstring(address.begin(), address.end()).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    local.copies = [this](const std::string& text) { if (!ui.unattended) ImGui::SetClipboardText(text.c_str()); };
    ImGui::PushID("workshop");  // its PLAY is not the one of the bar
    program.workshop->draw(kit, local, subpage[WorkshopTab]);
    ImGui::PopID();
}
