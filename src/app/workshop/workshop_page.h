// The page of the workshop: what the lists the player added have, what they follow of it, those lists, and the form to publish something. It goes on when the
// player leaves one place for another, so what it needs of the application comes in every frame, in Local. The internet is in src/workshop.
#pragma once
#include "app/file_picker.h"
#include "app/menu/menu_kit.h"
#include "workshop/library.h"
#include "workshop/publish.h"
#include "workshop/shared.h"
#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Something slow, in a thread of its own. It is left behind when the program ends, so nobody waits for the internet to leave.
template <class T> class Slow {
public:
    void start(std::function<T()> work);
    bool runs() const { return box_ != nullptr; }
    std::optional<T> take();  // what it gave, once
private:
    struct Box {
        std::mutex mutex;
        std::optional<T> result;
    };
    std::shared_ptr<Box> box_;
};

class WorkshopPage {
public:
    enum Sub { Browse, Followed, Links, Publish };
    struct Thing {  // of this computer, that can be published
        workshop::Kind kind = workshop::Kind::Drill;
        std::filesystem::path file;
        std::string title, label;  // label: how the list shows it
        std::string key;  // where it is, always the same wherever the game is
    };
    struct Local {
        ID3D11Device* device = nullptr;
        HWND window = nullptr;
        std::vector<std::filesystem::path> pictures;  // of a test, in the place of the ones chosen in the dialog of Windows
        std::vector<std::pair<std::string, std::string>> maps;  // the file and the name of each
        std::filesystem::path folder, memory;  // where what is published goes, and what is remembered of it
        int opens = -1;  // the links of websites: 0 no, 1 yes, -1 they cannot
        std::function<void(bool)> opensLinks;
        std::function<std::vector<Thing>()> things;
        std::function<std::string(const Thing&, workshop::Draft&)> pack;  // fills what goes along; what went wrong, or nothing
        std::function<std::string(const workshop::Library::Entry&)> plays;  // why it cannot be played; empty: it can
        std::function<void(const workshop::Library::Entry&)> play;
        std::function<void(const std::string& address)> browser;
        std::function<void(const std::filesystem::path& folder, const std::vector<std::string>& files)> explorer;  // with these selected
    };

    explicit WorkshopPage(std::shared_ptr<workshop::Library> library) : library_(std::move(library)) {}
    void draw(MenuKit& kit, const Local& local, int& sub);
    void show(const workshop::Link& link) { link_ = link; }  // it came from a website: shows it, and asks before adding its list
    bool isInside() const { return !open_.empty(); }  // one thing is open, and the arrow of the corner goes back to the list
    void back() { open_.clear(); }

private:
    struct Shown {  // a picture of the workshop
        Slow<std::optional<workshop::Pixels>> job;
        HudImage image;
        bool asked = false;
        int frame = 0;  // the last one that showed it
    };

    void poll(const Local& local);
    void follow(MenuKit& kit, int& sub);
    void browse(MenuKit& kit, const Local& local);
    void followed(MenuKit& kit, const Local& local);
    void room(MenuKit& kit);
    void cards(MenuKit& kit, const Local& local, const std::vector<const workshop::Item*>& items, const std::string& none, size_t best = 0);  // best: the first ones are of this week
    void card(MenuKit& kit, const Local& local, const workshop::Item& item, ImVec2 at, ImVec2 size, int place);  // place: among the ones of this week, or 0
    void detail(MenuKit& kit, const Local& local);
    void links(MenuKit& kit, const Local& local);
    void publish(MenuKit& kit, const Local& local);
    void choosing(MenuKit& kit, const Local& local);
    void details(MenuKit& kit, const Local& local);
    void gather(const Local& local);
    void fill(const Local& local);
    void put(const Local& local, bool quick);
    void addPictures(const std::vector<std::filesystem::path>& files);
    const workshop::Library::Entry* entryOf(const std::string& key) const;
    const workshop::Item* itemOf(const std::string& key) const;
    const HudImage* picture(const std::string& url);
    static HudImage imageOf(ID3D11Device* device, const workshop::Pixels& pixels);
    static std::string mapName(const Local& local, const std::string& file);
    static std::string about(const Local& local, const workshop::Item& item);  // map and side, or that it is a song
    static std::string stateOf(const workshop::Library::Entry& entry);

    const std::shared_ptr<workshop::Library> library_;
    workshop::Library::View view_;
    unsigned seen_ = 0;
    bool asked_ = false;  // the lists, since the game opened
    std::map<std::string, Shown> pictures_;
    std::optional<workshop::Link> link_;  // not shown yet
    workshop::Link asks_;  // for the question about its list

    char words_[64]{};
    int kind_ = 0, map_ = 0, side_ = 0, order_ = 0;

    std::string open_;  // the key of the one that is open
    size_t looking_ = 0;

    char address_[400]{};
    std::string linkNotice_, leaves_;

    // the form
    struct Chosen {
        workshop::Picture picture;
        HudImage image;
    };
    struct Ready {
        std::vector<std::pair<workshop::Picture, workshop::Pixels>> pictures;
        int failed = 0;
    };
    enum class News { Changed, New, None };  // in the order of the list
    struct Publishable {
        Thing thing;
        std::string id;  // in the folder; empty: it is not there
        News news = News::New;
    };
    struct Inside {  // the folder
        workshop::List list;
        workshop::Files files;
    };
    struct Done {
        workshop::Memory memory;
        int good = 0;
        std::vector<std::pair<std::string, std::string>> wrong;  // what, and why
    };
    std::vector<const Publishable*> picked() const;
    const workshop::Item* publishedOf(const std::string& id) const;
    std::vector<Publishable> things_;
    double thingsAt_ = -9;
    std::set<std::string> picks_, filled_;  // filled_: the ones the form is about
    bool fills_ = false;  // the form is open
    char title_[workshop::kLongestTitle + 1]{}, author_[workshop::kLongestAuthor + 1]{}, about_[workshop::kLongestAbout + 1]{}, page_[200]{};
    std::vector<Chosen> chosen_;
    FilePicker picker_;
    Slow<Ready> readies_;
    Slow<Done> publishes_;
    Slow<Inside> insides_;
    std::shared_ptr<std::atomic<int>> copied_;
    int copies_ = 0;
    std::string publishNotice_, removes_;
    workshop::List published_;
    workshop::Files files_;
    workshop::Memory memory_;
    bool readPublished_ = false, readMemory_ = false;
};
