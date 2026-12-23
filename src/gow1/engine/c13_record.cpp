// SuperMedo God of War Collection PC - decompiled GOW1: class 19's level records (slot 28 of 0x4d5da8).
// The payload is a PS2-endian shape: ObjDefSrc header, a name, counts, eight 4x2 halfword blocks, then
// a variable tail. The loader byte-swaps it, transposes those blocks, and builds a 0x7c-byte object.
#include <cstring>
#include <utility>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" gowc::u8 g_006d0a2c[];

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap16s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap16(p + i * 2);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}

// 8 halfwords [0,1,2,3,4,5,6,7] -> [0,2,4,6,1,3,5,7] (4x2 transpose)
void shuffle8(u8* p) {
    u16 t[8];
    std::memcpy(t, p, 16);
    const u16 o[8] = {t[0], t[2], t[4], t[6], t[1], t[3], t[5], t[7]};
    std::memcpy(p, o, 16);
}

struct LinkRing {
    bep<LinkRing> next, prev;
    bep<void> item;
};

}  // namespace


// @gow1 00195c4c @gow1 00196d74
// @lib gow1 0031c028 memcpy
// @lib gow1 00323d20 strcpy
// @lib gow1 00323bcc strcmp
void c13_obj_construct(C13Obj* o, u8* p) {
    auto* ring = static_cast<LinkRing*>(mem::pool_alloc(link_pool()));
    ring->next = ring;
    ring->prev = ring;
    ring->item = link_pool();
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), addr_of(ring));
    heap_array_init(&o->class8, &g_class8_array_vt, 1);
    o->_40 = *reinterpret_cast<be<u32>*>(p + 0x6c);
    o->_44 = f32(*reinterpret_cast<be<f32>*>(p + 0x70));
    o->_48 = *reinterpret_cast<be<u32>*>(p + 0x74);
    o->fade_near = f32(*reinterpret_cast<be<f32>*>(p + 0x78));
    o->fade_far = f32(*reinterpret_cast<be<f32>*>(p + 0x7c));
    o->flags = *reinterpret_cast<be<u32>*>(p + 0x80);
    o->_5c = *reinterpret_cast<be<u32>*>(p + 0x8c);
    o->_60 = *reinterpret_cast<be<u32>*>(p + 0x90);
    o->_64 = *reinterpret_cast<be<u32>*>(p + 0x94);
    void* level = ptr<void>(world_class()->vt->slot_48(world_class()));
    o->level = level;
    o->_74 = 0;
    o->scale = 1.0f;
    // (issue #118) the PS3 strcpy: a 24-character name (64 in 9 levels, particleFireHeat0Shape20 ...) fills name[0x18]
    // and the copy goes on into _40.. with the record's +0x6c.. bytes up to their first 0, the same bytes just stored
    // there. Copied through the object's bytes (name at +0x28), so the native Linux build's fortified strcpy does
    // not stop the game on it.
    {
        const char* src = reinterpret_cast<const char*>(p + 0x54);
        std::memcpy(reinterpret_cast<u8*>(o) + 0x28, src, std::strlen(src) + 1);
    }
    auto* w = static_cast<WorldLevel*>(level);
    const char* wad = w->def->name;
    if (sdk::stricmp(wad, "WAD_pand02a") == 0 && std::strcmp(o->name, "stairPart0Shape1") == 0) {
        o->scale = 0.5f;
    } else if ((sdk::stricmp(wad, "WAD_pand01bb") == 0 && std::strcmp(o->name, "dustShape") == 0) ||
               (sdk::stricmp(wad, "WAD_pand00b") == 0 && std::strcmp(o->name, "dustShape") == 0)) {
        o->scale = 0.7f;
    } else if (sdk::stricmp(wad, "WAD_dest01") == 0 && std::strcmp(o->name, "dustShape") == 0) {
        o->scale = 0.65f;
    }
    const u32 size = u32(*reinterpret_cast<be<u32>*>(p + 0x50)) - 0x98;
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    o->data = copy;
    std::memcpy(copy, p + 0x98, size);
    o->pos_count = 0;
    o->extra = u32(*reinterpret_cast<be<s32>*>(p + 0x84)) * 0x10 +
               u32(*reinterpret_cast<be<s32>*>(copy + 8)) + 0x90;
    for (u32 i = 0; i < 8; ++i) {
        if (s16(*reinterpret_cast<be<s16>*>(copy + 0x30 + i * 2)) > 0) o->pos_count = u32(o->pos_count) + 1;
    }
    for (u32 i = 0; i < 8; ++i) {
        if (s16(*reinterpret_cast<be<s16>*>(copy + 0x40 + i * 2)) > 0) o->pos_count = u32(o->pos_count) + 1;
    }
    u32 flags = o->flags;
    if (u32(*reinterpret_cast<be<u32>*>(p + 0x9c)) != 6) {
        flags |= 0x100;
        o->flags = flags;
    }
    if (f32(o->_44) < 0.0f) {
        o->_44 = 0.0f;
        flags |= 0x1000;
        o->flags = flags;
    }
    if (flags & 0x8000) {
        objdef_clear_xform(&o->def);
        o->def.joint = s16(0xffff);
    }
}

