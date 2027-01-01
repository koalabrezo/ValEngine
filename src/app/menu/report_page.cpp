#include "app/menu/report_page.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace {
    constexpr size_t kPlaces = 6, kKillers = 4;  // rows of each list
    constexpr float kTop = 180, kBottom = 940, kGap = 32;

    std::string counted(int n, const char* one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "S"); }
    std::string capitals(std::string t) {
        for (char& c : t)
            if (c >= 'a' && c <= 'z') c = char(c - 32);
        return t;
    }
    HudColor mixed(const HudColor& a, const HudColor& b, float k) {
        return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1};
    }
}

// What part of the map is shown, and its floor in rows of neighbors: a whole map has too many points to draw one by one.
void ReportPage::survey(const DuelReport& report, const Ways* ways, ImVec2 size) {
    constexpr float kAround = 800, kLeast = 2600;  // cm
    ImVec2 low{1e9f, 1e9f}, high{-1e9f, -1e9f};
    for (const Duel& d : report.duels()) {
        if (!d.lost) continue;
        for (const Vec3& p : {d.bot, d.player}) {
            const ImVec2 q = paper(p);
            low = {std::min(low.x, q.x), std::min(low.y, q.y)};
            high = {std::max(high.x, q.x), std::max(high.y, q.y)};
        }
    }
    middle_ = {(low.x + high.x) / 2, (low.y + high.y) / 2};
    scale_ = std::min(size.x / std::max(kLeast, high.x - low.x + 2 * kAround), size.y / std::max(kLeast, high.y - low.y + 2 * kAround));
    floor_.clear();
    if (!ways) return;
    const ImVec2 half{size.x / 2 / scale_ + Ways::kEach, size.y / 2 / scale_ + Ways::kEach};
    std::set<std::pair<int, int>> cells;  // row, column: each one once, whatever is over it
    for (size_t i = 0; i < ways->size(); i++) {
        const ImVec2 q = paper(ways->at(int(i)));
        if (std::fabs(q.x - middle_.x) < half.x && std::fabs(q.y - middle_.y) < half.y)
            cells.emplace(int(std::lround(q.y / Ways::kEach)), int(std::lround(q.x / Ways::kEach)));
    }
    int row = 0, next = 0;
    for (const auto& [y, x] : cells) {
        if (!floor_.empty() && y == row && x == next) floor_.back().wide += Ways::kEach;
        else floor_.push_back({(float(x) - .5f) * Ways::kEach, (float(y) - .5f) * Ways::kEach, Ways::kEach});
        row = y;
        next = x + 1;
    }
}

void ReportPage::draw(MenuKit& kit, const DuelReport& report, const Ways* ways, float yaw) {
    const float left = kit.listLeft(), all = kit.listWide();
    if (!report.lost()) {
        kit.middle(HudArt::Title, 30, {left + all / 2, 500}, "NO DEATHS YET", MenuKit::cream());
        kit.middle(HudArt::Regular, 12, {left + all / 2, 548}, "Play a drill: each duel you lose shows up here, with where it came from.", MenuKit::cream(.65f));
        return;
    }
    const float wide = std::clamp(all * .42f, 420.f, 560.f), x = left + all - wide;
    const ImVec2 at{left, kTop}, size{all - wide - kGap, kBottom - kTop};
    // up is where the player starts looking to, in quarter turns: the floor stays made of squares
    const int quarter = int(std::lround(yaw / 1.5707963f));
    const Vec3 ahead{std::round(std::cos(float(quarter) * 1.5707963f)), std::round(std::sin(float(quarter) * 1.5707963f)), 0};
    if (known_ != report.duels().size() || walked_ != ways || ahead.x != ahead_.x || ahead.y != ahead_.y) {
        ahead_ = ahead;
        right_ = {-ahead.y, ahead.x, 0};
        survey(report, ways, size);
        known_ = report.duels().size();
        walked_ = ways;
    }
    const std::vector<DuelReport::Place> places = report.places(DuelReport::By(by_));
    over_ = -1;

    const int duels = report.lost() + report.won();
    const float third = wide / 3;
    const std::pair<std::string, const char*> sums[]{{std::to_string(report.lost()), "DEATHS"}, {std::to_string(report.won()), "KILLS"},
        {std::to_string((100 * report.lost() + duels / 2) / duels) + "%", "DUELS LOST"}};
    for (int k = 0; k < 3; k++) {
        kit.art.text(HudArt::Title, 30, {x + third * float(k), kTop - 8}, sums[k].first, k == 1 ? MenuKit::cream() : MenuKit::red());
        kit.art.text(HudArt::Medium, 9.5f, {x + third * float(k), kTop + 44}, sums[k].second, MenuKit::cream(.6f));
    }
    if (kit.lit("WHERE THEY WERE", {x, kTop + 78}, {wide / 2 - 4, 38}, by_ == DuelReport::TheirPlace)) by_ = DuelReport::TheirPlace;
    if (kit.lit("WHERE I DIED", {x + wide / 2 + 4, kTop + 78}, {wide / 2 - 4, 38}, by_ == DuelReport::MyPlace)) by_ = DuelReport::MyPlace;
    drawPlaces(kit, places, {x, kTop + 132}, wide);
    drawKillers(kit, report.killers(), {x, kTop + 524}, wide);
    drawMap(kit, report, places, at, size);
}

