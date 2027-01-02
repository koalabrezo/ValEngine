// The controls of every menu, with the look of the settings of the game: a veil that lets the match be seen, a bar of tabs, rows with
// sliders, pairs of buttons, lists and keys. Everything is in units of a screen of 1080 lines and drawn with the fonts of the game;
// ImGui only tells where the mouse is and what is typed.
#pragma once
#include "app/game_hud/hud_art.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

class MenuKit {
public:
    explicit MenuKit(HudArt& a) : art(a) {}
    HudArt& art;

    static HudColor cream(float alpha = 1);
    static HudColor dark(float alpha = 1);
    static HudColor green(float alpha = 1);
    static HudColor red(float alpha = 1);
    static void style(float dpi);  // of the caret and of the selected letters, the only things ImGui draws by itself

    using Cue = HudArt::Sounds;
    std::function<void(Cue)> say;  // plays a sound

    void begin(const char* name, float veil);  // veil: how much of the match it hides, from 0 to 1
    // What is drawn from here to the end arrives: it fades in, and may grow, each time the menu opens or key changes. leaves: how much of
    // it is already gone, from 0 to 1. keepsSubtabs: they, and what comes before them, stay as they are.
    void body(const std::string& key, bool grows = false, float leaves = 0, bool keepsSubtabs = false);
    void fade(float part) { faded_ = part; }  // how much of the body is seen, in this frame
    float arrived() const { return arrived_; }  // how much of it already did, from 0 to 1
    void end();
    float width() const { return art.width(); }
    float center() const { return art.width() / 2; }

    bool tabs(const std::vector<const char*>& names, int& current);  // at the top; true when another one was chosen
    // The ones inside a tab. The one clicked is in picked() (-1: none) and is for the next frame: this one still draws the page it started.
    // What a page draws before them stays still when another one is chosen.
    void subtabs(const std::vector<const char*>& names, int current);
    int picked() const { return picked_; }
    bool back(const char* text);  // the arrow in the corner

    enum class Look { Plain, Main, Green };  // Main: the one that closes the menu
    bool button(const char* text, ImVec2 at, ImVec2 size, Look look = Look::Plain, bool enabled = true, Cue press = Cue::MenuClick);
    bool bottom(const char* text, int place, Look look = Look::Plain, bool enabled = true, Cue press = Cue::MenuClick);  // place: -1 left, 0 middle, 1 right

    // The column on the left: big buttons, one under the other.
    bool side(const char* text, Look look = Look::Plain, bool enabled = true);
    void sideTitle(const char* over, const std::string& big);
    void sideText(const std::string& text);
    void sideSearch(char* text, size_t size);
    void sideGap(float units) { side_ += units; }

    // The list of rows in the middle. top: where it starts
    static constexpr float kTop = 128, kUnderSubtabs = 172, kBottom = 944;
    float listLeft() const;  // next to the column on the left, when there is one
    float listWide() const;
    void beginList(const char* id, float top, float bottom = kBottom);
    void beginPanel(const char* id, ImVec2 at, ImVec2 size);  // the same rows, tighter, in a column of a screen with a layout of its own
    void endList();
    void section(const char* name, const char* scope = nullptr);  // scope: what it applies to, at the other side
    void note(const std::string& text);
    // Of things to pick, in two columns. count: of the section; lit: 0 all of it is picked, 1 none, -1 some. Clicked: 0 all, 1 none, -1.
    int sectionOfPicks(const char* name, const std::string& count, int lit, bool enabled);
    struct Pick {
        bool on = false, locked = false, only = false;  // locked: because of the only one
    };
    int pick(const std::string& name, const std::string& detail, const char* tag, const Pick& p, int column, bool last);  // clicked: 0 it, 1 its button, -1
    // hint: what the round "i" next to the name says
    bool onOff(const char* name, bool& on, const char* hint = nullptr);
    bool onOff(const char* name, float& on, const char* hint = nullptr);  // the settings are numbers
    bool pair(const char* name, float& second, const char* zero, const char* one, const char* hint = nullptr);
    bool slider(const char* name, float& v, float least, float most, int decimals, const char* hint = nullptr, const char* zero = nullptr,
        const char* unit = "");  // zero: what the number 0 is called
    bool slider(const char* name, int& v, int least, int most, const char* hint = nullptr, const char* zero = nullptr, const char* unit = "");
    // colors: 0xRRGGBB, a sample next to each option
    bool dropdown(const char* name, int& current, const std::vector<std::string>& options, const char* hint = nullptr,
        const std::vector<unsigned>& colors = {});
    bool text(const char* name, char* text, size_t size, const char* empty = "", const char* hint = nullptr);
    bool color(const char* name, unsigned& rgba);  // 0xRRGGBBAA, written as in the web; the sample opens a picker
    // A number with a button at each side; step: what each one adds
    bool stepper(const char* name, float& v, float least, float most, float step, int decimals, const char* hint = nullptr, const char* unit = "");
    int buttons(const std::vector<const char*>& names, const std::vector<const char*>& hints = {}, unsigned off = 0);  // a row of them; as in actions
    int keys(const char* name, const std::string& first, const std::string& second, int listening);  // the slot clicked, -1: none; +2: to clear it
    int actions(const std::string& name, const std::string& detail, const std::vector<const char*>& buttons, unsigned off = 0);  // the button pressed; off: bits of the ones that cannot be
    // The next row was changed: a mark, what it was, and an arrow that puts it back, which undone() tells of after the row.
    void changed(const std::string& before) { before_ = before; }
    bool undone() const { return undone_; }
    void absent(const char* name, const char* why);  // a row that does nothing here
    bool settled() const { return settled_; }  // the last control has just been let go with another value
    void enabled(bool on);  // for the rows that follow
    void inside(bool on) { inside_ = on; }  // the rows that follow depend on the one above