// @gow1 00198840
ObjHdr* c13_record_load(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p + 4);
    swap32(p + 0xc);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32s(p + 0x10, 16);
    swap32(p + 0x50);
    swap32(p + 0x6c);
    swap32(p + 0x70);
    swap32(p + 0x74);
    swap32(p + 0x78);
    swap32(p + 0x7c);
    swap32(p + 0x80);
    swap32(p + 0x84);
    swap32(p + 0x88);
    swap32(p + 0x98);
    swap32(p + 0x9c);
    swap32(p + 0xa0);
    swap32(p + 0xa4);
    for (u32 i = 0; i < 8; ++i) swap16s(p + 0xa8 + i * 0x10, 8);
    const u32 a0 = *reinterpret_cast<be<u32>*>(p + 0xa0);
    const u32 n84 = *reinterpret_cast<be<u32>*>(p + 0x84);
    const u32 n88 = *reinterpret_cast<be<u32>*>(p + 0x88);
    const u32 nA4 = *reinterpret_cast<be<u32>*>(p + 0xa4);
    u32 n = a0 >> 2;
    if (s32(n) != 0) swap32s(p + 0x128, n);
    n = (nA4 << 2) * n88;
    if (s32(n) != 0) swap32s(p + 0x128 + a0 + (n84 << 4), n);
    n = n84 << 2;
    if (s32(n) != 0) swap32s(p + 0x128 + a0, n);
    for (u32 i = 0; i < 8; ++i) shuffle8(p + 0xa8 + i * 0x10);
    auto* o = static_cast<C13Obj*>(mem::heap_alloc(mem::heap_current(), sizeof(C13Obj), 0x10));
    c13_obj_construct(o, p);
    return reinterpret_cast<ObjHdr*>(o);
}

// c13_obj_finish (0x195a4c) and c13_level_end (0x197744) moved to src/engine/engine/c13_finish.cpp

struct C13Handle {
    ObjHdr hdr;                    // 0x00
    be<u32> _14;                   // 0x14
    be<u32> _18;                   // 0x18
    bep<const ObjDef> def;         // 0x1c
    bep<ObjHdr> inner;             // 0x20
};
GOWC_SIZE(C13Handle, 0x24);

// c13_part_mask (0x186f4c) moved to src/engine/engine/c13_finish.cpp (GOW2's model objects use them)
void c13_part_mask(C13Part* o, u32 bits);

// Sets the part's alpha (colour w). Opaque (>= 1) clears the blend bits 0x20004 of the first word and sets
// them in the second; otherwise the first word gets 0x21000 (4 cleared) and the second loses 0x11004.
// @gow1 00186ed8
void c13_part_set_alpha(C13Part* o, f32 alpha) {
    if (alpha >= 1.0f) {
        const u64 b8 = u64(o->bits_c8) | 0x20004;
        o->bits_c0 = u64(o->bits_c0) & ~u64(0x20004);
        o->bits_c8 = b8;
    } else {
        const u64 b0 = ((u64(o->bits_c0) | 0x20000) & ~u64(4)) | 0x1000;
        o->bits_c8 = u64(o->bits_c8) & ~u64(0x11004);
        o->bits_c0 = b0;
    }
    o->color[3] = alpha;
}

