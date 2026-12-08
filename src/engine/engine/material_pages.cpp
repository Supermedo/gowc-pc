// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2 (moved from src/gow1/engine/material_pages.cpp,
// ): the materials' layer pages (class 8). GOW2 keeps the GS copies block in front of the table
// (MaterialPages, material_pages.h); its code is GOW1's over that layout and GOW2's material layout. Every
// material takes layer_count consecutive slots of a 0x400-slot page table (its first slot is the low 15
// bits of Material::flags). When a material is made or cloned (0x18b494, 0x18cea8: not decompiled yet)
// the layout is marked dirty, and the next class-8 update lays every page out again: five bands by the
// first layer's flag bits 32-36, packed from the top and the bottom, then each band split into kinds
// (Material::_3e) and the materials that share textures moved next to each other.
#include "gow1/engine/material_pages.h"

#include "gow1/engine/level_set.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/camera.h"
#include "gow1/render/material.h"
#include "gow1/render/view.h"

extern "C" gowc::u8 g_006a0fe4[8];   // the viewport list head {next, prev} (game_init.cpp)

namespace gowc::ps3std {
void qsort_wrap(void* base, u32 n, u32 width, int (*cmp)(const void*, const void*));   // 0x31e874
}

namespace gowc::engine {

MaterialPages g_material_pages;   // @gow1 006a1004 @gow2 007f2e6c

namespace {

using render::Material;

// first-layer flag bits
constexpr u64 kPagesFixed = 0x1400000000000000ull;   // keeps its page (bit 60 alone: the band's first slot)
constexpr u64 kPagesFixedFirst = 0x1000000000000000ull;

u64 first_layer_flags(const Material* m) { return u64(m->layers[0]->flags); }
s32 page_count(const Material* m) { return s16(m->layer_count); }
u16 page_of(const Material* m) { return u16(m->flags) & 0x7fff; }
void set_page(Material* m, u32 page) { m->flags = u16((u16(m->flags) & 0x8000) | page); }

Material* material_of(ObjLink* l) { return reinterpret_cast<Material*>(obj_from_active_link(l)); }

// @gow1 0018aef4 @gow2 002803c4  the pages of a sub-level's movable materials
u32 sub_pages(ObjClass* sub) {
    u32 n = 0;
    for (ObjLink* l = sub->active.get(); l; l = l->next.get()) {
        const Material* m = material_of(l);
        if (!(first_layer_flags(m) & kPagesFixed)) n += page_count(m);
    }
    return n;
}

// @gow1 0018af4c @gow2 0028041c
u32 level_pages(ObjClass* level) {
    u32 n = 0;
    for (ObjLink* l = level->active.get(); l; l = l->next.get()) n += sub_pages(sub_of_hdr(obj_from_active_link(l)));
    return n;
}

ObjClass* pages_base_level(ObjClass* set) { return base_level(set); }

// @gow1 0018afb8 @gow2 00280490
u32 set_pages(ObjClass* set) {
    ObjClass* base = pages_base_level(set);
    return base ? level_pages(base) : 0;
}

// @gow1 0018b014 @gow2 002804ec  each movable material into the table at its page
void sub_map_pages(ObjClass* sub) {
    for (ObjLink* l = sub->active.get(); l; l = l->next.get()) {
        Material* m = material_of(l);
        if (!(first_layer_flags(m) & kPagesFixed)) g_material_pages.slots[page_of(m)] = m;
    }
}

// @gow1 0018b068 @gow2 00280544
void level_map_pages(ObjClass* level) {
    for (ObjLink* l = level->active.get(); l; l = l->next.get()) sub_map_pages(sub_of_hdr(obj_from_active_link(l)));
}

// @gow1 0018b0c0 @gow2 0028059c  the table emptied and filled again by page (the base level is not checked for null)
void set_map_pages(ObjClass* set) {
    for (auto& s : g_material_pages.slots) s = nullptr;
    level_map_pages(pages_base_level(set));
}

// @gow1 0018b130 @gow2 00280610  each material into the table in list order from idx (the next free index back)
s32 sub_list(ObjClass* sub, s32 idx) {
    for (ObjLink* l = sub->active.get(); l; l = l->next.get()) g_material_pages.slots[idx++ & 0x7fff] = material_of(l);
    return idx;
}

// @gow1 0018b168 @gow2 0028064c  every material of the level into the table, in order (their count back)
s32 level_list(ObjClass* level) {
    s32 n = 0;
    for (ObjLink* l = level->active.get(); l; l = l->next.get()) n = sub_list(sub_of_hdr(obj_from_active_link(l)), n);
    return n;
}

// @gow1 0018b1e8 @gow2 002806c4  a fixed material inside a band goes to the band's first slot (bit 60) or the one after
void pin_fixed(ObjClass*, s32 n) {
    for (s32 i = 0; i < n; ++i) {
        Material* m = g_material_pages.slots[i].get();
        const u64 f = first_layer_flags(m);
        if (!(f & kPagesFixed)) continue;
        const u32 page = page_of(m);
        for (const PageBand& b : g_material_pages.bands) {
            if (page < u32(b.w[0])) continue;
            if (u32(b.w[7]) >= page) {
                m->_3e = 0;
                m->flags = u16((f & kPagesFixedFirst) ? u32(b.w[0]) : u32(b.w[0]) + 1);
                break;
            }
        }
    }
}

// @gow1 0018b2ac @gow2 00280788  the first n listed materials: those with a hi bit go down from *hi (and get kind), those
// with a lo bit up from *lo; a fixed one takes the place without moving it
void place_band(ObjClass*, u16* lo, u16* hi, u64 hi_bits, u64 lo_bits, u16 kind, s32 n) {
    for (s32 i = 0; i < n; ++i) {
        Material* m = g_material_pages.slots[i].get();
        const u64 f = first_layer_flags(m);
        if (f & hi_bits) {
            if (!(f & kPagesFixed)) *hi = u16(*hi - page_count(m));
            m->_3e = kind;
            set_page(m, *hi);
        } else if (f & lo_bits) {
            set_page(m, *lo);
            if (!(f & kPagesFixed)) *lo = u16(*lo + page_count(m));
        }
    }
}

// @gow1 0018b38c @gow2 0028087c  the same over the table's scan range by page, for the materials inside [*lo, *hi) as
// they were on entry
void place_range(ObjClass*, u16* lo, u16* hi, u64 hi_bits, u64 lo_bits, u16 kind) {
    const s32 lo0 = *lo, hi0 = *hi;
    for (s32 i = s32(u32(g_material_pages.scan_begin)); i < s32(u32(g_material_pages.scan_end));) {
        Material* m = g_material_pages.slots[i].get();
        const s32 page = page_of(m);
        const s32 size = page_count(m);
        if (lo0 <= page && page < hi0) {
            const u64 f = first_layer_flags(m);
            if (f & hi_bits) {
                *hi = u16(*hi - size);
                m->_3e = kind;
                set_page(m, *hi);
            } else if (f & lo_bits) {
                set_page(m, *lo);
                *lo = u16(*lo + size);
            }
        }
        i += size;
    }
}

// a material and the texture groups (texture +0x10) of its first two layers
struct PackEntry {
    bep<Material> m;
    be<u32> group[2];
};
GOWC_SIZE(PackEntry, 0xc);

// @gow1 0018b1d4 @gow2 002806b0
int pack_entry_compare(const void* a, const void* b) {
    return s32(addr_of(static_cast<const PackEntry*>(a)->m.get()) - addr_of(static_cast<const PackEntry*>(b)->m.get()));
}

// @gow1 0018b674 @gow2 00280b6c  the materials in pages [from, to): taken out of the table, sorted by address, each one
// followed by the next that shares a texture group with it, and put back one after another from `from`
void pack_range(ObjClass*, u32 from, u32 to) {
    if (from >= to) return;
    PackEntry buf[0x400];   // (PS3: 0x3000 bytes of stack, unchecked)
    PackEntry* e = buf;
    for (u32 i = from; i != to; ++i) {
        const u32 idx = i & 0x7fff;
        Material* m = g_material_pages.slots[idx].get();
        if (!m) continue;
        e->group[0] = 0;
        e->m = m;
        e->group[1] = 0;
        const s32 n = page_count(m);
        const u32 layers = (u32(n) > 2) ? 2 : u32(n);
        for (u32 j = 0; j < layers; ++j) {
            const u32 tex = m->layers[j]->texture;
            if (tex) e->group[j] = *ptr<be<u32>>(tex + 0x10);
        }
        ++e;
        g_material_pages.slots[idx] = nullptr;
    }
    const u32 count = u32(e - buf);
    if (count == 0) return;
    ps3std::qsort_wrap(buf, count, sizeof(PackEntry), pack_entry_compare);
    const u32 last = count - 1;
    for (u32 k = 0; k < last;) {
        const u32 a = buf[k].group[0], b = buf[k].group[1];
        if ((a | b) == 0 || count <= k + 1) {
            k = k + 1;
            continue;
        }
        u32 j = k + 1;
        for (; j < count; ++j) {
            const u32 c = buf[j].group[0], d = buf[j].group[1];
            if ((a && ((c && a == c) || (d && a == d))) || (b && ((c && b == c) || (d && b == d)))) break;
        }
        if (j == count) {
            k = k + 1;
            continue;
        }
        if (j != k + 1) {
            const PackEntry t = buf[k + 1];
            buf[k + 1] = buf[j];
            buf[j] = t;
        }
        k = k + 2;
    }
    u32 page = from;
    for (u32 i = 0; i < count; ++i) {
        Material* m = buf[i].m.get();
        set_page(m, page);
        g_material_pages.slots[page & 0x7fff] = m;
        page += page_count(m);
    }
}

}  // namespace

// @gow1 0018a670 @gow2 0027f8e4  the first view of the viewport list (12-byte links {next, prev, view}) that is on
// (+0x3a8; null when none is)
render::View* first_live_view() {
    const u32 head = addr_of(g_006a0fe4);
    for (u32 l = u32(*ptr<be<u32>>(head)); l != head; l = u32(*ptr<be<u32>>(l))) {
        auto* v = ptr<render::View>(u32(*ptr<be<u32>>(l + 8)));
        if (u32(v->_3a8) != 0) return v;
    }
    return nullptr;
}

// @gow1 0038c0cc @gow2 00424420  class 8's update_all: the page layout when dirty, then the default level's
void c8_set_update_all(ObjClass* set) {
    if (u32(g_material_pages.dirty) != 0) {
        material_pages_layout(set);
        g_material_pages.dirty = 0;
    }
    ObjClass* l = pages_base_level(set);
    l->vt->update_all(l);
}

// @gow1 0018b9a0 @gow2 00280ea4
void material_pages_layout(ObjClass* set) {
    ObjClass* base = pages_base_level(set);
    if (!base) return;
    const s32 n = level_list(base);
    MaterialPages& p = g_material_pages;
    PageBand* b = p.bands;
    const u32 total = set_pages(set);
    // the bands from the top: 4 (bit 36 down, bit 32-35 up), 3 (bit 35 / 32-34), 2, 1; band 0 below them
    u16 lo = 2, hi = u16(total + 10);
    b[4].w[7] = hi;
    b[0].w[0] = 0;
    static constexpr u64 k_bands[4][2] = {{0x1000000000ull, 0xf00000000ull},
                                          {0x800000000ull, 0x700000000ull},
                                          {0x400000000ull, 0x300000000ull},
                                          {0x200000000ull, 0x100000000ull}};
    for (s32 i = 0; i < 4; ++i) {
        place_band(set, &lo, &hi, k_bands[i][0], k_bands[i][1], 1, n);
        hi = u16(hi - 2);
        b[3 - i].w[7] = hi;
        b[4 - i].w[0] = hi;
        lo = 2;
    }
    pin_fixed(set, n);
    set_map_pages(set);
    // each band split by kind: w1..w6 its sub-boundaries
    for (PageBand* r = b; r != b + 5; ++r) {
        lo = u16(u32(r->w[0]) + 2);
        p.scan_end = u16(u32(r->w[7]));
        p.scan_begin = lo;
        hi = u16(u32(r->w[7]));
        place_range(set, &lo, &hi, 0x000001000a000000ull, 0xffffffffull, 1);
        r->w[2] = hi;
        lo = u16(u32(r->w[0]) + 2);
        place_range(set, &lo, &hi, 0x400, 0xffffffffull, 1);
        r->w[1] = hi;
        lo = u16(u32(r->w[2]));
        hi = u16(u32(r->w[7]));
        place_range(set, &lo, &hi, 0x0a000400, 0xffffffffull, 1);
        r->w[3] = hi;
        lo = hi;
        hi = u16(u32(r->w[7]));
        place_range(set, &lo, &hi, 0x0a000000, 0x400, 2);
        r->w[4] = hi;
        lo = hi;
        hi = u16(u32(r->w[7]));
        place_range(set, &lo, &hi, 0x08000000, 0x02000000, 3);
        r->w[5] = hi;
        lo = hi;
        hi = u16(u32(r->w[7]));
        place_range(set, &lo, &hi, 0x08000000, 0x02000000, 4);
        r->w[6] = hi;
    }
    set_map_pages(set);
    for (PageBand* r = b; r != b + 5; ++r) {
        pack_range(set, u32(r->w[0]) + 2, r->w[1]);
        pack_range(set, r->w[1], r->w[2]);
        pack_range(set, r->w[2], r->w[3]);
        pack_range(set, r->w[3], r->w[4]);
        pack_range(set, r->w[1], r->w[4]);
        pack_range(set, r->w[4], r->w[5]);
        pack_range(set, r->w[5], r->w[6]);
        pack_range(set, r->w[6], r->w[7]);
    }
}

}  // namespace gowc::engine
