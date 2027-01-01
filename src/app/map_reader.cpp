#include "app/map_reader.h"
#include "game/rhythm/beatmap.h"
#include <algorithm>

bool MapReader::waitsFor(const std::wstring& map) const { return now_ == map || std::find(waiting_.begin(), waiting_.end(), map) != waiting_.end(); }

void MapReader::want(const std::wstring& map) {
    if (waitsFor(map)) return;
    failed_.erase(map);
    waiting_.push_back(map);
}

void MapReader::step() {
    if (isReading()) {
        const int state = reader_.check();
        if (state == 0) return;
        if (state != 1) failed_[now_] = reader_.failure().empty() ? "The reader stopped without saying why." : reader_.failure();
        now_.clear();
        return;  // the next one starts in the next step, and the chat sees where one ends and the other begins
    }
    if (waiting_.empty()) return;
    const std::wstring map = waiting_.front();
    waiting_.pop_front();
    if (reader_.init({"map", textOf(map), textOf(data_ / (map + L".map"))})) now_ = map;
    else failed_[map] = reader_.available() ? "Could not start the reader. Is there space left on the disk?" : "The reader was not built. See Build in README.md";
}

std::string MapReader::doing() const {
    const auto& log = reader_.log();
    for (size_t k = log.size(); k--;)
        if (const std::string l = screenLogLine(log[k]); !l.empty()) {
            const size_t from = l.find("] ") + 2;
            return l.substr(from, l.find(": ", from) - from);
        }
    return "Starting";
}

std::string MapReader::failure(const std::wstring& map) const {
    const auto f = failed_.find(map);
    return f == failed_.end() ? "" : f->second;
}
