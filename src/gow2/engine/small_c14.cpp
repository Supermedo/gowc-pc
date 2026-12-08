// SuperMedo God of War Collection PC - decompiled GOW2: small GOW2 helpers with no GOW1 pair.
// None has a named caller in the port yet (vtable slots or not wired). Each checked against the asm.
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
extern gowc::u8 g_006ba030[];   // the "fxBoneData" dyna descriptor (passive2.cpp)
}

namespace gowc::engine {

namespace {
u32 word(u32 a) { return *ptr<be<u32>>(a); }
f32 fl(const u8* p, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p + off)); }
}  // namespace

// @gow2 002b8020  the determinant of a matrix's upper 3x3 (rows at +0, +0x10, +0x20)
f32 mat3_determinant_c14(const u8* m) {
    const f32 m0 = fl(m, 0), m1 = fl(m, 4), m2 = fl(m, 8);
    const f32 m4 = fl(m, 0x10), m5 = fl(m, 0x14), m6 = fl(m, 0x18);
    const f32 m8 = fl(m, 0x20), m9 = fl(m, 0x24), m10 = fl(m, 0x28);
    const f32 c1 = std::fmaf(m8, m6, -(m10 * m4));
    const f32 c0 = std::fmaf(m10, m5, -(m9 * m6));
    const f32 c2 = std::fmaf(m9, m4, -(m8 * m5));
    return std::fmaf(c2, m2, std::fmaf(c0, m0, c1 * m1));
}

// @gow2 00129648  a translation matrix: identity rows, the last row the given point (its w too)
void mat4_translation_c14(Vec4 p, Mat4* out) {
    auto* o = reinterpret_cast<be<f32>*>(out);
    for (u32 i = 0; i < 12; ++i) o[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    o[12] = f32(p.x);
    o[13] = f32(p.y);
    o[14] = f32(p.z);
    o[15] = f32(p.w);
}

// @gow2 00298f44  1 when the camera is on the view's camera ring (head at +0x360, links {next, prev, camera})
s32 view_has_camera_c14(u8* view, u32 cam) {
    const u32 head = addr_of(view) + 0x360;
    for (u32 l = word(head); l != head; l = word(l))
        if (word(l + 8) == cam) return 1;
    return 0;
}

// @gow2 00278794  the first entry of the list at +0x24 (next at +0) with keys (a, b) and a state other than 2: state 2
// (+0x20), +0x10 / +0x14 / +0x18 the three values, +0x1c cleared
void list_entry_start_c14(u8* o, u32 a, u32 b, f32 v18, f32 v10, f32 v14) {
    for (u32 e = word(addr_of(o) + 0x24); e; e = word(e)) {
        if (word(e + 8) != a || word(e + 0xc) != b || word(e + 0x20) == 2) continue;
        *ptr<be<f32>>(e + 0x10) = v10;
        *ptr<be<f32>>(e + 0x14) = v14;
        *ptr<be<u32>>(e + 0x20) = 2u;
        *ptr<be<f32>>(e + 0x18) = v18;
        *ptr<be<u32>>(e + 0x1c) = 0u;
        return;
    }
}

// @gow2 002baa34  a child out of a frame tree node's 16 child slots (+0x50); the ones after it move down one
void frame_tree_remove_child_c14(u8* node, u32 child) {
    bool found = false;
    u32 i = 0;
    for (; i < 16; ++i) {
        const u32 c = *reinterpret_cast<be<u32>*>(node + 0x50 + i * 4);
        if (c == 0) break;
        if (found) *reinterpret_cast<be<u32>*>(node + 0x4c + i * 4) = c;
        else if (c == child) found = true;
    }
    if (found) *reinterpret_cast<be<u32>*>(node + 0x4c + i * 4) = 0u;
}

// @gow2 0020f2dc  slot 2 of every object on the ring at +0x20 (each object's link at its +4), then bit 2 of the
// u16 at +0x28 cleared
void ring_call_slot2_c14(u8* o) {
    const u32 head = addr_of(o) + 0x20;
    struct Obj2;
    struct Obj2Vt {
        void (*s0)(Obj2*);
        void (*s1)(Obj2*);
        void (*s2)(Obj2*);   // 0x08
    };
    struct Obj2 {
        bep<const Obj2Vt> vt;
    };
    for (u32 l = word(head); l != head;) {
        Obj2* obj = ptr<Obj2>(l ? l - 4 : 0);
        obj->vt->s2(obj);
        l = word(l);
    }
    auto& f = *reinterpret_cast<be<u16>*>(o + 0x28);
    f = u16(u16(f) & ~4u);
}

}  // namespace gowc::engine

namespace gowc::game {

// @gow2 002380d4  an "fxBoneData" record back to the pool of its own heap (null: nothing)
void fx_bone_data_free_c14(void* p) {
    if (!p) return;
    mem::Pool* pool = engine::dyna_pool_find(g_006ba030, mem::heap_of(addr_of(p)));
    if (pool) mem::pool_free(pool, p);
}

// @gow2 00238140  ... back to the pool of the level's heap (+0x9c)
void fx_bone_data_free_level_c14(void* p, u8* level) {
    if (!p) return;
    mem::Pool* pool = engine::dyna_pool_find(g_006ba030, ptr<mem::Heap>(*reinterpret_cast<be<u32>*>(level + 0x9c)));
    if (pool) mem::pool_free(pool, p);
}

}  // namespace gowc::game
