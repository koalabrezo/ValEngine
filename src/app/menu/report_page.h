// The report of a match: a map of the duels that were lost, the places they were lost from, and who won them.
#pragma once
#include "app/menu/menu_kit.h"
#include "game/maps/ways.h"
#include "game/modes/duel_report.h"

class ReportPage {
public:
    // ways: the floor of the map; null while it is being walked. yaw: where the player looks at the start, which is up in the drawing
    void draw(MenuKit& kit, const DuelReport& report, const Ways* ways, float yaw);
private:
    struct Run { float x, y, wide; };  // of floor, on the paper: cm to the right and down
    void survey(const DuelReport& report, const Ways* ways, ImVec2 size);
    ImVec2 paper(const Vec3& p) const { return {p.x * right_.x + p.y * right_.y, -(p.x * ahead_.x + p.y * ahead_.y)}; }
    void drawMap(MenuKit& kit, const DuelReport& report, const std::vector<DuelReport::Place>& places, ImVec2 at, ImVec2 size);
    void drawPlaces(MenuKit& kit, const std::vector<DuelReport::Place>& places, ImVec2 at, float wide);
    void drawKillers(MenuKit& kit, const std::vector<DuelReport::Killer>& killers, ImVec2 at, float wide);

    int by_ = DuelReport::TheirPlace;
    int over_ = -1;  // the place under the mouse
    Vec3 ahead_, right_;
    std::vector<Run> floor_;
    ImVec2 middle_;  // of what is shown, on the paper
    float scale_ = 1;  // units for each cm
    size_t known_ = 0;  // duels of the drawing that is kept
    const Ways* walked_ = nullptr;
};
