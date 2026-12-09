// The 3DS 3D pass's record of the GPU state it last sent (engine/platforms/3ds/src/pass_cache3d.hpp, spec 026
// optimisation round 026a): each piece of per-draw state is sent the first time in a pass and again only when it
// changes, so a run of draws of one mesh and material sends only its matrices and the draw.

#include "pass_cache3d.hpp"
#include "test.hpp"

using nnh::platform::ctr::fixed_attribute_slots;
using nnh::platform::ctr::FixedSlots;
using nnh::platform::ctr::PassCache3D;

namespace {

namespace ctr = nnh::platform::ctr;

constexpr std::uintptr_t kCube = 0x1000, kShip = 0x2000;
constexpr std::uintptr_t kChecker = 0x3000, kFence = 0x4000;

} // namespace

NNH_TEST(pass_cache_binds_the_first_vertex_buffer_then_skips_the_same_one) {
    PassCache3D c;
    CHECK(c.vertex_buffer(kCube, 1));
    CHECK(!c.vertex_buffer(kCube, 1));
    CHECK(!c.vertex_buffer(kCube, 1));
}

NNH_TEST(pass_cache_rebinds_the_vertex_buffer_when_the_mesh_changes) {
    PassCache3D c;
    CHECK(c.vertex_buffer(kCube, 1));
    CHECK(c.vertex_buffer(kShip, 1));
    CHECK(c.vertex_buffer(kCube, 1));
}

NNH_TEST(pass_cache_rebinds_the_vertex_buffer_when_the_layout_changes) {
    PassCache3D c;
    CHECK(c.vertex_buffer(kCube, 3));
    CHECK(c.vertex_buffer(kCube, 1)); // the same mesh drawn without its vertex colours reads fewer attributes
    CHECK(!c.vertex_buffer(kCube, 1));
}

NNH_TEST(pass_cache_binds_a_mesh_at_address_zero_with_layout_zero_the_first_time) {
    PassCache3D c;
    CHECK(c.vertex_buffer(0, 0));
    CHECK(!c.vertex_buffer(0, 0));
}

// FB-053: a fixed value lives in an attribute slot (its place in the layout, video3d_3ds.cpp layout()), not in the
// shader's input register: loaders 0 position, 1 normal, then uv and colour when the mesh has them, then the fixed uv
// and the fixed colour in the slots after the loaders.
NNH_TEST(pass_fixed_slots_follow_the_loaders_of_each_layout) {
    const FixedSlots none = fixed_attribute_slots(0); // position, normal | uv, colour fixed
    CHECK(none.uv == 2);
    CHECK(none.colour == 3);
    const FixedSlots uv = fixed_attribute_slots(1); // position, normal, uv | colour fixed
    CHECK(uv.uv == -1);
    CHECK(uv.colour == 3);
    const FixedSlots colour = fixed_attribute_slots(2); // position, normal, colour | uv fixed in slot 3, not 2
    CHECK(colour.uv == 3);
    CHECK(colour.colour == -1);
    const FixedSlots both = fixed_attribute_slots(3); // four loaders, nothing fixed
    CHECK(both.uv == -1);
    CHECK(both.colour == -1);
}

// A layout that reads fewer bytes than the mesh's vertex holds (the colours of a mesh drawn with vertex_colors =
// false) names the rest as padding: without it the Old 3DS drew nothing (models probe "layouts", layout 0 of a mesh
// with colours and no uv).
// Every layout the meshes can have (strides 12, 16, 20; the pass drops only the colour), pinned at compile time too.
static_assert(nnh::platform::ctr::vertex_buffer_layout(0, 16).permutation == 0xC10u);
static_assert(nnh::platform::ctr::vertex_buffer_layout(1, 20).permutation == 0xC210u);
static_assert(nnh::platform::ctr::loader_count(3) == 4);

