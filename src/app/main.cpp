#include "app/app.h"
#include "app/server_data.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Options options = readOptions();
    if (!options.serverData.empty()) return writeServerData(options.exe.parent_path().parent_path() / L"data", options.serverData) > 0 ? 0 : 1;
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.deathmatch = program.next->deathmatch;
        program.online = program.next->online;
        options.test.clicks.clear();
    }
}
