// Gun buddies: the list read from the game and the file of each one. A buddy is read as the hands of an agent
// (model, materials, what moves by itself), so it reuses that format and its physics.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct BuddyInfo {
    std::string name, file, primary, kind;  // kind: normal, rank or riot
};

std::vector<BuddyInfo> loadBuddies(const std::filesystem::path& folder);  // empty until the list is read
std::filesystem::path buddyFile(const std::filesystem::path& folder, const BuddyInfo& b);
