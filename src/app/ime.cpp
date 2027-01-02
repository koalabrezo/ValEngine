#include "app/ime.h"
#include <imm.h>
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>

void imeCaret(float x, float y, float height) {
    auto& data = ImGui::GetCurrentContext()->PlatformImeData;
    // A type-to-search field wants an IME even before InputText takes keyboard focus.
    data.WantVisible = true;
    data.InputPos = {x, y};
    data.InputLineHeight = height;
    data.ViewportId = ImGui::GetMainViewport()->ID;
}

void WindowIme::open(HWND window) {
    // Handle placement after drawing, including frames where only the window size changed.
    ImGui::GetPlatformIO().Platform_SetImeDataFn = nullptr;
    window_ = window;
    if (window_) context_ = ImmAssociateContext(window_, nullptr);
}

void WindowIme::update(bool allow) {
    if (!window_) return;
    const auto& data = ImGui::GetCurrentContext()->PlatformImeData;
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    RECT client{};
    if (!allow || !data.WantVisible || size.x <= 0 || size.y <= 0 || !GetClientRect(window_, &client)
        || client.right <= 0 || client.bottom <= 0) {
        blur();
        return;
    }
    // Inverse of the mouse conversion for stretched resolutions.
    const float sx = float(client.right) / size.x, sy = float(client.bottom) / size.y;
    const LONG x = std::clamp(std::lround(data.InputPos.x * sx), 0L, client.right - 1);
    const LONG y = std::clamp(std::lround(data.InputPos.y * sy), 0L, client.bottom - 1);
    const RECT caret{x, y, x + 1, std::clamp(y + std::lround(data.InputLineHeight * sy), y + 1, client.bottom)};
    if (editing_ && EqualRect(&caret, &caret_)) return;
    caret_ = caret;
    if (!editing_) {
        editing_ = true;
        ImmAssociateContext(window_, context_);
    }
    place();
}

void WindowIme::place() {
    if (HIMC input = ImmGetContext(window_)) {
        COMPOSITIONFORM composition{CFS_POINT, {caret_.left, caret_.top}, {}};
        ImmSetCompositionWindow(input, &composition);
        CANDIDATEFORM candidates{0, CFS_EXCLUDE, {caret_.left, caret_.bottom}, caret_};
        ImmSetCandidateWindow(input, &candidates);
        ImmReleaseContext(window_, input);
    }
}

void WindowIme::blur() {
    if (!editing_) return;
    editing_ = false;
    if (composing_) {
        if (HIMC input = ImmGetContext(window_)) {
            ImmNotifyIME(input, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(window_, input);
        }
    }
    composing_ = false;
    context_ = ImmAssociateContext(window_, nullptr);
}

void WindowIme::close() {
    blur();
    if (window_) ImmAssociateContext(window_, context_);
    window_ = nullptr;
}

bool WindowIme::consumes(UINT message, WPARAM key) {
    if (message == WM_IME_STARTCOMPOSITION) {
        if (!editing_) return true;
        composing_ = true;
        place();
    } else if (message == WM_IME_ENDCOMPOSITION) {
        composing_ = false;
    } else if (message == WM_IME_COMPOSITION || message == WM_IME_CHAR) {
        return !editing_;
    } else if (message == WM_KEYDOWN && composing_) {
        // Enter confirms a candidate and Escape cancels it. Neither should leave the chat.
        return key == VK_RETURN || key == VK_ESCAPE || key == VK_BACK || key == VK_TAB || key == VK_SPACE
            || (key >= VK_PRIOR && key <= VK_DOWN) || key == VK_DELETE;
    }
    return false;
}