// Unless the part is flagged 0x1800: per class 8 object of the definition, a "global" one (+0x5c) sets
// bit 0x1000 (and clears it in the second word); the others get their colour (+0x10) and each of their
// layers' two colours (layer +0x14 and *(layer +0x10)) set to 1.
// @gow1 001871e0
void c13_part_init_class8(C13Part* o) {
    if (u32(u64(o->bits_c0)) & 0x1800) return;
    auto* arr = static_cast<HeapArray*>(o->class8.get());
    const s32 n = s32(u32(arr->count));
    if (n == 0) return;
    const auto ones = [](u8* p) {
        auto* v = reinterpret_cast<be<f32>*>(p);
        v[3] = 1.0f;
        v[0] = 1.0f;
        v[1] = 1.0f;
        v[2] = 1.0f;
    };
    s32 i = 0;
    do {
        arr = static_cast<HeapArray*>(o->class8.get());
        u8* e = ptr<u8>(u32(reinterpret_cast<be<u32>*>(arr->data.get())[i]));
        if (u32(*reinterpret_cast<be<u32>*>(e + 0x5c)) != 0) {
            o->bits_c0 = u64(o->bits_c0) | 0x1000;
            o->bits_c8 = u64(o->bits_c8) & ~u64(0x1000);
        } else {
            ones(e + 0x10);
            for (s32 j = 0; j < s16(*reinterpret_cast<be<s16>*>(e + 0x40)); ++j) {
                u8* layer = ptr<u8>(u32(reinterpret_cast<be<u32>*>(e + 0x64)[j]));
                ones(layer + 0x14);
                ones(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(layer + 0x10))));
            }
        }
        ++i;
    } while (n != i);
}

// @gow1 00186fb0  every layer of every class 8 object of the part gets a draw mode in its two state words:
// 0, 1, 2 put 1, 2 or 8 into bits 32..36 of the first word (both words' bits 32..36 cleared first); 3 sets
// bit 40 of the first and clears it in the second; others store the words unchanged
void c13_part_set_layer_mode(C13Part* o, s32 mode) {
    auto* arr = static_cast<HeapArray*>(o->class8.get());
    for (u32 i = 0; i < u32(arr->count); ++i) {
        u8* e = ptr<u8>(u32(reinterpret_cast<be<u32>*>(arr->data.get())[i]));
        const s16 n = *reinterpret_cast<be<s16>*>(e + 0x40);
        if (n != 0) {
            auto* layers = reinterpret_cast<be<u32>*>(e + 0x64);
            for (u32 j = 0; j != u32(s32(n)); ++j) {
                auto* w = ptr<be<u64>>(u32(layers[j]));
                u64 a = w[0], b = w[1];
                constexpr u64 kField = 0x1f00000000ull;
                if (mode == 1) {
                    a = (a & ~kField) | 0x200000000ull;
                    b &= ~kField;
                } else if (mode == 0) {
                    a = (a & ~kField) | 0x100000000ull;
                    b &= ~kField;
                } else if (mode == 2) {
                    a = (a & ~kField) | 0x800000000ull;
                    b &= ~kField;
                } else if (mode == 3) {
                    a |= 0x10000000000ull;
                    b &= ~0x10000000000ull;
                }
                w[0] = a;
                w[1] = b;
            }
            arr = static_cast<HeapArray*>(o->class8.get());
        }
    }
    g_material_pages.dirty = 1;   // 0x6a20ac (s74: was an unwritten stub, the layout never redone)
}

