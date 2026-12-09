// `expect-same-picture NAME_A NAME_B` (spec 039 AC-2): the screenshots a script compares are kept by name and screen as
// they arrive; when every screenshot is in (the script's end), each comparison runs in script order — every screen both
// pictures have — and the first difference fails the run at its line.

#include "remote/picture_compare.hpp"
#include "remote/script_runner.hpp"

namespace nnh::tool::remote {
namespace {

bool compares(const Script& script, const std::string& name) {
    for (const Step& s : script.steps)
        if (s.command == Command::ExpectSamePicture && (s.text == name || s.value == name)) return true;
    return false;
}

} // namespace

void ScriptRunner::keep_picture(const std::string& name, std::uint8_t screen, const RgbImage& image) {
    if (screen > 2 || !compares(script_, name)) return;
    pictures_[name][screen] = image;
}

bool ScriptRunner::pictures_match() {
    static constexpr const char* kScreen[3] = {"top", "bottom", "top (right eye)"};
    for (const Step& s : script_.steps) {
        if (s.command != Command::ExpectSamePicture) continue;
        const auto a = pictures_.find(s.text), b = pictures_.find(s.value);
        int compared = 0;
        for (int screen = 0; screen < 3 && a != pictures_.end() && b != pictures_.end(); ++screen) {
            const RgbImage& pa = a->second[static_cast<std::size_t>(screen)];
            const RgbImage& pb = b->second[static_cast<std::size_t>(screen)];
            if (pa.rgb.empty() || pb.rgb.empty()) continue;
            ++compared;
            const std::string diff = compare_pictures(pa, pb);
            if (diff.empty()) continue;
            finish(Verdict::Fail, s.line, s.text + " and " + s.value + " differ on the " + kScreen[screen] + " screen at " + diff);
            return false;
        }
        if (compared == 0) {
            finish(Verdict::Fail, s.line, "no picture of both " + s.text + " and " + s.value + " arrived");
            return false;
        }
        notes_.push_back("same picture: " + s.text + " = " + s.value);
    }
    return true;
}

} // namespace nnh::tool::remote
