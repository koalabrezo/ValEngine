#include "engine/core/safe_file.h"
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

bool settleFile(const std::filesystem::path& fresh, const std::filesystem::path& file) {
    const int f = open(fresh.c_str(), O_WRONLY | O_CLOEXEC);
    if (f < 0) return false;
    // fsync alone leaves it in the memory of the disk; not every disk knows the other one
    const bool written = fcntl(f, F_FULLFSYNC) == 0 || fsync(f) == 0;
    close(f);
    if (!written || std::rename(fresh.c_str(), file.c_str()) != 0) return false;
    // the new name has to reach the disk too
    const std::filesystem::path folder = file.has_parent_path() ? file.parent_path() : ".";
    if (const int d = open(folder.c_str(), O_RDONLY | O_CLOEXEC); d >= 0) {
        fsync(d);
        close(d);
    }
    return true;
}
