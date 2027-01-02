// One file from the internet. Only HTTPS, with nothing that says who is asking: no key, no cookie, and a name that is the same for everybody.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace update {

// The address may only be http for the computer itself, and only when a test asks for it.
struct Source {
    std::string url = "https://github.com/koalabrezo/ValEngine/releases";
    bool isLocalTest = false;
};

// False: cancelled, no internet, not there, more than "most" bytes or cut short. progress receives how much has come.
bool download(const Source& source, const std::string& path, uint64_t most, const std::filesystem::path& to, const std::atomic<bool>& cancel,
    const std::function<void(uint64_t)>& progress);

}
