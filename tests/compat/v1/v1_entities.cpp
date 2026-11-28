// Frozen 1.x compatibility check (spec 034 FR-12; README.md): object pools and entities (spec 020), prefabs
// (spec 021), the scene tree and 2D transforms (spec 022), written against docs/api/pool.md, entities.md,
// prefabs.md, hierarchy.md and transform.md. Compiled, never run.

#include <nnh/collision.hpp>
#include <nnh/entities.hpp>
#include <nnh/gfx.hpp>
#include <nnh/hierarchy.hpp>
#include <nnh/pool.hpp>
#include <nnh/prefabs.hpp>
#include <nnh/scene.hpp>
#include <nnh/transform.hpp>
#include <utility>

namespace compat_v1 {

struct Bullet {
    nnh::Vec2 position{};
    nnh::Vec2 velocity{};
};
struct Body {
    nnh::Rect box{};
    nnh::collision::Layers layers = nnh::collision::kNoLayers;
};
struct Coin {
    int value = 1;
};
constexpr nnh::Tag kEnemy = nnh::tag("enemy");
constexpr nnh::Tag kCoin = nnh::tag("coin");
static_assert(nnh::tags_distinct(kEnemy, kCoin));

class Level final : public nnh::Scene {
  public:
    Level() {
        const nnh::ComponentDesc kinds[] = {
            nnh::component<Body>(64, [](nnh::World& w, nnh::Entity, Body&) { (void)w.clearing(); }),
            nnh::component<Coin>(64), nnh::node_component(64)};
        world_ = std::move(nnh::World::create({.max_entities = 64}, kinds).value());
        world_.bind(*this);
    }
    void update() override {
        if (bullets_.count() < bullets_.capacity()) bullets_.acquire({{1, 2}, {0, -3}});
        for (auto [h, b] : bullets_.items()) {
            b.position = b.position + b.velocity;
            if (b.position.y < 0) bullets_.release(h);
        }
        const nnh::Entity e = world_.spawn();
        world_.add<Body>(e, {{40, 40, 16, 16}, nnh::collision::kDefaultLayer});
        world_.add_tag(e, kEnemy);
        if (world_.has<Body>(e)) world_.get<Body>(e)->box.x += 1;
        world_.each<Body>([](nnh::Entity, Body& b) { b.box.y += 1; });
        (void)world_.first(kEnemy);
        world_.destroy(e);
    }

  private:
    nnh::Pool<Bullet, 32> bullets_{*this};
    nnh::World world_;
};

void use_prefabs(nnh::World& world) {
    auto made = nnh::PrefabLibrary::create({.max_prefabs = 16, .max_entries = 32, .value_bytes = 512});
    if (!made) return;
    nnh::PrefabLibrary prefabs = std::move(made.value());
    const nnh::Prefab coin = prefabs
                                 .add("coin",
                                      {.tags = {kCoin},
                                       .place = nnh::place(&Body::box),
                                       .on_spawn = [](nnh::World& w, nnh::Entity e,
                                                      const nnh::SpawnInfo&) { w.get<Coin>(e)->value = 2; }},
                                      Body{{0, 0, 12, 12}, nnh::collision::kDefaultLayer}, Coin{1})
                                 .value();
    (void)prefabs.spawn(world, coin, {100, 60});
    (void)prefabs.spawn_with(world, coin, {10, 10}, Coin{5});
    (void)prefabs.find("coin");
}

nnh::Vec2 use_tree(nnh::World& world, const nnh::Texture& texture) {
    nnh::Hierarchy tree(world);
    const nnh::Entity ship = world.spawn(), gun = world.spawn();
    world.add<nnh::Node>(ship, nnh::Node({.position = {100, 60}}));
    world.add<nnh::Node>(gun, nnh::Node({.position = {12, -4}}));
    tree.attach(gun, ship, nnh::Reparent::KeepLocal);
    tree.local(ship)->rotation += 0.05f;
    tree.propagate();
    const nnh::Transform2D local{.position = {100, 60}, .rotation = nnh::kQuarterTurn};
    const nnh::WorldTransform2D world_t =
        nnh::compose(nnh::to_world(local), nnh::Transform2D{.position = {12, -4}});
    nnh::gfx::draw(nnh::Screen::Top, texture, world_t, {.pivot = {8, 8}});
    return nnh::transform_point(world_t.map, {10, 0});
}

} // namespace compat_v1
