// What a dedicated server needs of the game, written in a folder for whoever runs one.
#pragma once
#include <filesystem>

// Every map that is here and has a deathmatch. Returns how many were written; what happened goes in server-data.log, in that folder.
int writeServerData(const std::filesystem::path& data, const std::filesystem::path& to);
