// Vec3 fields and mesh references in nnh-assetc (spec 042 FR-13, FR-14, AC-8): `at = [40, 10, -400]` converts and
// loads with the expected bits (one value and a list), each component is checked against the field's range with
// `file:line`, a wrong shape is refused, `model = "models/drone"` is collected as a mesh reference, and the index
// checks it against the models in the assets ("did you mean"), writing version 2 with a mesh group.

#include <string>

#include "convert_fixture.hpp"
#include "data/index_format.hpp"
#include "data/index_validate.hpp"
#include "data/schema_registry.hpp"
#include "data_index_build.hpp"
#include "data_refs.hpp"
#include "nnh/data.hpp"
#include "nnh/detail/name_hash.hpp"
#include "nnh/math3d.hpp"
#include "test.hpp"

using convert_test::convert;
using convert_test::load_compiled;
using nnh::Vec3;
using nnh::assetc::DataReference;
using nnh::assetc::IndexInput;
using nnh::assetc::IndexModel;
using nnh::assetc::RefsFile;
using nnh::detail::FieldInfo;
using nnh::detail::FieldKind;
using nnh::detail::TypeInfo;
namespace data = nnh::data;

namespace {

struct Course {
    Vec3 at{};
    data::List<Vec3, 8> points;
    data::MeshRef model;
};
struct CourseFields {
    using Self = Course;
    static constexpr FieldInfo list[] = {NNH_DATA_FIELD(at, .min = -1000, .max = 1000), NNH_DATA_FIELD(points),
                                         NNH_DATA_FIELD(model)};
};
constexpr TypeInfo kCourse = nnh::detail::make_type<Course>("Course", "course", "c.cpp", CourseFields::list);

struct Registry {
    nnh::detail::DataRegistry registry;
    nnh::detail::TypeNode node{&kCourse, nullptr};
    Registry() { add_type(registry, node); }
};

const Registry& local() {
    static const Registry r;
    return r;
}

std::string problems(const std::string& text) {
    const auto r = convert(text, "course", convert_test::schema_of(local().registry));
    return r.ok ? "ok" : r.problems;
}

RefsFile course(const std::string& model) {
    RefsFile f;
    f.data = true;
    f.name = "levels/one";
    f.key = "course";
    f.size = 40;
    DataReference r;
    r.line = 3;
    r.kind = FieldKind::MeshRef;
    r.field = "model";
    r.path = model;
    f.references.push_back(r);
    return f;
}

IndexInput index_input(const RefsFile& f) {
    IndexInput in;
    in.schema = &convert_test::schema_of(local().registry);
    in.assets = {"models/drone.nnhmesh", "models/ship.nnhmesh", "art/drone.png", "levels/one.course"};
    in.data = {f};
    return in;
}

} // namespace

NNH_TEST(data_vec3_converts_and_loads_its_bits) {
    const auto r = convert("at = [40, 10.25, -400]\npoints = [[0, 0, 0], [1.5, -2, 3e2]]\nmodel = \"models/drone\"\n",
                           "course", convert_test::schema_of(local().registry));
    CHECK(r.ok && r.problems.empty());
    Course c;
    CHECK(load_compiled(r.data.bytes, c, local().registry));
    CHECK(c.at == (Vec3{40, 10.25f, -400}));
    CHECK(c.points.size() == 2 && c.points.begin()[1] == (Vec3{1.5f, -2, 300}));
    CHECK(c.model.id == nnh::detail::fnv1a32("models/drone"));
    CHECK(r.data.references.size() == 1 && r.data.references[0].kind == FieldKind::MeshRef &&
          r.data.references[0].line == 3 && r.data.references[0].path == "models/drone");
}

NNH_TEST(data_vec3_component_out_of_range) {
    CHECK(problems("at = [40, 1001, 0]\n") == "f:1: at.y: 1001 is out of range: from -1000 to 1000\n");
    CHECK(problems("\nat = [-1000.5, 0, 0]\n") == "f:2: at.x: -1000.5 is out of range: from -1000 to 1000\n");
    CHECK(problems("at = [1000, -1000, 0]\n") == "ok"); // the bounds belong to the range
}

NNH_TEST(data_vec3_wrong_shape) {
    CHECK(problems("at = [1, 2]\n") == "f:1: at: expected [x, y, z]\n");
    CHECK(problems("at = [1, 2, \"z\"]\n") == "f:1: at: expected [x, y, z]\n");
    CHECK(problems("at = 4\n") == "f:1: at: expected [x, y, z]\n");
    CHECK(problems("points = [[1, 2, 3], [4, 5]]\n") == "f:1: points[1]: expected [x, y, z]\n");
    CHECK(problems("model = 3\n") == "f:1: model: expected a path in quotes, found an integer\n");
}

NNH_TEST(data_mesh_ref_round_trips_its_sidecar) {
    const auto r = convert("model = \"models/drone\"\n", "course", convert_test::schema_of(local().registry));
    const std::string text = nnh::assetc::refs_text("levels/one", "course", 40, r.data.references);
    CHECK(text.find("ref 1 mesh - model models/drone\n") != std::string::npos);
    nnh::assetc::RefsFile back;
    std::string error;
    CHECK(nnh::assetc::read_refs(text, back, error));
    CHECK(back.references.size() == 1 && back.references[0].kind == FieldKind::MeshRef);
}

NNH_TEST(data_mesh_ref_unknown_model_did_you_mean) {
    IndexModel m;
    std::string errors;
    CHECK(!nnh::assetc::build_index(index_input(course("models/dronee")), m, errors));
    CHECK(errors == "assets/levels/one.course:3: model: no model 'models/dronee' (no file "
                    "assets/models/dronee.gltf or .glb; did you mean 'models/drone'?)\n");
}

NNH_TEST(data_mesh_ref_is_an_image_not_a_model) {
    IndexModel m;
    std::string errors;
    CHECK(!nnh::assetc::build_index(index_input(course("art/drone")), m, errors));
    CHECK(errors == "assets/levels/one.course:3: model: 'art/drone' is an image, not a model\n");
}

NNH_TEST(data_mesh_ref_index_has_a_mesh_group) {
    IndexModel m;
    std::string errors;
    CHECK(nnh::assetc::build_index(index_input(course("models/ship")), m, errors));
    CHECK(m.media[3] == std::vector<std::string>{"models/ship"});
    std::string problem;
    const std::vector<std::uint8_t> file = nnh::assetc::write_index(m, problem);
    CHECK(problem.empty() && nnh::detail::validate_index(file.data(), file.size()).ok());
    CHECK(file[nnh::detail::idxfmt::kVersionAt] == 2);
    const nnh::detail::IndexView view{file.data()};
    CHECK(view.find(nnh::detail::idxfmt::Group::Mesh, nnh::detail::fnv1a32("models/ship")) >= 0);
    // Without a model reference the index keeps version 1.
    IndexModel none;
    none.types = m.types;
    const std::vector<std::uint8_t> v1 = nnh::assetc::write_index(none, problem);
    CHECK(problem.empty() && v1[nnh::detail::idxfmt::kVersionAt] == 1);
}
