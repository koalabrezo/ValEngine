// The .env file with another name. Windows hides the end of the names it knows, and .env.example or .env.txt look like the right one.
#pragma once
#include <filesystem>
#include <string>

// Name of the file in this folder that was meant to be .env; empty when .env is there or nothing looks like it.
// .env.example comes with the game, so it only counts once somebody wrote the key in it.
std::string misnamedEnvFile(const std::filesystem::path& folder);
