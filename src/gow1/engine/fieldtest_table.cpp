// SuperMedo God of War Collection PC - decompiled GOW1 (P24): the "fieldtest" object (0x6d15b8) and its
// table of 48 handler functions (+0x50..+0x10c), filled by the unit's static initializer. The handlers are
// decompiled with their package; the table holds them as HandlerFn (void()) until then.
#include "gowc/types.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_006d15b8[];
}

namespace gowc::engine {

using HandlerFn = void();

// the force handlers written so far (particle_forces.cpp)
void force_accel_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n);   // 0x3996bc
void force_accel_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_old(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_end_old(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39d3e8
void force_axis_chain_mid(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n);   // 0x398378
void force_axis_chain_first(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n);   // 0x398420
void force_swirl_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x3984b8
void force_swirl_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x39859c
void force_push_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x39864c
void force_push_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x39873c
void force_jitter_chain_mid(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n);   // 0x39881c
void force_jitter_chain_first(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n);   // 0x398968
void force_jitter_chain_end_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x398aa0
void force_point_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x398e80
void force_jitter_chain_end_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x398f38
void force_jitter_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x399310
void force_push_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x3998dc
void force_push_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x399c04
void force_push_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x399f1c
void force_push_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39a200
void force_axis_chain_end_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39adcc
void force_axis_chain_end_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39b06c
void force_axis_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39b2f8
void force_axis_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39b760
void force_jitter_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39c058
void force_swirl_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39c3fc
void force_swirl_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39c6f0
void force_swirl_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39c9dc
void force_swirl_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39cc84
void force_point_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39d608
void force_point_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39d89c
void force_point_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39db24
void force_point_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);   // 0x39de10
void force_point_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);   // 0x39e108

struct FieldTest {
    u8 _00[0x10];
    be<u32> count;            // 0x10
    be<u32> capacity;         // 0x14
    be<u32> capacity2;        // 0x18
    u8 _1c[0xc];
    be<s32> min_a, min_b;     // 0x28, 0x2c (0x7fffffff)
    be<u32> w30, w34, w38, w3c;
    be<s32> min_c;            // 0x40 (0x7fffffff)
    be<u32> w44, w48;
    bep<const char> name;     // 0x4c
    bfn<HandlerFn> handlers[48];   // 0x50
};
GOWC_SIZE(FieldTest, 0x110);

// @gow1 001dcdd8 @gow1 001dcd94 @gow2 00263c20 @gow2 00263c64  (r6/r7 are passed but unused)
void fieldtest_construct(FieldTest* t, const char* name, u32 capacity, u32 /*unused*/, u32 /*unused*/) {
    t->name = name;
    t->min_c = 0x7fffffff;
    t->w48 = 0;
    t->capacity = capacity;
    t->count = 0;
    t->min_b = 0x7fffffff;
    t->min_a = 0x7fffffff;
    t->w34 = 0; t->w30 = 0; t->w44 = 0; t->w3c = 0; t->w38 = 0;
    t->capacity2 = capacity;
}

