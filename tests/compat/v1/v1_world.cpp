// Frozen 1.x compatibility check (spec 034 FR-12; README.md): collision and queries (specs 012, 019),
// tilemaps (spec 012) and pathfinding (spec 025), written against docs/api/collision.md, tilemap.md and
// pathfinding.md. Compiled, never run.

#include <nnh/collision.hpp>
#include <nnh/gfx.hpp>
#include <nnh/pathfinding.hpp>
#include <nnh/tilemap.hpp>
#include <utility>

namespace compat_v1 {

namespace collision = nnh::collision;

constexpr int kW = 20, kH = 15;
collision::Cell g_level[kW * kH];

nnh::Vec2 move_player(nnh::Rect player, nnh::Rect coin, nnh::Vec2 velocity) {
    collision::Grid grid = collision::grid_view(g_level, kW, kH, 16, 16);
    grid.outside = collision::Cell::Solid;
    if (collision::overlaps(player, coin)) velocity.y = 0;
    const nnh::Vec2 push = collision::separation(player, coin);
    const collision::MoveResult moved = collision::move(grid, player, velocity, {.drop_through = false});
    const collision::Sides sides = collision::contacts(grid, player);
    collision::CellHit hits[8];
    const int n = collision::cells_touching(grid, player, hits, 8);
    collision::RayHit hit;
    if (collision::raycast(grid, {0, 0}, {100, 50}, hit)) velocity.x = 0;
    (void)collision::line_of_sight(grid, {0, 0}, {100, 50});
    (void)sides;
    return {moved.position.x + push.x + static_cast<float>(n), moved.position.y};
}

void build_map(const nnh::Texture& tiles) {
    auto made = nnh::Tilemap::create({.width = 40, .height = 15, .max_tile_layers = 2});
    if (!made) return;
    nnh::Tilemap map = std::move(made.value());
    (void)map.add_tileset({.texture = &tiles});
    const int ground = map.add_tile_layer({.name = "ground", .collision = true}).value();
    map.set_tile(ground, 3, 4, nnh::Tile{.id = 1});
    map.fill(ground, 0, 14, 40, 1, nnh::Tile{.id = 2});
    (void)map.tile(ground, 3, 4);
    (void)map.bounds();
    (void)collision::move(map.collision_grid(), {0, 0, 16, 16}, {1, 0});
    nnh::gfx::draw_tilemap(nnh::Screen::Top, map, {.map_layer = ground, .layer = 2});
    auto loaded = nnh::load_tilemap("levels/level1");
    if (loaded) nnh::gfx::draw_tilemap(nnh::Screen::Top, loaded.value());
}

int ground_cost(const void*, int, int) {
    return 1;
}

nnh::Vec2 find_path(const collision::Grid& grid, nnh::Vec2 hero, nnh::Vec2 goal) {
    auto made = nnh::PathMap::create(nnh::path_map_desc(grid));
    if (!made) return hero;
    nnh::PathMap map = std::move(made.value());
    map.sync(grid, {ground_cost, nullptr});
    nnh::PathSearcher searcher = std::move(nnh::PathSearcher::create(map.width(), map.height()).value());
    const nnh::PathResult r = searcher.find(map, map.cell_at(hero), map.cell_at(goal), {.partial = true});
    (void)r;
    nnh::CellPos cells[256];
    const int n = nnh::smooth_path(map, cells, searcher.path(cells, 256), cells, 256);
    nnh::Vec2 points[256];
    nnh::PathFollower follower;
    follower.reset(points, nnh::cells_to_points(map, cells, n, points, 256), 3.0f);
    return follower.target(hero);
}

} // namespace compat_v1
