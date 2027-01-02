// What the player chose of the list. A drill only comes, or changes, when it is asked for, and the internet is only used after refresh(), in a thread of its own,
// which closing the game does not wait for.
#pragma once
#include "game/drills/drill_plan.h"
#include "workshop/source.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace workshop {

class Library {
public:
    struct Entry {
        Item item;
        bool hasNew = false;  // the list has another version, and the player has not taken it
        std::string has;      // the code it was kept with; another one than the one of item: it is still to be kept
        std::string drill;    // the name of its file, among the drills of the player
        bool own = false;     // the player already had this drill: their file is not touched
    };
    struct View {
        std::vector<Item> items;  // the list, as it came last
        std::vector<Entry> entries;
        bool updates = false;  // new versions are taken without asking
        bool reading = false, asked = false;  // asked: the list answered, or did not, at least once
        std::string error;
        std::string readAt;  // the time of this computer when the list last came
    };

    // folder: for what is being downloaded. file: keeps what was chosen. address: of the list; isLocal: it is of this computer, for a test.
    Library(std::filesystem::path folder, std::filesystem::path file, std::string address = kList, bool isLocal = false);
    ~Library();
    View view() const;
    unsigned revision() const;  // changes with what view() gives

    void refresh();
    void subscribe(const Item& item);
    void unsubscribe(const std::string& id);  // its drill stays
    void update(const std::string& id);       // takes the new version
    void updates(bool on);
    void keptDrill(const std::string& id, const std::string& file, bool own);

private:
    struct Shared;
    std::shared_ptr<Shared> s_;
};

// The drill that the player has is the version that was kept, with nothing changed. By what is in it: saving it again as it was changes nothing.
bool isAsKept(const Library::Entry& entry, const DrillPlan& plan);

}
