#include "game/ui/chat_commands.h"
#include <cstdio>
#include <string>

namespace {
    int failures = 0;

    void check(bool ok, const std::string& label) {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", label.c_str());
        if (!ok) failures++;
    }
}

int main() {
    check(ChatCommands::normalizeName("/Help") == "help", "normalizeName strips slash and lowercases");
    check(ChatCommands::normalizeName("  my_cmd-2  ") == "my_cmd-2", "normalizeName allows digits, _ and -");
    check(ChatCommands::normalizeName("/bad name").empty(), "normalizeName rejects spaces");
    check(ChatCommands::normalizeName("").empty(), "normalizeName rejects empty");

    {
        const ParsedCommand p = ChatCommands::parse("  /timer   60  ");
        check(p.isCommand && p.valid && p.modPrefix.empty() && p.name == "timer" && p.args == "60", "parse simple command with args");
        const ParsedCommand scoped = ChatCommands::parse("/AimCoach:HS on");
        check(scoped.isCommand && scoped.valid && scoped.modPrefix == "aimcoach" && scoped.name == "hs" && scoped.args == "on", "parse mod-scoped command");
        const ParsedCommand plain = ChatCommands::parse("hello team");
        check(!plain.isCommand && !plain.valid, "plain text is not a command");
        const ParsedCommand broken = ChatCommands::parse("/!@#");
        check(broken.isCommand && !broken.valid, "invalid command name flagged");
    }

    {
        std::string utf8 = "hola\xC3\xB1";  // "holañ"
        ChatCommands::popUtf8Char(utf8);
        check(utf8 == "hola", "popUtf8Char removes whole multibyte codepoint");
        ChatCommands::popUtf8Char(utf8);
        check(utf8 == "hol", "popUtf8Char removes ASCII char");
    }

    ChatCommands cmds;
    check(cmds.registerCommand("help", "", "ValEngine", "List commands"), "register built-in /help");
    check(cmds.registerCommand("mods", "", "ValEngine", "List mods"), "register built-in /mods");
    check(cmds.registerCommand("hs", "aimcoach", "AimCoach", "Headshot only"), "register mod /hs");
    check(cmds.registerCommand("hs", "other", "OtherMod", "Also headshot"), "two mods can share command name");
    check(cmds.registerCommand("hud", "aimcoach", "AimCoach", "Toggle HUD"), "register mod /hud");
    check(!cmds.registerCommand("bad cmd", "aimcoach", "AimCoach", "Invalid"), "reject invalid command name");

    {
        const auto all = cmds.list();
        check(all.size() == 5 && all[0].ownerId.empty() && all[1].ownerId.empty(), "built-in commands listed first");
        const auto byMod = cmds.list("aimcoach");
        check(byMod.size() == 2, "list filters by mod id");
    }

    {
        const auto both = cmds.matching(ChatCommands::parse("/hs on"));
        check(both.size() == 2, "unscoped match returns all handlers");
        const auto one = cmds.matching(ChatCommands::parse("/aimcoach:hs on"));
        check(one.size() == 1 && one[0].ownerId == "aimcoach", "mod:cmd disambiguates matching handler");
    }

    {
        check(cmds.complete("/mo") == "/mods ", "unique prefix completes with trailing space");
        check(cmds.complete("/h") == "/h", "ambiguous prefix keeps common prefix");
        check(cmds.candidates("/h").size() == 3, "candidates lists /help, /hs, /hud");
        check(cmds.complete("/aimcoach:hu") == "/aimcoach:hud ", "mod-scoped Tab completion works");
    }

    {
        const auto all = cmds.suggest("/");
        check(all.size() == 5 && all[0].token == "help" && all[0].ownerName.empty(), "suggest('/') lists all commands with built-ins first");
        const auto byPrefix = cmds.suggest("/h");
        check(byPrefix.size() == 4 && byPrefix[0].token == "help", "suggest('/h') prioritizes prefix matches");
        const auto byDesc = cmds.suggest("/head");
        check(byDesc.size() == 2 && byDesc[0].token.find("hs") != std::string::npos, "suggest matches descriptions too");
        const auto scoped = cmds.suggest("/aimcoach:");
        check(scoped.size() == 2 && scoped[0].token == "aimcoach:hs", "suggest supports mod:cmd prefix");
        check(cmds.suggest("/hs on").empty(), "suggest hides once arguments begin");
        check(cmds.suggest("hello").empty(), "suggest hides for normal chat text");
    }

    {
        cmds.forgetOwner("other");
        check(cmds.matching(ChatCommands::parse("/hs")).size() == 1, "forgetOwner removes only that mod's commands");
        check(cmds.unregisterCommand("hud", "aimcoach"), "unregisterCommand removes single command");
        check(cmds.matching(ChatCommands::parse("/hud")).empty(), "unregistered command no longer matches");
    }

    {
        cmds.pushHistory("/help");
        cmds.pushHistory("/hs on");
        check(cmds.historyPrev("/t") == "/hs on", "historyPrev recalls latest entry");
        check(cmds.historyPrev("") == "/help", "historyPrev steps backward");
        check(cmds.historyNext() == "/hs on", "historyNext steps forward");
        check(cmds.historyNext() == "/t", "historyNext restores live draft");
    }

    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
