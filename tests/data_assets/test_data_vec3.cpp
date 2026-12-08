// Vec3 fields and mesh references in data assets (spec 042 FR-13, FR-14, FR-15; T5.1-T5.3): the compiled tables
// (kind, per-component range), applying converted bytes, the validator's per-component range, MeshRef paths through
// the index's mesh group (version 2; version 1 still read), and the size limit's message.

#include <cstring>
#include <string>

#include "data/data_apply.hpp"
#include "data/data_validate.hpp"
#include "data/index_format.hpp"
#include "data/schema_check.hpp"
#include "data/schema_fingerprint.hpp"
#include "data/schema_registry.hpp"
#include "data_file.hpp"
#include "data_fixture.hpp"
#include "nnh/data.hpp"
#include "nnh/math3d.hpp"
#include "nnh/detail/name_hash.hpp"
#include "test.hpp"

using nnh::Vec3;
using nnh::detail::FieldInfo;
using nnh::detail::FieldKind;
using nnh::detail::TypeInfo;
namespace data = nnh::data;
namespace fmt = nnh::detail::idxfmt;

namespace {

struct Marker {
    Vec3 at{1, 2, 3};
    data::List<Vec3, 4> path;
    data::MeshRef model;
};
struct MarkerFields {
    using Self = Marker;
    static constexpr FieldInfo list[] = {NNH_DATA_FIELD(at, .min = -1000, .max = 1000), NNH_DATA_FIELD(path),
                                         NNH_DATA_FIELD(model)};
};
constexpr TypeInfo kMarker = nnh::detail::make_type<Marker>("Marker", "marker", "m.cpp", MarkerFields::list);

// FR-15: a struct over 16 KiB, its largest members in order: big (12,288), mid (4,100), small (64).
struct Block {
    float v[256];
};
struct BlockFields {
    using Self = Block;
    static constexpr FieldInfo list[] = {NNH_DATA_FIELD(v)};
};
constexpr TypeInfo kBlock = nnh::detail::make_type<Block>("Block", "", "huge.cpp", BlockFields::list);
struct Huge {
    float small[16];
    Block big[12];
    std::int32_t tiny = 0;
    data::List<Block, 4> mid;
};
struct HugeFields {
    using Self = Huge;
    static constexpr FieldInfo list[] = {NNH_DATA_FIELD(small), NNH_DATA_FIELD(big), NNH_DATA_FIELD(tiny),
                                         NNH_DATA_FIELD(mid)};
};
constexpr TypeInfo kHuge = nnh::detail::make_type<Huge>("Huge", "huge", "huge.cpp", HugeFields::list);

bool is(const char* a, const char* b) { return a != nullptr && std::strcmp(a, b) == 0; }

} // namespace

NNH_TEST(data_vec3_tables_take_a_range_per_component) {
    CHECK(kMarker.fields[0].kind == FieldKind::Vec3 && kMarker.fields[0].stride == 12);
    CHECK(kMarker.fields[0].min == -1000 && kMarker.fields[0].max == 1000);
    CHECK(kMarker.fields[1].kind == FieldKind::Vec3 && kMarker.fields[1].shape == nnh::detail::FieldShape::List);
    CHECK(kMarker.fields[1].min < -1e38 && kMarker.fields[1].max > 1e38); // a float's range when none is given
    CHECK(kMarker.fields[2].kind == FieldKind::MeshRef && kMarker.fields[2].stride == 4);
    CHECK(nnh::detail::data_ranged_kind(FieldKind::Vec3) && !nnh::detail::data_ranged_kind(FieldKind::MeshRef));
    // The kinds are appended: earlier numbers unchanged (they are in descriptions and fingerprints).
    CHECK(static_cast<int>(FieldKind::MusicRef) == 11 && static_cast<int>(FieldKind::Vec3) == 12 &&
          static_cast<int>(FieldKind::MeshRef) == 13);
}