    // A question over everything. ask opens it; confirm draws it, every frame, and says when the answer is yes.
    void ask(const char* id) { asked_ = id; }  // from anywhere
    bool confirm(const char* id, const char* title, const std::string& text, const char* yes, const char* check = nullptr, bool* checked = nullptr);

    // Pieces for the screens with a layout of their own.
    bool zone(const char* id, ImVec2 at, ImVec2 size, bool* hovered = nullptr, Cue hover = Cue::MenuHover, Cue press = Cue::MenuClick);  // clicked
    // Of the last zone, from 0 to 1: how much the mouse has been over it, and holding it. They come and go in a moment.
    float warm() const { return touch_.over; }
    float held() const { return touch_.held; }
    float warm(float cold, float hot) const { return cold + (hot - cold) * touch_.over; }
    float glide(const char* id, float target, float rate = 20);  // follows the target; the first time, it is already there
    bool lit(const char* text, ImVec2 at, ImVec2 size, bool on);  // a button that stays lit; clicked
    bool choice(const char* id, ImVec2 at, ImVec2 size, int& current, const std::vector<std::string>& options, const std::vector<unsigned>& colors = {});  // the list of a dropdown, anywhere
    bool measure(const char* id, ImVec2 at, float wide, float box, float& v, float least, float most, int decimals, const char* zero = nullptr, const char* unit = "");  // a track and its number; at: its left, at half its height
    void tip(const char* text);  // of the last zone, when the mouse rests on it
    void bubble(const std::string& text);  // next to the mouse
    void beginArea(const char* id, ImVec2 at, ImVec2 size);  // scrolls; what is in it is placed from areaTop()
    float areaTop() const { return listTop_ - scrolled_; }
    bool shows(float y, float height) const { return y + height > listTop_ && y < listTop_ + listTall_; }
    void endArea(float height);  // of everything that was placed in it
    bool typing(char* text, size_t size, const char* empty, ImVec2 at, ImVec2 size2, float points, bool takesKeys = false);  // takesKeys: writing starts it without a click
    float paragraph(HudArt::Face face, float points, ImVec2 at, float width, const std::string& text, const HudColor& color);  // its height
    void middle(HudArt::Face face, float points, ImVec2 center, const std::string& text, const HudColor& color, float spacing = 0);
    std::string shortened(HudArt::Face face, float points, std::string text, float width) const;
    void border(ImVec2 at, ImVec2 size, const HudColor& color);
    void cardEdge(ImVec2 at, ImVec2 size);  // of the last zone; the line under it is in three pieces
    void skewed(float left, float right, float top, float bottom, float lean, const HudColor (&corners)[4]);  // corners: from the top left, clockwise
    void fit(const HudImage* image, ImVec2 at, ImVec2 size, const HudColor& tint = {});  // as big as it goes without stretching

private:
    struct Touch {
        float over = 0, held = 0;
        bool isOver = false;
        int frame = 0;
    };
    struct Glide { float now = 0; int frame = 0; };
    struct Part { ImDrawList* list; int from; };
    static void arrive(const Part& p, float part, const std::function<ImVec2(ImVec2)>& place);
    std::map<ImGuiID, Touch> touches_;
    std::map<ImGuiID, Glide> glides_;
    Touch touch_;
    double saidHover_ = 0, bodySince_ = 0, listSince_ = 0;
    std::string bodyKey_;
    int bodyFrame_ = -9;
    int picked_ = -1;
    bool grows_ = false, keepsSubtabs_ = false;
    float arrived_ = 1, faded_ = 1, leaves_ = 0;
    std::vector<Part> parts_;  // the lists the body is drawn in

    struct Row { float y, tall; };
    Row row(const char* name, const char* hint, float tall = 0);
    void plate(ImVec2 at, ImVec2 size, const char* name);
    void undo(ImVec2 at, const std::string& before, float room);
    std::string before_;  // see changed()
    bool undone_ = false;
    bool choose(const char* first, const char* second, bool& isSecond, const Row& r);
    void field(ImVec2 at, ImVec2 size, bool hovered, bool lit = false);
    bool track(ImVec2 at, float wide, float& part);
    bool number(ImVec2 at, ImVec2 size, float& v, float least, float most, int decimals, const char* zero, const char* unit);
    void info(ImVec2 at, const char* hint);
    bool picker(ImVec2 at, unsigned& rgba);
    float high() const { return slim_ ? 32.f : 40.f; }  // of what is in a row
    float edge() const { return left_ + wide_ - (slim_ ? 6.f : 20.f); }  // where it ends
    HudColor shade(const HudColor& c) const { return c.faded(dim_); }
    ImVec2 pixels(ImVec2 p) const { return {p.x * art.unit(), p.y * art.unit()}; }

    static constexpr float kSideTop = 176;
    float side_ = kSideTop, dim_ = 1;
    float left_ = 0, wide_ = 0;  // of the list
    float y_ = 0, listTop_ = 0, listTall_ = 0, scrolled_ = 0;
    ImVec2 areaAt_, areaSize_;
    float barWide_ = 5;
    ImGuiID areaId_ = 0, dragged_ = 0;
    float wanted_ = -1;  // where the bar being dragged takes the list
    bool slim_ = false;  // the rows of a panel
    float hue_ = 0;  // of the picker: black and gray have none
    bool inside_ = false, settled_ = false, moved_ = false;
    ImGuiID typed_ = 0;  // the number being written
    bool opens_ = false;
    std::string asked_;
    char written_[32]{};
};
