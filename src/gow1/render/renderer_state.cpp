// SuperMedo God of War Collection PC - decompiled GOW1 (P15/P27): the renderer's global state (0x563a78,
// 0x134980 bytes; GOW2 0x6ba098, 0x1349cc bytes) and a debug record stack in it. The static initializer of
// its unit, which builds its shader objects, is in renderer_state_gow1.cpp (GOW2: src/gow2/render/).
//
// Defined here (not as a gen_stubs placeholder: those are at most 64 KB). Layout known so far, from the
// state's base R:
//   R+0x30008 .. R+0x30780  twelve CallbackShaders (0xa8 each, not contiguous)
//   R+0x30868               eight BasicShaders (0x80 each)
//   R+0x30d1c               256 records of 0x18 bytes whose first word starts as 0xff000000
//   R+0x34628, R+0x34664    two owned objects; R+0xb48c0 a GOWShader
//   R+0x13496c .. 0x134978  four owned objects; R+0x134954 a {begin, end, capacity} buffer
#include <initializer_list>

#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader.h"
#include "gow1/sound/event_queue.h"

namespace gowc::render {

// (GOW2: 0x1349cc bytes; its static initializer is in src/gow2/render/renderer_state.cpp)
// @gow1 00563a78 @gow2 006ba098
alignas(128) u8 g_renderer_state[GOWC_PICK(0x134980, 0x1349cc)];

namespace {
u8* at(u32 off) { return g_renderer_state + off; }
be<u32>& word(u32 off) { return *reinterpret_cast<be<u32>*>(at(off)); }
void* ptr(u32 off) { return reinterpret_cast<void*>(uintptr_t(u32(word(off)))); }
}  // namespace

// ---- a stack of 12-byte records at R+4 (R+0 the count, at most 0x4000; R+0x30004 the top record), nothing in
// GOW1 calls these
struct StateRecord {
    be<u32> depth;   // 0x00
    u8 rgba[4];      // 0x04
    u8 flag;         // 0x08
    u8 _09[3];
};
static_assert(sizeof(StateRecord) == 0xc);

// @gow1 0014d184 @gow2 0023f97c  (an empty function)
void state_stack_nop() {}

// @gow1 0014d188 @gow2 0023f980  push a record {0, r, g, b, a, flag} unless the stack is full
void state_stack_push(u8 r, u8 g, u8 b, u8 a, u8 flag) {
    const s32 n = s32(word(0));
    auto* rec = reinterpret_cast<StateRecord*>(at(4 + u32(n) * 0xc));
    if (n > 0x3fff) return;
    word(0x30004) = addr_of(rec);
    rec->flag = flag;
    rec->depth = 0;
    rec->rgba[0] = r;
    rec->rgba[1] = g;
    rec->rgba[2] = b;
    rec->rgba[3] = a;
    word(0) = u32(word(0)) + 1;
}

// @gow1 0014d1e4 @gow2 0023f9dc  drop the top record's depth + 1 records (when its depth is at most 1)
void state_stack_pop() {
    const u32 depth = reinterpret_cast<StateRecord*>(ptr(0x30004))->depth;
    if (depth > 1) return;
    word(0) = u32(word(0)) - depth - 1;
}

// a point record {x, y, z} after the top record, which counts it (its depth + 1), unless the stack is full
// @gow1 0014fc78 @gow2 00242774
void state_stack_add_point(f32 x, f32 y, f32 z) {
    if (s32(word(0)) > 0x3fff) return;
    auto* top = reinterpret_cast<StateRecord*>(ptr(0x30004));
    top->depth = u32(top->depth) + 1;
    auto* p = reinterpret_cast<be<f32>*>(at(4 + u32(word(0)) * 0xc));
    p[2] = z;
    p[0] = x;
    p[1] = y;
    word(0) = u32(word(0)) + 1;
}

// a line: a record {2, r, g, b, a, flag} and its two points (the second colour is not kept)
// @gow1 0014fce8 @gow2 002427e4
void state_stack_add_line(f32 ax, f32 ay, f32 az, f32, u8 r, u8 g, u8 b, u8 a, f32 bx, f32 by, f32 bz, f32,
                          u8, u8, u8, u8, u8 flag) {
    const s32 n = s32(word(0));
    auto* rec = reinterpret_cast<StateRecord*>(at(4 + u32(n) * 0xc));
    if (n > 0x3ffd) return;
    auto* p0 = reinterpret_cast<be<f32>*>(rec + 1);
    auto* p1 = reinterpret_cast<be<f32>*>(rec + 2);
    word(0x30004) = addr_of(rec);
    rec->flag = flag;
    rec->depth = 2;
    rec->rgba[0] = r;
    rec->rgba[1] = g;
    rec->rgba[2] = b;
    rec->rgba[3] = a;
    p0[2] = az;
    p0[0] = ax;
    p0[1] = ay;
    p1[2] = bz;
    p1[0] = bx;
    p1[1] = by;
    word(0) = u32(word(0)) + 3;
}

}  // namespace gowc::render
