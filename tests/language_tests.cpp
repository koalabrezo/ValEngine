#include "game/settings/settings.h"
#include "game/ui/language.h"
#include "game/weapons/weapon_stats.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <string_view>

namespace {
    int failures = 0;
    void check(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }

    // All printf conversions used in the catalog, including escaped percent signs.
    std::string conversions(std::string_view text) {
        std::string result;
        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] != '%') continue;
            const size_t end = text.find_first_not_of(".0123456789", i + 1);
            if (end == text.npos || text[end] == ' ') continue;  // literal percent in a label
            result += text.substr(i, end - i + 1);
            i = end;
        }
        return result;
    }
}

int main() {
    using namespace std::string_view_literals;
    check(int(Language::Count) == 2, "only English and Simplified Chinese are offered");
    check(inEnglish() && Settings{}.language == Language::English, "English is the default");
    check(tr("PLAY") == "PLAY"sv, "start in English regardless of the system language");
    check(doorPrompt(0) == "TOGGLE DOOR", "available door");
    check(doorPrompt(1) == "Available in 1 Second", "original singular door prompt");
    check(doorPrompt(3) == "Available in 3 Seconds", "original plural door prompt");
    for (const char* tag : {"", "en-GB", "zh-TW", "pt-BR", "unknown"})
        check(languageFor(tag) == Language::English, tag);
    check(languageFor("zh-CN") == Language::Chinese && languageFor("ZH_cn") == Language::Chinese, "opt in to Chinese");
    check(trWith("%s of %s", {"%s", "9"}) == "%s of 9", "a value is never taken for a place of another");
    setLanguage(Language::Chinese);
    check(tr("GENERAL") == "常规"sv, "Chinese override");
    check(tr("Warden") == "悍狼"sv && tr("Bandit") == "追猎"sv, "Simplified Chinese weapon names");
    check(tr("Classic") == "标配"sv && tr("Jett") == "捷风"sv, "Simplified Chinese shop labels");
    check(doorPrompt(1) == "1 秒后可用" && doorPrompt(3) == "3 秒后可用", "localized door countdown");
    check(trCount("%d left", 12) == "剩余 12 项", "localized refresh count");
    for (const ActionInfo& action : kActionInfos) check(tr(action.name) != std::string_view(action.name), action.name);

    std::set<std::string_view> keys, codes;
    for (auto entry : localeInfo(Language::Chinese).labels) keys.insert(entry.key);
    for (int i = 0; i < int(Language::Count); ++i) {
        const Language language = Language(i);
        const auto& locale = localeInfo(language);
        check(codes.insert(locale.code).second && languageFor(locale.code) == language, locale.code);
        setLanguage(language);
        check(tr("Unknown label") == "Unknown label"sv, "missing translations fall back to English");
        check(inEnglish() == (language == Language::English), locale.code);
        if (inEnglish()) continue;
        std::set<std::string_view> seen;
        const auto suffix = [](std::string_view s) { return s.substr(std::min(s.size(), s.find("##"))); };
        for (const auto& [key, label] : locale.labels) {
            check(seen.insert(key).second && *label && tr(key) == std::string_view(label), key);
            const auto format = conversions(key);
            if (!format.empty()) check(format == conversions(label), key);
            for (const char* token : {"README.md", "extraction.log", "hands.log", "stats.log", "ValEngine.exe",
                                      ".env.example", "VAL_AES_KEY=", "valorant.usmap", ".beatmap"})
                if (std::strstr(key, token)) check(std::strstr(label, token) != nullptr, key);
            check(suffix(key) == suffix(label), key);
        }
        check(!keys.empty() && seen == keys, locale.code);
        const auto distinct = [&](std::initializer_list<const char*> labels) {
            std::set<std::string_view> values;
            for (const char* key : labels) check(seen.contains(key) && values.insert(tr(key)).second, key);
        };
        distinct({" Line Opacity", " Line Length", " Line Length (Vertical)", " Line Thickness", " Line Offset"});
        distinct({"Crosshair Color", "Center Dot Color"});
        distinct({"Outline Opacity", "Outline Thickness", "Center Dot", "Center Dot Opacity", "Center Dot Thickness"});
        distinct({"Disable Crosshair", "Use Advanced Options"});
        distinct({"Endless magazine", "Endless, with reloading", "As in a match"});
        for (const char* label : {"TOGGLE DOOR", "Available in %d Second", "Available in %d Seconds",
                                  "%d left", "pictures of the skins", "could not be read from the game"})
            check(seen.contains(label) && tr(label) != std::string_view(label), label);
        check(doorPrompt(17).find("17") != std::string::npos, locale.code);
        // Comparing catalogs alone cannot catch a weapon missing from every translation.
        for (const auto& weapon : catalog()) {
            check(seen.contains(weapon.name) && seen.contains(weapon.category), weapon.name);
            if (inChinese()) check(tr(weapon.name) != std::string_view(weapon.name), weapon.name);
        }
        setLanguage(Language::English);
        check(tr("PLAY") == "PLAY"sv, "switch back to English");
    }

    char buffer[6];
    copyLabel(buffer, "A中文");
    check(buffer == "A中"sv, "truncate imported names at a UTF-8 boundary");
    copyLabel(buffer, "AB中");
    check(buffer == "AB中"sv, "keep a last character that fits exactly");

    const std::filesystem::path file = L"language_tests_中文.ini";
    std::ofstream(file) << "sens=0.75\nkey.jump=74 0\n";
    Settings old;
    check(loadSettings(old, file) && old.language == Language::English && old.sens == .75f, "settings from before the language option");
    for (const char* value : {"0", "1", "3", "15", "pt-BR", "invalid"}) {
        std::ofstream(file) << "language=" << value << '\n';
        Settings settings;
        check(loadSettings(settings, file) && settings.language == Language::English, "no system or unsupported language override");
    }
    std::ofstream(file) << "language=2\n";
    Settings preview;
    check(loadSettings(preview, file) && preview.language == Language::Chinese, "keep an explicit Chinese selection");
    old.crosshairs[0].name = "我的准星 PLAY";
    for (int i = 0; i < int(Language::Count); ++i) {
        old.language = Language(i);
        check(saveSettings(old, file), "write settings");
        Settings loaded;
        check(loadSettings(loaded, file) && loaded.language == old.language, "remember the selected language");
        check(loaded.keys.t[ActJump][0] == 74 && loaded.crosshairs[0].name == old.crosshairs[0].name, "keep bindings and UTF-8 user text");
    }
    std::filesystem::remove(file);
    std::printf("%zu locales, %zu labels, %d failures\n", codes.size(), keys.size(), failures);
    return failures ? 1 : 0;
}
