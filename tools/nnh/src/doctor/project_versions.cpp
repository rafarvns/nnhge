// What nnh doctor reads from a project's files (project_versions.hpp).

#include "doctor/project_versions.hpp"

namespace nnh::tool {
namespace {

/// "x.y.z", or with `labelled` also "x.y.z-dev" / "x.y.z-rc.N" (the labels of spec 034).
bool is_version(std::string_view v, bool labelled) {
    if (v.size() > 32) return false;
    if (const std::size_t dash = v.find('-'); labelled && dash != std::string_view::npos) {
        const std::string_view label = v.substr(dash + 1);
        const bool rc = label.size() > 3 && label.size() <= 6 && label.substr(0, 3) == "rc." && label[3] != '0' &&
                        label.find_first_not_of("0123456789", 3) == std::string_view::npos;
        if (label != "dev" && !rc) return false;
        v = v.substr(0, dash);
    }
    int dots = 0;
    bool digit = false;
    for (char c : v) {
        if (c >= '0' && c <= '9')
            digit = true;
        else if (c == '.' && digit)
            ++dots, digit = false;
        else
            return false;
    }
    return dots == 2 && digit && v.size() <= 32;
}

/// Each line of `text`, '\r' removed, until `visit` returns true.
template <typename Visit> void each_line(std::string_view text, Visit visit) {
    for (std::size_t start = 0; start < text.size();) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (visit(line)) return;
        start = end + 1;
    }
}

} // namespace

std::string cache_engine_version(std::string_view cache) {
    std::string numbers, whole; // NNHGE_VERSION ("1.0.0") and NNHGE_VERSION_STRING ("1.0.0-rc.1", spec 034)
    each_line(cache, [&](std::string_view line) {
        static constexpr std::string_view kNumbers = "NNHGE_VERSION:", kWhole = "NNHGE_VERSION_STRING:";
        const bool is_whole = line.substr(0, kWhole.size()) == kWhole;
        if (!is_whole && line.substr(0, kNumbers.size()) != kNumbers) return false;
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos) return false;
        const std::string_view value = line.substr(eq + 1);
        if (is_whole && whole.empty() && is_version(value, true)) whole = std::string(value);
        if (!is_whole && numbers.empty() && is_version(value, false)) numbers = std::string(value);
        return !whole.empty();
    });
    return whole.empty() ? numbers : whole;
}

std::string project_pin_url(std::string_view cmakelists) {
    std::string found;
    each_line(cmakelists, [&](std::string_view line) {
        static constexpr std::string_view kStart = "set(nnhge_url \"";
        if (line.substr(0, kStart.size()) != kStart) return false;
        const std::size_t end = line.find('"', kStart.size());
        if (end != std::string_view::npos)
            found = std::string(line.substr(kStart.size(), end - kStart.size()));
        return true;
    });
    return found;
}

} // namespace nnh::tool
