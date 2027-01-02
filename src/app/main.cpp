#include "app/app.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Options options = readOptions();
    Program program;
    if (!options.playlist.empty()) {
        Playlist pl;
        if (loadPlaylist(pl, options.playlist) && !pl.steps.empty()) {
            program.playlist.start(options.playlist, pl, 0);
            const PlaylistStep& first = pl.steps[0];
            std::error_code e;
            std::filesystem::path root = options.playlist.parent_path().parent_path();
            if (!std::filesystem::exists(root / L"data", e)) root = options.exe.parent_path().parent_path();
            options.map = (root / L"data" / (std::wstring(first.map.begin(), first.map.end()) + L".map")).wstring();
            options.deathmatch = first.deathmatch;
            options.drill = first.deathmatch ? std::filesystem::path{} : (root / L"drills" / std::wstring(first.drill.begin(), first.drill.end()));
        }
        options.playlist.clear();
    }
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.deathmatch = program.next->deathmatch;
        options.test.clicks.clear();
    }
}
