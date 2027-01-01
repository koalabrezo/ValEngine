#include "app/i18n/i18n.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace i18n {
namespace {
    struct Catalog {
        std::unordered_map<std::string, std::string> values;
    };

    std::filesystem::path langDir_, resourceDir_, missingFile_;
    Catalog english_, chinese_;
    bool loaded_ = false, chineseActive_ = false, diagnosticsDirty_ = false;
    std::string requested_ = "en-US", selected_ = "en-US";
    std::vector<std::string> diagnostics_;
    std::unordered_set<std::string> reported_;
    std::unordered_map<std::string, std::string> missingFallback_;
    std::mutex logLock_;

    bool validUtf8(std::string_view s, size_t* bad = nullptr) {
        size_t i = 0;
        while (i < s.size()) {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            size_t n, lo = 0x80, hi = 0xBF;
            if (c < 0x80) { i++; continue; }
            if (c >= 0xC2 && c <= 0xDF) n = 2;
            else if (c == 0xE0) n = 3, lo = 0xA0;
            else if (c >= 0xE1 && c <= 0xEC) n = 3;
            else if (c == 0xED) n = 3, hi = 0x9F;
            else if (c >= 0xEE && c <= 0xEF) n = 3;
            else if (c == 0xF0) n = 4, lo = 0x90;
            else if (c >= 0xF1 && c <= 0xF3) n = 4;
            else if (c == 0xF4) n = 4, hi = 0x8F;
            else { if (bad) *bad = i; return false; }
            if (i + n > s.size()) { if (bad) *bad = i; return false; }
            if (static_cast<unsigned char>(s[i + 1]) < lo || static_cast<unsigned char>(s[i + 1]) > hi) { if (bad) *bad = i; return false; }
            for (size_t k = 2; k < n; k++) {
                const unsigned char d = static_cast<unsigned char>(s[i + k]);
                if (d < 0x80 || d > 0xBF) { if (bad) *bad = i; return false; }
            }
            i += n;
        }
        return true;
    }

