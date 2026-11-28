// Frozen 1.x compatibility check (spec 034 FR-12; README.md): the foundation's entry points as a game uses
// them — app, build, version, log, assert, result, memory, fs and saves of spec 002, system, time, profile,
// events, scenes, debug text. Compiled, never run.

#include <cstdint>
#include <nnh/app.hpp>
#include <nnh/assert.hpp>
#include <nnh/build.hpp>
#include <nnh/debug.hpp>
#include <nnh/events.hpp>
#include <nnh/fs.hpp>
#include <nnh/gfx.hpp>
#include <nnh/log.hpp>
#include <nnh/memory.hpp>
#include <nnh/nnh.hpp>
#include <nnh/profile.hpp>
#include <nnh/result.hpp>
#include <nnh/scene.hpp>
#include <nnh/system.hpp>
#include <nnh/time.hpp>
#include <nnh/version.hpp>

#if NNH_VERSION < NNH_VERSION_OF(0, 1, 0)
#error "a 1.x engine"
#endif

NNH_LOG_CHANNEL(compat);
NNH_MEM_TAG(compat);

namespace compat_v1 {

struct CoinCollected {
    int value;
};

class Level : public nnh::Scene {
  public:
    void on_enter() override {
        coins_ = nnh::events::subscribe<CoinCollected>([this](const CoinCollected& c) { total_ += c.value; });
    }
    void on_exit() override { coins_.reset(); }
    void update() override { nnh::events::publish(CoinCollected{1}); }
    void draw() override { nnh::debug::printf(nnh::Screen::Top, 8, 8, "coins %d", total_); }

  private:
    nnh::Subscription coins_;
    int total_ = 0;
};

int foundation() {
    if (!nnh::init({.title = "Compat"})) return 1;
    NNH_LOG_INFO(compat, "flavour %s, engine %s", nnh::build::flavor_name(), nnh::version_string());
    NNH_LOG_WARN(compat, "warn %d", 1);
    NNH_ASSERT(nnh::version_number() == NNH_VERSION, "the version");
    static_assert(nnh::version_at_least(0, 1, 0));
    constexpr nnh::Version v = nnh::version();
    (void)v;

    void* block = nnh::mem::alloc(nnh::MemRegion::Heap, NNH_MEM_TAG_REF(compat), 64);
    nnh::mem::free(block);

    std::uint8_t buffer[64] = {};
    const nnh::Result<std::size_t> read = nnh::fs::read_file("save.bin", buffer, sizeof buffer);
    if (!read.ok()) NNH_LOG_ERROR(compat, "%s", nnh::error_code_name(read.error().code));
    (void)nnh::fs::write_file_atomic("save.bin", buffer, sizeof buffer);
    (void)nnh::save::write("slot1", buffer, sizeof buffer, 1);
    std::uint16_t version = 0;
    (void)nnh::save::read("slot1", buffer, sizeof buffer, &version);
    (void)nnh::fs::exists("save.bin");

    (void)nnh::system::has(nnh::Capability::Stereo3D);
    (void)nnh::system::language();
    const nnh::Duration dt = nnh::time::delta();
    (void)dt;
    nnh::time::FixedStep step(60);
    while (step.next()) {
    }

    Level level;
    nnh::scenes::push(level);
    nnh::scenes::replace(level);
    nnh::scenes::pop();
    while (nnh::frame()) {
        NNH_PROFILE_SCOPE("frame");
        nnh::scenes::update_and_draw();
    }
    nnh::shutdown();
    return 0;
}

void run_scene() {
    Level level;
    nnh::run(level);
}

} // namespace compat_v1
