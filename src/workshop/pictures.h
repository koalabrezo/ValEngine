// The pictures of the workshop, with the decoders of Windows. Whatever is chosen leaves as a new JPEG, with nothing of the original file but the image:
// no place, no camera, no name.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace workshop {

struct Picture {
    std::string whole, reduced;  // JPEG: to be looked at, and for the cards
};
std::optional<Picture> readyToShare(const std::filesystem::path& file);  // none: it is not a picture

struct Pixels {
    int w = 0, h = 0;
    std::vector<unsigned char> bytes;  // blue, green, red, alpha
};
std::optional<Pixels> openPicture(const std::string& jpeg);

}