// @gow1 00187100  unless the part is flagged 0x1800: every class 8 object of the definition gets its colour
// (+0x10) and its layers' two colours set to 1 (c13_part_init_class8 without its "global" check)
void c13_part_reset_colours(C13Part* o) {
    if (u32(u64(o->bits_c0)) & 0x1800) return;
    const s32 n = s32(u32(static_cast<HeapArray*>(o->class8.get())->count));
    if (n <= 0) return;
    const auto ones = [](u8* p) {
        auto* v = reinterpret_cast<be<f32>*>(p);
        v[3] = 1.0f;
        v[0] = 1.0f;
        v[1] = 1.0f;
        v[2] = 1.0f;
    };
    for (s32 i = 0; i != n; ++i) {
        auto* arr = static_cast<HeapArray*>(o->class8.get());
        u8* e = ptr<u8>(u32(reinterpret_cast<be<u32>*>(arr->data.get())[i]));
        ones(e + 0x10);
        for (s32 j = 0; j < s16(*reinterpret_cast<be<s16>*>(e + 0x40)); ++j) {
            u8* layer = ptr<u8>(u32(reinterpret_cast<be<u32>*>(e + 0x64)[j]));
            ones(layer + 0x14);
            ones(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(layer + 0x10))));
        }
    }
}

// c13_part_base (0x1872fc) moved to src/engine/engine/c13_finish.cpp (GOW2's model objects use them)
void c13_part_base(C13Part* o, const ObjDef* def, void* class8);

static void stir_vec4(be<f32>* v) {
    f32 t[4] = {f32(v[0]), f32(v[1]), f32(v[2]), f32(v[3])};
    for (f32& x : t) {
        s32 n = s32(x * 65536.0f + 0.5f) * 75;
        n %= 65537;
        x = f32(n) * (1.0f / 65536.0f);
    }
    v[3] = t[3];
    v[0] = t[0];
    v[1] = t[1];
    v[2] = t[2];
}

// @gow1 001960a0 @gow1 001971c8
void c13_part_construct(C13Part* o, const C13Obj* def, ObjClass* mgr) {
    c13_part_base(o, &def->def, const_cast<HeapArray*>(&def->class8));
    o->_11c = 0.0f;
    o->_120 = 0.0f;
    o->_124 = 0.0f;
    o->_128 = u32(def->_48);
    o->_140 = 0;
    o->_148 = u32(def->_5c);
    o->_14c = u32(def->_60);
    o->_150 = u32(def->_64);
    o->mgr = mgr;
    o->block_tail = 0;
    o->block_head = 0;
    o->frame_fn = nullptr;
    node_set_from_def(o, &def->def);
    o->_158 = 0;
    o->emitted = 0;
    o->_164 = u32((s32(u32(def->extra)) >> 4) + 0x16);
    for (int i = 0; i < 16; i++) o->mtx.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    auto* b = reinterpret_cast<const u8*>(&o->_150);
    const u32 b152 = b[2];
    const u32 b151 = b[1];
    const u32 b153 = b[3];
    s32 a = (0x109 - s32(u32(o->_164))) / s32(b152);
    s32 c = 0x7d / s32(b151 + (2 - ((b153 & 1) ^ 1)) * b152);
    if (a < c) c = a;
    o->block_records = u32(c);
    o->max_count = u32(def->_40);
    o->_168 = f32(def->_44);
    o->block_qwords = u32(c) * b152;
    auto* g = reinterpret_cast<be<f32>*>(g_006d0a2c);
    o->rand[0] = f32(g[0]);
    o->rand[1] = f32(g[1]);
    o->rand[2] = f32(g[2]);
    o->rand[3] = f32(g[3]);
    stir_vec4(g);
    const u32 flags = u32(def->flags);
    if (flags & 0x4040) o->mode = 6;
    else if (flags & 0x2000) o->mode = 5;
    else switch (flags & 3) {
        case 1: o->mode = 3; break;
        case 0: o->mode = 1; break;
        case 2: o->mode = (flags & 0x40000) ? 4 : 2; break;
        case 3: o->mode = 0; break;
        }
    if (flags & 0x80000) o->sounds = 3;
}

