// VRAM in use (spec 038 T6.2, FR-13, AC-8): the bytes a platform holds outside alloc() are in region_stats(), under the
// engine tag "targets", and the region's total is the sum of its tags.

#include "nnh/app.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace mem = nnh::mem;
using nnh::MemRegion;

namespace {
NNH_MEM_TAG(reserved_test);

/// No engine running (its blocks would outlive mem::reset()), fresh stats and fake.
void fresh() {
    nnh::shutdown();
    fake::reset();
    mem::reset();
}
} // namespace

NNH_TEST(reserved_in_region_stats) {
    fresh();
    CHECK(mem::region_stats(MemRegion::Vram).bytes == 0);
    fake::set_region_reserved(MemRegion::Vram, 1'036'800);
    CHECK(mem::region_reserved(MemRegion::Vram) == 1'036'800);
    CHECK(mem::region_stats(MemRegion::Vram).bytes == 1'036'800);
    CHECK(mem::region_stats(MemRegion::Vram).peak == 1'036'800);
    CHECK(mem::region_stats(MemRegion::Vram).count == 0); // not alloc() allocations
    CHECK(mem::region_stats(MemRegion::Heap).bytes == 0);
    fake::reset();
}

NNH_TEST(targets_tag_reads_reserved) {
    fresh();
    CHECK(mem::tag_stats(mem::engine_targets_tag()).bytes == 0);
    fake::set_region_reserved(MemRegion::Vram, 4096);
    fake::set_region_reserved(MemRegion::Linear, 100);
    const nnh::MemStats t = mem::tag_stats(mem::engine_targets_tag());
    CHECK(t.bytes == 4196);
    CHECK(t.count == 0);
    CHECK(mem::engine_targets_tag().name != nullptr);
    CHECK(&mem::engine_targets_tag() == &mem::engine_targets_tag());
    fake::reset();
}

NNH_TEST(sum_of_tags_is_total) {
    fresh();
    fake::set_region_reserved(MemRegion::Vram, 768'000);
    void* block = mem::alloc(MemRegion::Vram, NNH_MEM_TAG_REF(reserved_test), 8192);
    CHECK(block != nullptr);
    const std::size_t total = mem::region_stats(MemRegion::Vram).bytes;
    CHECK(total == 768'000 + 8192);
    CHECK(mem::tag_stats(mem::engine_targets_tag()).bytes + mem::tag_stats(NNH_MEM_TAG_REF(reserved_test)).bytes ==
          total);
    mem::free(block);
    CHECK(mem::region_stats(MemRegion::Vram).bytes == 768'000);
    mem::reset();
    fake::reset();
}