    void putUtf8(std::string& out, uint32_t c) {
        if (c <= 0x7F) out += char(c);
        else if (c <= 0x7FF) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
        else if (c <= 0xFFFF) { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
        else { out += char(0xF0 | c >> 18); out += char(0x80 | (c >> 12 & 63)); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
    }

    // A small strict JSON reader for a flat object of strings. It rejects duplicate keys, bad escapes and trailing data.
    class FlatJson {
    public:
        FlatJson(std::string_view text, std::string& error) : s_(text), error_(error) {}
        bool read(Catalog& into) {
            if (!validUtf8(s_)) return fail("the file is not valid UTF-8");
            if (s_.size() >= 3 && static_cast<unsigned char>(s_[0]) == 0xEF && static_cast<unsigned char>(s_[1]) == 0xBB && static_cast<unsigned char>(s_[2]) == 0xBF) p_ += 3;
            space();
            if (!take('{')) return fail("the root must be an object");
            space();
            if (!take('}')) {
                for (;;) {
                    space();
                    std::string key;
                    if (!string(key)) return false;
                    space();
                    if (!take(':')) return fail("expected ':' after a key");
                    space();
                    std::string value;
                    if (!string(value)) return false;
                    if (!into.values.emplace(key, std::move(value)).second) return fail("duplicate key \"" + key + "\"");
                    space();
                    if (take('}')) break;
                    if (!take(',')) return fail("expected ',' or '}'");
                }
            }
            space();
            if (p_ != s_.size()) return fail("unexpected text after the root object");
            return true;
        }
    private:
        std::string_view s_;
        std::string& error_;
        size_t p_ = 0;

        bool fail(const std::string& why) { error_ = why + " at byte " + std::to_string(p_); return false; }
        void space() { while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\r' || s_[p_] == '\n')) p_++; }
        bool take(char c) { if (p_ < s_.size() && s_[p_] == c) { p_++; return true; } return false; }
        bool hex(uint32_t& v) {
            if (p_ + 4 > s_.size()) return false;
            v = 0;
            for (int k = 0; k < 4; k++) {
                const char c = s_[p_++];
                v <<= 4;
                if (c >= '0' && c <= '9') v |= uint32_t(c - '0');
                else if (c >= 'a' && c <= 'f') v |= uint32_t(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') v |= uint32_t(c - 'A' + 10);
                else return false;
            }
            return true;
        }
        bool string(std::string& out) {
            if (!take('"')) return fail("expected a string");
            out.clear();
            while (p_ < s_.size()) {
                const unsigned char c = static_cast<unsigned char>(s_[p_++]);
                if (c == '"') return true;
                if (c < 0x20) return fail("control character inside a string");
                if (c != '\\') { out += char(c); continue; }
                if (p_ >= s_.size()) return fail("unfinished escape");
                const char e = s_[p_++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!hex(cp)) return fail("bad \\u escape");
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (p_ + 2 > s_.size() || s_[p_] != '\\' || s_[p_ + 1] != 'u') return fail("unpaired high surrogate");
                            p_ += 2;
                            uint32_t low = 0;
                            if (!hex(low) || low < 0xDC00 || low > 0xDFFF) return fail("bad low surrogate");
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        } else if (cp >= 0xDC00 && cp <= 0xDFFF) return fail("unpaired low surrogate");
                        if (cp == 0) return fail("NUL is not allowed in a catalog string");
                        putUtf8(out, cp);
                        break;
                    }
                    default: return fail("unknown escape");
                }
            }
            return fail("unterminated string");
        }
    };

    std::set<std::string> placeholders(std::string_view s) {
        std::set<std::string> names;
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] == '{') {
                if (i + 1 < s.size() && s[i + 1] == '{') { i++; continue; }
                const size_t e = s.find('}', i + 1);
                if (e == std::string_view::npos) { names.emplace("<unclosed>"); break; }
                names.emplace(s.substr(i + 1, e - i - 1));
                i = e;
            } else if (s[i] == '}' && i + 1 < s.size() && s[i + 1] == '}') i++;
        }
        return names;
    }

    bool placeholdersValid(std::string_view s) {
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] == '{') {
                if (i + 1 < s.size() && s[i + 1] == '{') { i++; continue; }
                const size_t e = s.find('}', i + 1);
                if (e == std::string_view::npos || e == i + 1) return false;
                for (size_t k = i + 1; k < e; k++) {
                    const unsigned char c = static_cast<unsigned char>(s[k]);
                    if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') && c != '_') return false;
                }
                i = e;
            } else if (s[i] == '}') {
                if (i + 1 < s.size() && s[i + 1] == '}') { i++; continue; }
                return false;
            }
        }
        return true;
    }

    bool readCatalog(const std::filesystem::path& file, Catalog& into, std::string& error) {
        std::ifstream in(file, std::ios::binary);
        if (!in) { error = "cannot open " + file.string(); return false; }
        std::ostringstream bytes;
        bytes << in.rdbuf();
        const std::string text = bytes.str();
        into.values.clear();
        FlatJson parser(text, error);
        return parser.read(into);
    }

    void diagnose(const std::string& what) {
        diagnostics_.push_back(what);
        diagnosticsDirty_ = true;
    }

    std::string normalize(std::string_view requested) {
        std::string r(requested);
        std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (r.empty() || r == "auto" || r == "system") {
            const LANGID id = GetUserDefaultUILanguage();
            r = (id & 0x3FF) == 0x04 ? "zh-cn" : "en-us";
        }
        if (r == "zh" || r == "zh-cn" || r == "zh_cn" || r == "zh-hans" || r == "chinese" || r == "simplified-chinese") return "zh-CN";
        return "en-US";
    }

    bool known(std::string_view key) {
        const std::string k(key);
        if ((chineseActive_ && chinese_.values.contains(k)) || english_.values.contains(k)) return true;
        return false;
    }

    void reportMissing(const std::string& key) {
        if (reported_.insert(key).second && !missingFile_.empty()) {
            std::lock_guard<std::mutex> lock(logLock_);
            std::error_code e;
            std::filesystem::create_directories(missingFile_.parent_path(), e);
            std::ofstream out(missingFile_, std::ios::app);
            out << key << '\n';
        }
    }

    std::string valueOf(std::string_view key) {
        const std::string k(key);
        if (chineseActive_) {
            const auto z = chinese_.values.find(k);
            if (z != chinese_.values.end()) return z->second;
        }
        const auto e = english_.values.find(k);
        if (e != english_.values.end()) return e->second;
        return k;
    }
} // namespace

