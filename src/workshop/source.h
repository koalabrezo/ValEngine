// A list that somebody publishes: a workshop.json wherever they want, with what it has beside it (docs/WORKSHOP.md). Only rules: nothing here uses the network.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace workshop {

inline constexpr uint64_t kLargestList = 2 << 20, kLargestPicture = 1 << 20, kLargestVideo = 500 << 20;
inline constexpr size_t kMostItems = 2000, kMostSources = 50;

// Songs, and the pictures of everything, would have Windows open inside the game a video or a JPEG made by a stranger. Until there is a closed place for that,
// they are not read, shown nor published: only drills, which are a text that the game checks. The tests turn it on.
inline bool withSongs = false;

struct File {
    std::string url, sha256;  // in small letters
    uint64_t size = 0;
    bool operator==(const File&) const = default;
};

enum class Kind { Drill, Song, Other };  // Other: of a newer version of the game

struct Item {
    std::string source, id;  // source: the address of its list
    Kind kind = Kind::Other;
    std::string title, author, about;
    std::string cover;  // the small picture of the cards; may be empty
    std::vector<std::string> pictures;
    std::string code, map;  // of a drill; map: the name of its file
    bool defense = false;
    int parts = 0;  // places of a drill
    File file, video;  // of a song
    // what a website counts, as it says it; empty vote: it does not
    std::string vote;  // the page where one votes
    int votes = 0, against = 0, week = 0;  // week: for it, in the last seven days
    long long updated = 0;
    std::string key() const { return source + '#' + id; }
    std::string content() const { return kind == Kind::Drill ? code : file.sha256 + video.sha256; }  // another one is a new version
    uint64_t size() const { return file.size + video.size; }
};

struct List {
    std::string name;
    std::vector<Item> items;  // the ones that are not as they should be are left out
    std::vector<std::string> sources;  // other lists that this one recommends
};

// What the player writes, as the address of a list: a repository of GitHub, whose latest release has it, or the address of a list that GitHub keeps. Empty: it is neither.
// local: also http, of this computer, for tests and for who develops.
std::string addressOf(const std::string& typed, bool local = false);
std::optional<List> readList(const std::string& json, const std::string& address, bool local = false);  // none: it is not a list

std::string itemJson(const Item& item);  // as it is in a list, with the addresses as they are

// What a website opens the game with: valengine://workshop?source=<address>&item=<id>. It only says what to show.
struct Link {
    std::string address, item;  // item: may be empty
};
std::optional<Link> readLink(const std::string& text, bool local = false);

// Two lists that are in the same place are of the same person: a large website has its things in several, and may move them from one to another.
bool sameOwner(const std::string& listA, const std::string& listB);

// Trending: the votes of this week first. They say how good something is when there are enough of them: nine of ten is more than one of one.
enum class Order { Trending, Votes, Newest, Name };
void sortBy(Order order, std::vector<const Item*>& items);

bool isHash(const std::string& text);  // SHA-256
bool isId(const std::string& text);

}
