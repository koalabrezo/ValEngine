// The chat of the game: InGameChatScreen, SharedThreadedChatWidgetV3 and ChatMessageV2, with the colors of ChatMessageStyles. Closed, it
// shows what just came, which fades; open, everything there is and, below, the bar where one types in the game.
#include "app/game_hud/game_hud.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
    // From the files, plus the 2 units that a button of the game keeps around what it has inside when they say nothing: the whole chat
    // is inside one, and so is each message. An image of the game has the same places.
    constexpr float kLeft = 26.02f, kWidth = 444, kTop = 787, kBottom = 1061, kBar = 32, kFooter = 10, kPoints = 11, kWrap = 395;
    constexpr float kBefore = 12, kAbove = 5, kUnder = 6;  // around the words of a message
    constexpr float kRow = 1.2f, kLift = 2;  // a row of words for each unit of the letters, and what it has above them
    constexpr float kLifeLeft = 430, kLifeTall = 84;  // where the life starts, from the middle of the screen, and what it takes from the bottom
    constexpr size_t kPopups = 11;
    constexpr HudColor kBack{0, 0, 0, .35f}, kBarBack{0, 0, 0, .5f}, kWords{1, 1, 1, 1}, kHint{.2865f, .2865f, .2865f, 1};

    HudColor colorOf(ChatLog::Channel c) {
        switch (c) {
            case ChatLog::Channel::Match: return {.3255f, .5647f, .702f};
            case ChatLog::Channel::Warning: return {1, .3438f, .9331f};
            case ChatLog::Channel::Error: return {.8714f, .107f, .0953f};
            default: return {1, .7529f, .2353f};
        }
    }

    // Words as the game writes them: letters of a whole number of pixels, each a whole number of them after the one before. At this
    // size the difference shows.
    struct Pen {
        const HudArt& art;
        HudArt::Face face;
        float unit;  // pixels
        float points = letters() / unit * 72 / 96;

        float letters() const { return std::round(kPoints * 96 / 72 * unit); }  // in pixels
        float row() const { return std::round(letters() * kRow) / unit; }

        // The end of the letter that starts there, which may have several bytes.
        static size_t after(const std::string& s, size_t k) {
            for (k++; k < s.size() && (s[k] & 0xC0) == 0x80;) k++;
            return k;
        }
        float wide(const std::string& s) const {
            float x = 0;
            for (size_t k = 0, next; k < s.size(); k = next) {
                next = after(s, k);
                x += std::round(art.measure(face, points, s.substr(k, next - k)).x * unit) / unit;
            }
            return x;
        }
    };

    void write(HudArt& art, const Pen& pen, ImVec2 at, const std::string& s, const HudColor& color) {
        for (size_t k = 0, next; k < s.size(); k = next) {
            next = Pen::after(s, k);
            const std::string letter = s.substr(k, next - k);
            art.text(pen.face, pen.points, at, letter, color);
            at.x += pen.wide(letter);
        }
    }

    // The words in rows no wider than kWrap; the first row starts after the name of the channel. A word that is too long is cut.
    std::vector<std::string> rowsOf(const Pen& pen, const std::string& text, float taken) {
        std::vector<std::string> rows{""};
        const float space = pen.wide(" ");
        for (size_t from = 0; from < text.size();) {
            const size_t to = std::min(text.find(' ', from), text.size());
            const std::string word = text.substr(from, to - from);
            from = to + 1;
            const float width = pen.wide(word), gap = rows.back().empty() ? 0 : space;
            if (taken + gap + width <= kWrap) {
                rows.back() += (gap > 0 ? " " : "") + word;
                taken += gap + width;
                continue;
            }
            taken = 0;
            rows.push_back("");
            for (size_t k = 0, next; k < word.size(); k = next) {
                next = Pen::after(word, k);
                const std::string letter = word.substr(k, next - k);
                const float w = pen.wide(letter);
                if (taken + w > kWrap) {
                    rows.push_back("");
                    taken = 0;
                }
                rows.back() += letter;
                taken += w;
            }
        }
        return rows;
    }
    std::string fitText(const HudArt& art, HudArt::Face face, float points, const std::string& s, float maxW) {
        if (maxW <= 8 || s.empty()) return "";
        if (art.measure(face, points, s).x <= maxW) return s;
        const float dots = art.measure(face, points, "..").x;
        std::string out;
        for (size_t k = 0, next; k < s.size(); k = next) {
            next = Pen::after(s, k);
            const std::string tryOut = out + s.substr(k, next - k);
            if (art.measure(face, points, tryOut).x + dots > maxW) break;
            out = tryOut;
        }
        return out.empty() ? "" : out + "..";
    }
}

