// The maps that the setup does not read: one at a time and only when asked for, because each one takes a while and some space on the disk. It goes on
// while the player is somewhere else.
#pragma once
#include "game/weapons/skins.h"
#include <deque>
#include <filesystem>
#include <map>
#include <string>

class MapReader {
public:
    explicit MapReader(const std::filesystem::path& data) : data_(data), reader_(data, L"map.log") {}
    void want(const std::wstring& map);  // the name of its file, without the extension
    void step();
    bool isReading() const { return !now_.empty(); }
    bool waitsFor(const std::wstring& map) const;  // in line, or being read
    const std::wstring& now() const { return now_; }
    const GameReader& reader() const { return reader_; }
    std::string doing() const;  // the step it is in, for the screen
    std::string failure(const std::wstring& map) const;  // why it was not read the last time; empty: it did not fail
private:
    std::filesystem::path data_;
    GameReader reader_;
    std::deque<std::wstring> waiting_;
    std::wstring now_;
    std::map<std::wstring, std::string> failed_;
};
