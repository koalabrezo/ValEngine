// The Windows dialog that chooses a video. It runs on its own thread, so the application keeps drawing behind it.
#pragma once
#include <windows.h>
#include <filesystem>
#include <future>

class FilePicker {
public:
    enum class Kind { Video, Osz, Osk };
    void open(HWND owner, Kind kind = Kind::Video);
    Kind kind() const { return kind_; }
    std::filesystem::path poll();  // the chosen file, once; empty while there is none
private:
    Kind kind_ = Kind::Video;
    std::future<std::filesystem::path> choice_;
};

bool recycle(const std::filesystem::path& file);  // a file or a folder, to the Recycle Bin, never for good without Windows asking