void GameHud::scrollChat(float notches) { chatScroll_ = std::max(0.f, chatScroll_ + notches * 40); }

void GameHud::drawChat(const ChatLog& chat, bool open, bool popups, const std::string& hint, const std::string& draft,
    const std::vector<ChatSuggestion>& suggestions, int selectedSuggestion) {
    // on a screen that is not 16:9 the life comes closer to the corner: the chat goes over it
    const float up = kLeft + kWidth > art.width() / 2 - kLifeLeft ? kLifeTall : 0, top = kTop - up, bottom = kBottom - up;
    const float end = bottom - kBar - (open ? kFooter : 0);  // the place of the bar stays empty while closed: the messages never jump
    if (!open) chatScroll_ = 0;
    if (!open && !popups) return;
    const float unit = ImGui::GetIO().DisplaySize.y / 1080;
    const Pen bold{art, HudArt::Medium, unit}, plain{art, HudArt::Regular, unit};
    const float row = plain.row();
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    list->PushClipRect({kLeft * unit, top * unit}, {(kLeft + kWidth) * unit, end * unit}, true);
    float y = end + chatScroll_;
    size_t count = 0;
    bool whole = true;  // down to the oldest one
    for (auto l = chat.lines().rbegin(); l != chat.lines().rend(); ++l) {
        const float alpha = open ? 1 : l->shown(now_);
        if (alpha <= 0) continue;
        if (y <= top || (!open && count == kPopups)) {
            whole = false;
            break;
        }
        count++;
        const std::string channel = std::string("(") + tr(ChatLog::name(l->channel)) + ") ";
        const float taken = bold.wide(channel);
        const auto rows = rowsOf(plain, l->text, taken);
        const float height = kAbove + row * float(rows.size()) + kUnder;
        y -= height;
        if (y >= end) continue;
        art.rect({kLeft, y}, {kWidth, height}, kBack.faded(alpha));
        write(art, bold, {kLeft + kBefore, y + kAbove + kLift}, channel, colorOf(l->channel).faded(alpha));
        for (size_t k = 0; k < rows.size(); k++)
            write(art, plain, {kLeft + kBefore + (k ? 0 : taken), y + kAbove + kLift + row * float(k)}, rows[k], kWords.faded(alpha));
    }
    list->PopClipRect();
    if (!open) return;
    if (whole && chatScroll_ > 0) chatScroll_ = std::max(0.f, chatScroll_ - std::max(0.f, y - top));
    const float bar = bottom - kBar;
    art.rect({kLeft, bar}, {kWidth, kBar}, kBarBack);
    const std::string name = tr(ChatLog::name(ChatLog::Channel::System));
    const ImVec2 size = art.measure(HudArt::Regular, 12, name);
    art.text(HudArt::Regular, 12, {kLeft + kBefore, bar + (kBar - size.y) / 2}, name, colorOf(ChatLog::Channel::System));
    const float fieldLeft = kLeft + kBefore + 10 + size.x, fieldRight = kLeft + kWidth - 32;
    const float textY = bar + (kBar - size.y) / 2;
    const bool blink = std::fmod(now_, 1.0) < 0.55;
    list->PushClipRect({fieldLeft * unit, bar * unit}, {fieldRight * unit, (bar + kBar) * unit}, true);
    if (draft.empty()) {
        art.text(HudArt::Regular, 12, {fieldLeft, textY}, hint, kHint);
        if (blink) art.rect({fieldLeft, bar + 7}, {1.5f, kBar - 14}, kWords);
    } else {
        const float w = art.measure(HudArt::Regular, 12, draft).x;
        const float avail = std::max(10.f, fieldRight - fieldLeft - 4);
        const float shift = std::max(0.f, w - avail);
        art.text(HudArt::Regular, 12, {fieldLeft - shift, textY}, draft, kWords);
        if (blink) art.rect({fieldLeft - shift + w + 1, bar + 7}, {1.5f, kBar - 14}, kWords);
    }
    list->PopClipRect();
    art.image(art.find("chat_arrow"), {kLeft + kWidth - 27, bar + 4}, {24, 24}, {}, true, true);  // upside down while open

    // Code-editor style command autocomplete popup right above the input bar.
    if (suggestions.empty()) return;
    constexpr int kMaxVisible = 7;
    constexpr float kItemH = 24, kFootH = 18, kPadY = 4;
    const int total = int(suggestions.size());
    const int sel = std::clamp(selectedSuggestion, 0, total - 1);
    const int shown = std::min(total, kMaxVisible);
    int first = 0;
    if (total > kMaxVisible) first = std::clamp(sel - kMaxVisible / 2, 0, total - kMaxVisible);

    const float panelH = kPadY + float(shown) * kItemH + kFootH + 2;
    const float panelY = bar - panelH - 4;
    constexpr HudColor kPopBg{0.03f, 0.05f, 0.08f, 0.94f};
    constexpr HudColor kPopAccent{0.18f, 0.84f, 0.78f, 0.95f};
    constexpr HudColor kPopSelBg{0.18f, 0.84f, 0.78f, 0.20f};
    constexpr HudColor kPopBorder{1, 1, 1, 0.12f};
    constexpr HudColor kPopDesc{0.70f, 0.76f, 0.82f, 0.95f};
    constexpr HudColor kPopOwner{0.42f, 0.78f, 0.76f, 0.85f};
    constexpr HudColor kPopFoot{0.52f, 0.58f, 0.65f, 0.90f};

    art.rect({kLeft, panelY}, {kWidth, panelH}, kPopBg);
    art.rect({kLeft, panelY}, {kWidth, 2}, kPopAccent);
    art.rect({kLeft, panelY + panelH - 1}, {kWidth, 1}, kPopBorder);

    for (int i = 0; i < shown; i++) {
        const int idx = first + i;
        const ChatSuggestion& s = suggestions[size_t(idx)];
        const bool isSel = idx == sel;
        const float ry = panelY + kPadY + float(i) * kItemH;
        if (isSel) {
            art.rect({kLeft, ry}, {kWidth, kItemH}, kPopSelBg);
            art.rect({kLeft, ry}, {3, kItemH}, kPopAccent);
        }
        const std::string cmdText = "/" + s.token;
        const ImVec2 cmdSize = art.measure(HudArt::Medium, 11, cmdText);
        const float textY = ry + (kItemH - cmdSize.y) / 2;
        art.text(HudArt::Medium, 11, {kLeft + 10, textY}, cmdText, isSel ? kPopAccent : kWords);

        float rightEdge = kLeft + kWidth - 10;
        if (!s.ownerName.empty()) {
            const std::string tag = "[" + s.ownerName + "]";
            const ImVec2 tagSize = art.measure(HudArt::Regular, 9.5f, tag);
            rightEdge -= tagSize.x;
            art.text(HudArt::Regular, 9.5f, {rightEdge, ry + (kItemH - tagSize.y) / 2}, tag, kPopOwner);
            rightEdge -= 8;
        }
        const float descX = kLeft + 10 + std::max(cmdSize.x + 10, 92.f);
        if (!s.about.empty() && rightEdge > descX + 20) {
            const std::string desc = fitText(art, HudArt::Regular, 10, s.about, rightEdge - descX);
            if (!desc.empty()) {
                const ImVec2 dSize = art.measure(HudArt::Regular, 10, desc);
                art.text(HudArt::Regular, 10, {descX, ry + (kItemH - dSize.y) / 2}, desc, isSel ? kWords : kPopDesc);
            }
        }
    }

    const float footY = panelY + kPadY + float(shown) * kItemH + 1;
    art.rect({kLeft + 8, footY}, {kWidth - 16, 1}, kPopBorder);
    const std::string navHint = tr("Up/Down: select  |  Tab: complete  |  Enter: run");
    const ImVec2 navSize = art.measure(HudArt::Regular, 9, navHint);
    art.text(HudArt::Regular, 9, {kLeft + 10, footY + (kFootH - navSize.y) / 2}, navHint, kPopFoot);
    const std::string counter = std::to_string(sel + 1) + "/" + std::to_string(total);
    const ImVec2 cntSize = art.measure(HudArt::Medium, 9, counter);
    art.text(HudArt::Medium, 9, {kLeft + kWidth - 10 - cntSize.x, footY + (kFootH - cntSize.y) / 2}, counter, kPopAccent);
}
