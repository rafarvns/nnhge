// Frozen 1.x compatibility check (spec 034 FR-12; README.md): assets (spec 007, the stable part of
// <nnh/assets.hpp>), data assets (spec 014) and save data with versions (spec 027), written against
// docs/api/assets.md, data.md and saves.md. Compiled, never run.

#include <cstdint>
#include <nnh/assets.hpp>
#include <nnh/data.hpp>
#include <nnh/saves.hpp>

namespace compat_v1 {

enum class Element { Normal, Fire, Ice };
struct Stats {
    std::int32_t hp = 10;
    std::int32_t attack = 1;
};
struct Item;
struct Drop {
    nnh::data::Ref<Item> item;
    float chance = 1.0f;
};
struct Enemy {
    nnh::data::String<16> name;
    Stats stats;
    Element element = Element::Normal;
    nnh::data::TextureRef sprite;
    nnh::data::List<Drop, 4> drops;
};
struct Item {
    nnh::data::String<16> name;
    std::int32_t price = 10;
};

NNH_DATA_ENUM(Element, Normal, Fire, Ice);
NNH_DATA_STRUCT(Stats, NNH_DATA_FIELD(hp, .min = 1, .max = 9999, .required = true), NNH_DATA_FIELD(attack));
NNH_DATA_STRUCT(Drop, NNH_DATA_FIELD(item, .required = true), NNH_DATA_FIELD(chance, .min = 0, .max = 1));
NNH_DATA_TYPE(Enemy, "enemy", NNH_DATA_FIELD(name, .required = true), NNH_DATA_FIELD(stats),
              NNH_DATA_FIELD(element), NNH_DATA_FIELD(sprite), NNH_DATA_FIELD(drops));
NNH_DATA_TYPE(Item, "item", NNH_DATA_FIELD(name), NNH_DATA_FIELD(price, .min = 0));

struct Progress {
    nnh::data::String<24> name;
    std::uint16_t level = 1;
    std::uint64_t play_frames = 0;
};
NNH_SAVE_TYPE(Progress, "progress", NNH_SAVE_FIELD(name, 1), NNH_SAVE_FIELD(level, 2),
              NNH_SAVE_FIELD(play_frames, 5));

nnh::save::Buffer<Progress> g_buffer;

int read_assets() {
    unsigned char bytes[32] = {};
    int total = 0;
    if (nnh::assets::exists("levels/one.txt")) {
        const nnh::Result<std::size_t> n = nnh::assets::read("levels/one.txt", bytes, sizeof bytes);
        total += n.ok() ? static_cast<int>(n.value()) : 0;
    }
    (void)nnh::assets::size("levels/one.txt");
    return total;
}

int read_data() {
    Enemy goblin;
    if (!nnh::data::load("enemies/goblin", goblin).ok()) return 0;
    Item item;
    for (const Drop& d : goblin.drops) {
        if (nnh::data::load(d.item, item).ok()) (void)nnh::data::path(d.item);
    }
    (void)nnh::data::path(goblin.sprite);
    for (int i = 0; i < nnh::data::count<Enemy>(); ++i)
        (void)nnh::data::name<Enemy>(i);
    (void)nnh::data::find<Item>("items/potion");
    return goblin.stats.hp;
}

void save_progress(Progress& progress) {
    (void)nnh::save::store("slot1.sav", progress, g_buffer);
    if (auto r = nnh::save::load("slot1.sav", progress, g_buffer); !r) progress = Progress{};
    (void)nnh::save::exists("slot1.sav");
    (void)nnh::save::max_size<Progress>();
}

} // namespace compat_v1
