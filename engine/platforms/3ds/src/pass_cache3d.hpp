#pragma once
// The 3DS 3D pass's record of the per-draw GPU state it last sent (pass3d_3ds.cpp; spec 026, optimisation round of
// 026a). Each piece is sent the first time in a pass and again only when it changes, so a run of draws of one mesh and
// one material sends only its matrices and the draw: the vertex buffer (citro3d rewrites 40 command words for it on
// every C3D_GetBufInfo), the uv decode and colour scale uniforms (8 words together, so the matrices' upload stays one
// run; 12 with spec 040's fade) and the texture (C3D_TexBind makes citro3d set the unit again and clear the GPU's texture cache). Reset at the
// start of every pass: citro2d changes the same state between passes. The fixed attributes are not cached: they are
// sent with every layout change (fixed_attribute_slots, FB-053). The attribute layout's helpers live here too: the
// fixed slots and the vertex buffer's components with their padding (vertex_buffer_layout). Pure (no citro3d), tested
// on the PC (tests/platform_3ds/test_pass_cache3d.cpp).

#include <cstdint>
#include <cstring>

namespace nnh::platform::ctr {

/// The attribute slots holding the fixed uv and the fixed colour in a mesh layout (flags: uv = 1, colour = 2), −1 when
/// the layout loads that attribute from the vertex buffer. C3D_FixedAttribSet takes a slot — the attribute's place in
/// the layout (video3d_3ds.cpp layout(): loaders position, normal, [uv], [colour], then the fixed uv, the fixed colour)
/// — not the shader's input register. A slot that is a loader in one layout loses its fixed value on the PICA200, so
/// the pass sends both values again whenever the layout changes (FB-053: a uv + colour mesh drawn between two meshes
/// without colours left the second one reading garbage).
/// The vertex buffer loaders of a mesh layout (flags: uv = 1, colour = 2): position and normal, then uv, then colour.
constexpr int loader_count(std::uint8_t flags) {
    return 2 + ((flags & 1) != 0 ? 1 : 0) + ((flags & 2) != 0 ? 1 : 0);
}

struct FixedSlots {
    int uv = -1;
    int colour = -1;
};

constexpr FixedSlots fixed_attribute_slots(std::uint8_t flags) {
    FixedSlots s;
    int next = loader_count(flags); // the fixed slots come after the loaders
    if ((flags & 1) == 0) s.uv = next++;
    if ((flags & 2) == 0) s.colour = next;
    return s;
}

/// The floats of the per-draw constants run (uvDecode, colorScale, fade: three vec4 uniforms).
inline constexpr int kPassConstants = 12;

/// The vertex buffer's components for BufInfo_Add: the layout's loaders in slot order (position, normal, [uv],
/// [colour]: 12, 16 or 20 bytes), then padding for the bytes of the vertex it doesn't read (a mesh with colours drawn
/// with vertex_colors = false skips its last 4). On the PICA200 the components must fill the stride: without the
/// padding component (0xC = 4 bytes ... 0xF = 16) the Old 3DS drew nothing (models probe "layouts", layout 0).
struct VertexBufferLayout {
    int count = 0;                 ///< components, padding included
    std::uint64_t permutation = 0; ///< one nibble per component, first in the lowest
};

constexpr VertexBufferLayout vertex_buffer_layout(std::uint8_t flags, int stride) {
    VertexBufferLayout l;
    l.count = loader_count(flags);
    for (int i = 0; i < l.count; ++i) l.permutation |= static_cast<std::uint64_t>(i) << (4 * i);
    const int read = 12 + 4 * (l.count - 2); // position 8, normal 4, uv 4, colour 4
    // The vertex format keeps every attribute 4-aligned, so the bytes skipped are a multiple of 4; any other count
    // names no padding component and gets none (the test's static_asserts pin every layout the meshes can have).
    for (int pad = stride - read; pad >= 4 && pad % 4 == 0; pad -= 16) {
        const int bytes = pad < 16 ? pad : 16;
        l.permutation |= static_cast<std::uint64_t>(0xB + bytes / 4) << (4 * l.count++);
    }
    return l;
}

class PassCache3D {
public:
    /// Forgets everything: the next request of each kind is sent.
    void reset() { *this = PassCache3D{}; }

    /// The vertex buffer of `mesh` read with the attribute `layout`: true = bind it (first, or either changed).
    bool vertex_buffer(std::uintptr_t mesh, std::uint8_t layout) {
        if (has_buffer_ && mesh == mesh_ && layout == layout_) return false;
        has_buffer_ = true, mesh_ = mesh, layout_ = layout;
        return true;
    }

    /// The per-draw constants other than the matrices (uv scale and offset, base colour, the fade pairs of spec 040:
    /// kPassConstants floats, one uniform run): true = upload (first, or any bit changed — compared as bits, so the
    /// GPU always holds exactly what the draw asked for).
    bool constants(const float values[kPassConstants]) {
        if (has_constants_ && std::memcmp(values, constants_, sizeof constants_) == 0) return false;
        has_constants_ = true;
        std::memcpy(constants_, values, sizeof constants_);
        return true;
    }

    /// A texture with its sampling parameters (filter and wraps, packed by the caller): true = set them and bind.
    bool texture(std::uintptr_t texture, std::uint32_t params) {
        if (has_texture_ && texture == texture_ && params == params_) return false;
        has_texture_ = true, texture_ = texture, params_ = params;
        return true;
    }

private:
    std::uintptr_t mesh_ = 0;
    std::uintptr_t texture_ = 0;
    std::uint32_t params_ = 0;
    float constants_[kPassConstants] = {};
    std::uint8_t layout_ = 0;
    bool has_buffer_ = false;
    bool has_constants_ = false;
    bool has_texture_ = false;
};

} // namespace nnh::platform::ctr
