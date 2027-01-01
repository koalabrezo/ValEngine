#include "app/hud_style.h"
#include "app/i18n/i18n.h"
#include <algorithm>
#include <filesystem>

namespace {
    ImFont* numbers = nullptr;
    #include "app/glyph_ranges.inc"

    ImFont* fontOf(hud::Font f) { return f == hud::Font::Number && numbers ? numbers : ImGui::GetFont(); }
    ImVec2 measure(ImFont* font, float size, const char* text) { return font->CalcTextSizeA(size, 1e5f, 0, text); }

    void write(ImDrawList* list, ImFont* font, float size, ImVec2 p, ImU32 color, const char* text) {
        const float shadow = std::max(1.f, size * .04f);
        list->AddText(font, size, {p.x + shadow, p.y + shadow}, IM_COL32(0, 0, 0, (color >> IM_COL32_A_SHIFT) * 3 / 4), text);
        list->AddText(font, size, p, color, text);
    }
}

void hud::mergeSymbols(float size, const char* weight) {
    ImFontConfig merge;
    merge.MergeMode = true;
    for (const char* file : {"C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\seguisym.ttf", "C:\\Windows\\Fonts\\YuGothM.ttc"})
        if (std::filesystem::exists(file)) ImGui::GetIO().Fonts->AddFontFromFileTTF(file, size, &merge);
    // Latin stays in the font above. GB2312 plus punctuation covers every translated label and normal Chinese input.
    const std::filesystem::path chinese = i18n::resourcePath("fonts/NotoSansSC-" + std::string(weight) + ".otf");
    if (std::filesystem::exists(chinese)) {
        ImFontConfig own;
        own.MergeMode = true;
        own.GlyphRanges = kGlyphRanges;
        ImGui::GetIO().Fonts->AddFontFromFileTTF(chinese.string().c_str(), size, &own);
    }
}

ImFont* hud::addChineseFont(float size, const char* weight) {
    const std::filesystem::path chinese = i18n::resourcePath("fonts/NotoSansSC-" + std::string(weight) + ".otf");
    if (!std::filesystem::exists(chinese)) return nullptr;
    ImFontConfig own;
    own.GlyphRanges = kGlyphRanges;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(chinese.string().c_str(), size, &own);
}

void hud::loadFonts() {
    if (const char* heavy = "C:\\Windows\\Fonts\\impact.ttf"; std::filesystem::exists(heavy)) {
        numbers = ImGui::GetIO().Fonts->AddFontFromFileTTF(heavy, 32);
        mergeSymbols(32, "Bold");  // a Chinese phrase drawn with the number font also has real glyphs
    }
}

void hud::draw(Font f, ImVec2 c, float size, ImU32 color, const char* text, ImDrawList* list) {
    ImFont* font = fontOf(f);
    const std::string shown = i18n::text(text ? text : "");
    const ImVec2 t = measure(font, size, shown.c_str());
    write(list ? list : ImGui::GetBackgroundDrawList(), font, size, {c.x - t.x / 2, c.y - t.y / 2}, color, shown.c_str());
}

void hud::drawLeft(Font f, ImVec2 p, float size, ImU32 color, const char* text) {
    const std::string shown = i18n::text(text ? text : "");
    write(ImGui::GetBackgroundDrawList(), fontOf(f), size, {p.x, p.y - size / 2}, color, shown.c_str());
}

std::string hud::shortened(std::string text, float size, float width) {
    text = i18n::text(text);
    const auto isWide = [&](const std::string& t) { return measure(ImGui::GetFont(), size, t.c_str()).x > width; };
    if (!isWide(text)) return text;
    do {
        while (!text.empty() && (text.back() & 0xC0) == 0x80) text.pop_back();  // whole UTF-8 characters
        if (!text.empty()) text.pop_back();
    } while (!text.empty() && isWide(text + "..."));
    return text + "...";
}

void hud::drawRow(ImVec2 c, const std::vector<Piece>& pieces) {
    const auto ascent = [](const Piece& p) { return fontOf(p.font)->GetFontBaked(p.size)->Ascent; };
    float width = 0;
    const Piece* tallest = nullptr;
    for (const Piece& p : pieces) {
        const std::string shown = i18n::text(p.text);
        width += (&p == &pieces.front() ? 0 : p.gap) + measure(fontOf(p.font), p.size, shown.c_str()).x;
        if (!tallest || p.size > tallest->size) tallest = &p;
    }
    if (!tallest) return;
    const float base = c.y - tallest->size / 2 + ascent(*tallest);
    float x = c.x - width / 2;
    for (const Piece& p : pieces) {
        if (&p != &pieces.front()) x += p.gap;
        const std::string shown = i18n::text(p.text);
        write(ImGui::GetBackgroundDrawList(), fontOf(p.font), p.size, {x, base - ascent(p)}, p.color, shown.c_str());
        x += measure(fontOf(p.font), p.size, shown.c_str()).x;
    }
}

void hud::drawPair(ImVec2 c, float size, const std::string& main, const std::string& with, ImU32 color) {
    drawRow(c, {{main, size, color}, {with, size * .62f, kLilac, Font::Number, size * .41f}});
}

void hud::drawStats(ImVec2 c, const std::vector<Stat>& stats, float size, float spacing, float nameSize) {
    float x = c.x - spacing * float(stats.size() - 1) / 2;
    for (const Stat& s : stats) {
        draw(Font::Number, {x, c.y}, size, s.color, s.value.c_str());
        draw(Font::Text, {x, c.y + size * .5f + nameSize * .8f}, nameSize, kPale, s.name);
        x += spacing;
    }
}
