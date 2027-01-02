#include "app/app.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Options options = readOptions();
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.deathmatch = program.next->deathmatch;
        options.teamMatch = program.next->deathMode == DeathMode::Spike;
        options.deathMode = options.teamMatch ? DeathMode::Off : program.next->deathMode;
        options.defendFirst = program.startDefense;
        options.test.clicks.clear();
    }
}
