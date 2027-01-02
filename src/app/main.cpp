#include "app/app.h"

// On a computer with two graphics cards, the drivers of NVIDIA and AMD look for these names to open the game on the fast one.
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 1;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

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
        options.test.clicks.clear();
    }
}
