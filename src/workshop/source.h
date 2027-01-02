// The list of the drills that people share: one for everybody, in a repository of GitHub that only has that (docs/WORKSHOP.md). Each drill is an issue there,
// and a robot writes the list. Only rules: nothing here uses the network.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace workshop {

inline constexpr char kList[] = "https://raw.githubusercontent.com/koalabrezo/ValEngine-Workshop/list/workshop.json";
inline constexpr char kRepository[] = "https://github.com/koalabrezo/ValEngine-Workshop";
inline constexpr uint64_t kLargestList = 2 << 20;
inline constexpr size_t kMostItems = 2000, kLongestTitle = 63, kLongestAuthor = 31, kLongestAbout = 2000;
inline constexpr size_t kLongestLink = 2000;  // Windows cuts the ones that are longer

struct Item {  // a drill
    std::string id, title, author, about, code;
    std::string map;  // the name of its file; this and what follows is what the code says, and not what the list says of it
    bool defense = false;
    int parts = 0;  // its places
    std::string page;  // its issue, where one votes
    int votes = 0, against = 0, week = 0;  // week: for it, in the last seven days
    long long updated = 0;
};

std::optional<std::vector<Item>> readList(const std::string& json);  // without the ones that are not as they should be; none: it is not a list
std::string itemJson(const Item& item);  // as it is in a list

// Trending: the votes of this week first. They say how good something is when there are enough of them: nine of ten is more than one of one.
enum class Order { Trending, Votes, Newest, Name };
void sortBy(Order order, std::vector<const Item*>& items);

// The page that shares a drill, already filled in: one only has to confirm. whole: with the code, which fits nearly always; without it, it has to be pasted there.
struct Share {
    std::string link;
    bool whole = true;
};
Share shareLink(const std::string& title, const std::string& code);

// A text to be shown: no control characters, whole letters only, and no longer than most. lines: it may have more than one.
std::string clean(const std::string& text, size_t most, bool lines = false);

}
