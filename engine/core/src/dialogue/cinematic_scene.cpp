// A scene-bound cinematic mode (spec 036 FR-16, decision D30 unchanged): the mode keeps a scene attachment in its node
// bytes; the scene stack notifies it right before the scene's update() (one update()) and right after its on_exit()
// (the mode ends at once: inactive, no bars, the block lifted, CinematicEnded published).

#include <cstddef>
#include <new>
#include <type_traits>

#include "dialogue/cinematic_internal.hpp"
#include "dialogue/queue_block.hpp"
#include "scene/scene_attachments.hpp"

namespace nnh {
namespace {

static_assert(std::is_standard_layout_v<Cinematic>, "the attachment's mode is found with offsetof");

detail::SceneAttachment& node_of(unsigned char* storage) {
    return *std::launder(reinterpret_cast<detail::SceneAttachment*>(storage));
}

Cinematic& mode_of(detail::SceneAttachment& node) {
    return *reinterpret_cast<Cinematic*>(reinterpret_cast<unsigned char*>(&node) - CinematicAccess::node_offset());
}

void on_scene_hook(detail::SceneAttachment& node, detail::SceneHook hook) {
    Cinematic& c = mode_of(node);
    if (hook == detail::SceneHook::BeforeUpdate) {
        c.update();
    } else {
        CinematicAccess::end_now(c);
    }
}

} // namespace

std::size_t CinematicAccess::node_offset() { return offsetof(Cinematic, node_); }

void CinematicAccess::detach(Cinematic& c) {
    if (c.scene_ == nullptr) return;
    detail::scene_detach(*c.scene_, node_of(c.node_));
    c.scene_ = nullptr;
}

void Cinematic::bind(Scene& scene) {
    static_assert(sizeof(detail::SceneAttachment) <= sizeof(node_), "Cinematic::node_ must hold a SceneAttachment");
    if (scene_ != nullptr) {
        detail::dialogue_misuse("Cinematic::bind: already bound (ignored)");
        return;
    }
    auto* node = ::new (static_cast<void*>(node_)) detail::SceneAttachment{};
    node->notify = &on_scene_hook;
    scene_ = &scene;
    detail::scene_attach(scene, *node);
}

void Cinematic::unbind() { CinematicAccess::detach(*this); }

} // namespace nnh
