// SuperMedo God of War Collection PC - decompiled GOW2: SCR_VirtualWind, a wind source that
// follows its creature. Each checked against the asm.
//
// A state (0x24, from the "SC_VirtualWind" dyna pool g_0058dde4 of the level's heap): +0 the force (3 half floats of
// the record, w 1.0), +0x10 flags (bit 0 a wind source added, bit 1 at a joint), +0x14 the source's id, +0x18 the
// joint, +0x1c the place's w, +0x20 the force's scale. The record: +0x14 the kind (0 a source added, 1 none, 2 only
// the joint), +0x18 / +0x1c the w and scale (in 16ths), +0x20 the joint's hash, +0x24..+0x28 the force.
#include "gowc/types.h"
#include <bit>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "engine/mem/heap.h"
#include "gow2/engine/wind2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table
extern gowc::be<gowc::u32> g_00821fc8[2];   // the frame registry; +4 the level list (slot 20: a level by its id)
extern gowc::u8 g_0058dde4[];               // the "SC_VirtualWind" dyna descriptor (unit_inits.cpp)
}

namespace gowc::engine {
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8 (dyna_pool.cpp)
Mat4* model_joint_world(Mat4* out, Model* m, s32 joint);   // 0x258024 (model_pose.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void wind_source_remove2(s32 id);                    // 0x233930 (wind2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags);   // 0xe4800 (play_fx2.cpp)
void move_cmd_add2(u8* hv, u8* o);                   // 0xe4bc8 (play_fx2.cpp)
void move_cmd_remove2(u8* hv, u8* o);                // 0xe4aa4 (play_fx2.cpp)
void clear_10_c7(u8* o);                             // 0x1406b8 (vslots_c7.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
// the object of the command's handle (+0x64; null: a flagged or stale handle, or none)
u8* command_obj(u8* o) {
    const u32 h = w(o, 0x64);
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
const engine::Mat4* xform_of(u8* in) {
    if (s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
engine::ObjClass* class22() { return engine::class_by_type(22); }
}  // namespace

// @gow2 001406c4  the state's wind source moved to the creature: at its joint (bit 1) or its node's place, w +0x1c;
// the force the state's (+0) times +0x20
void virtual_wind_update_c10(u8* st, u8* c) {
    engine::Vec4 at{};
    if (u32(w(st, 0x10)) & 2) {
        auto* model = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
        const s32 j = s32(u32(w(st, 0x18)));
        engine::Mat4 jw;
        if (u64(model->stamp) != u64(engine::g_xform_stamp))
            engine::model_joint_world(&jw, model, j);
        else
            jw = model->world_joints.get()[j];
        at = engine::Vec4{jw.m[12], jw.m[13], jw.m[14], 0.0f};
    } else {
        const engine::Mat4* m = xform_of(p8(w(c, 4)));
        at = engine::Vec4{m->m[12], m->m[13], m->m[14], 0.0f};
    }
    at.w = f(st, 0x1c);
    const f32 s = f(st, 0x20);
    const engine::Vec4 force{s * f32(f(st, 0)), s * f32(f(st, 4)), s * f32(f(st, 8)), s * f32(f(st, 0xc))};
    wind_source_set2(s32(u32(w(st, 0x14))), at, force);
}

// @gow2 001408b0  the source moved while it is added
void virtual_wind_follow_c10(u8* st, u8* c) {
    if (u32(w(st, 0x10)) & 1) virtual_wind_update_c10(st, c);
}

// @gow2 001408cc @gow2 00140904 (identical)  the source taken away while it is added
void virtual_wind_stop_c10(u8* st) {
    if (u32(w(st, 0x10)) & 1) wind_source_remove2(s32(u32(w(st, 0x14))));
}

// @gow2 00140990  a state given back to its pool (the one of its heap)
void virtual_wind_free_c10(u8* st) {
    if (mem::Pool* p = engine::dyna_pool_find(g_0058dde4, mem::heap_of(addr_of(st)))) mem::pool_free(p, st);
}

// @gow2 001409f0  a state from the pool of the level's heap (+0x9c; 0 without one)
u8* virtual_wind_alloc_c10(u8* level) {
    mem::Pool* p = engine::dyna_pool_find(g_0058dde4, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return p ? static_cast<u8*>(mem::pool_alloc(p)) : nullptr;
}

// @gow2 00140a3c  (C4Obj run) the state follows the creature; without a state or a creature the script ends
// (+0x2a -1)
void virtual_wind_frame_c10(u8* o) {
    u8* st = p8(w(o, 0x50));
    u8* c = st ? command_obj(o) : nullptr;
    if (!c) {
        *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
        return;
    }
    virtual_wind_follow_c10(st, c);
}

// @gow2 00140ab0  (C4Obj release) the state stopped and freed, the command taken off its creature's hit volumes
void virtual_wind_release_c10(u8* o) {
    if (u8* st = p8(w(o, 0x50))) {
        virtual_wind_stop_c10(st);
        virtual_wind_free_c10(st);
        w(o, 0x50) = 0u;
    }
    if (u8* c = command_obj(o)) move_cmd_remove2(p8(w(c, 0x1c0)), o);
}

// @gow2 00140b90  a state set up for the creature by the record (kind +0x14: 0 adds the source, 2 keeps none, 1
// neither looks for the joint; any other: 0). Without an added source: 0; else the values from the record, the
// source placed, 1.
s32 virtual_wind_start_c10(u8* st, u8* c, u8* rec) {
    const u8 kind = rec[0x14];
    if (kind > 2) return 0;
    if (kind != 1) {
        if (kind == 0 && !(u32(w(st, 0x10)) & 1)) {
            if (wind_source_add2(&w(st, 0x14))) w(st, 0x10) = u32(w(st, 0x10)) | 1u;
        }
        if (const u32 m = w(p8(w(c, 4)), 0xfc)) {
            const s32 j = model_find_joint2(ptr<engine::Model>(m), w(rec, 0x20));
            w(st, 0x18) = u32(j);
            w(st, 0x10) = (j == -1) ? (u32(w(st, 0x10)) & ~2u) : (u32(w(st, 0x10)) | 2u);
        }
    }
    if (!(u32(w(st, 0x10)) & 1)) return 0;
    f(st, 0x1c) = f32(f(rec, 0x18)) * 16.0f;
    f(st, 0x20) = f32(f(rec, 0x1c)) * 16.0f;
    f(st, 0xc) = 1.0f;
    f(st, 4) = half(*reinterpret_cast<be<u16>*>(rec + 0x26));
    f(st, 8) = half(*reinterpret_cast<be<u16>*>(rec + 0x28));
    f(st, 0) = half(*reinterpret_cast<be<u16>*>(rec + 0x24));
    virtual_wind_update_c10(st, c);
    return 1;
}

// @gow2 00140d90  SCR_VirtualWind's run: a command like it already waiting (kind 2) hands its state over and ends
// (+0x2a -1); else a state is made in class 22's level (the creature's own level entered first, and class 22's slot
// 0x44 run after, when it is another), its flags cleared. A state that starts gives the script its run and release
// (+0x2c 0x4000); one that does not ends the script. The command is added to the creature's hit volumes. NB the PS3
// reads through a null creature and writes the flags of a missing state; the PC returns / skips.
void scr_virtual_wind_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = command_obj(o);
    if (!c) return;
    u8* rec = p8(w(o, 0x6c));
    u8* hv = p8(w(c, 0x1c0));
    u8* other = hv ? move_cmd_find_like2(hv, o, 2) : nullptr;
    u8* st = nullptr;
    if (other) {
        st = p8(w(other, 0x50));
        *reinterpret_cast<be<s16>*>(other + 0x2a) = s16(-1);
        w(other, 0x50) = 0u;
    } else {
        engine::ObjClass* c22 = class22();
        const u32 lvl22 = c22->vt->slot_48(c22);
        u8* levels = p8(u32(g_00821fc8[1]));
        u8* lv = engine::vcall<u8*>(levels, 20, u32(w(c, 4)));
        const bool own = u32(w(lv, 0x88)) == lvl22;
        if (!own) {
            u8* lvl = p8(w(engine::vcall<u8*>(levels, 20, u32(w(c, 4))), 0x88));
            engine::ObjClass* lc = engine::obj_class_by_index(*reinterpret_cast<be<u16>*>(lvl + 6));
            lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
        }
        st = virtual_wind_alloc_c10(p8(c22->vt->slot_48(c22)));
        if (st) clear_10_c7(st);
        if (!own) c22->vt->slot_44(c22);
    }
    if (st) {
        if (!virtual_wind_start_c10(st, c, rec)) {
            *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
            return;
        }
        *reinterpret_cast<be<u16>*>(o + 0x2c) = u16(0x4000);
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x3c) = virtual_wind_frame_c10;
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = virtual_wind_release_c10;
        w(o, 0x50) = addr_of(st);
    }
    if (hv) move_cmd_add2(hv, o);
}

}  // namespace gowc::game
