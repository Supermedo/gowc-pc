// SuperMedo God of War Collection PC - decompiled GOW2: the "fieldtest" object's static initializer (GOW1:
// src/gow1/engine/fieldtest_table.cpp, whose constructor gow2 shares). GOW2 fills the same 48 handler slots
// (+0x50..+0x10c) in the same order, with its own copies of the particle force handlers: GOW1's code (src/engine/engine/particle_forces.cpp)
// except the row +0xb0..+0xc4 (src/gow2/engine/particle_forces2.cpp).
#include "gowc/types.h"
#include "gow2/engine/dyna_desc.h"
#include "gow1/engine/object.h"

extern "C" {








extern gowc::u8 g_006b9f20[0x110];   // the fieldtest object (GOW1 0x6d15b8)
}

namespace gowc::engine {

// GOW2's own row (src/gow2/engine/particle_forces2.cpp)
void force_pull_old2(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_pull_new2(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_pull_chain_first2(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_pull_chain_mid2(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_pull_chain_end_old2(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_pull_chain_end_new2(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
// the forces GOW2 has as GOW1's code (src/engine/engine/particle_forces.cpp)
void force_swirl_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_jitter_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_end_old(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_point_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_point_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_swirl_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_swirl_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,                                u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,                                u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,                      s32 pos_qw, s32 vel_qw, s32 n);
void force_accel_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,                      s32 pos_qw, s32 vel_qw, s32 n);
void force_axis_chain_end_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_axis_chain_end_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_axis_chain_first(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n);
void force_axis_chain_mid(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n);
void force_axis_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_axis_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_drag_old(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_jitter_chain_end_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_jitter_chain_end_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_jitter_chain_first(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n);
void force_jitter_chain_mid(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n);
void force_jitter_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);
void force_point_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_point_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
void force_point_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_point_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_swirl_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_swirl_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n);
void force_swirl_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw, s32 vel_qw, s32 n);

struct FieldTest;
void fieldtest_construct(FieldTest* t, const char* name, u32 capacity, u32, u32);   // 0x263c64 (fieldtest_table.cpp)

namespace {
void (*const kHandlers2[48])() = {
    reinterpret_cast<void (*)()>(force_drag_old),   // 0x50
    reinterpret_cast<void (*)()>(force_drag_new),   // 0x54
    reinterpret_cast<void (*)()>(force_drag_chain_first),   // 0x58
    reinterpret_cast<void (*)()>(force_drag_chain_mid),   // 0x5c
    reinterpret_cast<void (*)()>(force_drag_chain_end_old),   // 0x60
    reinterpret_cast<void (*)()>(force_drag_chain_end_new),   // 0x64
    reinterpret_cast<void (*)()>(force_axis_old),   // 0x68
    reinterpret_cast<void (*)()>(force_axis_new),   // 0x6c
    reinterpret_cast<void (*)()>(force_axis_chain_first),   // 0x70
    reinterpret_cast<void (*)()>(force_axis_chain_mid),   // 0x74
    reinterpret_cast<void (*)()>(force_axis_chain_end_old),   // 0x78
    reinterpret_cast<void (*)()>(force_axis_chain_end_new),   // 0x7c
    reinterpret_cast<void (*)()>(force_accel_old),   // 0x80
    reinterpret_cast<void (*)()>(force_accel_new),   // 0x84
    reinterpret_cast<void (*)()>(force_accel_chain_first),   // 0x88
    reinterpret_cast<void (*)()>(force_accel_chain_mid),   // 0x8c
    reinterpret_cast<void (*)()>(force_accel_chain_end_old),   // 0x90
    reinterpret_cast<void (*)()>(force_accel_chain_end_new),   // 0x94
    reinterpret_cast<void (*)()>(force_point_old),   // 0x98
    reinterpret_cast<void (*)()>(force_point_new),   // 0x9c
    reinterpret_cast<void (*)()>(force_point_chain_first),   // 0xa0
    reinterpret_cast<void (*)()>(force_point_chain_mid),   // 0xa4
    reinterpret_cast<void (*)()>(force_point_chain_end_old),   // 0xa8
    reinterpret_cast<void (*)()>(force_point_chain_end_new),   // 0xac
    reinterpret_cast<void (*)()>(force_pull_old2),   // 0xb0
    reinterpret_cast<void (*)()>(force_pull_new2),   // 0xb4
    reinterpret_cast<void (*)()>(force_pull_chain_first2),   // 0xb8
    reinterpret_cast<void (*)()>(force_pull_chain_mid2),   // 0xbc
    reinterpret_cast<void (*)()>(force_pull_chain_end_old2),   // 0xc0
    reinterpret_cast<void (*)()>(force_pull_chain_end_new2),   // 0xc4
    reinterpret_cast<void (*)()>(force_accel_old),   // 0xc8
    reinterpret_cast<void (*)()>(force_accel_new),   // 0xcc
    reinterpret_cast<void (*)()>(force_accel_chain_first),   // 0xd0
    reinterpret_cast<void (*)()>(force_accel_chain_mid),   // 0xd4
    reinterpret_cast<void (*)()>(force_accel_chain_end_old),   // 0xd8
    reinterpret_cast<void (*)()>(force_accel_chain_end_new),   // 0xdc
    reinterpret_cast<void (*)()>(force_swirl_old),   // 0xe0
    reinterpret_cast<void (*)()>(force_swirl_new),   // 0xe4
    reinterpret_cast<void (*)()>(force_swirl_chain_first),   // 0xe8
    reinterpret_cast<void (*)()>(force_swirl_chain_mid),   // 0xec
    reinterpret_cast<void (*)()>(force_swirl_chain_end_old),   // 0xf0
    reinterpret_cast<void (*)()>(force_swirl_chain_end_new),   // 0xf4
    reinterpret_cast<void (*)()>(force_jitter_old),   // 0xf8
    reinterpret_cast<void (*)()>(force_jitter_new),   // 0xfc
    reinterpret_cast<void (*)()>(force_jitter_chain_first),   // 0x100
    reinterpret_cast<void (*)()>(force_jitter_chain_mid),   // 0x104
    reinterpret_cast<void (*)()>(force_jitter_chain_end_old),   // 0x108
    reinterpret_cast<void (*)()>(force_jitter_chain_end_new),   // 0x10c
};
}  // namespace

// @gow2 0023528c
static void fieldtest_table_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    fieldtest_construct(reinterpret_cast<FieldTest*>(g_006b9f20), "fieldtest", 3000, 0xc0, 0x30000);
    for (u32 i = 0; i < 48; ++i) gow2::word(g_006b9f20, 0x50 + i * 4) = gow2::addr(reinterpret_cast<const void*>(kHandlers2[i]));
}
// @gow2 002354cc
void fieldtest_table_static_init() { fieldtest_table_init_and_destruction(1, 0xffff); }

}  // namespace gowc::engine
