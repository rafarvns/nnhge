// Scene-bound queues (spec 036 FR-7, decision D30 unchanged): the block carries a scene attachment; the scene stack
// notifies it right before the scene's update() (one update()) and right after its on_exit() (a silent clear: the voice
// stops, no events).

#include <cstddef>
#include <type_traits>

#include "dialogue/queue_block.hpp"

namespace nnh {
namespace detail {
namespace {

static_assert(std::is_standard_layout_v<DialogueBlock>, "the attachment's block is found with offsetof");

DialogueBlock& block_of(SceneAttachment& node) {
    return *reinterpret_cast<DialogueBlock*>(reinterpret_cast<unsigned char*>(&node) - offsetof(DialogueBlock, attachment));
}

void on_scene_hook(SceneAttachment& node, SceneHook hook) {
    DialogueBlock& b = block_of(node);
    if (hook == SceneHook::BeforeUpdate) {
        queue_step(b);
        return;
    }
    // the scene left: nothing it said may still show or sound when it comes back
    const bool publish = b.publish;
    b.publish = false;
    if (b.showing) queue_end_shown(b, LineEnd::Cleared);
    queue_drop_waiting(b);
    b.breath_left = 0;
    b.paused = false;
    b.voice.set_paused(false);
    b.publish = publish;
}

} // namespace

void queue_unbind(DialogueBlock& b) {
    if (b.scene == nullptr) return;
    scene_detach(*b.scene, b.attachment);
    b.scene = nullptr;
}

} // namespace detail

void DialogueQueue::bind(Scene& scene) {
    if (block_ == nullptr || block_->scene != nullptr) {
        detail::dialogue_misuse("DialogueQueue::bind: an empty queue, or already bound (ignored)");
        return;
    }
    block_->attachment = detail::SceneAttachment{};
    block_->attachment.notify = &detail::on_scene_hook;
    block_->scene = &scene;
    detail::scene_attach(scene, block_->attachment);
}

void DialogueQueue::unbind() {
    if (block_ != nullptr) detail::queue_unbind(*block_);
}

} // namespace nnh
