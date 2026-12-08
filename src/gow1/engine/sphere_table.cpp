// SuperMedo God of War Collection PC - decompiled GOW1: sphere tables (see sphere_table.h).
#include "gow1/engine/sphere_table.h"

#include <cmath>

#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {
// the PS3 squares dy, then adds dx*dx and dz*dz with fused multiply-adds (fmadds)
inline f32 dist2(f32 dx, f32 dy, f32 dz) { return std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)); }
}  // namespace

// @gow1 001b63e4 @gow2 002aa13c
void sphere_table_clear(SphereTable* t) { t->used = 0; }

// @gow1 001b63f0 @gow2 002aa148  (no capacity check)
void sphere_table_add(SphereTable* t, const Vec4& sphere, u32 owner, u32 collides_with) {
    SphereEntry& e = t->entries.get()[s32(t->used)];
    e.sphere.x = f32(sphere.x);
    e.collides_with = collides_with;
    e.sphere.y = f32(sphere.y);
    e.sphere.z = f32(sphere.z);
    e.sphere.w = f32(sphere.w);
    e.owner = owner;
    t->used = s32(t->used) + 1;
}

// @gow1 001b644c @gow2 002aa1a4  the owners of the entries that overlap `sphere`, at most `max`
s32 sphere_table_query(SphereTable* t, const Vec4& sphere, be<u32>* out, s32 max) {
    const f32 x = sphere.x, y = sphere.y, z = sphere.z, r = sphere.w;
    s32 n = 0;
    for (s32 i = 0; i < s32(t->used); ++i) {
        const SphereEntry& e = t->entries.get()[i];
        const f32 rr = r + f32(e.sphere.w);
        if (dist2(x - f32(e.sphere.x), y - f32(e.sphere.y), z - f32(e.sphere.z)) < rr * rr) {
            if (n >= max) return n;
            out[n++] = u32(e.owner);
        }
    }
    return n;
}

// @gow1 001b6760 @gow2 002aa4b8
s32 sphere_table_query_masked(SphereTable* t, const Vec4& sphere, be<u32>* out, s32 max, const be<u32>* mask) {
    const u32 m = *mask;
    const f32 x = sphere.x, y = sphere.y, z = sphere.z, r = sphere.w;
    if (m == 0) sphere_table_query(t, sphere, out, max);   // (its count is not kept)
    s32 n = 0;
    for (s32 i = 0; i < s32(t->used); ++i) {
        const SphereEntry& e = t->entries.get()[i];
        if (!(m & u32(e.collides_with))) continue;
        const f32 dy = y - f32(e.sphere.y);
        const f32 dx = x - f32(e.sphere.x);
        const f32 dz = z - f32(e.sphere.z);
        const f32 rr = r + f32(e.sphere.w);
        const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (!(d2 < rr * rr)) continue;
        if (max <= n) return n;
        out[n++] = u32(e.owner);
    }
    return n;
}

// @gow1 001b64f8 @gow2 002aa250 @gow1 001b6520 @gow2 002aa278
void sphere_table_free(SphereTable* t) { mem::free(t->entries.get()); }

// @gow1 001b65b4 @gow2 002aa30c  every overlapping pair whose masks match (either way) as two owner words; `max_words`
// counts words. First each entry's category is taken from its owner (owner+0x20 when owner+0x28 is set).
s32 sphere_table_find_pairs(SphereTable* t, be<u32>* out, s32 max_words) {
    for (s32 i = 0; i < s32(t->used); ++i) {
        SphereEntry& e = t->entries.get()[i];
        const u8* owner = ptr<u8>(u32(e.owner));
        u32 category = 0;
        if (u32(*reinterpret_cast<const be<u32>*>(owner + 0x28)) != 0)
            category = *reinterpret_cast<const be<u32>*>(owner + 0x20);
        e.category = category;
    }
    s32 n = 0;
    for (s32 i = 0; i < s32(t->used); ++i) {
        const SphereEntry& a = t->entries.get()[i];
        const u32 a_category = a.category, a_wants = a.collides_with;
        for (s32 j = i + 1; j < s32(t->used); ++j) {
            const SphereEntry& b = t->entries.get()[j];
            if ((a_category & u32(b.collides_with)) == 0 && (a_wants & u32(b.category)) == 0) continue;
            const f32 rr = f32(a.sphere.w) + f32(b.sphere.w);
            if (!(dist2(f32(a.sphere.x) - f32(b.sphere.x), f32(a.sphere.y) - f32(b.sphere.y),
                        f32(a.sphere.z) - f32(b.sphere.z)) < rr * rr))
                continue;
            if (n + 1 >= max_words) return n;
            out[n] = u32(a.owner);
            out[n + 1] = u32(b.owner);
            n += 2;
        }
    }
    return n;
}

// @gow1 001b68bc @gow2 002aa614 @gow1 001b6548 @gow2 002aa2a0  (the name is not used)
void sphere_table_init(SphereTable* t, const char*, u32 capacity) {
    t->capacity = capacity;
    t->entries = static_cast<SphereEntry*>(mem::heap_alloc(mem::heap_current(), capacity * 0x1c, 0x10));
    t->used = 0;
}

}  // namespace gowc::engine
