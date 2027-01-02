// A picture from a file of any kind Windows can read.
#pragma once
#include "engine/assets/map_file.h"
#include <filesystem>
#include <optional>

// With its smaller versions, and no side bigger than most. Nothing: it cannot be read.
std::optional<TextureCpu> readPicture(const std::filesystem::path& file, int most);
// As a JPEG. pixels: four bytes each, blue first.
bool savePicture(const std::filesystem::path& file, int w, int h, const std::vector<unsigned char>& pixels);