std::string load(const std::filesystem::path& langDir, std::string_view requested) {
    langDir_ = langDir;
    resourceDir_ = langDir.parent_path();
    diagnostics_.clear();
    diagnosticsDirty_ = true;
    reported_.clear();
    loaded_ = false;
    requested_ = std::string(requested);
    std::string why;
    if (!readCatalog(langDir / "en-US.json", english_, why)) diagnose("en-US.json: " + why);
    if (chineseActive_ || !english_.values.empty()) loaded_ = !english_.values.empty();
    // When English itself is broken, keep any usable entries from memory; the English source still acts as a last-resort fallback.
    selected_ = normalize(requested);
    chineseActive_ = selected_ == "zh-CN";
    if (chineseActive_) {
        const std::filesystem::path file = langDir / "zh-CN.json";
        Catalog fresh;
        if (!readCatalog(file, fresh, why)) {
            diagnose("zh-CN.json: " + why + "; falling back to English");
            chinese_.values.clear();
            chineseActive_ = false;
            selected_ = "en-US";
        } else {
            std::unordered_set<std::string> skipped;
            for (auto it = fresh.values.begin(); it != fresh.values.end();) {
                const auto en = english_.values.find(it->first);
                if (en == english_.values.end()) {
                    // Extra entries are allowed for English-source keys, but report them as suspicious for maintenance.
                    diagnose("zh-CN.json: key not present in en-US.json: " + it->first);
                    it = fresh.values.erase(it);
                } else if (!placeholdersValid(it->second)) {
                    diagnose("zh-CN.json: bad placeholder syntax in " + it->first + "; English used");
                    skipped.insert(it->first);
                    it = fresh.values.erase(it);
                } else if (placeholders(en->second) != placeholders(it->second)) {
                    diagnose("zh-CN.json: placeholders differ in " + it->first + "; English used");
                    skipped.insert(it->first);
                    it = fresh.values.erase(it);
                } else {
                    for (const auto& name : placeholders(it->second))
                        if (name == "<unclosed>" || name.empty()) diagnose("zh-CN.json: bad placeholder in " + it->first + "; English used");
                    ++it;
                }
            }
            for (const auto& [key, ignored] : english_.values)
                if (!fresh.values.contains(key) && !skipped.contains(key)) {
                    diagnose("zh-CN.json: missing translation for " + key + "; English used");
                    reportMissing(key);
                }
            chinese_ = std::move(fresh);
        }
    }
    loaded_ = !english_.values.empty() || !chinese_.values.empty();
    // A broken Chinese file is not cached as a half language: the safe fallback is the whole English catalog.
    return selected_;
}

std::string select(std::string_view requested) {
    const std::string want = normalize(requested);
    if (want == "zh-CN" && !chinese_.values.empty()) { chineseActive_ = true; selected_ = want; }
    else { chineseActive_ = false; selected_ = "en-US"; }
    return selected_;
}

bool ready() { return loaded_; }
bool isChinese() { return loaded_ && chineseActive_; }
const std::string& language() { return selected_; }
std::filesystem::path resourcePath(std::string_view relative) { return resourceDir_ / std::filesystem::path(std::string(relative)); }
void setMissingLog(const std::filesystem::path& file) { missingFile_ = file; }
const std::vector<std::string>& diagnostics() { return diagnostics_; }
size_t entryCount(bool chinese) { return chinese ? chinese_.values.size() : english_.values.size(); }

const std::string& tr(std::string_view key) {
    const std::string k(key);
    if (chineseActive_) {
        const auto z = chinese_.values.find(k);
        if (z != chinese_.values.end()) return z->second;
    }
    const auto e = english_.values.find(k);
    if (e != english_.values.end()) return e->second;
    reportMissing(k);
    return missingFallback_.try_emplace(k, k).first->second;
}

std::string text(std::string_view source) {
    const std::string k(source);
    if (chineseActive_) {
        const auto z = chinese_.values.find(k);
        if (z != chinese_.values.end()) return z->second;
    }
    const auto e = english_.values.find(k);
    if (e != english_.values.end()) return e->second;
    return k;
}

std::string format(std::string_view key, std::initializer_list<Arg> args) {
    const std::vector<Arg> values(args);
    return i18n::format(key, values);
}

std::string format(std::string_view key, const std::vector<Arg>& args) {
    const std::string& shape = tr(key);
    std::string out;
    out.reserve(shape.size() + 16);
    for (size_t i = 0; i < shape.size(); i++) {
        if (shape[i] == '{') {
            if (i + 1 < shape.size() && shape[i + 1] == '{') { out += '{'; i++; continue; }
            const size_t e = shape.find('}', i + 1);
            if (e == std::string::npos) { out += shape.substr(i); break; }
            const std::string_view name(shape.data() + i + 1, e - i - 1);
            const auto a = std::find_if(args.begin(), args.end(), [&](const Arg& v) { return v.name == name; });
            if (a == args.end()) { out += shape.substr(i, e - i + 1); reportMissing(std::string(key) + " -> {" + std::string(name) + "}"); }
            else out.append(a->value);
            i = e;
        } else if (shape[i] == '}' && i + 1 < shape.size() && shape[i + 1] == '}') { out += '}'; i++; }
        else out += shape[i];
    }
    return out;
}
} // namespace i18n