void ReportPage::drawPlaces(MenuKit& kit, const std::vector<DuelReport::Place>& places, ImVec2 at, float wide) {
    constexpr float kTall = 56, kEach = 62;
    for (size_t k = 0; k < std::min(places.size(), kPlaces); k++) {
        const DuelReport::Place& p = places[k];
        const ImVec2 row{at.x, at.y + float(k) * kEach};
        bool over = false;
        ImGui::PushID(int(k));
        kit.zone("place", row, {wide, kTall}, &over, MenuKit::Cue::SubtabHover, MenuKit::Cue::Silent);
        ImGui::PopID();
        if (over) over_ = int(k);
        kit.art.rect(row, {wide, kTall}, MenuKit::cream(kit.warm(.06f, .16f)));
        kit.middle(HudArt::Title, 20, {row.x + 28, row.y + kTall / 2}, std::to_string(k + 1), MenuKit::cream());
        kit.art.text(HudArt::Medium, 12.5f, {row.x + 58, row.y + 5}, counted(p.lost, "DEATH"), MenuKit::cream());
        std::string detail = p.gun + ", " + std::to_string(int(std::lround(p.away / 100))) + " m";
        if (p.head) detail += ", " + std::to_string(p.head) + " HS";
        if (p.wall) detail += ", " + std::to_string(p.wall) + (p.wall == 1 ? " wallbang" : " wallbangs");
        kit.art.text(HudArt::Regular, 10, {row.x + 58, row.y + 29}, kit.shortened(HudArt::Regular, 10, detail, wide - 58 - 150), MenuKit::cream(.65f));
        // of the duels of this place, how many were lost
        const float bar = 120, x = row.x + wide - bar - 16, share = float(p.lost) / float(p.duels());
        const std::string said = std::to_string(p.lostShare()) + "% LOST";
        kit.art.text(HudArt::Medium, 10, {x + bar - kit.art.measure(HudArt::Medium, 10, said).x, row.y + 9}, said, MenuKit::cream(.9f));
        kit.art.rect({x, row.y + 38}, {bar, 4}, MenuKit::green(.7f));
        kit.art.rect({x, row.y + 38}, {bar * share, 4}, MenuKit::red());
    }
}

void ReportPage::drawKillers(MenuKit& kit, const std::vector<DuelReport::Killer>& killers, ImVec2 at, float wide) {
    constexpr float kTall = 42, kEach = 46;
    kit.art.text(HudArt::Title, 18, at, "WHO KILLED ME MOST", MenuKit::cream());
    const float top = at.y + 44;
    for (size_t k = 0; k < std::min(killers.size(), kKillers); k++) {
        const DuelReport::Killer& q = killers[k];
        const ImVec2 row{at.x, top + float(k) * kEach};
        kit.art.rect(row, {wide, kTall}, MenuKit::cream(.06f));
        kit.fit(kit.art.find("face:" + q.face), {row.x + 8, row.y + 3}, {36, 36});
        kit.art.text(HudArt::Medium, 11.5f, {row.x + 58, row.y + 10}, kit.shortened(HudArt::Medium, 11.5f, capitals(q.name), 170), MenuKit::cream());
        kit.art.text(HudArt::Regular, 10, {row.x + 240, row.y + 12}, q.gun, MenuKit::cream(.65f));
        const std::string said = counted(q.kills, "KILL");
        kit.art.text(HudArt::Medium, 11, {row.x + wide - 16 - kit.art.measure(HudArt::Medium, 11, said).x, row.y + 11}, said, MenuKit::cream(.9f));
    }
}

