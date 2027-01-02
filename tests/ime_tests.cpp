// Exercise the game window without showing it, focusing it or changing the user's keyboard layout.
#include "app/window.h"
#include <imm.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <cstdio>
#include <string_view>

static HIMC associated(HWND window) {
    HIMC input = ImmGetContext(window);
    if (input) ImmReleaseContext(window, input);
    return input;
}

int main() {
    int failures = 0;
    const auto check = [&](bool ok, const char* what) {
        if (ok) return;
        std::printf("FAIL: %s\n", what);
        failures++;
    };
    HWND window = createWindow(GetModuleHandleW(nullptr), false);
    if (!window) return 1;
    ImGui::CreateContext();
    ImGui_ImplWin32_Init(window);
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    RECT client{};
    GetClientRect(window, &client);
    io.DisplaySize = {float(client.right) / 2, float(client.bottom)};
    const HIMC original = associated(window);
    ui.ime.open(window);
    ui.ready = true;
    check(!associated(window), "no IME for movement");
    ui.chatTyping = true;
    SendMessageW(window, WM_IME_CHAR, L'走', 1);
    ui.mouse.pump(false);
    check(ui.chatChars.empty(), "ignore stale commits before a field has a caret");
    imeCaret(60, 40, 18);
    ui.ime.update(true);
    check(associated(window) == original, "restore input context for chat");
    if (original) {
        COMPOSITIONFORM composition{};
        CANDIDATEFORM candidates{};
        check(ImmGetCompositionWindow(original, &composition) && composition.ptCurrentPos.x == 120
            && composition.ptCurrentPos.y == 40, "scale composition to client coordinates");
        check(ImmGetCandidateWindow(original, 0, &candidates) && candidates.dwStyle == CFS_EXCLUDE
            && candidates.ptCurrentPos.x == 120 && candidates.ptCurrentPos.y == 58, "candidates below the caret");
    } else std::puts("Windows has no input context. Skipped native caret readback.");
    ui.ime.consumes(WM_IME_STARTCOMPOSITION, 0);
    for (int key : {VK_RETURN, VK_ESCAPE, VK_BACK, VK_TAB, VK_UP, VK_DOWN}) SendMessageW(window, WM_KEYDOWN, key, 0);
    check(ui.chatKeys.empty() && !ui.menuOpen, "choosing a candidate does not operate the chat");
    SendMessageW(window, WM_IME_CHAR, L'中', 1);
    SendMessageW(window, WM_IME_CHAR, L'文', 1);
    ui.ime.consumes(WM_IME_ENDCOMPOSITION, 0);
    ui.mouse.pump(false);
    check(ui.chatChars == "中文" && ui.hanInput, "commit UTF-8 exactly once");
    SendMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
    check(ui.chatKeys == std::vector{UiState::ChatKey::Enter}, "Enter sends after composition");

    ui.chatTyping = false;
    ui.menuOpen = true;
    char text[32]{};
    const auto field = [&](bool focus) {
        ImGui::NewFrame();
        ImGui::Begin("Menu");
        if (focus) ImGui::SetKeyboardFocusHere();
        ImGui::InputText("Search", text, sizeof text);
        ImGui::End();
        ImGui::Render();
        ui.ime.update(true);
    };
    field(true);
    field(false);
    check(associated(window) == original, "focused ImGui field accepts composition");
    SendMessageW(window, WM_IME_CHAR, L'枪', 1);
    ui.mouse.pump(false);
    field(false);
    check(std::string_view(text) == "枪", "menu gets one character");
    ImGui::NewFrame();
    ImGui::EndFrame();
    ui.ime.update(true);
    check(!associated(window), "no text field in the next frame");
    imeCaret(10, 30, 15);
    ui.ime.update(true);
    ui.ime.consumes(WM_IME_STARTCOMPOSITION, 0);
    SendMessageW(window, WM_KILLFOCUS, 0, 0);
    check(!associated(window) && !ui.ime.consumes(WM_KEYDOWN, VK_ESCAPE), "focus loss ends composition");
    ui.ime.update(false);
    check(!associated(window), "do not reopen while unfocused");
    ui.ready = false;
    ui.ime.close();
    check(associated(window) == original, "restore original association when changing maps");
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    DestroyWindow(window);
    return failures ? 1 : 0;
}
