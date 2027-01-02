#include "game/ui/language.h"
#include "game/weapons/skins.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// Synthetic labels only. No game installation, network or specific IME is needed.
int main() {
    const auto folder = fs::temp_directory_path() / ("ValEngine-skin-text-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder / "zh-CN");
    const auto base = folder / "sample.skins", text = folder / "zh-CN" / base.filename();
    std::ofstream(base) << "Moon Light\tplain\tone\nMoon Light (Variant 1 Blue)\tblue\ttwo\nAnother\tother\tthree\n";
    int errors = 0;
    const auto check = [&](bool ok, const char* name) {
        if (!ok) {
            std::printf("FAIL %s\n", name);
            ++errors;
        }
    };
    setLanguage(Language::Chinese);
    const auto original = loadSkins(base);
    check(needsSkinText(base) && original.size() == 3 && original[1].title() == "Moon Light", "missing translations");
    // IDs, rather than the order or the title, determine which colour a label belongs to.
    std::ofstream(text) << "blue\t月光\t炫彩1 蓝色\tyueguang yg\txuancai1lanse xcls\t\n"
                        << "unused\t忽略\t\thulue hl\t\t\n"
                        << "plain\t月光\t\tyueguang yg\t\t\n"
                        << "other\tincomplete\n";
    fs::last_write_time(text, fs::last_write_time(base));
    const auto skins = loadSkins(base);
    check(!needsSkinText(base) && skins.size() == original.size(), "matching optional labels");
    if (skins.size() == 3 && original.size() == 3) {
        const auto& blue = skins[1];
        check(blue.title() == "月光" && blue.variantName() == "炫彩1 蓝色", "Chinese display");
        check(blue.color == original[1].color && blue.level == original[1].level && blue.family() == skins[0].family(), "stable paths and family");
        check(skins[2].displayName() == "Another" && SkinQuery("another").matches(&skins[2]), "partial translation fallback");
        for (auto language : {Language::Chinese, Language::English}) {
            setLanguage(language);
            for (const char* query : {"月光", "月 光", "Moon Light", "MOONLIGHT", "YueGuang", "yg", "月光 BLUE", "light 蓝色", "YG lanse", "other, 月光"})
                check(SkinQuery(query).matches(&blue), query);
            check(!SkinQuery("月光 蓝色").matches(&skins[0]), "specific variant");
            check(!SkinQuery("月光 -blue").matches(&blue), "exclude colour");
            check(!SkinQuery("unknown").matches(&blue), "no match");
        }
        check(blue.title() == "Moon Light" && blue.variantName() == "Variant 1 Blue", "English display after switching");
    }
    const auto traditionalFolder = folder / "zh-TW", traditionalText = traditionalFolder / base.filename();
    fs::create_directories(traditionalFolder);
    setLanguage(languageFor("zh-TW"));
    check(screenLogLine("[12:34] Skin list ready: Vandal") == "[12:34] 造型清單已就緒", "收藏讀取狀態也必須翻譯");
    check(screenLogLine("[12:34] Weapon ready: /Game/Test_Weapon") == "[12:34] 武器已就緒: /Game/Test_Weapon", "翻譯狀態時保留資源識別碼");
    check(needsSkinText(base), "其他語系的快取不能代替繁體中文");
    check(loadSkins(base)[1].title() == "Moon Light", "繁中名稱缺漏時回退英文");
    std::ofstream(traditionalText) << "blue\t測試月光\t樣式1 藍色\tceshiyueguang csyg\tyangshi1lanse\t\n"
                                 << "plain\t測試月光\t\tceshiyueguang csyg\t\t\n";
    fs::last_write_time(traditionalText, fs::last_write_time(base));
    const auto traditional = loadSkins(base);
    check(!needsSkinText(base) && traditional.size() == 3, "依繁中目錄判斷快取有效性");
    check(traditional[1].title() == "測試月光" && traditional[1].variantName() == "樣式1 藍色", "繁中造型名稱與樣式");
    check(traditional[1].displayName() == "測試月光（樣式1 藍色）", "繁中完整顯示名稱");
    check(SkinQuery("測試月光 BLUE").matches(&traditional[1]) && SkinQuery("csyg").matches(&traditional[1]), "繁中與英文混合搜尋");
    check(traditional[1].color == skins[1].color && traditional[1].level == skins[1].level, "語系不改變資源識別碼");
    check(SkinQuery("標準").matches(nullptr) && SkinQuery("預設").matches(nullptr), "繁中預設造型搜尋");
    setLanguage(Language::Chinese);
    check(traditional[1].title() == "Moon Light", "切換語言後不顯示上一語系名稱");
    setLanguage(Language::English);
    check(traditional[1].displayName() == traditional[1].name, "英文仍顯示原始名稱");
    check(screenLogLine("[12:34] Skin list ready: Vandal") == "[12:34] Skin list ready", "英文讀取狀態保持原樣");
    check(screenLogLine("[12:34] Unknown internal message").empty(), "不顯示未知的原始內部訊息");
    setLanguage(languageFor("zh-TW"));
    fs::last_write_time(base, fs::last_write_time(traditionalText) + std::chrono::seconds(5));
    check(needsSkinText(base) && loadSkins(base)[1].title() == "Moon Light", "忽略過期的繁中名稱");
    fs::remove(traditionalText);
    fs::remove(traditionalFolder);
    setLanguage(Language::Chinese);
    fs::last_write_time(base, fs::last_write_time(text) + std::chrono::seconds(5));
    const auto stale = loadSkins(base);
    check(needsSkinText(base) && stale.size() == 3 && !SkinQuery("月光").matches(&stale.front()), "ignore outdated translations");
    fs::remove(text);
    fs::remove(base);
    fs::remove(folder / "zh-CN");
    fs::remove(folder);
    return errors ? 1 : 0;
}
