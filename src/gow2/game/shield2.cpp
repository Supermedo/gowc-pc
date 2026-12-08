// SuperMedo God of War Collection PC - decompiled GOW2: SC_Shield (the list 0x58dd34, objects of 0x12ac bytes; the
// unit's statics in unit_inits.cpp): what a level going does to its shields. The shields' own code (construct, frame, SCR_Shield)
// is in shield_c8.cpp.
#include <initializer_list>

#include "gow1/engine/object.h"
#include "gowc/types.h"

extern "C" {
extern gowc::u8 g_0058dd34[];              // SC_Shield: the list (+0, {next, prev, shield}) and its descriptor (+8)
extern gowc::be<gowc::u32> g_00577518;     // the slot table: +8 + (h & 0x1ff) * 0xc {handle, object, actor}
}

namespace gowc::engine {
struct Instance;
void instance_def_release2(Instance* in);   // 0x24ea98 (instance_put2.cpp)
}

namespace gowc::game {

namespace {
be<u32>& w(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the actor (+8 of the slot-table record) of a handle; null when the handle is not a plain one (top bits set), stale
// or has none
u8* handle_actor(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* r = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 0xc);
    if (u32(w(r, 0)) != h) return nullptr;
    return p8(w(r, 8));
}
}  // namespace

// @gow2 00135c3c  a shield piece's holder (its handle +0x50) forgets it when it is its current one (+0x1c8)
void shield_piece_unhook2(u8* x) {
    u8* a = handle_actor(w(x, 0x50));
    if (a && u32(w(a, 0x1c8)) == addr_of(x)) w(a, 0x1c8) = 0u;
}

// @gow2 00135e0c  a shield piece let go (once: flag 0x8000 in +4; only with an instance +0x70): unhooked from its
// holder, whose current object (+0x1c8) is also cleared when that object's slot 0 says 0; its instance's definition
// released, then +4 bit 0x2000 cleared and 0x8000 set
void shield_piece_release2(u8* x) {
    if (u32(w(x, 4)) & 0x8000) return;
    if (!w(x, 0x70)) return;
    shield_piece_unhook2(x);
    if (u8* a = handle_actor(w(x, 0x50))) {
        if (const u32 o = w(a, 0x1c8)) {
            if (engine::vcall<u32>(p8(o), 0) == 0) w(a, 0x1c8) = 0u;
        }
    }
    engine::instance_def_release2(ptr<engine::Instance>(u32(w(x, 0x70))));
    w(x, 4) = (u32(w(x, 4)) & ~0x2000u) | 0x8000u;
}

// @gow2 0013601c  a shield emptied: its holder (handle +0x1220) forgets its current object (+0x1c8) and, with the
// definition's (+0x1278) flag 0x4000, the holder's own holder (+0x1b8) too; every piece of its two lists (+0x1270,
// +0x1274, linked through +0x68) let go and taken off; no holder (+0x1220 0, +0x1224 -1)
void shield_empty2(u8* s) {
    if (u8* a = handle_actor(w(s, 0x1220))) {
        w(a, 0x1c8) = 0u;
        if (*ptr<be<u16>>(u32(w(s, 0x1278))) & 0x4000) {
            if (u8* b = handle_actor(w(a, 0x1b8))) w(b, 0x1c8) = 0u;
        }
    }
    for (const u32 off : {0x1270u, 0x1274u}) {
        while (const u32 x = w(s, off)) {
            shield_piece_release2(p8(x));
            // (taken off its list: it is the first, so the list starts at the next one)
            if (u32(w(s, off)) == x) {
                w(s, off) = u32(w(p8(x), 0x68));
                continue;
            }
            for (u32 k = w(s, off); k; k = w(p8(k), 0x68)) {
                if (u32(w(p8(k), 0x68)) == x) {
                    w(p8(k), 0x68) = u32(w(p8(x), 0x68));
                    break;
                }
            }
        }
    }
    w(s, 0x1220) = 0u;
    w(s, 0x1224) = 0xffffffffu;
}

// @gow2 001361fc  a level goes: each shield of the list made in it (+0x1298) emptied and destroyed (its slot 6)
void shields_level_gone2(engine::ObjClass* level) {
    u8* head = g_0058dd34;
    for (u32 n = w(head, 0); n != addr_of(head);) {
        u8* s = p8(w(p8(n), 8));
        n = w(p8(n), 0);
        if (u32(w(s, 0x1298)) != addr_of(level)) continue;
        shield_empty2(s);
        engine::vcall<void>(s, 6);
    }
}

}  // namespace gowc::game
