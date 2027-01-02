#include "app/hud_style.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <windows.h>

namespace {
    ImFont *numbers = nullptr, *code = nullptr;

    // Chinese faces share the font bytes. Load them only on the first opt-in.
    std::vector<char> readFont(std::initializer_list<const char*> names) {
        wchar_t windows[MAX_PATH];
        const UINT n = GetWindowsDirectoryW(windows, MAX_PATH);
        if (!n || n >= MAX_PATH) return {};
        for (const char* file : names) {
            std::ifstream in(std::filesystem::path(windows) / "Fonts" / file, std::ios::binary | std::ios::ate);
            if (!in || in.tellg() <= 0) continue;
            std::vector<char> bytes(static_cast<size_t>(in.tellg()));
            if (in.seekg(0).read(bytes.data(), std::streamsize(bytes.size()))) return bytes;
        }
        return {};
    }

    std::vector<char>& chineseFont(bool bold = false) {
        if (bold) {
            static auto heavy = readFont({"msyhbd.ttc"});
            if (!heavy.empty()) return heavy;
        }
        static auto regular = readFont({"msyh.ttc", "simsun.ttc", "simhei.ttf"});
        return regular;
    }

    // Yu Gothic comes with Windows 10 and 11 in every language, and Meiryo with the Japanese ones.
    std::vector<char>& japaneseFont(bool bold = false) {
        if (bold) {
            static auto heavy = readFont({"YuGothB.ttc", "meiryob.ttc"});
            if (!heavy.empty()) return heavy;
        }
        static auto regular = readFont({"YuGothM.ttc", "YuGothR.ttc", "meiryo.ttc", "msgothic.ttc"});
        return regular;
    }

    // Japanese has no spaces to break a line at: it breaks between any two characters, except before what closes and after what opens.
    std::string wrapJapanese(ImFont* font, float size, float wrap, const std::string& text) {
        constexpr std::string_view kNeverFirst = "、。，．・：；？！）」』】〕”’ー〜～…ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ々%),.:;?!]}", kNeverLast = "（「『【〔“‘([{";
        const auto in = [](std::string_view set, std::string_view c) { return set.find(c) != set.npos; };
        const auto isWord = [](std::string_view c) { return c.size() == 1 && c[0] > ' '; };
        std::string out;
        float line = 0;
        for (size_t i = 0; i < text.size();) {
            // what cannot be broken: a word in the Latin alphabet, or a character with its punctuation
            size_t end = i;
            std::string_view last;
            while (end < text.size()) {
                size_t next = end + 1;
                while (next < text.size() && (text[next] & 0xC0) == 0x80) next++;
                const std::string_view c(text.data() + end, next - end);
                if (end > i && (c == "\n" || c == " " || last == " " || !(in(kNeverFirst, c) || in(kNeverLast, last) || (isWord(c) && isWord(last))))) break;
                last = c;
                end = next;
                if (c == "\n") break;
            }
            const std::string_view piece(text.data() + i, end - i);
            i = end;
            const float width = piece == "\n" ? 0 : font->CalcTextSizeA(size, 1e6f, 0, piece.data(), piece.data() + piece.size()).x;
            if (piece == "\n") line = 0;
            else if (line > 0 && line + width > wrap) {
                out += '\n';
                line = 0;
                if (piece == " ") continue;
            }
            out += piece;
            line += width;
        }
        return out;
    }

    ImFont* fontOf(hud::Font f) { return f == hud::Font::Number && numbers ? numbers : ImGui::GetFont(); }
    ImVec2 measure(ImFont* font, float size, const char* text) { return font->CalcTextSizeA(size, 1e5f, 0, text); }

    void write(ImDrawList* list, ImFont* font, float size, ImVec2 p, ImU32 color, const char* text) {
        const float shadow = std::max(1.f, size * .04f);
        list->AddText(font, size, {p.x + shadow, p.y + shadow}, IM_COL32(0, 0, 0, (color >> IM_COL32_A_SHIFT) * 3 / 4), text);
        list->AddText(font, size, p, color, text);
    }
}

bool hud::canDisplay(Language language) {
    if (language == Language::Japanese) return !japaneseFont().empty();
    return language != Language::Chinese || !chineseFont().empty();
}

