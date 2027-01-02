// The ValEngine.exe the player opens. It opens the game, which has the same name, from its own folder, "play", so that building and testing never
// touch the one being played. play/next is a new version, left ready by the update button of the game or by tools/dev.ps1 publish: it goes in here, when
// the game is not open, and the one before comes back if it does not open.
//   "ValEngine.exe" [map] [wait]     wait: the update button of the game, which is closing
#include "update/install.h"
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

static bool inUse(const fs::path& exe) {
    const HANDLE f = CreateFileW(exe.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    return f == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND;
}

static void installNext(const fs::path& root, bool wait) {
    std::error_code e;
    if (!fs::exists(root / L"play" / L"next", e)) return;
    for (int i = 0; inUse(root / L"play" / L"ValEngine.exe"); ++i) {
        if (!wait || i == 80) return;
        Sleep(250);
    }
    update::install(root);
}

// The process of the game, or null.
static HANDLE open(const fs::path& game, const fs::path& root, const std::wstring& map) {
    std::wstring command = L"\"" + game.wstring() + L"\" --map \"" + (root / L"data" / (map + L".map")).wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    AllowSetForegroundWindow(ASFW_ANY);  // the game comes to the front, as this one would
    if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &si, &pi)) return nullptr;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

// A new version has to open once. False: it ended, with an error, before that.
static bool opens(HANDLE game, const fs::path& root) {
    while (game && update::isOnTrial(root)) {
        if (WaitForSingleObject(game, 200) == WAIT_TIMEOUT) continue;
        DWORD code = 1;
        GetExitCodeProcess(game, &code);
        return code == 0 || !update::isOnTrial(root);
    }
    return game != nullptr;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t self[32768];
    const DWORD got = GetModuleFileNameW(nullptr, self, 32768);
    if (!got || got >= 32768) return 1;
    fs::path root = fs::path(self).parent_path();
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring map = argc > 1 ? argv[1] : L"Menu";
    const bool wait = argc > 2 && std::wstring(argv[2]) == L"wait";
    LocalFree(argv);
    if (map.empty() || map.size() > 100) map = L"Menu";
    for (const wchar_t c : map)
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L' ' || c == L'_' || c == L'-')) {
            map = L"Menu";
            break;
        }

    std::error_code e;
    std::string player;
    std::getline(std::ifstream(root / L"local" / L"play-folder.txt"), player);
    while (!player.empty() && (player.back() == ' ' || player.back() == '\t' || player.back() == '\r')) player.pop_back();
    const fs::path target(std::u8string(player.begin(), player.end()));
    if (!player.empty() && fs::exists(target / L"play", e)) root = target;

    installNext(root, wait);
    fs::path game = root / L"play" / L"ValEngine.exe";
    if (!fs::exists(game, e)) game = root / L"build" / L"Release" / L"ValEngine.exe";
    if (!fs::exists(game, e)) {
        MessageBoxW(nullptr, L"The rest of the game is not next to this file.\n\n"
            L"Extract the whole .zip to a folder and open \"ValEngine\" from there.", L"ValEngine", MB_ICONINFORMATION);
        return 1;
    }
    HANDLE process = open(game, root, map);
    if (update::isOnTrial(root) && !opens(process, root)) {
        if (process) CloseHandle(process);
        update::goBack(root);  // and the game says it
        process = open(game, root, map);
    }
    if (!process) {
        const std::wstring text = L"Windows did not open the game (error " + std::to_wstring(GetLastError()) + L"):\n\n" + game.wstring();
        MessageBoxW(nullptr, text.c_str(), L"ValEngine", MB_ICONERROR);
        return 1;
    }
    CloseHandle(process);
    return 0;
}
