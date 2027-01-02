// Slash commands in the in-game chat: built-in commands and commands registered by active mods,
// with parsing, /help formatting, Tab autocomplete, and input history. Only rules: no video or window.
#pragma once
#include <deque>
#include <string>
#include <vector>

struct ChatCommand {
    std::string name;       // lowercase, without leading '/'
    std::string ownerId;    // empty for built-in commands, mod folder id for mod commands
    std::string ownerName;  // display name shown in /help
    std::string about;      // short description shown in /help
};

struct ChatSuggestion {
    std::string token;      // command token without leading '/' (e.g. "hs" or "aimcoach:hs")
    std::string ownerName;  // display name of owner (empty for built-in)
    std::string about;      // short description
};

struct ParsedCommand {
    std::string modPrefix;  // optional owner id in "/mod:cmd"
    std::string name;       // normalized command name without '/'
    std::string args;       // trimmed arguments after the command name
    bool isCommand = false; // true when input begins with '/'
    bool valid = false;     // true when name is well-formed
};

class ChatCommands {
public:
    static constexpr size_t kMaxName = 32;
    static constexpr size_t kMaxAbout = 160;
    static constexpr size_t kMaxPerOwner = 32;
    static constexpr size_t kMaxHistory = 32;

    static std::string normalizeName(std::string s);
    static ParsedCommand parse(const std::string& input);
    static void popUtf8Char(std::string& s);

    bool registerCommand(const std::string& name, const std::string& ownerId, const std::string& ownerName, const std::string& about);
    bool unregisterCommand(const std::string& name, const std::string& ownerId);
    void forgetOwner(const std::string& ownerId);

    std::vector<ChatCommand> list(const std::string& filter = "") const;
    std::vector<ChatCommand> matching(const ParsedCommand& parsed) const;
    std::vector<ChatSuggestion> suggest(const std::string& draft) const;
    std::vector<std::string> candidates(const std::string& draft) const;
    std::string complete(const std::string& draft) const;

    void pushHistory(const std::string& line);
    std::string historyPrev(const std::string& current);
    std::string historyNext();
    void resetHistoryCursor();

private:
    std::vector<ChatCommand> commands_;
    std::deque<std::string> history_;
    size_t historyPos_ = 0;  // history_.size() means at the live draft
    std::string liveDraft_;
};
