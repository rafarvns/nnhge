// An engine folder's version from its <nnh/version.hpp> (engine_location.hpp, spec 034 FR-1): the C++ port of
// cmake/nnh_version_read.cmake's rules, so nnh accepts exactly the headers the engine's configure accepts.
// Bounded by the caller (64 KiB); mini-fuzzed in tools/nnh/tests/test_fuzz_tool.cpp.

#include "new/engine_location.hpp"

#include <array>

namespace nnh::tool {
namespace {

constexpr std::array<std::string_view, 5> kNames = {"MAJOR", "MINOR", "PATCH", "LABEL", "STRING"};

bool blank(char c) {
    return c == ' ' || c == '\t';
}

/// The value of a `#define NNH_VERSION_<NAME> <value>` line (`// comment` and blanks around it removed) and
/// the index of NAME, else -1.
int version_line(std::string_view line, std::string_view& value) {
    static constexpr std::string_view kDefine = "#define";
    static constexpr std::string_view kPrefix = "NNH_VERSION_";
    if (line.substr(0, kDefine.size()) != kDefine) return -1;
    std::size_t at = kDefine.size();
    if (at >= line.size() || !blank(line[at])) return -1;
    while (at < line.size() && blank(line[at]))
        ++at;
    if (line.substr(at, kPrefix.size()) != kPrefix) return -1;
    at += kPrefix.size();
    for (std::size_t k = 0; k < kNames.size(); ++k) {
        const std::string_view name = kNames[k];
        const std::size_t end = at + name.size();
        if (line.substr(at, name.size()) != name || end >= line.size() || !blank(line[end])) continue;
        value = line.substr(end);
        if (const std::size_t comment = value.find("//"); comment != std::string_view::npos)
            value = value.substr(0, comment);
        while (!value.empty() && blank(value.front()))
            value.remove_prefix(1);
        while (!value.empty() && blank(value.back()))
            value.remove_suffix(1);
        return static_cast<int>(k);
    }
    return -1;
}

/// Digits without a leading zero, below 1000 (minimum 1 when `positive`).
bool small_number(std::string_view v, bool positive = false) {
    if (v.empty() || v.size() > 3 || (v.size() > 1 && v[0] == '0') || (positive && v == "0")) return false;
    for (char c : v) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

/// `""`, `"dev"` or `"rc.N"` (N >= 1): the label without its quotes, else false.
bool label_value(std::string_view v, std::string_view& label) {
    if (v.size() < 2 || v.front() != '"' || v.back() != '"') return false;
    label = v.substr(1, v.size() - 2);
    return label.empty() || label == "dev" ||
           (label.substr(0, 3) == "rc." && small_number(label.substr(3), true));
}

} // namespace

std::string engine_version_from_header(std::string_view text) {
    std::array<std::string_view, 5> values;
    std::array<bool, 5> seen = {};
    for (std::size_t start = 0; start < text.size();) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        std::string_view value;
        const int k = version_line(line, value);
        if (k >= 0) {
            if (seen[k]) return ""; // defined twice
            seen[k] = true;
            values[k] = value;
        }
        start = end + 1;
    }
    for (bool s : seen) {
        if (!s) return "";
    }
    std::string_view label;
    if (!small_number(values[0]) || !small_number(values[1]) || !small_number(values[2]) ||
        !label_value(values[3], label))
        return "";
    std::string version =
        std::string(values[0]) + "." + std::string(values[1]) + "." + std::string(values[2]);
    if (!label.empty()) version += "-" + std::string(label);
    return values[4] == "\"" + version + "\"" ? version : "";
}

} // namespace nnh::tool
