// SuperMedo God of War Collection PC - decompiled GOW2: three small AI actor steps used by the PegasusEnemy states
//. Checked against the asm.
#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"

namespace gowc::game {
u8* screen_obj2();               // 0x11f528 (camera_object2.cpp)
void held_target_set2(u32 t);    // 0x11fb3c (camera_object2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the speed block (+0x568) from a record (+0 / +4 the speeds, times 16, +8 / +0xc): +0x5b0 its +0xc, +0x5b8 0,
// +0x5b4 its +8, +0x5ac and +0x5a8 its +0 * 16, +0x5a4 its +4 * 16
void speeds_from(u8* a, u8* r) {
    u8* s = a + 0x568;
    f(s, 0x48) = f32(f(r, 0xc));
    w(s, 0x50) = 0u;
    f(s, 0x4c) = f32(f(r, 8));
    const f32 v = f32(f(r, 0)) * 16.0f;
    f(s, 0x44) = v;
    f(s, 0x40) = v;
    f(s, 0x3c) = f32(f(r, 4)) * 16.0f;
}
}  // namespace

// @gow2 000816ac  an AI actor back to its plain speeds: the order +0x5ee 0, the speed block from the record at
// +0x590
void ai_speeds_plain_b178(u8* a) {
    at<be<u16>>(a, 0x5ee) = 0;
    speeds_from(a, p8(u32(w(a, 0x590))));
}

// @gow2 000820b8  an AI actor starts circling: order +0x5ee 4, a random angle (0..2 pi, +0x308) whose cosine / sine /
// sine / 0 go to +0x2f8.., the screen object's +0xb8.. place to +0x2e8.., the speed block from the record at the
// self-relative +0x14 of its data (+0x5e0; NB the PS3 reads the record at 0 when there is none)
void ai_circle_start_b178(u8* a) {
    u8* d = p8(u32(w(a, 0x5e0)) + 0x14);
    const u32 rel = w(d, 0);
    const u32 rec = rel != 0 ? rel + addr_of(d) : 0u;
    at<be<u16>>(a, 0x5ee) = 4;
    const f32 r = engine::rng_next(&engine::g_rng);
    f(a, 0x308) = (r + r) * 3.14159274f;
    const f32 c = math::sin_cos(f(a, 0x308), 1);
    const f32 s1 = math::sin_cos(f(a, 0x308), 0);
    const f32 s2 = math::sin_cos(f(a, 0x308), 0);
    f(a, 0x2f8) = c;
    w(a, 0x304) = 0u;
    f(a, 0x2fc) = s1;
    f(a, 0x300) = s2;
    u8* so = screen_obj2();
    f(a, 0x2e8) = f32(f(so, 0xb8));
    f(a, 0x2f4) = f32(f(so, 0xc4));
    f(a, 0x2ec) = f32(f(so, 0xbc));
    f(a, 0x2f0) = f32(f(so, 0xc0));
    speeds_from(a, p8(rec));
}

// @gow2 00081b40  an AI actor becomes the held target: order +0x5ee 2, held_target_set2 with the actor (the screen
// object is asked for first and not used), the speed block from the record at its data's (+0x58c) +0x1c
void ai_hold_start_b178(u8* a) {
    u8* d = p8(u32(w(a, 0x58c)));
    at<be<u16>>(a, 0x5ee) = 2;
    (void)screen_obj2();
    held_target_set2(addr_of(a));
    speeds_from(a, d + 0x1c);
}

}  // namespace gowc::game
