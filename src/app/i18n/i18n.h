// ValEngine UI text localization. Catalogs are UTF-8 JSON files under resources/lang; English is the fallback for every key.
// Static labels use their English source text as the stable key, while sentences with values use semantic keys and format().
#pragma once
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace i18n {
    struct Arg {
        std::string_view name;
        std::string_view value;
    };

    // langDir contains en-US.json and zh-CN.json. requested: "auto", "zh-CN" or "en-US" (short forms are accepted).
    // A broken Chinese catalog keeps the English one usable. Returns the language actually selected.
    std::string load(const std::filesystem::path& langDir, std::string_view requested);
    // Switch between the already loaded catalogs, used by the Language setting.
    std::string select(std::string_view requested);

    // Explicit lookup with English -> key fallback. Missing keys are reported once to data/i18n-missing.log when configured.
    const std::string& tr(std::string_view key);
    // Safe lookup for text already written in English in the UI: unknown strings (names, chat, file paths) stay unchanged.
    std::string text(std::string_view source);
    // Named placeholders written as {name}; doubled braces are literal. Unknown placeholders stay visible rather than blanking a button.
    std::string format(std::string_view key, std::initializer_list<Arg> args = {});
    std::string format(std::string_view key, const std::vector<Arg>& args);

    bool ready();
    bool isChinese();
    const std::string& language();
    std::filesystem::path resourcePath(std::string_view relative);
    void setMissingLog(const std::filesystem::path& file);

    // Diagnostics from the last load, one issue per line. Empty when both catalogs were accepted cleanly.
    const std::vector<std::string>& diagnostics();
    size_t entryCount(bool chinese);
}