NNH_TEST(pass_vertex_buffer_layout_pads_the_bytes_a_layout_skips) {
    using nnh::platform::ctr::vertex_buffer_layout;
    const auto plain = vertex_buffer_layout(0, 12); // position, normal
    CHECK(plain.count == 2);
    CHECK(plain.permutation == 0x10u);
    const auto skips_colour = vertex_buffer_layout(0, 16); // a colour mesh, colours off: 4 bytes of padding
    CHECK(skips_colour.count == 3);
    CHECK(skips_colour.permutation == 0xC10u);
    const auto uv = vertex_buffer_layout(1, 16);
    CHECK(uv.count == 3);
    CHECK(uv.permutation == 0x210u);
    const auto uv_skips_colour = vertex_buffer_layout(1, 20);
    CHECK(uv_skips_colour.count == 4);
    CHECK(uv_skips_colour.permutation == 0xC210u);
    const auto colour = vertex_buffer_layout(2, 16); // the colour loader is slot 2 here
    CHECK(colour.count == 3);
    CHECK(colour.permutation == 0x210u);
    const auto both = vertex_buffer_layout(3, 20);
    CHECK(both.count == 4);
    CHECK(both.permutation == 0x3210u);
}

NNH_TEST(pass_cache_uploads_the_first_constants_then_skips_identical_ones) {
    PassCache3D c;
    const float v[ctr::kPassConstants] = {1, 1, 0, 0, 0.9f, 0.5f, 0.1f, 1, 0, 1, 0, 1};
    CHECK(c.constants(v));
    CHECK(!c.constants(v));
    const float same[ctr::kPassConstants] = {1, 1, 0, 0, 0.9f, 0.5f, 0.1f, 1, 0, 1, 0, 1};
    CHECK(!c.constants(same));
}

NNH_TEST(pass_cache_uploads_the_constants_when_any_value_changes) {
    PassCache3D c;
    const float base[ctr::kPassConstants] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}; // uv decode, colour, fade (040)
    CHECK(c.constants(base));
    for (int i = 0; i < ctr::kPassConstants; ++i) {
        float v[ctr::kPassConstants];
        for (int k = 0; k < ctr::kPassConstants; ++k) v[k] = base[k];
        v[i] += 0.5f;
        CHECK(c.constants(v));    // changed at position i
        CHECK(c.constants(base)); // and back
    }
}

NNH_TEST(pass_cache_compares_constants_by_bits) {
    PassCache3D c;
    const float plus[ctr::kPassConstants] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const float minus[ctr::kPassConstants] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.0f}; // equal as numbers, not as bits
    CHECK(c.constants(plus));
    CHECK(c.constants(minus));
}

NNH_TEST(pass_cache_binds_the_first_texture_then_skips_the_same_texture_and_parameters) {
    PassCache3D c;
    CHECK(c.texture(kChecker, 0x000100));
    CHECK(!c.texture(kChecker, 0x000100));
}

NNH_TEST(pass_cache_rebinds_when_the_texture_or_its_parameters_change) {
    PassCache3D c;
    CHECK(c.texture(kChecker, 0));
    CHECK(c.texture(kFence, 0));
    CHECK(c.texture(kFence, 1)); // linear filtering now
    CHECK(c.texture(kFence, 0x10000)); // another wrap mode
    CHECK(!c.texture(kFence, 0x10000));
}

NNH_TEST(pass_cache_binds_texture_zero_with_parameters_zero_the_first_time) {
    PassCache3D c;
    CHECK(c.texture(0, 0));
}

NNH_TEST(pass_cache_reset_forgets_every_piece_of_state) {
    PassCache3D c;
    const float v[ctr::kPassConstants] = {1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 0, 1};
    (void)c.vertex_buffer(kCube, 1);
    (void)c.constants(v);
    (void)c.texture(kChecker, 0);
    c.reset();
    CHECK(c.vertex_buffer(kCube, 1));
    CHECK(c.constants(v));
    CHECK(c.texture(kChecker, 0));
}
