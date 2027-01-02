// The fuel of the agents that have it: Widget_AbilitySlot_Sprinter_E_Fuel, where Widget_Sprinter_E_Energy_AbilityHUD_Fuel (the bottom
// of the HUD of Sprinter_PC) puts it. Only the places and the text, in units of a screen of 1080 lines, so that tests can check them.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace fuelGauge {
    struct Box { float x = 0, y = 0, w = 0, h = 0; };

    // SizeBox_5, over the bottom center (anchors, alignment and Offsets.Top of the slot in the canvas)
    inline constexpr float kWide = 430, kHigh = 20, kUp = 114.489f;
    inline constexpr float kLine = 2;  // the ImageSize of the edges (TX_HUD_1px_border) and of the four corners
    inline constexpr float kBlur = 10;  // BackgroundBlur_193
    inline constexpr float kPoints = 15;  // AbilityUsage_Enabled
    inline constexpr int kMarks = 4;  // the four Borders of HorizontalBox_2: every fifth of the bar

    struct Layout {
        Box whole;  // Overlay_5: blur and backgroundImage
        Box glow;  // Image_371
        Box bar;  // ProgressBar_0: its background, and the fill from the left
        std::array<Box, kMarks> marks;
        std::array<Box, 4> edges;  // Top, Bottom, Left, Right
        std::array<Box, 4> corners;  // Image_595, Image_596, Image_597, Image_593
        float textRight = 0, textTop = 0;  // of the line of AbilityUsage_Enabled, right aligned
    };

    // screenWide: of the screen, in units
    inline Layout layout(float screenWide) {
        Layout l;
        const float x = screenWide / 2 - kWide / 2, y = 1080 - kUp - kHigh;
        l.whole = {x, y, kWide, kHigh};
        // HorizontalBox_1 keeps 2 above and below; Overlay_4 4 at each side, Image_371 goes 2 out of it, ProgressBar_0 4 and 5 into it
        constexpr float kRow = 2, kSides = 4;
        l.glow = {x + kSides - 2, y + kRow, kWide - 2 * (kSides - 2), kHigh - 2 * kRow};
        l.bar = {x + kSides + 4, y + kRow + 5, kWide - 2 * (kSides + 4), kHigh - 2 * kRow - 2 * 5};
        // HorizontalBox_0 keeps 45 at each side; each mark, 1 wide and centered, in a fourth of what is left
        constexpr float kAside = 45;
        const float cell = (kWide - 2 * kSides - 2 * kAside) / kMarks;
        for (int k = 0; k < kMarks; k++)
            l.marks[size_t(k)] = {x + kSides + kAside + cell * float(k) + (cell - 1) / 2, y + kRow, 1, kHigh - 2 * kRow};
        l.edges = {Box{x, y, kWide, kLine}, Box{x, y + kHigh - kLine, kWide, kLine}, Box{x, y, kLine, kHigh}, Box{x + kWide - kLine, y, kLine, kHigh}};
        l.corners = {Box{x, y, kLine, kLine}, Box{x + kWide - kLine, y, kLine, kLine}, Box{x + kWide - kLine, y + kHigh - kLine, kLine, kLine},
            Box{x, y + kHigh - kLine, kLine, kLine}};
        // SizeBox_0: 65 wide in the middle, at the top, moved 33 down; the text sits 6 above its box
        constexpr float kTextWide = 65, kDown = 33, kRaised = 6;
        l.textRight = screenWide / 2 + kTextWide / 2;
        l.textTop = y + kDown - kRaised;
        return l;
    }

    // UpdateAbilityUsageEnabledText: FCeil(fuel * 100), with at least two digits. fuel: from 0 to 1
    inline std::string percent(float fuel) {
        const int whole = int(std::ceil(double(std::clamp(fuel, 0.f, 1.f)) * 100));
        return whole < 10 ? '0' + std::to_string(whole) : std::to_string(whole);
    }
}
