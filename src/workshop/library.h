// What the player follows: the lists they added, and what they chose of them, which is downloaded and kept up to date. Nothing comes that was not chosen, and the
// internet is only used after refresh(), subscribe() or picture(). Everything slow is in threads of its own, which closing the game does not wait for.
#pragma once
#include "workshop/source.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace workshop {

class Library {
public:
    enum class State { Waiting, Downloading, Ready, Freed, Failed };  // Freed: its video was deleted to make room, and comes back when asked for
    struct Entry {
        Item item;
        State state = State::Waiting;
        uint64_t done = 0;  // bytes, while it downloads
        std::string error;
        bool keep = false;   // never freed
        bool hasNew = false;  // there is another version, and the player updates by hand
        long long used = 0;  // when it was last played, or downloaded; in seconds
        std::string folder;  // of a song, inside the one of the workshop
        std::string has, hasVideo;  // the version of what is on the disk; empty: nothing
        std::string drill;  // the name of its file, among the drills of the player; has: the code it was kept with
        bool own = false;  // the player already had this drill: their file is not touched
    };
    struct Source {
        std::string address, name, error;
        bool reading = false, asked = false;
        size_t items = 0, recommended = 0;  // recommended: lists that came through this one
    };
    struct View {
        std::vector<Source> sources;
        std::vector<Item> items;  // of every list, without the ones that are the same
        std::vector<Entry> entries;
        uint64_t used = 0, limit = 0;  // bytes; limit 0: none
        bool updates = false, reading = false;
        std::string page;  // the repository where the player publishes
    };

    // folder: for the songs. file: keeps the sources and the subscriptions. local: lists of this computer may be added, for tests.
    Library(std::filesystem::path folder, std::filesystem::path file, bool local = false);
    ~Library();
    View view() const;
    unsigned revision() const;  // changes with what view() gives

    std::string add(const std::string& typed);  // a list; what went wrong, or nothing
    void leave(const std::string& address);      // what was chosen of it stays, without updates
    void refresh();                              // reads every list, and updates what is followed

    void subscribe(const Item& item);
    void unsubscribe(const std::string& key);  // and deletes its song; a drill is of the application
    void download(const std::string& key);      // again, or the new version
    void cancel(const std::string& key);
    void keep(const std::string& key, bool on);
    void keptDrill(const std::string& key, const std::string& file, bool own);

    void limit(uint64_t bytes);
    void updates(bool on);
    void page(const std::string& repository);
    void freeSpace();  // all the videos but the ones to keep

    std::filesystem::path songOf(const Entry& entry) const;  // its beatmap
    void playing(const std::filesystem::path& song);  // it is used now: it does not go away. Empty: none
    std::string picture(const std::string& url) const;  // the JPEG; empty: it did not come. Waits for the internet

private:
    struct Shared;
    static void work(const std::shared_ptr<Shared>& s);
    std::shared_ptr<Shared> s_;
};

// Which ones give their video up so that "need" bytes more fit, the one played the longest ago first. Not enough: gives none and fits is false.
std::vector<size_t> toFree(const std::vector<Library::Entry>& entries, uint64_t need, uint64_t limit, const std::string& except, bool& fits);

}
