#include "app/server_data.h"
#include "game/deathmatch/deathmatch_view.h"
#include "game/maps/level.h"
#include "net/stage.h"
#include <algorithm>
#include <fstream>

int writeServerData(const std::filesystem::path& data, const std::filesystem::path& to) {
    std::error_code e;
    std::filesystem::create_directories(to, e);
    std::ofstream log(to / L"server-data.log");
    std::string error;
    const auto starts = DeathmatchView::readStarts(data / L"Deathmatch.dm", error);
    if (!error.empty()) log << "The starts of the deathmatch could not be read: " << error << '\n';
    const std::filesystem::path stats = data / L"WeaponStats.txt";
    if (!std::filesystem::copy_file(stats, to / L"WeaponStats.txt", std::filesystem::copy_options::overwrite_existing, e)) log << "The numbers of the weapons are missing\n";
    std::vector<std::filesystem::path> maps;
    for (const auto& f : std::filesystem::directory_iterator(data, e))
        if (f.path().extension() == L".map") maps.push_back(f.path());
    std::sort(maps.begin(), maps.end());
    int written = 0;
    for (const auto& f : maps) {
        const std::string name = f.stem().string();
        const auto at = starts.find(name);
        if (at == starts.end() || at->second.empty()) continue;
        Level level;
        buildLevel(level, f.wstring());
        error.clear();
        if (!loadLevelFile(level, error)) {
            log << name << ": " << error << '\n';
            continue;
        }
        openParts(level.map.collision, level.map.parts);
        const auto stage = makeStage(name, level.world(), level.map.fallZones, at->second, stats);
        const bool good = writeStage(*stage, to / (name + ".stage"));
        written += good;
        log << name << ": " << (good ? "written, " : "could not be written, ") << stage->world->triangles() << " triangles, " << stage->starts.size() << " starts, number "
            << std::hex << stage->files << std::dec << std::endl;
    }
    log << written << " maps\n";
    return written;
}
