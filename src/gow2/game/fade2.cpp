// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Fade (registered in tmove2.cpp): the script creature
// (+0x64) fades in or out over the template's time. Template (+0x6c): +0x14 the time, +0x18 bit 0 fade in (else out),
// bit 1 also switch the creature's class-15 children's draw flags (+0xb8 &= 0x00f7fffe; +0xb0 low 24 bits under 0x48080000
// less 1 at the start, under 0x44000000 less 0x80000 with 1 at the release). The alpha runs in +0x78 (0..0xffff).
#include <cstdint>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;     // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_007eec74[];   // the instances' child-list slots by class
}

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
}

namespace gowc::game {
void actor_set_alpha2(f32 alpha, u8* a);    // 0x65964 (creature2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
f32 f(const void* base, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the creature's class-15 children: +0xb0 keeps its low 24 bits under `top` (and `bits`, less `clear`), +0xb8 loses
// 0xff080001
void children_flags(u8* c, u32 top, u32 clear, u32 bits) {
    u8* in = p8(w(c, 4));
    for (u32 n = w(in, u32(g_007eec74[15]) * 4 + 0xb0 + 8); n; n = w(p8(n), 0)) {
        u8* e = p8(n);
        w(e, 0xb8) = u32(w(e, 0xb8)) & 0x00f7fffeu;
        w(e, 0xb0) = (((u32(w(e, 0xb0)) & 0x00ffffffu) | top) & ~clear) | bits;
    }
}
u32 to_u32(f32 v) {   // fctidz, the low word kept
    if (!(v == v)) return 0;
    if (v >= 9.2233720368547758e18f) return 0xffffffffu;
    if (v <= -9.2233720368547758e18f) return 0;
    return u32(uint64_t(int64_t(v)));
}
}  // namespace

// @gow2 000fd940  SCR_Fade's tick (+0x3c): the alpha moves by the time step over the time (down when fading out),
// unclamped; the creature takes it. Checked against the asm.
void fade_tick2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* t = p8(w(o, 0x6c));
    f32 r = engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(p8(w(c, 4))), 0) / f(t, 0x14);
    if (!(t[0x18] & 1)) r = -r;
    const f32 K = 65535.0f;   // TOC 0x53be40
    const f32 a = r + f32(double(int64_t(u32(w(o, 0x78))))) / K;
    actor_set_alpha2(a, c);
    w(o, 0x78) = to_u32(a * K);
}

// @gow2 000fda70  SCR_Fade's release (+0x48): the children's flags (with bit 1) and the final alpha (1 in, 0 out).
// Checked against the asm.
void fade_release2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* t = p8(w(o, 0x6c));
    if (t[0x18] & 2) children_flags(c, 0x44000000u, 0x80000u, 1u);
    actor_set_alpha2((t[0x18] & 1) ? 1.0f : 0.0f, c);
}

// @gow2 000fdf34  SCR_Fade's run: the children's flags (template bit 1), the alpha set to the start (0 fading in,
// 1 out), the release and the tick. Checked against the asm.
void scr_fade2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* t = p8(w(o, 0x6c));
    if (t[0x18] & 2) children_flags(c, 0x48080000u, 0x1u, 0u);
    u32 a = 0;
    f32 v = 0.0f;
    if (!(t[0x18] & 1)) {
        a = 0xffff;
        v = 1.0f;
    }
    actor_set_alpha2(v, c);
    *reinterpret_cast<bfn<void(engine::C4Obj*)>*>(o + 0x48) = fade_release2;
    w(o, 0x78) = a;
    *reinterpret_cast<bfn<void(engine::C4Obj*)>*>(o + 0x3c) = fade_tick2;
}

}  // namespace gowc::game
