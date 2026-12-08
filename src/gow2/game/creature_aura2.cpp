// SuperMedo God of War Collection PC - decompiled GOW2: the creature's aura (its weapon / body glow effects, +0x3c4 of
// a creature; GOW1's aura is foe/creature_weapon.cpp). The aura: +4 / +8 its two effect objects, +0xc a record with two
// self-relative links (+0 / +4: the effect records, their +0x14 the kind), +0x10 the owner, +0x14 flags (1 made, 4 make
// them hidden-flagged). aura_release2 0xd01a8 is in creature2.cpp.
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block (+0xbc / +0xc0 tables, self-relative << 12)
extern gowc::be<gowc::u32> g_00577658;      // the hero state flags
extern gowc::be<gowc::u32> g_00576730;      // a tweak block (+4: the hero level row)
extern gowc::be<gowc::u32> g_00576658[4];   // the weapon records the glow is checked against (+0x18 key, +0x1c flags)
extern gowc::u8 g_005775b8[0x3b4];          // the hero state (+0x89 / +0x8e / +0x91 the weapons' levels, +0x8a magic)
extern gowc::u8 g_0058b9a0[];   // the "tHand" dyna descriptor (0x44 bytes)
extern gowc::u8 g_0058b9d0[];   // the "tChained" dyna descriptor (0x154 bytes)
}

namespace gowc::game {
void aura_release2(u8* a);   // 0xd01a8 (creature2.cpp)
u8* wad_level_by_kind2(u32 kind, u8* dflt);   // 0x44960 (play_fx2.cpp)
void hand_construct2(u8* h, u8* aura, s32 which, u32 rec, engine::Vec4 colour);       // 0xd26ec (blades2.cpp)
void chained_construct2(u8* e, u8* aura, s32 which, u32 rec, engine::Vec4 colour);    // 0xd79dc (blades2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative link at `at` (32-bit wrap; 0: none)
u32 rel(u32 at_) {
    const u32 v = w(p8(at_), 0);
    return v != 0 ? u32(v + at_) : 0u;
}
// a GBL table (its word holds the self-relative offset << 12)
u8* gbl_table(u32 off) {
    const u32 field = u32(g_00576790) + off;
    const s32 v = s32(u32(w(p8(field), 0)));
    return v ? p8(u32(v >> 12) + field) : nullptr;
}
}  // namespace

// @gow2 000d0264  the aura's flag 2 cleared and both effects' +0x1c bit 0
void aura_clear_flags2(u8* a) {
    w(a, 0x14) = u32(w(a, 0x14)) & ~2u;
    for (u32 off = 4; off != 0xc; off += 4)
        if (const u32 e = w(a, off)) w(p8(e), 0x1c) = u32(w(p8(e), 0x1c)) & ~1u;
}

