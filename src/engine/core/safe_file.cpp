#include "engine/core/safe_file.h"
#ifndef _WIN32
// Where the dedicated server runs, no other program holds a file, and a rename takes the place of the old one at once.
bool isLocked(const std::filesystem::path&) { return false; }

bool settleFile(const std::filesystem::path& fresh, const std::filesystem::path& file) {
    std::error_code e;
    std::filesystem::rename(fresh, file, e);
    return !e;
}
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

bool isLocked(const std::filesystem::path& file) {
    for (int tries = 0;; tries++) {
        // shared as std::ifstream does, which is who reads it next
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) return CloseHandle(h), false;
        if (const DWORD why = GetLastError(); why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND) return false;
        if (tries == 10) return true;
        Sleep(100);
    }
}

bool settleFile(const std::filesystem::path& fresh, const std::filesystem::path& file) {
    const HANDLE h = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const bool written = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return written && MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
#endif
