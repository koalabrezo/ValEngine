#include "engine/core/bytes.h"
#include <algorithm>
#include <atomic>
#include <fcntl.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

// The same as the one of Windows: parts of 8 MB, up to four at once.
bool readWhole(const std::filesystem::path& file, Bytes& to) {
    const int f = open(file.c_str(), O_RDONLY | O_CLOEXEC);
    struct stat is{};
    if (f < 0 || fstat(f, &is) != 0 || !S_ISREG(is.st_mode)) {
        if (f >= 0) close(f);
        return false;
    }
    to.resize(size_t(is.st_size));
    constexpr size_t kPart = 8 << 20;
    const size_t parts = (to.size() + kPart - 1) / kPart;
    std::atomic<size_t> next = 0;
    std::atomic<bool> good = true;
    const auto work = [&] {
        for (size_t k; good && (k = next++) < parts;) {
            const size_t from = k * kPart, until = std::min(from + kPart, to.size());
            for (size_t at = from; good && at < until;) {
                const ssize_t got = pread(f, to.data() + at, until - at, off_t(at));
                if (got <= 0) good = false;
                else at += size_t(got);
            }
        }
    };
    std::vector<std::thread> others;
    for (size_t k = 1; k < std::min<size_t>(parts, 4); k++) others.emplace_back(work);
    work();
    for (auto& t : others) t.join();
    close(f);
    return good;
}