// @gow1 00199200  slot 0x4c: 0x188 particle, or a 0x24 wrapper when flags & 0x8000
ObjHdr* c13_obj_alloc(ObjClass* c, const ObjDef* def) {
    auto* d = reinterpret_cast<C13Obj*>(const_cast<ObjDef*>(def));
    if (u32(d->flags) & 0x8000) {
        if (u32(d->_74) == 0) {
            auto* level = static_cast<ObjClass*>(d->level.get());
            ObjHdr* lh = hdr_of_sub(level);
            ObjClass* m = g_006cffd0[obj_class(u32(lh->id))];   // the level's class (its id's low half, level +6)
            m->vt->slot_40(m, lh);
            d->flags = u32(d->flags) & ~0x8000u;
            m = g_006cffd0[obj_class(u32(d->def.id))];
            ObjHdr* inner = m->vt->create(m, &d->def);
            m = g_006cffd0[obj_class(u32(inner->id))];
            m->vt->activate(m, inner);
            d->_74 = addr_of(inner);
            d->flags = u32(d->flags) | 0x8000u;
            world_class()->vt->slot_44(world_class());
        }
        auto* h = static_cast<C13Handle*>(mem::alloc(sizeof(C13Handle)));
        h->hdr.id = kObjLive | (1u << 16) | obj_class(u32(d->def.id));
        h->hdr.state = kObjStateNew;
        h->hdr.next = nullptr;
        h->hdr.prev = nullptr;
        h->hdr.guard = 0xdeadbeef;
        h->_18 = 0;
        h->def = &d->def;
        h->inner = ptr<ObjHdr>(u32(d->_74));
        return &h->hdr;
    }
    auto* o = static_cast<C13Part*>(mem::heap_alloc(mem::heap_current(), sizeof(C13Part), 0x10));
    c13_part_construct(o, d, c);
    return o;
}

// @gow1 00197520  push a node onto the manager's free list (shared+0)
void c13_part_free_node(ObjClass* mgr, u8* node) {
    auto* shared = (*reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(mgr) + 0x50)).get();
    *reinterpret_cast<be<u32>*>(node + 0x20) = *reinterpret_cast<be<u32>*>(shared);
    *reinterpret_cast<be<u32>*>(shared) = addr_of(node);
}

// @gow1 001959dc  drop every node on +0x17c
void c13_part_release(void* part) {
    auto* o = static_cast<C13Part*>(part);
    for (u8* n = ptr<u8>(u32(o->block_head)); n;) {
        u8* next = ptr<u8>(*reinterpret_cast<be<u32>*>(n + 0x20));
        c13_part_free_node(o->mgr.get(), n);
        n = next;
    }
    o->emitted = 0;
    o->block_head = 0;
    o->block_tail = 0;
}


// @gow1 00195934 @gow2-open 0028bf7c  every block on +0x17c straight back to the shared pool (not through the frame's free list)
void c13_part_return_blocks(C13Part* o) {
    for (u8* n = ptr<u8>(u32(o->block_head)); n;) {
        u8* next = ptr<u8>(*reinterpret_cast<be<u32>*>(n + 0x20));
        c13_block_return(o->mgr.get(), n);
        n = next;
    }
    o->emitted = 0;
    o->block_head = 0;
    o->block_tail = 0;
}

// @gow1 001959a4 @gow1 00195c14  the particle system's destructor body: its blocks returned, unlinked
void c13_part_destruct(C13Part* o) {
    c13_part_return_blocks(o);
    obj_detach(o);
}

// @gow1 001977cc @gow2-open 0028e230  slot 0x54 of the class 19 server: an object freed. A particle system (type 0) is no longer
// its definition's shared instance (+0x74), is destroyed and freed; a 0x24 handle (type 1) is unlinked and
// freed.
void c13_obj_free(ObjClass*, ObjHdr* o) {
    if (obj_type(u32(o->id)) == 0) {
        auto* p = static_cast<C13Part*>(o);
        auto* d = reinterpret_cast<C13Obj*>(const_cast<ObjDef*>(p->def.get()));
        if (u32(d->_74) == addr_of(p)) d->_74 = 0;
        c13_part_destruct(p);
        mem::free(p);
        return;
    }
    obj_detach(static_cast<Obj*>(o));
    mem::free_checked(o);
}

}  // namespace gowc::engine