namespace {
HandlerFn* const kHandlers[48] = {
    reinterpret_cast<HandlerFn*>(force_drag_old),   // 0x50
    reinterpret_cast<HandlerFn*>(force_drag_new),   // 0x54
    reinterpret_cast<HandlerFn*>(force_drag_chain_first),   // 0x58
    reinterpret_cast<HandlerFn*>(force_drag_chain_mid),   // 0x5c
    reinterpret_cast<HandlerFn*>(force_drag_chain_end_old),   // 0x60
    reinterpret_cast<HandlerFn*>(force_drag_chain_end_new),   // 0x64
    reinterpret_cast<HandlerFn*>(force_axis_old),   // 0x68
    reinterpret_cast<HandlerFn*>(force_axis_new),   // 0x6c
    reinterpret_cast<HandlerFn*>(force_axis_chain_first),   // 0x70
    reinterpret_cast<HandlerFn*>(force_axis_chain_mid),   // 0x74
    reinterpret_cast<HandlerFn*>(force_axis_chain_end_old),   // 0x78
    reinterpret_cast<HandlerFn*>(force_axis_chain_end_new),   // 0x7c
    reinterpret_cast<HandlerFn*>(force_accel_old),   // 0x80
    reinterpret_cast<HandlerFn*>(force_accel_new),   // 0x84
    reinterpret_cast<HandlerFn*>(force_accel_chain_first),   // 0x88
    reinterpret_cast<HandlerFn*>(force_accel_chain_mid),   // 0x8c
    reinterpret_cast<HandlerFn*>(force_accel_chain_end_old),   // 0x90
    reinterpret_cast<HandlerFn*>(force_accel_chain_end_new),   // 0x94
    reinterpret_cast<HandlerFn*>(force_point_old),   // 0x98
    reinterpret_cast<HandlerFn*>(force_point_new),   // 0x9c
    reinterpret_cast<HandlerFn*>(force_point_chain_first),   // 0xa0
    reinterpret_cast<HandlerFn*>(force_point_chain_mid),   // 0xa4
    reinterpret_cast<HandlerFn*>(force_point_chain_end_old),   // 0xa8
    reinterpret_cast<HandlerFn*>(force_point_chain_end_new),   // 0xac
    reinterpret_cast<HandlerFn*>(force_push_old),   // 0xb0
    reinterpret_cast<HandlerFn*>(force_push_new),   // 0xb4
    reinterpret_cast<HandlerFn*>(force_push_chain_first),   // 0xb8
    reinterpret_cast<HandlerFn*>(force_push_chain_mid),   // 0xbc
    reinterpret_cast<HandlerFn*>(force_push_chain_end_old),   // 0xc0
    reinterpret_cast<HandlerFn*>(force_push_chain_end_new),   // 0xc4
    reinterpret_cast<HandlerFn*>(force_accel_old),   // 0xc8
    reinterpret_cast<HandlerFn*>(force_accel_new),   // 0xcc
    reinterpret_cast<HandlerFn*>(force_accel_chain_first),   // 0xd0
    reinterpret_cast<HandlerFn*>(force_accel_chain_mid),   // 0xd4
    reinterpret_cast<HandlerFn*>(force_accel_chain_end_old),   // 0xd8
    reinterpret_cast<HandlerFn*>(force_accel_chain_end_new),   // 0xdc
    reinterpret_cast<HandlerFn*>(force_swirl_old),   // 0xe0
    reinterpret_cast<HandlerFn*>(force_swirl_new),   // 0xe4
    reinterpret_cast<HandlerFn*>(force_swirl_chain_first),   // 0xe8
    reinterpret_cast<HandlerFn*>(force_swirl_chain_mid),   // 0xec
    reinterpret_cast<HandlerFn*>(force_swirl_chain_end_old),   // 0xf0
    reinterpret_cast<HandlerFn*>(force_swirl_chain_end_new),   // 0xf4
    reinterpret_cast<HandlerFn*>(force_jitter_old),   // 0xf8
    reinterpret_cast<HandlerFn*>(force_jitter_new),   // 0xfc
    reinterpret_cast<HandlerFn*>(force_jitter_chain_first),   // 0x100
    reinterpret_cast<HandlerFn*>(force_jitter_chain_mid),   // 0x104
    reinterpret_cast<HandlerFn*>(force_jitter_chain_end_old),   // 0x108
    reinterpret_cast<HandlerFn*>(force_jitter_chain_end_new),   // 0x10c
};
}  // namespace

// @gow1 001d5de8 @gow2-open 0023528c
static void fieldtest_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    auto* t = reinterpret_cast<FieldTest*>(g_006d15b8);
    fieldtest_construct(t, "fieldtest", 3000, 0xc0, 0x30000);   // "fieldtest" at 0x4854a0
    for (int i = 0; i < 48; ++i) t->handlers[i] = kHandlers[i];
}
// @gow1 001d6028
void fieldtest_static_init() { fieldtest_init_and_destruction(1, 0xffff); }

}  // namespace gowc::engine