void ReportPage::drawMap(MenuKit& kit, const DuelReport& report, const std::vector<DuelReport::Place>& places, ImVec2 at, ImVec2 size) {
    const float u = kit.art.unit();
    ImDrawList* l = kit.art.list();
    const auto place = [&](const Vec3& p) {
        const ImVec2 q = paper(p);
        return ImVec2{at.x + size.x / 2 + (q.x - middle_.x) * scale_, at.y + size.y / 2 + (q.y - middle_.y) * scale_};
    };
    const auto pixels = [&](ImVec2 p) { return ImVec2{p.x * u, p.y * u}; };
    const HudColor back = mixed(MenuKit::dark(), {0, 0, 0}, .35f), ground = mixed(MenuKit::dark(), MenuKit::cream(), .07f), edge = mixed(MenuKit::dark(), MenuKit::cream(), .3f);
    kit.art.rect(at, size, back);
    l->PushClipRect(pixels(at), pixels({at.x + size.x, at.y + size.y}), true);
    // all of it a bit bigger first: what is left around it is the line of the walls
    for (const bool inside : {false, true}) {
        const float out = inside ? 0 : 1.5f;
        for (const Run& r : floor_) {
            const ImVec2 p{at.x + size.x / 2 + (r.x - middle_.x) * scale_, at.y + size.y / 2 + (r.y - middle_.y) * scale_};
            kit.art.rect({p.x - out, p.y - out}, {r.wide * scale_ + 2 * out, Ways::kEach * scale_ + 2 * out}, inside ? ground : edge);
        }
    }
    const bool theirs = by_ == DuelReport::TheirPlace;
    const HudColor me = MenuKit::cream(), them = MenuKit::red();
    // each death by itself, and over them the places
    for (const Duel& d : report.duels())
        if (d.lost) {
            const ImVec2 a = pixels(place(d.bot)), b = pixels(place(d.player));
            l->AddLine(a, b, them.faded(over_ < 0 ? .22f : .08f).packed(), 1.5f * u);
            l->AddCircleFilled(theirs ? b : a, 3.5f * u, (theirs ? me : them).faded(.8f).packed());
        }
    const size_t shown = std::min(places.size(), kPlaces);
    std::vector<ImVec2> centers;
    std::vector<float> radii;
    for (size_t k = 0; k < shown; k++) {
        ImVec2 c = place(places[k].at);
        const float radius = 13 + 9 * std::sqrt(float(places[k].lost) / float(places[0].lost));
        // the ones of more deaths stay where they are and the others make room, so each number can be read
        for (int pass = 0; pass < 8; pass++)
            for (size_t j = 0; j < k; j++) {
                const ImVec2 off{c.x - centers[j].x, c.y - centers[j].y};
                const float apart = std::hypot(off.x, off.y), least = radius + radii[j] + 8;
                if (apart >= least) continue;
                const ImVec2 to = apart > .5f ? ImVec2{off.x / apart, off.y / apart} : ImVec2{1, 0};
                c = {centers[j].x + to.x * least, centers[j].y + to.y * least};
            }
        centers.push_back(c);
        radii.push_back(radius);
    }
    for (size_t k = shown; k--;) {
        const DuelReport::Place& p = places[k];
        const bool over = over_ == int(k), dims = over_ >= 0 && !over;
        const ImVec2 c = centers[k];
        const float radius = radii[k];
        const HudColor color = theirs ? them : me;
        if (over) l->AddLine(pixels(c), pixels(place(p.other)), color.packed(), 2.5f * u);
        l->AddCircleFilled(pixels(c), radius * u, mixed(back, color, dims ? .35f : 1).packed(), 32);
        l->AddCircle(pixels(c), (radius + 3) * u, color.faded(over ? 1 : dims ? .15f : .45f).packed(), 32, 1.5f * u);
        kit.middle(HudArt::Medium, 12, c, std::to_string(k + 1), MenuKit::dark());
    }
    l->PopClipRect();
    kit.border(at, size, MenuKit::cream(.25f));
    // what each color is
    float x = at.x + 18;
    const float y = at.y + size.y - 24;
    kit.art.rect({at.x + 1, y - 16}, {126, 39}, back);
    for (const bool mine : {false, true}) {
        const char* name = mine ? "ME" : "THEM";
        l->AddCircleFilled(pixels({x + 5, y}), 5 * u, (mine ? me : them).packed());
        kit.art.text(HudArt::Medium, 9.5f, {x + 18, y - 9}, name, MenuKit::cream(.8f));
        x += 34 + kit.art.measure(HudArt::Medium, 9.5f, name).x;
    }
}
