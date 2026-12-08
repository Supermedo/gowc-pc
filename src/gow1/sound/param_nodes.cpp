// SuperMedo God of War Collection PC - decompiled GOW1: small float-parameter / CFE virtuals that live
// in the audio glue range (0x2751d8..). Full evaluator classes stay with fx/; these are the create-hash,
// construct-from-cursor, evaluate, and nop slots their vtables point at here.
#include "gowc/types.h"
#include "gow1/fx/fx_vtables.h"

#include <cmath>
#include <cstring>

namespace gowc::sound {

// Scratch / registry blob returned by the chunk-reader context helper.

// @gow1 002751d8 @gow2 00195a28
extern "C" u8 g_00810380[];
u8* param_node_scratch() { return g_00810380; }   // 0x810380 is the evaluator registry (fx/evaluator_registry.cpp)

// ---- CFEInitialRandom-style blob reader (vt 0x4d93d8 create/construct helpers here)
struct ParamCursorObj {
    bep<const void> vt;   // 0x00
    be<u32> _04;
    be<u32> _08;
    be<u32> _0c;
    be<u32> _10;
    be<u32> cursor;       // 0x14 aligned offset into the source blob
};

// @gow1 002751e0 @gow2 00195a30
void param_cursor_construct(ParamCursorObj* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_vt;
    o->_04 = 0;
    o->_08 = 0;
    o->_0c = 0;
    o->_10 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 00275220 @gow2 00195a70
u32 cfe_initial_random_create_hash() { return 0x8138f4e0u; }

// ---- CFERandom
struct ParamRandomObj {
    bep<const void> vt;
    be<u32> a, b, c, d;
};

// @gow1 00275230 @gow2 00195a80
void param_random_construct(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_random_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00275258 @gow2 00195aa8
u32 cfe_random_create_hash() { return 0xe59b23f7u; }

// ---- CFEConst
struct ParamConstObj {
    bep<const void> vt;   // 0x00
    be<f32> value;        // 0x04
};

// @gow1 00275264 @gow2 00195ab4
void param_const_construct(ParamConstObj* o) {
    o->value = 0.0f;
    o->vt = &fx::g_cfe_const_vt;
}

// @gow1 00275278 @gow2 00195ac8
f64 param_const_evaluate(const ParamConstObj* o) { return f64(f32(o->value)); }

// @gow1 00275280 @gow2 00195ad0
u32 cfe_const_create_hash() { return 0x58c7ba28u; }

// @gow1 0027528c @gow2 00195adc @gow1 00275290 @gow2 00195ae0
void param_nop() {}

// ---- CFETimeProvider
struct ParamTimeObj {
    bep<const void> vt;   // 0x00
    be<s32> mode;         // 0x04 0/1/2 select which float field on the context
};

// Context floats used by time-provider evaluate (offsets from the binary).
struct TimeEvalCtx {
    u8 _00[0x10];
    be<f32> at_10;   // mode 2
    u8 _14[0xc];
    be<f32> at_20;   // mode 1
    u8 _24[0xc];
    be<f32> at_30;   // mode 0
};

// @gow1 00275294 @gow2 00195ae4
void param_time_construct(ParamTimeObj* o) {
    o->mode = 0;
    o->vt = &fx::g_cfe_time_provider_vt;
}

// @gow1 002752a8 @gow2 00195af8
f64 param_time_evaluate(const ParamTimeObj* o, const TimeEvalCtx* ctx) {
    const s32 m = s32(o->mode);
    if (m == 1) return f64(f32(ctx->at_20));
    if (m == 2) return f64(f32(ctx->at_10));
    if (m != 0) return 0.0;
    return f64(f32(ctx->at_30));
}

// @gow1 002752e0 @gow2 00195b30
u32 cfe_time_provider_create_hash() { return 0x275039a8u; }

// @gow1 002752ec @gow2 00195b3c @gow1 002752f0 @gow2 00195b40
void param_time_nop() {}

// @gow1 002752f4 @gow2 00195b44
u32 param_hash_1bb90d00() { return 0x1bb90d00u; }

// Larger zero-init node (vt 0x4d92e8).
struct ParamBigObj {
    bep<const void> vt;
    be<u32> w[8];
    u8 flag;          // +0x24 = 1
    u8 _25[3];
    be<u32> a, b;     // +0x28, +0x2c
};

// @gow1 00275300 @gow2 00195b50
void param_big_construct(ParamBigObj* o) {
    o->vt = &fx::g_cfe_pulse_vt;
    for (be<u32>& w : o->w) w = 0;
    o->flag = 1;
    o->a = 0;
    o->b = 0;
}

// @gow1 00275354 @gow2 00195ba4
u32 param_hash_b000b63f() { return 0xb000b63fu; }

struct ParamDualCursor {
    bep<const void> vt;
    be<u32> z0, z1, z2, z3, z4, z5;
    be<u32> c0;   // 0x1c
    be<u32> c1;   // 0x20
};

// @gow1 00275364 @gow2 00195bb4
void param_dual_cursor_construct(ParamDualCursor* o, u32* cursor) {
    o->vt = &fx::g_cfe_sample_and_hold_vt;
    o->z0 = 0;
    u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    o->z3 = 0;
    *cursor = aligned + 4;
    o->c0 = aligned;
    aligned = (*cursor + 3u) & ~3u;
    o->z2 = 0;
    o->z5 = 0;
    o->z4 = 0;
    *cursor = aligned + 4;
    o->c1 = aligned;
}

// @gow1 002753c8 @gow2 00195c18
u32 param_hash_db257918() { return 0xdb257918u; }

struct ParamMode2 {
    bep<const void> vt;
    be<u32> mode;   // 0x04 = 2
    be<u32> a, b, c, d;
};

// @gow1 002753d4 @gow2 00195c24
void param_mode2_construct(ParamMode2* o) {
    o->vt = &fx::g_cfe_math_operator_vt;
    o->a = o->b = 0;
    o->mode = 2;
    o->d = o->c = 0;
}

// @gow1 00275404 @gow2 00195c54
u32 param_hash_f4f1c8f0() { return 0xf4f1c8f0u; }

struct ParamFloatOne {
    bep<const void> vt;
    be<u32> z;
    be<f32> one;     // 0x08 = 1.0f
    be<u32> cursor;  // 0x0c
};

// @gow1 00275414 @gow2 00195c64
void param_float_one_construct(ParamFloatOne* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_s_vt;
    o->one = 1.0f;
    o->z = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 00275448 @gow2 00195c98
u32 param_hash_a41ac064() { return 0xa41ac064u; }

// @gow1 00275458 @gow2 00195ca8
void param_nop2() {}

struct ParamFloatOneSimple {
    bep<const void> vt;
    be<u32> z;
    be<f32> one;
};

// @gow1 0027545c @gow2 00195cac
void param_float_one_simple_construct(ParamFloatOneSimple* o) {
    o->one = 1.0f;
    o->vt = &fx::g_cfe_random_s_vt;
    o->z = 0;
}

// @gow1 00275478 @gow2 00195cc8
u32 param_hash_27ade674() { return 0x27ade674u; }

// @gow1 00275484 @gow2 00195cd4 @gow1 00275488 @gow2 00195cd8
void param_nop3() {}

// Same shape as ParamCursorObj / 0x2751e0.
// @gow1 0027548c @gow2 00195cdc
void param_cursor_construct_b(ParamCursorObj* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_v_vt;
    o->_04 = 0;
    o->_08 = 0;
    o->_0c = 0;
    o->_10 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 002754cc @gow2 00195d1c
u32 param_hash_f622efc3() { return 0xf622efc3u; }

// @gow1 002754dc @gow2 00195d2c
void param_random_construct_b(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_random_v_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00275504 @gow2 00195d54
u32 param_hash_7595c9d3() { return 0x7595c9d3u; }

struct ParamHalfHalf {
    bep<const void> vt;
    be<f32> a;       // 0.5
    be<f32> b;       // 0.5
    be<u32> cursor;
};

// @gow1 00275510 @gow2 00195d60
void param_half_half_construct(ParamHalfHalf* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_vs_vt;
    o->b = 0.5f;
    o->a = 0.5f;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 00275540 @gow2 00195d90
u32 param_hash_60aab0d() { return 0x060aab0du; }

// @gow1 0027554c @gow2 00195d9c
void param_nop4() {}

struct ParamHalfHalfSimple {
    bep<const void> vt;
    be<f32> a;
    be<f32> b;
};

// @gow1 00275550 @gow2 00195da0
void param_half_half_simple_construct(ParamHalfHalfSimple* o) {
    o->b = 0.5f;
    o->vt = &fx::g_cfe_random_vs_vt;
    o->a = 0.5f;
}

// @gow1 00275568 @gow2 00195db8
u32 param_hash_1b3e0c4f() { return 0x1b3e0c4fu; }

// @gow1 00275574 @gow2 00195dc4 @gow1 00275578 @gow2 00195dc8
void param_nop5() {}

// @gow1 0027557c @gow2 00195dcc
void param_float_one_construct_b(ParamFloatOne* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_gaussian_random_s_vt;
    o->one = 1.0f;
    o->z = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 002755b0 @gow2 00195e00
u32 param_hash_95da8627() { return 0x95da8627u; }

// @gow1 002755c0 @gow2 00195e10
void param_nop6() {}

// @gow1 002755c4 @gow2 00195e14
void param_float_one_simple_construct_b(ParamFloatOneSimple* o) {
    o->one = 1.0f;
    o->vt = &fx::g_cfe_gaussian_random_s_vt;
    o->z = 0;
}

// @gow1 002755e0 @gow2 00195e30
u32 param_hash_b4855225() { return 0xb4855225u; }

// @gow1 002755ec @gow2 00195e3c @gow1 002755f0 @gow2 00195e40
void param_nop7() {}

// @gow1 002755f4 @gow2 00195e44
void param_cursor_construct_c(ParamCursorObj* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_gaussian_random_vt;
    o->_04 = 0;
    o->_08 = 0;
    o->_0c = 0;
    o->_10 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 00275634 @gow2 00195e84
u32 param_hash_2ff0584e() { return 0x2ff0584eu; }

// @gow1 00275640 @gow2 00195e90
void param_random_construct_c(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_gaussian_random_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00275668 @gow2 00195eb8
u32 param_hash_c4d0ef7a() { return 0xc4d0ef7au; }

struct ParamCursorShort {
    bep<const void> vt;
    be<u32> z0, z1;
    be<u32> cursor;
};

// @gow1 00275678 @gow2 00195ec8
void param_cursor_short_construct(ParamCursorShort* o, u32* cursor) {
    o->vt = &fx::g_cfe_keep_initial_vt;
    o->z0 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 002756ac @gow2 00195efc
u32 param_hash_84659304() { return 0x84659304u; }

struct ParamOneMid {
    bep<const void> vt;
    be<u32> z0;
    be<f32> one;   // 0x08
    be<u32> z1, z2;
};

// @gow1 002756bc @gow2 00195f0c
void param_one_mid_construct(ParamOneMid* o) {
    o->z2 = 0;
    o->vt = &fx::g_cfe_time_provider_ex_vt;
    o->z0 = 0;
    o->one = 1.0f;
    o->z1 = 0;
}

// @gow1 002756e4 @gow2 00195f34
u32 param_hash_e4f12dcb() { return 0xe4f12dcbu; }

// @gow1 002756f0 @gow2 00195f40 @gow1 002756f4 @gow2 00195f44
void param_nop8() {}

struct ParamOnes8 {
    bep<const void> vt;
    be<f32> a, b, c;     // 1.0
    be<u32> z0;
    be<f32> d;           // 1.0 at +0x14
    be<u32> z1, z2;
};

// @gow1 002756f8 @gow2 00195f48
void param_ones8_construct(ParamOnes8* o) {
    o->vt = &fx::g_cfe_sin_vt;
    o->d = 1.0f;
    o->a = 1.0f;
    o->z1 = 0;
    o->z2 = 0;
    o->z0 = 0;
    o->b = 1.0f;
    o->c = 1.0f;
}

// @gow1 00275730 @gow2 00195f80
u32 param_hash_4ba4f69f() { return 0x4ba4f69fu; }

struct ParamZero15 {
    bep<const void> vt;
    be<u32> w[14];
};

// @gow1 0027573c @gow2 00195f8c
void param_zero15_construct(ParamZero15* o) {
    o->vt = &fx::g_cfe_spline_cr3_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 002757a0 @gow2 00195ff0
u32 param_hash_2d4e1ec3() { return 0x2d4e1ec3u; }

struct ParamZero19 {
    bep<const void> vt;
    be<u32> w[18];
};

// @gow1 002757ac @gow2 00195ffc
void param_zero19_construct(ParamZero19* o) {
    o->vt = &fx::g_cfe_spline_cr4_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275838 @gow2 00196088
u32 param_hash_e8e9204d() { return 0xe8e9204du; }

// @gow1 00275844 @gow2 00196094
void param_cursor_construct_d(ParamCursorObj* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_binary_vt;
    o->_04 = 0;
    o->_08 = 0;
    o->_0c = 0;
    o->_10 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// @gow1 00275884 @gow2 001960d4
u32 param_hash_639eba9c() { return 0x639eba9cu; }

// @gow1 00275890 @gow2 001960e0
void param_random_construct_d(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_random_binary_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 002758b8 @gow2 00196108
u32 param_hash_5698fee1() { return 0x5698fee1u; }

struct ParamZero7 {
    bep<const void> vt;
    be<u32> w[6];
};

// @gow1 002758c4 @gow2 00196114
void param_zero7_construct(ParamZero7* o) {
    o->vt = &fx::g_cfe_clamp_min_max_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 002758f8 @gow2 00196148
u32 param_hash_77796f8c() { return 0x77796f8cu; }

struct ParamZero3 {
    bep<const void> vt;
    be<u32> a, b;
};

// @gow1 00275904 @gow2 00196154
void param_zero3_construct(ParamZero3* o) {
    o->vt = &fx::g_cbe_convert_float_to_bool_vt;
    o->a = o->b = 0;
}

// @gow1 0027591c @gow2 0019616c
u32 param_hash_63ebd56a() { return 0x63ebd56au; }

struct ParamZero4 {
    bep<const void> vt;
    be<u32> a, b, c;
};

// @gow1 00275928 @gow2 00196178
void param_zero4_construct(ParamZero4* o) {
    o->a = 0;
    o->vt = &fx::g_cve_const_vt;
    o->c = 0;
    o->b = 0;
}

// Copy three words from src+4 into out (pair / vec3 field copy).
// @gow1 00275944 @gow2 00196194
u32* param_copy3(u32* out, const u32* src) {
    out[0] = src[1];
    out[1] = src[2];
    out[2] = src[3];
    return out;
}

// @gow1 00275968 @gow2 001961b8
u32 param_hash_ae2fe58e() { return 0xae2fe58eu; }

// @gow1 00275978 @gow2 001961c8 @gow1 0027597c @gow2 001961cc
void param_nop9() {}

// @gow1 00275980 @gow2 001961d0
void param_zero7_construct_b(ParamZero7* o) {
    o->vt = &fx::g_cve_build_vector_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 002759b4 @gow2 00196204
u32 param_hash_50be592d() { return 0x50be592du; }

// @gow1 002759c0 @gow2 00196210
void param_zero3_construct_b(ParamZero3* o) {
    o->vt = &fx::g_cve_random_vt;
    o->a = o->b = 0;
}

// @gow1 002759d8 @gow2 00196228
u32 param_hash_b8fe7652() { return 0xb8fe7652u; }

// Cursor advance by 0xc (three words) instead of 4.
// @gow1 002759e4 @gow2 00196234
void param_cursor_construct_12(ParamCursorShort* o, u32* cursor) {
    o->vt = &fx::g_cve_initial_random_vt;
    o->z0 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    *cursor = aligned + 0xc;
    o->cursor = aligned;
}

// @gow1 00275a18 @gow2 00196268
u32 param_hash_3b495042() { return 0x3b495042u; }

struct ParamZero9 {
    bep<const void> vt;
    be<u32> w[8];
};

// @gow1 00275a24 @gow2 00196274
void param_zero9_construct(ParamZero9* o) {
    o->vt = &fx::g_cve_circle_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275a64 @gow2 001962b4
u32 param_hash_7b3b15f6() { return 0x7b3b15f6u; }

// @gow1 00275a70 @gow2 001962c0
void param_zero9_construct_b(ParamZero9* o) {
    o->vt = &fx::g_cve_circle_tangent_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275ab0 @gow2 00196300
u32 param_hash_825826e8() { return 0x825826e8u; }

// @gow1 00275abc @gow2 0019630c
u32 param_hash_9bd933c3() { return 0x9bd933c3u; }

// Dual cursor: first field advances by 0xc, second by 4.
// @gow1 00275ac8 @gow2 00196318
void param_dual_cursor_12_4_construct(ParamDualCursor* o, u32* cursor) {
    o->vt = &fx::g_cve_sample_and_hold_vt;
    o->z0 = 0;
    u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    o->z3 = 0;
    *cursor = aligned + 0xc;
    o->c0 = aligned;
    aligned = (*cursor + 3u) & ~3u;
    o->z2 = 0;
    o->z5 = 0;
    o->z4 = 0;
    *cursor = aligned + 4;
    o->c1 = aligned;
}

// @gow1 00275b2c @gow2 0019637c
u32 param_hash_887537e1() { return 0x887537e1u; }

// @gow1 00275b38 @gow2 00196388
void param_zero3_construct_c(ParamZero3* o) {
    o->vt = &fx::g_cve_build_from_float_vt;
    o->a = o->b = 0;
}

// @gow1 00275b50 @gow2 001963a0
u32 param_hash_29582bf() { return 0x029582bfu; }

struct ParamHalfRamp {
    bep<const void> vt;
    be<f32> a;   // ends as 0.5
    be<f32> b;   // 0.5
    be<f32> c;   // 0.5
    be<f32> d;   // 1.0
};

// Binary writes zeros then overwrites with 0.5/0.5/0.5/1.0.
// @gow1 00275b5c @gow2 001963ac @gow1 00275b98 @gow2 001963e8
void param_half_ramp_construct(ParamHalfRamp* o) {
    o->vt = &fx::g_cce_const_vt;
    o->a = 0.5f;
    o->d = 1.0f;
    o->c = 0.5f;
    o->b = 0.5f;
}

// @gow1 00275bd4 @gow2 00196424
u32* param_copy4(u32* out, const u32* src) {
    out[0] = src[1];
    out[1] = src[2];
    out[2] = src[3];
    out[3] = src[4];
    return out;
}

// @gow1 00275c00 @gow2 00196450
u32 param_hash_f734ac54() { return 0xf734ac54u; }

// @gow1 00275c10 @gow2 00196460 @gow1 00275c14 @gow2 00196464
void param_nop10() {}

// @gow1 00275c18 @gow2 00196468
void param_zero9_construct_c(ParamZero9* o) {
    o->vt = &fx::g_cce_build_color_rgba_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275c58 @gow2 001964a8
u32 param_hash_eeb9d6e9() { return 0xeeb9d6e9u; }

struct ParamMix10 {
    bep<const void> vt;
    be<f32> a, b;     // 180.0f (0x43340000)
    be<u32> z0;
    be<f32> c;        // 1.0
    be<u32> z1;
    be<f32> d, e;     // 1.0
    be<u32> z2;
    be<u32> cursor;   // +0x24
};

// @gow1 00275c68 @gow2 001964b8
void param_mix10_construct(ParamMix10* o, u32* cursor) {
    o->vt = &fx::g_cce_initial_random_hsvs_vt;
    o->e = 1.0f;
    o->b = 180.0f;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->a = 180.0f;
    o->z2 = 0;
    o->c = 1.0f;
    o->z0 = 0;
    *cursor = aligned + 0x10;
    o->z1 = 0;
    o->cursor = aligned;
    o->d = 1.0f;
}

// @gow1 00275cb8 @gow2 00196508
u32 param_hash_809a4adc() { return 0x809a4adcu; }

// @gow1 00275cc4 @gow2 00196514
void param_nop11() {}

// @gow1 00275cc8 @gow2 00196518
void param_random_construct_e(ParamRandomObj* o) {
    o->vt = &fx::g_cce_scale_rgba_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00275cf0 @gow2 00196540
u32 param_hash_b44fb946() { return 0xb44fb946u; }

// @gow1 00275d00 @gow2 00196550
void param_zero7_construct_c(ParamZero7* o) {
    o->vt = &fx::g_cce_scale_ia_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275d34 @gow2 00196584
u32 param_hash_218f68f5() { return 0x218f68f5u; }

// @gow1 00275d40 @gow2 00196590
void param_mode2_construct_b(ParamMode2* o) {
    o->vt = &fx::g_cce_math_operator_vt;
    o->a = o->b = 0;
    o->mode = 2;
    o->d = o->c = 0;
}

// @gow1 00275d70 @gow2 001965c0
u32 param_hash_5b02de8c() { return 0x5b02de8cu; }

// @gow1 00275d7c @gow2 001965cc
u32 param_hash_b44a1b7c() { return 0xb44a1b7cu; }

// Cursor advance by 0x10 (four words).
// @gow1 00275d88 @gow2 001965d8
void param_cursor_construct_16(ParamCursorShort* o, u32* cursor) {
    o->vt = &fx::g_cce_keep_initial_vt;
    o->z0 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    *cursor = aligned + 0x10;
    o->cursor = aligned;
}

// Load 0x10 bytes from (reader.base + self.cursor) into out (binary calls memcpy @ 0x31c5ec).
// @gow1 00275dbc @gow2 0019660c
void* param_memcpy16(void* out, const ParamCursorShort* self, const be<u32>* reader) {
    const u8* src = reinterpret_cast<const u8*>(uintptr_t(u32(reader[1]))) + u32(self->cursor);
    std::memcpy(out, src, 0x10);
    return out;
}

// @gow1 00275e08 @gow2 00196658
u32 param_hash_2b968578() { return 0x2b968578u; }

// @gow1 00275e14 @gow2 00196664
void param_zero9_construct_d(ParamZero9* o) {
    o->vt = &fx::g_cce_build_color_hsva_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275e54 @gow2 001966a4
u32 param_hash_e49cbdeb() { return 0xe49cbdebu; }

struct ParamZero15b {
    bep<const void> vt;
    be<u32> w[14];
};

// @gow1 00275e64 @gow2 001966b4
void param_zero15_construct_b(ParamZero15b* o) {
    o->vt = &fx::g_cce_spline_cr3_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275ec8 @gow2 00196718
u32 param_hash_82bd08bf() { return 0x82bd08bfu; }

struct ParamZero19b {
    bep<const void> vt;
    be<u32> w[18];
};

// @gow1 00275ed4 @gow2 00196724
void param_zero19_construct_b(ParamZero19b* o) {
    o->vt = &fx::g_cce_spline_cr4_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00275f60 @gow2 001967b0
u32 param_hash_471a3631() { return 0x471a3631u; }

// @gow1 00275f6c @gow2 001967bc
void param_random_construct_f(ParamRandomObj* o) {
    o->vt = &fx::g_cmpve_wind_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00275f94 @gow2 001967e4
u32 param_hash_103abdfe() { return 0x103abdfeu; }

struct ParamZero3b {
    bep<const void> vt;
    be<u32> a, b;
};

// @gow1 00275fa0 @gow2 001967f0
void param_zero3_construct_d(ParamZero3b* o) {
    o->vt = &fx::g_cmpve_gravity_vt;
    o->a = o->b = 0;
}

// @gow1 00275fb8 @gow2 00196808
u32 param_hash_f121806a() { return 0xf121806au; }

// Flag blob: word zeros, byte 1 at +0x20, byte 0 at +0x21.
struct ParamFlagBlob {
    bep<const void> vt;
    be<u32> w[7];     // +0x04 .. +0x1c
    u8 flag_20;       // +0x20
    u8 flag_21;       // +0x21
    u8 pad[2];
    be<u32> a;        // +0x24
    be<u32> b;        // +0x28
};

// @gow1 00275fc8 @gow2 00196818
void param_flag_blob_construct(ParamFlagBlob* o) {
    o->vt = &fx::g_cmpve_swirl_vt;
    for (be<u32>& x : o->w) x = 0;
    o->flag_21 = 0;
    o->flag_20 = 1;
    o->b = 0;
    o->a = 0;
}

// @gow1 00276018 @gow2 00196868
u32 param_hash_6ab7de9b() { return 0x6ab7de9bu; }

// @gow1 00276024 @gow2 00196874
void param_zero7_construct_d(ParamZero7* o) {
    o->vt = &fx::g_cmpve_turbulence_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00276058 @gow2 001968a8
u32 param_hash_f2204526() { return 0xf2204526u; }

struct ParamZero8 {
    bep<const void> vt;
    be<u32> w[7];
};

// @gow1 00276064 @gow2 001968b4
void param_zero8_construct(ParamZero8* o) {
    o->vt = &fx::g_cmpve_attractor_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 0027609c @gow2 001968ec
u32 param_hash_45440ae0() { return 0x45440ae0u; }

// Bytes at +0x14 / +0x15 cleared; remaining words zero.
struct ParamByteFlags {
    bep<const void> vt;
    be<u32> w0, w1, w2, w3;
    u8 b14, b15;
    u8 pad[2];
    be<u32> w6, w7, w8, w9;
};

// @gow1 002760a8 @gow2 001968f8
void param_byte_flags_construct(ParamByteFlags* o) {
    o->vt = &fx::g_cmpve_velocity_damp_vt;
    o->w0 = o->w1 = o->w2 = o->w3 = 0;
    o->w6 = o->w7 = 0;
    o->b15 = 0;
    o->w9 = 0;
    o->b14 = 0;
    o->w8 = 0;
}

// @gow1 002760f0 @gow2 00196940
u32 param_hash_44fb1d59() { return 0x44fb1d59u; }

// @gow1 002760fc @gow2 0019694c
void param_zero7_construct_e(ParamZero7* o) {
    o->vt = &fx::g_cepve_sphere_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00276130 @gow2 00196980
u32 param_hash_ba288e1c() { return 0xba288e1cu; }

struct ParamFlagMid {
    bep<const void> vt;
    be<u32> w[10];    // +0x04 .. +0x28
    u8 flag_2c;       // +0x2c
    u8 pad[3];
    be<u32> a, b;     // +0x30, +0x34
};

// @gow1 00276140 @gow2 00196990
void param_flag_mid_construct(ParamFlagMid* o) {
    o->vt = &fx::g_cepve_angle_sphere_vt;
    for (be<u32>& x : o->w) x = 0;
    o->flag_2c = 1;
    o->a = o->b = 0;
    // binary also zeros w[6] after setting flag; already zeroed above
}

// @gow1 002761a0 @gow2 001969f0
u32 param_hash_179b6e78() { return 0x179b6e78u; }

// @gow1 002761ac @gow2 001969fc
void param_random_construct_g(ParamRandomObj* o) {
    o->vt = &fx::g_cepve_simple_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 002761d4 @gow2 00196a24
u32 param_hash_409a437a() { return 0x409a437au; }

struct ParamZero13 {
    bep<const void> vt;
    be<u32> w[12];
};

// @gow1 002761e0 @gow2 00196a30
void param_zero13_construct(ParamZero13* o) {
    o->vt = &fx::g_cepve_disc_vt;
    for (be<u32>& x : o->w) x = 0;
}

// @gow1 00276238 @gow2 00196a88
u32 param_hash_6edecc96() { return 0x6edecc96u; }

// Binary: zeros [1..8], byte *(param_1+0xb)=1, [10]=0, [9]=0.
struct ParamFlagShort2 {
    bep<const void> vt;
    be<u32> z[8];
    be<u32> a;        // +0x24
    be<u32> b;        // +0x28
    u8 flag;          // +0x2c
    u8 pad[3];
};

// @gow1 00276244 @gow2 00196a94
void param_flag_short_construct(ParamFlagShort2* o) {
    o->vt = &fx::g_cfe_range_scale_vt;
    for (be<u32>& x : o->z) x = 0;
    o->flag = 1;
    o->b = 0;
    o->a = 0;
}

// @gow1 00276298 @gow2 00196ae8
u32 param_hash_e0b17143() { return 0xe0b17143u; }

struct ParamDualCursorCompact {
    bep<const void> vt;
    be<u32> z0, z1, z2, z3;
    be<u32> c0;   // +0x14
    be<u32> c1;   // +0x18
};

// @gow1 002762a4 @gow2 00196af4
void param_dual_cursor_compact_construct(ParamDualCursorCompact* o, u32* cursor) {
    o->vt = &fx::g_cfe_follow_value_vt;
    o->z0 = 0;
    u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    o->z3 = 0;
    *cursor = aligned + 4;
    o->c0 = aligned;
    aligned = (*cursor + 3u) & ~3u;
    o->z2 = 0;
    *cursor = aligned + 4;
    o->c1 = aligned;
}

// @gow1 002762fc @gow2 00196b4c
u32 param_hash_879cb96a() { return 0x879cb96au; }

// @gow1 0027630c @gow2 00196b5c
void param_random_construct_h(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_smooth_step_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00276334 @gow2 00196b84
u32 param_hash_f4db3ba2() { return 0xf4db3ba2u; }

// Dual cursor: first advance +0x10, second +4 (fields at +0x1c / +0x20).
// @gow1 00276340 @gow2 00196b90
void param_dual_cursor_16_4_construct(ParamDualCursor* o, u32* cursor) {
    o->vt = &fx::g_cce_interpolate_speed_vt;
    o->z0 = 0;
    u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    o->z3 = 0;
    *cursor = aligned + 0x10;
    o->c0 = aligned;
    aligned = (*cursor + 3u) & ~3u;
    o->z5 = 0;
    o->z2 = 0;
    o->z4 = 0;
    *cursor = aligned + 4;
    o->c1 = aligned;
}

// @gow1 002763a4 @gow2 00196bf4
u32 param_hash_d07a7e67() { return 0xd07a7e67u; }

// @gow1 002763b0 @gow2 00196c00
void param_mode2_construct_c(ParamMode2* o) {
    o->vt = &fx::g_cve_math_operator_vt;
    o->a = o->b = 0;
    o->mode = 2;
    o->d = o->c = 0;
}

// @gow1 002763e0 @gow2 00196c30
u32 param_hash_268b891a() { return 0x268b891au; }

struct ParamFloatDualCursor {
    bep<const void> vt;
    be<u32> z0, z1;
    be<f32> one;      // +0x0c
    be<u32> z2, z3;
    be<u32> c0;       // +0x18
    be<u32> c1;       // +0x1c
};

// @gow1 002763ec @gow2 00196c3c
void param_float_dual_cursor_construct(ParamFloatDualCursor* o, u32* cursor) {
    o->vt = &fx::g_cfe_accumulate_vt;
    o->one = 1.0f;
    o->z0 = 0;
    u32 aligned = (*cursor + 3u) & ~3u;
    o->z1 = 0;
    o->z3 = 0;
    *cursor = aligned + 4;
    o->c0 = aligned;
    aligned = (*cursor + 3u) & ~3u;
    o->z2 = 0;
    *cursor = aligned + 4;
    o->c1 = aligned;
}

// @gow1 0027644c @gow2 00196c9c
u32 param_hash_d2096b0d() { return 0xd2096b0du; }

// @gow1 00276458 @gow2 00196ca8
u32 param_const_one() { return 1u; }

// @gow1 00276460 @gow2 00196cb0
u32 param_hash_abc24ca4() { return 0xabc24ca4u; }

// @gow1 0027646c @gow2 000f9030 @gow2 000f94fc @gow2 000fa95c @gow2 00196cbc
u32 param_const_three() { return 3u; }

// @gow1 00276474 @gow2 00196cc4
u32 param_hash_864bf971() { return 0x864bf971u; }

// @gow1 00276484 @gow2 00196cd4 @gow1 00276488 @gow2 00196cd8
void param_nop12() {}

// @gow1 0027648c @gow2 00196cdc
u32 param_const_seven() { return 7u; }

// @gow1 00276494 @gow2 00196ce4
u32 param_hash_b4d0a522() { return 0xb4d0a522u; }

// @gow1 002764a4 @gow2 00196cf4
void param_random_construct_i(ParamRandomObj* o) {
    o->vt = &fx::g_cve_gaussian_random_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 002764cc @gow2 00196d1c
u32 param_hash_2bd6c203() { return 0x2bd6c203u; }

struct ParamFloatOneCursor {
    bep<const void> vt;
    be<f32> one;      // +0x04
    be<u32> z0;
    be<u32> cursor;   // +0x0c
};

// @gow1 002764d8 @gow2 00196d28
void param_float_one_cursor_construct(ParamFloatOneCursor* o, u32* cursor) {
    o->vt = &fx::g_cfe_timestep_vt;
    o->one = 1.0f;
    o->z0 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    *cursor = aligned + 4;
    o->cursor = aligned;
}

// Blend: write ctx.at_30 into (ctx.base + self.cursor), return (new-old)*scale + bias.
struct ParamBlendObj {
    bep<const void> vt;
    be<f32> scale;    // +0x04
    be<f32> bias;     // +0x08
    be<u32> cursor;   // +0x0c
};

struct ParamBlendCtx {
    be<u32> _00;
    be<u32> base;     // +0x04 host/VA base for the scratch blob
    u8 _08[0x28];
    be<f32> at_30;    // +0x30
};

// @gow1 0027650c @gow2 00196d5c
f64 param_blend_evaluate(const ParamBlendObj* o, ParamBlendCtx* ctx) {
    const f32 neu = f32(ctx->at_30);
    f32* slot = reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor));
    const f32 old = *slot;
    *slot = neu;
    return f64((neu - old) * f32(o->scale) + f32(o->bias));
}

// @gow1 0027653c @gow2 00196d8c
u32 param_hash_885478a7() { return 0x885478a7u; }

// @gow1 00276548 @gow2 00196d98
void param_nop13() {}

// Store ctx.at_30 into (ctx.base + self.cursor).
// @gow1 0027654c @gow2 00196d9c
void param_blend_store(const ParamBlendObj* o, const ParamBlendCtx* ctx) {
    *reinterpret_cast<be<u32>*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) =
        *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(ctx) + 0x30);
}

// @gow1 00276568 @gow2 00196db8
void param_random_construct_j(ParamRandomObj* o) {
    o->vt = &fx::g_cfe_distance_vt;
    o->a = o->b = o->c = o->d = 0;
}

// @gow1 00276590 @gow2 00196de0
u32 param_hash_c2d64126() { return 0xc2d64126u; }

// SSO / small-string data pointer: inline buffer at +8 when size <= 0xf.
struct ParamSsoBuf {
    be<u32> _00;
    be<u32> _04;
    be<u32> ptr_or_local;   // +0x08
    u8 local[0x10];         // overlaps when inline
    be<u32> size;           // +0x1c
};

// @gow1 0027659c @gow2 00196dec
char* param_sso_data(ParamSsoBuf* s) {
    if (u32(s->size) > 0xfu) return reinterpret_cast<char*>(uintptr_t(u32(s->ptr_or_local)));
    return reinterpret_cast<char*>(reinterpret_cast<u8*>(s) + 8);
}

}  // namespace gowc::sound
namespace gowc::fx { struct EvalInputSlot; }
namespace gowc::component {
f32 random_gaussian(be<u32>* seed, f32 mean, f32 stddev);                             // 0x2ea530 (perlin.cpp)
void eval_input_slot_construct(fx::EvalInputSlot* slot, u8 flag, void* a, void* b);   // 0x2ed3fc (eval_slot.cpp)
}  // namespace gowc::component
namespace gowc::sound {

struct ParamRandRange {
    bep<const void> vt;
    be<f32> lo;   // +0x04
    be<f32> hi;   // +0x08
};

// @gow1 002765bc @gow2 00196e0c
void param_rand_range_apply(const ParamRandRange* o, u32* state) {
    component::random_gaussian(reinterpret_cast<be<u32>*>(state), f32(o->lo), f32(o->hi));
}

// Scaled time-provider evaluate: pick ctx float by mode, *scale, optional fmod, +bias.
struct ParamScaledTime {
    bep<const void> vt;
    be<s32> mode;     // +0x04
    be<f32> scale;    // +0x08
    be<f32> mod;      // +0x0c  if > 0, fmod
    be<f32> bias;     // +0x10
};

// @gow1 002765f0 @gow2 00196e40
f64 param_scaled_time_evaluate(const ParamScaledTime* o, const TimeEvalCtx* ctx) {
    const s32 m = s32(o->mode);
    f32 v = 0.0f;
    if (m == 1) {
        v = f32(ctx->at_20);
    } else if (m == 2) {
        v = f32(ctx->at_10);
    } else if (m != 0) {
        return 0.0;
    } else {
        v = f32(ctx->at_30);
    }
    f64 d = f64(v * f32(o->scale));
    const f32 mod = f32(o->mod);
    if (0.0 < f64(mod)) d = f64(std::fmod(f32(d), mod));
    return f64(f32(d + f64(f32(o->bias))));
}

// CCESpline_color body construct (vt 0x4d8bf8); factory create lives in fx/.
// EvalInputSlot is 0x20.

struct ParamSplineColor {
    bep<const void> vt;
    u8 slots[0x80];   // four EvalInputSlot @ +0x04
    be<u32> extra_px; // +0x84
    be<u32> extra_pn; // +0x88
};

// @gow1 00276678 @gow2 00196ec8
void param_spline_color_construct(ParamSplineColor* o) {
    o->vt = &fx::g_cce_spline_color_vt;
    u8* slot = reinterpret_cast<u8*>(o) + 4;
    for (int i = 0; i < 4; ++i)
        component::eval_input_slot_construct(reinterpret_cast<fx::EvalInputSlot*>(slot + u32(i) * 0x20u), 0, nullptr, nullptr);
    o->extra_px = 0;
    o->extra_pn = 0;
}

}  // namespace gowc::sound
