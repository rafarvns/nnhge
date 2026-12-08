// The size limit of a data type (spec 042 FR-15, D73): checked with the rest of the schema by the build's schema step
// instead of a static_assert, so the message can give the struct's size, the limit and its three largest members.
// Pure.

#include <cstdio>

#include "data/schema_check.hpp"

namespace nnh::detail {
namespace {

/// The bytes a field takes inside its struct: one value, N values, or a List's count and N items.
std::size_t field_bytes(const FieldInfo& f) {
    const std::size_t values = static_cast<std::size_t>(f.stride) * (f.shape == FieldShape::One ? 1u : f.count);
    return f.shape == FieldShape::List ? f.items_offset + values : values;
}

} // namespace

int check_type_sizes(const DataRegistry& r, SchemaIssueSink sink, void* context) {
    int problems = 0;
    for (const TypeNode* n = r.types; n != nullptr; n = n->next) {
        const TypeInfo& t = *n->info;
        if (t.size <= data::kMaxStructBytes) continue; // 0 in tables read from a description
        int top[3] = {-1, -1, -1};
        for (int i = 0; i < t.field_count; ++i) { // the three largest, the first listed winning a tie
            int at = i;
            for (int k = 0; k < 3 && at >= 0; ++k) {
                if (top[k] < 0 || field_bytes(t.fields[at]) > field_bytes(t.fields[top[k]])) {
                    const int swap = top[k];
                    top[k] = at;
                    at = swap;
                }
            }
        }
        char members[256] = "";
        int used = 0;
        for (int k = 0; k < 3 && top[k] >= 0; ++k) {
            const FieldInfo& f = t.fields[top[k]];
            used += std::snprintf(members + used, sizeof members - static_cast<std::size_t>(used), "%s%.40s (%zu)",
                                  k > 0 ? ", " : "", f.name, field_bytes(f));
            if (used >= static_cast<int>(sizeof members)) break;
        }
        char message[400];
        std::snprintf(message, sizeof message,
                      "%s: type %s is %u bytes, over the limit of %zu (data::kMaxStructBytes); largest members: %s",
                      t.source, t.name, static_cast<unsigned>(t.size), data::kMaxStructBytes, members);
        if (sink != nullptr) sink(context, message);
        ++problems;
    }
    return problems;
}

} // namespace nnh::detail
