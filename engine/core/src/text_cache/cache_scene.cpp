// Scene-bound text caches (spec 039 FR-1, decision D30 unchanged): the block carries a scene attachment; right after the
// scene's on_exit() the cache is cleared (its handles go stale, its strips are freed from the next frame).

#include <cstddef>
#include <type_traits>

#include "text_cache/cache_block.hpp"

namespace nnh {
namespace detail {
namespace {

static_assert(std::is_standard_layout_v<TextCacheBlock>, "the attachment's block is found with offsetof");

void on_scene_hook(SceneAttachment& node, SceneHook hook) {
    if (hook != SceneHook::AfterExit) return;
    auto& b = *reinterpret_cast<TextCacheBlock*>(reinterpret_cast<unsigned char*>(&node) - offsetof(TextCacheBlock, attachment));
    cache_follow(b);
    cache_clear(b);
}

} // namespace

void cache_unbind(TextCacheBlock& b) {
    if (b.scene == nullptr) return;
    scene_detach(*b.scene, b.attachment);
    b.scene = nullptr;
}

} // namespace detail

void TextCache::bind(Scene& scene) {
    if (block_ == nullptr || block_->scene != nullptr) {
        detail::text_cache_misuse("TextCache::bind: an empty cache, or already bound (ignored)");
        return;
    }
    block_->attachment = detail::SceneAttachment{};
    block_->attachment.notify = &detail::on_scene_hook;
    block_->scene = &scene;
    detail::scene_attach(scene, block_->attachment);
}

void TextCache::unbind() {
    if (block_ != nullptr) detail::cache_unbind(*block_);
}

} // namespace nnh