NNH_TEST(data_vec3_loads_its_bits) {
    nnh::detail::DataRegistry registry;
    nnh::detail::TypeNode node{&kMarker, nullptr};
    nnh::detail::add_type(registry, node);
    const std::uint32_t fp = nnh::detail::schema_fingerprint(registry, kMarker);
    const std::uint32_t id = nnh::detail::fnv1a32("models/drone");
    const auto file_with = [&](float y) {
        data_file::Writer w(fp);
        w.fields(3).field(0).f32(40.0f).f32(y).f32(-400.0f);
        w.field(1).u16(2).f32(1).f32(2).f32(3).f32(-4).f32(-5).f32(-6);
        w.field(2).u32(id);
        return w.bytes();
    };
    const data_file::Bytes file = file_with(10.5f);
    CHECK(nnh::detail::validate_data(file.data(), file.size(), registry, kMarker, fp).ok());
    Marker m;
    nnh::detail::apply_data(file.data(), file.size(), registry, kMarker, &m);
    CHECK(m.at == (Vec3{40.0f, 10.5f, -400.0f}));
    CHECK(m.path.size() == 2 && m.path.begin()[1] == (Vec3{-4, -5, -6}));
    CHECK(m.model.id == id);
    // A component out of the field's range is refused by the validator.
    const data_file::Bytes bad = file_with(4000.0f);
    CHECK(!nnh::detail::validate_data(bad.data(), bad.size(), registry, kMarker, fp).ok());
}

NNH_TEST(data_mesh_ref_path) {
    data_test::Files f = data_test::standard();
    data_file::IndexSpec spec = data_test::standard_index();
    spec.media[3] = {"models/drone", "models/ship"};
    f.index = data_file::index_bytes(spec);
    data_test::start(f);
    CHECK(data::preload().ok());
    CHECK(is(data::path(data::MeshRef{nnh::detail::fnv1a32("models/drone")}), "models/drone"));
    CHECK(is(data::path(data::MeshRef{nnh::detail::fnv1a32("models/ship")}), "models/ship"));
    CHECK(is(data::path(data::MeshRef{}), ""));
    CHECK(is(data::path(data::TextureRef{nnh::detail::fnv1a32("models/drone")}), "")); // another group
    data_test::stop();
}

NNH_TEST(index_v1_still_reads) {
    data_test::Files f = data_test::standard();
    data_file::put16(f.index, fmt::kVersionAt, fmt::kVersionNoMesh);
    data_file::seal_index(f.index);
    data_test::start(f);
    CHECK(data::preload().ok());
    CHECK(is(data::path(data::TextureRef{nnh::detail::fnv1a32("art/goblin")}), "art/goblin"));
    data_test::stop();
}

NNH_TEST(schema_oversized_struct_names_size_and_largest_members) {
    nnh::detail::DataRegistry registry;
    nnh::detail::TypeNode nodes[3] = {{&kMarker, nullptr}, {&kBlock, nullptr}, {&kHuge, nullptr}};
    for (auto& n : nodes) nnh::detail::add_type(registry, n);
    std::string seen;
    const int problems = nnh::detail::check_schema(
        registry, [](void* c, const char* m) { *static_cast<std::string*>(c) += std::string(m) + "\n"; }, &seen);
    CHECK(problems == 1);
    CHECK(seen == "huge.cpp: type Huge is 16456 bytes, over the limit of 16384 (data::kMaxStructBytes); largest "
                  "members: big (12288), mid (4100), small (64)\n");
}

NNH_TEST(schema_size_table_matches_the_fixture) {
    // docs/api/data.md's table: float 4, int32 4, T[N] = N x T, a struct = its members, List<T, N> = 4 (the count,
    // padded to the item's alignment) + N x T.
    const std::size_t worked_out = 16 * 4 + 12 * (256 * 4) + 4 + (4 + 4 * (256 * 4));
    CHECK(sizeof(Huge) == worked_out);
    CHECK(kHuge.size == worked_out);
    // And the 3D kinds: Vec3 12, MeshRef 4, List<Vec3, 4> = 4 + 48.
    CHECK(sizeof(Marker) == 12 + (4 + 4 * 12) + 4);
}
