// A name in the temporary folder that only this run of the test uses: two builds may be tested at the same time (docs/TESTING.md).
#pragma once
#include <filesystem>
#include <process.h>
#include <string>

inline std::filesystem::path ownTemp(const std::string& name) { return std::filesystem::temp_directory_path() / (std::to_string(_getpid()) + "_" + name); }
