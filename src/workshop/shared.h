// The rules of what may come in and go out. No network here. Everything that comes from the workshop was written by a stranger: it goes through clean()
// and sharedSong() before anything else looks at it.
#pragma once
#include <string>

namespace workshop {

inline constexpr size_t kLongestTitle = 63, kLongestAuthor = 31, kLongestAbout = 2000, kMostPictures = 6, kLongestSong = 1000000;

// A text to be shown: no control characters, whole letters only, and no longer than most. lines: it may have more than one.
std::string clean(const std::string& text, size_t most, bool lines = false);

// A beatmap as it travels: only the lines the format has, and of the video only its name, never where it is. A full path would tell who shares
// it, and could send who opens it to another computer. video: the name it gets instead. Empty: it is not a beatmap, or has no orb.
std::string sharedSong(const std::string& text, const std::string& video = {});
int orbsOf(const std::string& song);
std::string videoOf(const std::string& song);  // the name of its file

std::string fileName(const std::string& title);  // for a folder or a file, always valid on Windows; without the ending

}
