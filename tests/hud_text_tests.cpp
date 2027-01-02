#include "app/hud_style.h"
#include <cstdio>

// Exercise the real ImGui wrapping path without a window, renderer or game data.
int main() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280, 720};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    setLanguage(Language::English);
    io.Fonts->AddFontDefault();
    ImFont* face = io.Fonts->Fonts.back();
    const int original = face->Sources.Size;
    hud::mergeChinese(16);
    if (face->Sources.Size != original) return 1;
    ImGui::NewFrame();
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    constexpr float size = 18;
    int failures = 0;
    const auto paragraph = [&](const char* text, int lines) {
        const int before = draw->VtxBuffer.Size;
        const float height = hud::paragraph(draw, ImGui::GetFont(), size, {0, 0}, 500, text, IM_COL32_WHITE);
        if (height != lines * size) {
            std::printf("Expected %d lines, got %.1f pixels\n", lines, height);
            ++failures;
        }
        return draw->VtxBuffer.Size - before;
    };
    const int both = paragraph("Hello", 1) + paragraph("世界", 1);
    if (both == 0 || paragraph("Hello\n世界", 2) != both || paragraph("Hello\r\n\r\n世界", 3) != both)
        ++failures;
    paragraph("\n第一行\n\nVALORANT 123", 4);
    paragraph("第一行\n", 1);
    ImGui::EndFrame();
    // A minimal Windows installation may not have the optional Chinese fonts.
    if (hud::canDisplay(Language::Chinese)) {
        for (Language language : {Language::Chinese, Language::English}) {
            setLanguage(language);
            io.Fonts->ClearFonts();
            ImFont* current = io.Fonts->AddFontDefault();
            hud::mergeChinese(16);
            if (current->Sources.Size != original + int(inChinese())) ++failures;
            ImGui::NewFrame();
            if (inChinese() && !current->IsGlyphInFont(ImWchar(L'中'))) ++failures;
            ImGui::TextUnformatted(tr("GENERAL"));
            ImGui::EndFrame();
        }
    }
    // Yu Gothic comes with Windows 10 and 11, but a server may lack it.
    if (hud::canDisplay(Language::Japanese)) {
        for (Language language : {Language::Japanese, Language::English}) {
            setLanguage(language);
            io.Fonts->ClearFonts();
            ImFont* current = io.Fonts->AddFontDefault();
            hud::mergeJapanese(16);
            if (current->Sources.Size != original + int(inJapanese())) ++failures;
            ImGui::NewFrame();
            if (inJapanese() && !(current->IsGlyphInFont(ImWchar(L'あ')) && current->IsGlyphInFont(ImWchar(L'設')))) ++failures;
            ImGui::TextUnformatted(tr("GENERAL"));
            ImGui::EndFrame();
        }
    }
    if (hud::canDisplay(Language::Japanese)) {
        setLanguage(Language::Japanese);
        io.Fonts->ClearFonts();
        ImFont* current = io.Fonts->AddFontDefault();
        hud::mergeJapanese(16);
        ImGui::NewFrame();
        // A line takes what fits, and never begins with the full stop that closes it.
        const auto wide = [&](const char* text) { return current->CalcTextSizeA(size, 1e6f, 0, text).x; };
        const auto lines = [&](const char* text, float wrap) { return int(hud::paragraph(ImGui::GetBackgroundDrawList(), current, size, {0, 0}, wrap, text, IM_COL32_WHITE) / size + 0.5f); };
        if (lines("設定を保存", wide("設定を保存") + 1) != 1 || lines("設定を保存", wide("設定を") + 1) != 2) ++failures;
        if (lines("設定を保存。", wide("設定を保存") + 1) != 2 || lines("設定\n保存", 500) != 2) ++failures;
        ImGui::EndFrame();
    }
    ImGui::DestroyContext();
    return failures ? 1 : 0;
}
