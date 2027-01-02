// The Windows dialog that chooses a video, or pictures. It runs on its own thread, so the application keeps drawing behind it.
#pragma once
#include <windows.h>
#include <filesystem>
#include <future>
#include <vector>

class FilePicker {
public:
    void open(HWND owner);  // for a video
    void openPictures(HWND owner);
    std::filesystem::path poll();  // the chosen file, once; empty while there is none
    std::vector<std::filesystem::path> pollAll();
private:
    std::future<std::vector<std::filesystem::path>> choice_;
};

bool recycle(const std::filesystem::path& file);  // a file or a folder, to the Recycle Bin, never for good without Windows asking
