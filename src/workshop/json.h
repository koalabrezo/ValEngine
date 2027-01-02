// The little of JSON that the workshop needs: reading an answer, and writing a text inside a question.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace workshop {

struct Json {
    enum class Kind { Null, Bool, Number, Text, List, Object } kind = Kind::Null;
    double number = 0;  // of a Bool, 0 or 1
    std::string text;
    std::vector<Json> list;
    std::map<std::string, Json> fields;
    const Json& operator[](const std::string& name) const;  // a Null when it is not there
    static std::optional<Json> read(const std::string& text);  // none: it is not JSON
};

std::string inQuotes(const std::string& text);  // with the quotes

}
