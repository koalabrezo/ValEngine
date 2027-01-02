#include "workshop/json.h"
#include <charconv>
#include <cstdint>
#include <cstdio>

namespace workshop {

namespace {
    constexpr int kDeepest = 32;

    struct Reader {
        const std::string& s;
        size_t at = 0;
        bool ok = true;

        void space() { while (at < s.size() && (s[at] == ' ' || s[at] == '\n' || s[at] == '\r' || s[at] == '\t')) at++; }
        bool take(char c) {
            space();
            if (at >= s.size() || s[at] != c) return false;
            at++;
            return true;
        }
        Json fail() {
            ok = false;
            return {};
        }
        bool word(const char* w) {
            const std::string t = w;
            if (s.compare(at, t.size(), t)) return false;
            at += t.size();
            return true;
        }
        uint32_t four() {
            uint32_t v = 0;
            if (at + 4 > s.size() || std::from_chars(s.data() + at, s.data() + at + 4, v, 16).ptr != s.data() + at + 4) ok = false;
            at += 4;
            return v;
        }
        static void add(std::string& out, uint32_t c) {
            if (c < 0x80) out += char(c);
            else if (c < 0x800) out += char(0xC0 | c >> 6), out += char(0x80 | (c & 63));
            else if (c < 0x10000) out += char(0xE0 | c >> 12), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
            else out += char(0xF0 | c >> 18), out += char(0x80 | (c >> 12 & 63)), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
        }
        std::string string() {
            std::string out;
            while (ok) {
                if (at >= s.size()) return ok = false, out;
                const char c = s[at++];
                if (c == '"') return out;
                if (c != '\\') {
                    out += c;
                    continue;
                }
                if (at >= s.size()) return ok = false, out;
                switch (const char e = s[at++]) {
                    case '"': case '\\': case '/': out += e; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        uint32_t v = four();
                        if (v >= 0xD800 && v < 0xDC00 && word("\\u")) {
                            const uint32_t low = four();
                            v = low >= 0xDC00 && low < 0xE000 ? 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00) : 0xFFFD;
                        } else if (v >= 0xD800 && v < 0xE000) v = 0xFFFD;
                        add(out, v);
                        break;
                    }
                    default: ok = false;
                }
            }
            return out;
        }
        Json value(int deep) {
            space();
            if (at >= s.size() || deep > kDeepest) return fail();
            Json v;
            if (take('"')) {
                v.kind = Json::Kind::Text;
                v.text = string();
            } else if (take('[')) {
                v.kind = Json::Kind::List;
                if (take(']')) return v;
                do v.list.push_back(value(deep + 1));
                while (ok && take(','));
                if (!take(']')) return fail();
            } else if (take('{')) {
                v.kind = Json::Kind::Object;
                if (take('}')) return v;
                do {
                    if (!take('"')) return fail();
                    const std::string name = string();
                    if (!take(':')) return fail();
                    v.fields[name] = value(deep + 1);
                } while (ok && take(','));
                if (!take('}')) return fail();
            } else if (word("null")) return v;
            else if (word("true")) v.kind = Json::Kind::Bool, v.number = 1;
            else if (word("false")) v.kind = Json::Kind::Bool;
            else {
                v.kind = Json::Kind::Number;
                const auto [end, error] = std::from_chars(s.data() + at, s.data() + s.size(), v.number);
                if (error != std::errc()) return fail();
                at = size_t(end - s.data());
            }
            return v;
        }
    };
}

const Json& Json::operator[](const std::string& name) const {
    static const Json none;
    const auto i = fields.find(name);
    return i == fields.end() ? none : i->second;
}

std::optional<Json> Json::read(const std::string& text) {
    Reader r{text};
    Json v = r.value(0);
    r.space();
    if (!r.ok || r.at != text.size()) return {};
    return v;
}

std::string inQuotes(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\', out += c;
        else if (static_cast<unsigned char>(c) < 32) {
            char code[8];
            std::snprintf(code, sizeof code, "\\u%04x", c);
            out += code;
        } else out += c;
    }
    return out + '"';
}

}
