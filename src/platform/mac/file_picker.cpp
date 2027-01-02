// The Mac asks on its main thread, and the application goes on drawing behind: src/app/file_picker.cpp does it with a thread of its own on Windows.
#include "app/file_picker.h"
#include "app/window.h"
#include "platform/mac/movie.h"
#include <chrono>

void FilePicker::open(HWND) {
    if (ui.unattended || choice_.valid()) return;
    auto chosen = std::make_shared<std::promise<std::filesystem::path>>();
    choice_ = chosen->get_future();
    chooseMacVideo([chosen](std::string file) { chosen->set_value(file); });
}

std::filesystem::path FilePicker::poll() {
    if (!choice_.valid() || choice_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
    return choice_.get();
}