namespace {
// an element from the pool of `desc` for the heap of `level` (+0x9c); null when the heap has none
u8* level_pool_alloc(u8* desc, u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(desc, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<u8*>(mem::pool_alloc(pool)) : nullptr;
}
// a level object (a C++ object, its ObjHdr at +4) entered: its class's slot 0x40
void level_enter2(u8* lvl) {
    engine::ObjClass* c = engine::class_by_type(u16(at<be<u16>>(lvl, 6)));
    c->vt->slot_40(c, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
}
}  // namespace

// @gow2 000d0864  a tHand from the level's pool
u8* hand_alloc2(u8* level) { return level_pool_alloc(g_0058b9a0, level); }

// @gow2 000d5124  a tChained from the level's pool
u8* chained_alloc2(u8* level) { return level_pool_alloc(g_0058b9d0, level); }

// @gow2 000d2af4  one effect of the aura made for the record `rec` (slot `which`): inside the level its +0x14 kind
// names (a WAD level, the flags cleared first) or, kind 0, the owner instance's level (its owner object at +0x88
// entered, then the level), the record's +0x20 picks a tHand (0) or a tChained (1) from the world's current level
// pool; anything else: none. The levels left again (class 1, then the world).
u32 aura_effect_make2(u8* a, u32 which, u32 rec, engine::Vec4 colour) {
    const u32 kind = p8(rec)[0x14];
    if (kind != 0) {
        aura_clear_flags2(a);
        level_enter2(wad_level_by_kind2(kind, nullptr));
    } else {
        engine::ObjClass* ic = engine::class_by_type(1);
        auto* in = ptr<engine::ObjHdr>(u32(w(p8(u32(w(a, 0x10))), 4)));
        level_enter2(p8(u32(w(static_cast<u8*>(ic->vt->slot_50(ic, in)), 0x88))));
        level_enter2(static_cast<u8*>(ic->vt->slot_50(ic, in)));
    }
    u32 obj = 0;
    engine::ObjClass* wc = engine::world_class();
    switch (p8(rec)[0x20]) {
    case 0: {
        u8* e = hand_alloc2(ptr<u8>(wc->vt->slot_48(wc)));
        hand_construct2(e, a, s32(which), rec, colour);
        obj = addr_of(e);
        break;
    }
    case 1: {
        u8* e = chained_alloc2(ptr<u8>(wc->vt->slot_48(wc)));
        chained_construct2(e, a, s32(which), rec, colour);
        obj = addr_of(e);
        break;
    }
    default: break;
    }
    if (kind == 0) {
        engine::ObjClass* ic = engine::class_by_type(1);
        ic->vt->slot_44(ic);
    }
    wc->vt->slot_44(wc);
    return obj;
}

// @gow2 000d2df8  the aura's effects made once (+0x14 bit 0) when they may show: always for other creatures; for the
// player (owner +0x16c bit 21) when the record's kind (the second link's +0x14, else the first's) 7 / 8 / 2 matches
// the weapon record 3 / 2 / 0 of 0x576658 (its +0x1c flag 8 and key +0x18 = the hero state's +0x91 / +0x8e / +0x89,
// for kind 2 with the hero level row's (GBL +0xc0, 0x24 each) +0x20 bit 1 the level << 16 or'ed in); other kinds
// always. The player's colour is the magic's row (GBL +0xbc, 0x50 each, +0x10) with hero flag 0x200, else white.
// The old effects released; each link makes one (0xd2af4, which 0 / 1) into +4 / +8, slot 7 on it unless its +0x1c
// bit 1, and +0x1c bit 2 with the aura's flag 4; then flag 4 cleared.
void aura_update2(u8* a) {
    f32 cx = 1.0f, cy = 1.0f, cz = 1.0f, cw = 1.0f;
    u32 ok = 1;
    if (u32(w(p8(u32(w(a, 0x10))), 0x16c)) & 0x200000) {
        const u32 rec = w(a, 0xc);
        if (rec != 0) {
            u32 kind = 0;
            if (const u32 r0 = rel(rec)) kind = p8(r0)[0x14];
            if (const u32 r1 = rel(rec + 4)) kind = p8(r1)[0x14];
            u32 sel = 4, key = 0;
            if (kind == 7) {
                sel = 3;
                key = g_005775b8[0x91];
            } else if (kind == 8) {
                sel = 2;
                key = g_005775b8[0x8e];
            } else if (kind == 2) {
                const u32 lv = w(p8(u32(g_00576730)), 4);
                u8* row = gbl_table(0xc0) + lv * 0x24;
                key = (row[0x20] & 2) ? (lv << 16) : 0u;
                key |= g_005775b8[0x89];
                sel = 0;
            }
            if (sel != 4) {
                u8* t = p8(u32(g_00576658[sel]));
                ok = (u32(w(t, 0x1c)) & 8) ? (key == u32(w(t, 0x18)) ? 1u : 0u) : 0u;
            }
        }
        if (u32(g_00577658) & 0x200) {
            u8* row = gbl_table(0xbc) + u32(g_005775b8[0x8a]) * 0x50 + 0x10;
            cx = f(row, 0);
            cw = f(row, 0xc);
            cz = f(row, 8);
            cy = f(row, 4);
        }
    }
    if (u32(w(a, 0x14)) & 1) return;
    if (ok == 0) return;
    aura_release2(a);
    const u32 rec = w(a, 0xc);
    if (rec == 0) return;
    w(a, 0x14) = u32(w(a, 0x14)) | 1u;
    const engine::Vec4 colour{cx, cy, cz, cw};
    for (u32 i = 0; i < 2; i++) {
        const u32 r = rel(rec + 4 * i);
        if (r == 0) continue;
        const u32 obj = aura_effect_make2(a, i, r, colour);
        w(a, 4 + 4 * i) = obj;
        if (!(u32(w(p8(obj), 0x1c)) & 2)) engine::vcall<void>(p8(obj), 7);
        if (u32(w(a, 0x14)) & 4) w(p8(obj), 0x1c) = u32(w(p8(obj), 0x1c)) | 4u;
    }
    w(a, 0x14) = u32(w(a, 0x14)) & ~4u;
}

// @gow2 000d3224  the aura's frame: aura_update2, then both effects (+4, +8) get slot 2 with the creature's scale
void aura_frame2(u8* a, f32 scale) {
    aura_update2(a);
    for (u32 off = 4; off != 0xc; off += 4)
        if (const u32 e = w(a, off)) engine::vcall<void>(p8(e), 2, scale, 0u);
}

}  // namespace gowc::game
