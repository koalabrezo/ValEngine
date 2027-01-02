// What the player publishes: a folder with a workshop.json and everything it names, ready to be put in a release of GitHub or on any website. The game does not
// send it anywhere.
#pragma once
#include "workshop/pictures.h"
#include "workshop/source.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace workshop {

struct Draft {
    std::string id;  // the one in the folder that this is a new version of; empty: it is another thing
    bool keeps = false;  // of a new version: its name, author, description and pictures stay as they are
    Kind kind = Kind::Drill;
    std::string title, author, about;
    std::string code, map;  // of a drill
    bool defense = false;
    int parts = 0;
    std::string song;             // what sharedSong gives
    std::filesystem::path video;  // its MP4
    std::vector<Picture> pictures;
};

struct Published {
    std::string id, error;  // error: what went wrong, or nothing
};

List published(const std::filesystem::path& folder);  // what is there already
Published publish(const std::filesystem::path& folder, const Draft& draft);  // copies the video, so it may take a while
std::string unpublish(const std::filesystem::path& folder, const std::string& id);
std::vector<Picture> picturesOf(const std::filesystem::path& folder, const Item& item);  // to change them
bool isSame(const std::filesystem::path& folder, const Item& item, const Draft& draft);  // nothing new to publish. Of a video, only its size is looked at

// Everything that has to be online, and the SHA-256 of each one.
using Files = std::map<std::string, std::string>;
Files filesOf(const std::filesystem::path& folder);
std::vector<std::string> differences(const Files& now, const Files& online);  // the ones of now that are not online like that

// What only this computer needs to know, which is never inside the folder.
struct Memory {
    struct Made {
        std::string id, thing, title;  // thing: the file of the player it came from, and how it was called there
    };
    std::vector<Made> made;
    Files online;  // the last time the player said that everything was there
};
Memory remembered(const std::filesystem::path& file);
bool remember(const std::filesystem::path& file, const Memory& memory);

}
