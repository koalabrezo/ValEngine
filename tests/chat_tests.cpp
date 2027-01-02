// The log behind the chat: what stays on the screen, what changes in place and what goes to the file.
#include "game/ui/chat_log.h"
#include "own_temp.h"
#include <cstdio>
#include <fstream>
#include <sstream>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) failures++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

int main() {
    using Channel = ChatLog::Channel;
    const auto file = ownTemp("val_chat_tests.log");
    std::error_code e;
    std::filesystem::remove(file, e);
    ChatLog chat;
    check(chat.last() == 0, "empty at first");
    chat.keepIn(file);
    chat.say(Channel::System, "hello", 10);
    const auto& first = chat.lines().front();
    check(first.shown(13.9) == 1 && first.shown(14.25) > 0 && first.shown(14.25) < 1 && first.shown(14.6) == 0, "a line stays four seconds and fades");

    const int job = chat.say(Channel::System, "reading", 20, true);
    chat.say(Channel::Match, "round", 25);
    chat.change(job, Channel::System, "reading 5 of 9", 30, true);
    check(chat.lines().size() == 3 && chat.lines()[1].text == "reading 5 of 9" && chat.lines()[1].shown(30) == 0, "it changes in place, without coming back");
    chat.change(job, Channel::Error, "no key", 40, false);
    check(chat.lines().size() == 3 && chat.lines().back().text == "no key" && chat.lines().back().shown(41) == 1 && chat.lines().back().shown(46) == 0, "and its end is a new message");

    for (int k = 0; k < 400; k++) chat.say(Channel::Match, "round", 50);
    check(chat.lines().size() == ChatLog::kMost, "never more than the game keeps");
    chat.change(job, Channel::System, "late", 60, false);
    check(chat.lines().back().text == "late", "the end of a line that left comes as a new one");

    std::ifstream in(file);
    std::stringstream all;
    all << in.rdbuf();
    in.close();
    const std::string text = all.str();
    check(text.find("(System) hello") != text.npos && text.find("(Error) no key") != text.npos, "the file has what was said");
    check(text.find("5 of 9") == text.npos, "but not every step");
    std::filesystem::remove(file, e);
    std::printf(failures ? "%d failures\n" : "all good\n", failures);
    return failures != 0;
}