std::vector<std::string> hud::languageNames() {
    std::vector<std::string> names;
    for (int i = 0; i < int(Language::Count); i++) names.push_back(localeInfo(Language(i)).name);
    // The others can offer these without loading their fonts.
    if (!inChinese()) names[size_t(Language::Chinese)] = "Simplified Chinese";
    if (!inJapanese()) names[size_t(Language::Japanese)] = "Japanese";
    return names;
}

void hud::mergeChinese(float size, bool bold, ImFont* input) {
    if (!inChinese() && !input) return;
    auto& data = chineseFont(bold);
    if (data.empty()) return;
    ImFontConfig merge;
    merge.MergeMode = true;
    merge.DstFont = input;
    merge.FontDataOwnedByAtlas = false;
    merge.ExtraSizeScale = 1.14f;
    merge.OversampleH = merge.OversampleV = 2;
    ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data.data(), int(data.size()), size, &merge);
}

void hud::mergeJapanese(float size, bool bold, const std::vector<char>* ofGame, float scale) {
    if (!inJapanese()) return;
    const bool game = ofGame && !ofGame->empty();
    const auto& data = game ? *ofGame : japaneseFont(bold);
    if (data.empty()) return;
    ImFontConfig merge;
    merge.MergeMode = true;
    merge.FontDataOwnedByAtlas = false;
    if (game && scale > 0) merge.ExtraSizeScale = scale;
    merge.OversampleH = merge.OversampleV = 2;
    ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<char*>(data.data()), int(data.size()), size, &merge);
}

void hud::mergeSymbols(float size) {
    ImFontConfig merge;
    merge.MergeMode = true;
    for (const char* file : {"C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\seguisym.ttf", "C:\\Windows\\Fonts\\YuGothM.ttc"})
        if (std::filesystem::exists(file)) ImGui::GetIO().Fonts->AddFontFromFileTTF(file, size, &merge);
}

float hud::paragraph(ImDrawList* list, ImFont* font, float size, ImVec2 at, float wrap, const std::string& original, ImU32 color) {
    const std::string text = inJapanese() && wrap > 0 ? wrapJapanese(font, size, wrap, original) : original;
    if (inJapanese()) wrap = 0;  // the lines are ready
    list->AddText(font, size, at, color, text.c_str(), nullptr, wrap);
    return font->CalcTextSizeA(size, 1e5f, wrap, text.c_str()).y;
}

void hud::loadFonts() {
    auto* atlas = ImGui::GetIO().Fonts;
    atlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16);
    mergeChinese(16);
    mergeJapanese(16);
    mergeSymbols(16);
    numbers = nullptr;
    if (const char* heavy = "C:\\Windows\\Fonts\\impact.ttf"; std::filesystem::exists(heavy)) {
        numbers = ImGui::GetIO().Fonts->AddFontFromFileTTF(heavy, 32);
        mergeChinese(32, true);
        mergeJapanese(32, true);
    }
    const char* even = "C:\\Windows\\Fonts\\consola.ttf";
    code = std::filesystem::exists(even) ? ImGui::GetIO().Fonts->AddFontFromFileTTF(even, 20) : nullptr;
}

ImFont* hud::codeFont() { return code ? code : ImGui::GetFont(); }

void hud::draw(Font f, ImVec2 c, float size, ImU32 color, const char* text, ImDrawList* list) {
    ImFont* font = fontOf(f);
    const ImVec2 t = measure(font, size, text);
    write(list ? list : ImGui::GetBackgroundDrawList(), font, size, {c.x - t.x / 2, c.y - t.y / 2}, color, text);
}

void hud::drawLeft(Font f, ImVec2 p, float size, ImU32 color, const char* text) {
    write(ImGui::GetBackgroundDrawList(), fontOf(f), size, {p.x, p.y - size / 2}, color, text);
}

std::string hud::shortened(std::string text, float size, float width) {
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
        width += (&p == &pieces.front() ? 0 : p.gap) + measure(fontOf(p.font), p.size, p.text.c_str()).x;
        if (!tallest || p.size > tallest->size) tallest = &p;
    }
    if (!tallest) return;
    const float base = c.y - tallest->size / 2 + ascent(*tallest);
    float x = c.x - width / 2;
    for (const Piece& p : pieces) {
        if (&p != &pieces.front()) x += p.gap;
        write(ImGui::GetBackgroundDrawList(), fontOf(p.font), p.size, {x, base - ascent(p)}, p.color, p.text.c_str());
        x += measure(fontOf(p.font), p.size, p.text.c_str()).x;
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
