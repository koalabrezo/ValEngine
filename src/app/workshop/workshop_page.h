// The page of the workshop: the drills that everybody shares, the ones the player chose, and the ones they can share. What it needs of the application comes in
// every frame, in Local, since the page goes on when the player leaves one place for another. The internet is in src/workshop.
#pragma once
#include "app/menu/menu_kit.h"
#include "game/drills/drill_plan.h"
#include "workshop/library.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class WorkshopPage {
public:
    enum Sub { Browse, Followed, Publish };
    struct Mine {  // a drill of this computer
        std::string file, title, map, code;  // file: its name; map: the name of the file of its map
        bool defense = false;
    };
    struct Local {
        std::vector<std::pair<std::string, std::string>> maps;  // the file and the name of each
        std::function<std::vector<Mine>()> drills;
        std::function<std::string(const workshop::Library::Entry&)> plays;  // why it cannot be played; empty: it can
        std::function<void(const workshop::Library::Entry&)> play;
        std::function<void(const std::string& address)> browser;
        std::function<void(const std::string& text)> copies;  // to the clipboard
    };

    explicit WorkshopPage(std::shared_ptr<workshop::Library> library) : library_(std::move(library)) {}
    void draw(MenuKit& kit, const Local& local, int& sub);
    bool isInside() const { return !open_.empty(); }  // one drill is open, and the arrow of the corner goes back to the list
    void back() { open_.clear(); }

private:
    void browse(MenuKit& kit, const Local& local);
    void followed(MenuKit& kit, const Local& local);
    void publish(MenuKit& kit, const Local& local);
    void cards(MenuKit& kit, const Local& local, const std::vector<const workshop::Item*>& items, const std::string& none, size_t best = 0);  // best: the first ones are of this week
    void card(MenuKit& kit, const Local& local, const workshop::Item& item, ImVec2 at, ImVec2 size, int place);  // place: among the ones of this week, or 0
    void detail(MenuKit& kit, const Local& local);
    void picture(MenuKit& kit, const workshop::Item& item, ImVec2 at, ImVec2 size, float light, float zoom);
    void refreshes(MenuKit& kit);  // the button, and what went wrong
    const workshop::Library::Entry* entryOf(const std::string& id) const;
    const workshop::Item* itemOf(const std::string& id) const;

    const std::shared_ptr<workshop::Library> library_;
    workshop::Library::View view_;
    unsigned seen_ = 0;
    bool asked_ = false;  // the list, since the game opened

    char words_[64]{};
    int map_ = 0, side_ = 0, order_ = 0;
    std::map<std::string, DrillPlan> plans_;  // of the codes whose picture was shown
    std::string open_;  // the id of the one that is open

    std::vector<Mine> mine_;
    double mineAt_ = -9;
    std::map<std::string, std::string> sent_;  // the file and the code of each one whose page was opened: the list takes some minutes to have it
    std::string notice_;
};
