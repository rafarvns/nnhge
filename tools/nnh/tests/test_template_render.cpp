// The embedded template and its rendering (new/template_files.hpp, new/template_render.hpp; spec 033 FR-7 to
// FR-9).

#include "build_info.hpp"
#include "new/template_render.hpp"
#include "project_file.hpp"
#include "test.hpp"

#include <fstream>
#include <iterator>
#include <string>

using namespace nnh::tool;

namespace nnh::tool {
extern const TemplateFile kStandinTemplate[]; // tests/data/template_standin, embedded like the real one
extern const std::size_t kStandinTemplate_count;
} // namespace nnh::tool

namespace {

std::string file_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string bytes_of(const TemplateFile& f) {
    return std::string(reinterpret_cast<const char*>(f.bytes), f.size);
}

NewInputs inputs() {
    NewInputs in;
    in.name = "demo";
    in.title = "Demo Game";
    in.unique_id = 0x5A3C1;
    in.engine_version = "0.1.0";
    return in;
}

const TemplateFile* stand_in(const char* written) {
    for (std::size_t i = 0; i < kStandinTemplate_count; ++i) {
        if (std::string(kStandinTemplate[i].written) == written) return &kStandinTemplate[i];
    }
    return nullptr;
}

TemplateFile text_file(const char* stored, const char* written, const char* content) {
    return {stored, written, reinterpret_cast<const unsigned char*>(content), std::string(content).size(),
            true,   true};
}

std::string render_one(const char* content, const NewInputs& in, bool* ok = nullptr,
                       std::string* error = nullptr) {
    const TemplateFile f = text_file("x.in", "x", content);
    const RenderResult r = render_files(&f, 1, in);
    if (ok) *ok = r.ok;
    if (error) *error = r.error;
    return r.ok ? r.files[0].bytes : "";
}

} // namespace

NNH_TEST(the_embed_step_keeps_order_names_and_bytes) {
    CHECK(kStandinTemplate_count == 4);
    CHECK(std::string(kStandinTemplate[0].stored) == "greeting.txt.in");
    CHECK(std::string(kStandinTemplate[1].stored) == "art/blob.png");
    CHECK(std::string(kStandinTemplate[2].stored) == "gitignore");
    CHECK(std::string(kStandinTemplate[3].stored) == "notes.txt");
    const TemplateFile* greeting = stand_in("greeting.txt");
    CHECK(greeting && greeting->text && greeting->render);
    CHECK(greeting && bytes_of(*greeting) == "Hello @name@\nbye\n"); // CRLF on disk, LF embedded
    const TemplateFile* blob = stand_in("art/blob.png");
    CHECK(blob && !blob->text && !blob->render);
    const std::string original = file_bytes(NNH_TOOL_SOURCE_DIR "/tests/data/template_standin/art/blob.png");
    CHECK(!original.empty() && blob &&
          bytes_of(*blob) == original); // binary: byte for byte, CR LF and NUL kept
    CHECK(stand_in(".gitignore") != nullptr && !stand_in(".gitignore")->render);
    CHECK(stand_in("notes.txt") && !stand_in("notes.txt")->render);
}

NNH_TEST(only_in_files_are_rendered_and_binaries_are_copied) {
    const RenderResult r = render_files(kStandinTemplate, kStandinTemplate_count, inputs());
    CHECK(r.ok && r.files.size() == 4);
    if (r.files.size() != 4) return;
    CHECK(r.files[0].path == "greeting.txt" && r.files[0].bytes == "Hello demo\nbye\n");
    CHECK(r.files[1].path == "art/blob.png" && r.files[1].bytes == bytes_of(kStandinTemplate[1]));
    CHECK(r.files[3].path == "notes.txt" &&
          r.files[3].bytes.find("@name@") != std::string::npos); // not rendered
}

NNH_TEST(placeholders_are_replaced_once) {
    NewInputs in = inputs();
    CHECK(render_one("@name@|@title@|@unique_id@|@engine_version@|@engine_min@", in) ==
          "demo|Demo Game|0x5A3C1|0.1.0|0.1");
    in.engine_version = "12.34.5";
    CHECK(render_one("@engine_min@", in) == "12.34");
    in.title = "@name@"; // a value is never scanned again (titles can't hold '@', but URLs can)
    CHECK(render_one("@title@", in) == "@name@");
    CHECK(render_one("a@b.c @ x@y", in) == "a@b.c @ x@y"); // not placeholders: copied
    CHECK(render_one("@@name@", in) == "@demo");
}

NNH_TEST(an_unknown_placeholder_is_an_error) {
    bool ok = true;
    std::string error;
    render_one("x @nmae@ y", inputs(), &ok, &error);
    CHECK(!ok && error.find("x.in") != std::string::npos && error.find("@nmae@") != std::string::npos);
}

