// D3DDisassemble for the reader of the game content on a Mac (tools/extractor/Materials/SceneryPrograms.cs). vkd3d-shader writes the text, and
// here it gets what the one of Microsoft has and the reader looks for: the numbers in hexadecimal, the names of the derivatives and the lists of what goes in and out.
// mac/extractor.sh puts it beside the reader, with the name that .NET looks for.
#include <vkd3d_shader.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace {
    // A piece of text with the functions of ID3DBlob in their places
    struct Text {
        virtual int QueryInterface(const void*, void** to) { return *to = nullptr, int(0x80004002); }
        virtual unsigned AddRef() { return ++users; }
        virtual unsigned Release() {
            const unsigned n = --users;
            if (!n) delete this;
            return n;
        }
        virtual void* GetBufferPointer() { return text.data(); }
        virtual size_t GetBufferSize() { return text.size() + 1; }
        virtual ~Text() = default;
        std::string text;
        std::atomic<unsigned> users = 1;
    };

    uint32_t word(std::string_view all, size_t at) {
        uint32_t v = 0;
        if (at + 4 <= all.size()) std::memcpy(&v, all.data() + at, 4);
        return v;
    }

    // "// TEXCOORD  0  xyzw  1  NONE  float  xyzw": the reader uses the first four
    void list(std::string& to, std::string_view part, size_t each, size_t skip, const char* title) {
        to += "// " + std::string(title) + " signature:\n//\n";
        const size_t count = word(part, 0);
        for (size_t i = 0; i < count && 8 + (i + 1) * each <= part.size(); i++) {
            const size_t at = 8 + i * each + skip, name = word(part, at);
            if (name >= part.size()) continue;
            const std::string_view rest = part.substr(name);
            const auto letters = std::string(rest.substr(0, rest.find('\0')));
            const uint32_t mask = word(part, at + 20) & 15;
            std::string on;
            for (int c = 0; c < 4; c++)
                if (mask >> c & 1) on += "xyzw"[c];
            if (on.empty()) continue;
            to += "// " + letters + "  " + std::to_string(word(part, at + 4)) + "  " + on + "  " + std::to_string(word(part, at + 16)) + "  -\n";
        }
        to += "//\n";
    }

    std::string signatures(std::string_view all) {
        std::string in, out;
        for (uint32_t i = 0; i < word(all, 28) && i < 64; i++) {
            const size_t at = word(all, 32 + i * 4), size = word(all, at + 4);
            if (at + 8 > all.size() || size > all.size() - at - 8) continue;
            const auto tag = all.substr(at, 4), part = all.substr(at + 8, size);
            if (tag == "ISGN") list(in, part, 24, 0, "Input");
            else if (tag == "ISG1") list(in, part, 32, 4, "Input");
            else if (tag == "OSGN") list(out, part, 24, 0, "Output");
            else if (tag == "OSG5") list(out, part, 28, 4, "Output");
            else if (tag == "OSG1") list(out, part, 32, 4, "Output");
        }
        return in + out;
    }

    // one line: "dsx_fine r0.x, l(1.00000000e+00)" turns into "deriv_rtx_fine r0.x, l(0x3f800000)"
    void rewrite(std::string& to, std::string_view line) {
        line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
        if (line.starts_with("dsx") || line.starts_with("dsy")) {
            to += line[2] == 'x' ? "deriv_rtx" : "deriv_rty";
            line.remove_prefix(3);
        }
        for (size_t from; (from = line.find("l(")) != line.npos;) {
            const size_t end = line.find(')', from);
            const bool isNumber = (!from || line[from - 1] == ' ') && end != line.npos;
            to += line.substr(0, from + 2);
            line.remove_prefix(from + 2);
            if (!isNumber) continue;
            std::string_view inside = line.substr(0, end - from - 2);
            line.remove_prefix(inside.size());
            while (!inside.empty()) {
                const size_t comma = inside.find(',');
                const std::string one(inside.substr(0, comma));
                if (one.find("0x") == one.npos && one.find_first_of(".ni") != one.npos) {
                    const float f = std::strtof(one.c_str(), nullptr);
                    uint32_t bits;
                    std::memcpy(&bits, &f, 4);
                    char hex[16];
                    std::snprintf(hex, sizeof hex, "%s0x%08x", one[0] == ' ' ? " " : "", bits);
                    to += hex;
                } else to += one;
                if (comma == inside.npos) break;
                to += ',';
                inside.remove_prefix(comma + 1);
            }
        }
        to += line;
        to += '\n';
    }
}

extern "C" __attribute__((visibility("default"))) int D3DDisassemble(const void* code, size_t size, unsigned, const char*, Text** to) {
    *to = nullptr;
    const std::string_view all(static_cast<const char*>(code), size);
    if (size < 32 || !all.starts_with("DXBC")) return int(0x80070057);
    const vkd3d_shader_compile_option options[]{{VKD3D_SHADER_COMPILE_OPTION_API_VERSION, VKD3D_SHADER_API_VERSION_CURRENT}};
    vkd3d_shader_compile_info info{};
    info.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
    info.source = {code, size};
    info.source_type = VKD3D_SHADER_SOURCE_DXBC_TPF;
    info.target_type = VKD3D_SHADER_TARGET_D3D_ASM;
    info.options = options;
    info.option_count = 1;
    vkd3d_shader_code text{};
    if (vkd3d_shader_compile(&info, &text, nullptr) < 0) return int(0x80004005);
    auto* r = new Text;
    r->text = signatures(all);
    for (std::string_view rest(static_cast<const char*>(text.code), text.size); !rest.empty();) {
        const size_t end = rest.find('\n');
        rewrite(r->text, rest.substr(0, end));
        rest.remove_prefix(end == rest.npos ? rest.size() : end + 1);
    }
    vkd3d_shader_free_shader_code(&text);
    *to = r;
    return 0;
}
