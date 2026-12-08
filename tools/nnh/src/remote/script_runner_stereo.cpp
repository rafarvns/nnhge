// `screenshot NAME anaglyph` (spec 041 FR-15, Q7): when both top pictures of the request have arrived, the runner adds
// `…-top-anaglyph.png` and `…-top-sbs.png` (stereo_pictures.hpp). A one-picture frame sends the left eye for the right,
// so its anaglyph is the picture itself and its halves are equal.

#include <cstdio>
#include <utility>

#include "remote/script_runner.hpp"
#include "remote/stereo_pictures.hpp"

namespace nnh::tool::remote {

void ScriptRunner::keep_eye(Sent& sent, const Record& record, const RgbImage& image, const std::string& stem) {
    sent.eyes[record.screen.screen == 2 ? 1 : 0] = image;
    if (++sent.eyes_in < 2) return;
    static constexpr const char* kSuffix[2] = {"top-anaglyph", "top-sbs"};
    for (int k = 0; k < 2; ++k) {
        ScreenJob job;
        const std::string error = k == 0 ? make_anaglyph(sent.eyes[0], sent.eyes[1], job.image)
                                         : make_side_by_side(sent.eyes[0], sent.eyes[1], job.image);
        if (!error.empty()) {
            problem(sent.line, "screenshot " + stem + " anaglyph: " + error);
            break;
        }
        char file[96];
        std::snprintf(file, sizeof file, "frame-%06u-%s-%s.png", static_cast<unsigned>(record.frame), stem.c_str(),
                      kSuffix[k]);
        job.line = sent.line;
        job.name = stem;
        job.file_name = file;
        screens_.push_back(std::move(job));
    }
    sent.eyes[0] = sent.eyes[1] = RgbImage{};
}

} // namespace nnh::tool::remote