NNH_TEST(the_author_line_is_a_keyword_or_a_comment) {
    NewInputs in = inputs();
    const std::string none = render_one("@author_line@", in);
    CHECK(none.find("# AUTHOR \"Your name\"") != std::string::npos);
    in.author = "Me";
    const std::string given = render_one("@author_line@", in);
    CHECK(given.find("AUTHOR \"Me\"") != std::string::npos && given.find("# AUTHOR") == std::string::npos);
}

NNH_TEST(the_pin_and_the_docs_follow_the_build_kind) {
    NewInputs in = inputs();
    CHECK(render_one("[@engine_url@][@engine_sha256@]", in) == "[][]");
    CHECK(docs_base(in) == "https://github.com/rafarvns/nnhge/blob/main/docs");
    CHECK(render_one("@engine_state@", in).find("NNHGE_ENGINE_DIR") != std::string::npos);
    in.engine_url = "https://github.com/rafarvns/nnhge/archive/refs/tags/v0.1.0.tar.gz";
    in.engine_sha256 = std::string(64, 'b');
    CHECK(render_one("[@engine_url@][@engine_sha256@]", in) ==
          "[" + in.engine_url + "][" + in.engine_sha256 + "]");
    CHECK(docs_base(in) == "https://github.com/rafarvns/nnhge/blob/v0.1.0/docs");
    CHECK(render_one("@engine_state@", in).find("0.1.0") != std::string::npos);
}

NNH_TEST(rendering_is_deterministic) {
    const RenderResult a = render_files(kStandinTemplate, kStandinTemplate_count, inputs());
    const RenderResult b = render_files(kStandinTemplate, kStandinTemplate_count, inputs());
    CHECK(a.ok && b.ok && a.files.size() == b.files.size());
    for (std::size_t i = 0; i < a.files.size() && i < b.files.size(); ++i) {
        CHECK(a.files[i].path == b.files[i].path && a.files[i].bytes == b.files[i].bytes);
    }
}

// ---- the real template (stage 3) ----

namespace {

const OutputFile* output(const RenderResult& r, const char* path) {
    for (const OutputFile& f : r.files) {
        if (f.path == path) return &f;
    }
    return nullptr;
}

} // namespace

NNH_TEST(the_template_writes_exactly_the_files_of_fr8) {
    const RenderResult r = render_project(inputs());
    CHECK(r.ok && r.error.empty());
    std::string paths;
    for (const OutputFile& f : r.files)
        paths += f.path + "\n";
    CHECK(paths ==
          "CMakeLists.txt\nCMakePresets.json\nnnh.toml\nREADME.md\n.gitignore\n.gitattributes\nsrc/main.cpp\n"
          "src/scenes/play_scene.hpp\nsrc/scenes/play_scene.cpp\nassets/art/player.png\nassets/sfx/blip.wav\n"
          "tests/smoke.nnhs\n");
}

NNH_TEST(the_template_presets_are_the_consumer_projects) {
    const RenderResult r = render_project(inputs());
    const OutputFile* presets = output(r, "CMakePresets.json");
    std::string consumer = file_bytes(NNH_TOOL_SOURCE_DIR "/../../tests/consumer/CMakePresets.json");
    std::string lf;
    for (char c : consumer) {
        if (c != '\r') lf += c; // the checkout may have CRLF; nnh embeds LF
    }
    CHECK(presets && !lf.empty() && presets->bytes == lf);
}

NNH_TEST(the_template_text_files_are_lf_without_placeholders_or_local_paths) {
    NewInputs in = inputs();
    in.author = "Me";
    const RenderResult r = render_project(in);
    CHECK(r.ok);
    for (const OutputFile& f : r.files) {
        if (f.path.find(".png") != std::string::npos || f.path.find(".wav") != std::string::npos) continue;
        CHECK(f.bytes.find('\r') == std::string::npos);
        // A leftover "@word@" would be a placeholder the render missed (emails and decorators have no closing
        // '@').
        bool leftover = false;
        for (std::size_t at = f.bytes.find('@'); at != std::string::npos; at = f.bytes.find('@', at + 1)) {
            std::size_t end = at + 1;
            while (end < f.bytes.size() &&
                   ((f.bytes[end] >= 'a' && f.bytes[end] <= 'z') || f.bytes[end] == '_'))
                ++end;
            leftover = leftover || (end > at + 1 && end < f.bytes.size() && f.bytes[end] == '@');
        }
        CHECK(!leftover);
        // FR-10: no local engine path anywhere (a release nnh knows none: spec 034's pinned build)
        CHECK(build_info().checkout_dir.empty() || f.bytes.find(build_info().checkout_dir) == std::string::npos);
    }
}

