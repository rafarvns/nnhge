// The opt-in operator new count (spec 038 FR-12, D71): nnh_add_game(... COUNT_NEW) links this file (the object library
// nnh_count_new), which replaces the global operator new and delete with malloc and free plus one note_new() per new.
// Debug and Development only: in Release it is empty and the program keeps the library's operators. A game with its own
// operator new doesn't use COUNT_NEW (two replacements would not link) and calls nnh::profile::note_new() from it.
// The aligned forms keep the library's own versions.

#include "nnh/build.hpp"

#if !defined(NNH_FLAVOR_RELEASE)

#include <cstdlib>
#include <new>

#include "measure/new_count.hpp"
#include "nnh/profile.hpp"

namespace {

/// The nothrow forms: null when the allocation can't be served, as the library's own.
void* counted_new_or_null(std::size_t size) noexcept {
    nnh::profile::note_new();
    return std::malloc(size == 0 ? 1 : size);
}

void* counted_new(std::size_t size) {
    void* p = counted_new_or_null(size);
    if (p == nullptr) std::abort(); // built without exceptions: no std::bad_alloc
    return p;
}

/// counting_new() is true from the start, before the first new.
struct Enable {
    Enable() { nnh::detail::new_count_enable(); }
};
const Enable g_enable;

} // namespace

void* operator new(std::size_t size) { return counted_new(size); }
void* operator new[](std::size_t size) { return counted_new(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return counted_new_or_null(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return counted_new_or_null(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

#endif
