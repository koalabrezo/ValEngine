#include "game/ui/language.h"
#include <unordered_map>

namespace {
    constexpr Translation kChinese[]{
#include "game/ui/locales/zh-CN.inc"
    };

    constexpr Locale locales[]{
        {"en-US", "English", {}},
        {"zh-CN", "简体中文", kChinese},
    };
    static_assert(std::size(locales) == size_t(Language::Count));

    // Background readers keep their original messages.
    thread_local Language active = Language::English;
    thread_local std::unordered_map<std::string_view, const char*> labels;
}

const Locale& localeInfo(Language choice) {
    if (choice < Language::English || choice >= Language::Count) choice = Language::English;
    return locales[int(choice)];
}

Language languageFor(std::string_view tag) {
    std::string code(tag);
    for (char& c : code) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c == '_') c = '-';
    }
    if (code == "zh-cn" || code == "zh-hans" || code == "zh-sg") return Language::Chinese;
    return Language::English;
}

void setLanguage(Language choice) {
    if (choice < Language::English || choice >= Language::Count) choice = Language::English;
    if (choice == active) return;
    active = choice;
    labels.clear();
    const auto entries = localeInfo(choice).labels;
    labels.reserve(entries.size());
    for (const auto& [key, text] : entries) labels.emplace(key, text);
}

bool inEnglish() { return active == Language::English; }
bool inChinese() { return active == Language::Chinese; }

std::string trCount(const char* english, int count) {
    std::string text = tr(english);
    const auto pos = text.find("%d");
    if (pos != text.npos) text.replace(pos, 2, std::to_string(count));
    return text;
}

std::string trWith(const char* english, std::initializer_list<std::string> values) {
    std::string text = tr(english);
    size_t from = 0;
    for (const std::string& value : values) {
        const auto pos = text.find("%s", from);
        if (pos == text.npos) break;
        text.replace(pos, 2, value);
        from = pos + value.size();
    }
    return text;
}

std::string doorPrompt(int seconds) {
    if (!seconds) return tr("TOGGLE DOOR");
    return trCount(seconds == 1 ? "Available in %d Second" : "Available in %d Seconds", seconds);
}

const char* tr(const char* english) {
    if (inEnglish() || !english) return english;
    const auto found = labels.find(english);
    return found == labels.end() ? english : found->second;
}