NNH_TEST(the_template_nnh_toml_reads_back_without_warnings) {
    const RenderResult r = render_project(inputs());
    const OutputFile* toml = output(r, "nnh.toml");
    CHECK(toml != nullptr);
    if (!toml) return;
    const ProjectFile p = read_project_file(toml->bytes);
    CHECK(p.errors.empty() && p.warnings.empty());
    CHECK(p.name == "demo" && p.engine == "0.1.0");
}

NNH_TEST(the_template_cmakelists_carries_name_title_id_and_the_guard) {
    NewInputs in = inputs();
    const OutputFile* cmake = nullptr;
    RenderResult r = render_project(in);
    cmake = output(r, "CMakeLists.txt");
    CHECK(cmake != nullptr);
    if (!cmake) return;
    const std::string& t = cmake->bytes;
    CHECK(t.find("project(demo LANGUAGES C CXX)") != std::string::npos);
    CHECK(t.find("nnh_add_game(demo\n") != std::string::npos &&
          t.find("TITLE \"Demo Game\"") != std::string::npos);
    CHECK(t.find("CIA UNIQUE_ID 0x5A3C1)") != std::string::npos &&
          t.find("VERSION 0.1.0") != std::string::npos);
    CHECK(t.find("set(nnhge_url \"\")") != std::string::npos &&
          t.find("set(nnhge_sha256 \"\")") != std::string::npos);
    CHECK(t.find("no engine release is pinned") != std::string::npos);
    // The guard: no pin and no local engine stops the configure (FR-9: never an unverified download)
    CHECK(t.find("if(nnhge_url STREQUAL \"\" AND NOT FETCHCONTENT_SOURCE_DIR_NNHGE)\n    message(FATAL_ERROR") !=
          std::string::npos);
    CHECK(t.find("NNHGE_VERSION VERSION_LESS 0.1)") != std::string::npos);
    CHECK(t.find("# AUTHOR \"Your name\"") != std::string::npos);
    CHECK(t.find("# Docs for this engine version: https://github.com/rafarvns/nnhge/blob/main/docs\n") !=
          std::string::npos);
    // Every comment of nnh_add_game starts in the same column (the author line included), and no line is long
    CHECK(t.find("    # AUTHOR \"Your name\"               # shown in the HOME Menu") != std::string::npos);
    CHECK(t.find("    ASSETS assets                      # ") != std::string::npos);
    for (std::size_t start = 0, end = 0; start < t.size(); start = end + 1) {
        end = t.find('\n', start);
        if (end == std::string::npos) end = t.size();
        CHECK(end - start <= 120);
    }
    in.engine_url = "https://github.com/rafarvns/nnhge/archive/refs/tags/v0.1.0.tar.gz";
    in.engine_sha256 = std::string(64, 'c');
    r = render_project(in);
    cmake = output(r, "CMakeLists.txt");
    CHECK(cmake && cmake->bytes.find("set(nnhge_url \"" + in.engine_url + "\")") != std::string::npos);
    CHECK(cmake && cmake->bytes.find("set(nnhge_sha256 \"" + in.engine_sha256 + "\")") != std::string::npos);
    CHECK(cmake && cmake->bytes.find("blob/v0.1.0/docs\n") != std::string::npos);
}

NNH_TEST(the_template_readme_has_every_section) {
    const RenderResult r = render_project(inputs());
    const OutputFile* readme = output(r, "README.md");
    CHECK(readme != nullptr);
    if (!readme) return;
    for (const char* part :
         {"# Demo Game", "## Build and run", "nnh run demo --pc", "## The test script",
          "nnh run demo --pc --script tests/smoke.nnhs", "## Install on the HOME Menu (.cia)",
          "CIA UNIQUE_ID 0x5A3C1", "keep it for the life of the game", "## The engine", "NNHGE_ENGINE_DIR",
          "## Version control", "git init", "## Licence", "zlib", "newlib", "GCC Runtime Library Exception",
          "No Nintendo SDK"}) {
        CHECK(readme->bytes.find(part) != std::string::npos);
    }
}

NNH_TEST(the_smoke_script_only_expects_lines_its_own_input_causes) { // the Linux final pass, 2026-11-27
    // A line the game logs before the script attaches can't be expected (the runner reads lines from its Hello's
    // answer on; on a fast machine the game's first frames come first), so the first expect follows an input.
    const RenderResult r = render_project(inputs());
    const OutputFile* script = output(r, "tests/smoke.nnhs");
    CHECK(script != nullptr);
    if (!script) return;
    const std::string& s = script->bytes;
    const std::size_t expect = s.find("\nexpect ");
    CHECK(expect != std::string::npos && s.substr(0, expect).find("\ntap ") != std::string::npos);
    CHECK(s.find("\ntap SELECT\nexpect \"play: running") != std::string::npos);
}
