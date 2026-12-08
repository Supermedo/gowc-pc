// SuperMedo God of War Collection PC - decompiled GOW2: class 0x11's (GOW1 19's) render frame begin, the particle
// systems' block work (slot 0x6c of the c13 server, vtable 0x516ab0). GOW1's c13_server_frame_begin
// (src/gow1/engine/c13_frame.cpp) reshaped:
//   - the blocks freed during the last frame sit on the world level's list (+0x44, linked by ParticleBlock::next)
//     and go back to the server's own pool (+0x54) through c13_block_free2;
//   - the server's pause bit skips everything (GOW1 checked a busy byte in front of the force table instead);
//   - every system has its own step (c13_part_step2: its time rate, or its whole life when +0x188 was set by
//     activation), and +0x188 is cleared;
//   - the forces are class 0x19's (GOW1 30's) force objects of the owner, the entries in g_c13_forces2.
// The motion, force entries and spheres are the shared code in src/engine/engine/c13_motion.cpp.
#include <bit>
#include <cmath>
#include <cstring>

#include "engine/engine/c13_motion.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/engine/camera.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::u8 g_007f3fe8[];            // the global particle systems (c13_record2.cpp), linked through ObjHdr +0x14
extern gowc::be<gowc::u32> g_0056ba44;   // the frame's buffer parity, as the frame began (GOW1 0x52b564)
extern gowc::be<gowc::u32> g_008226d0;   // the frame's buffer parity: which stream-1 copy this frame writes (GOW1 0x6d0a24)
extern gowc::u8 g_007f3fa0[0x48];        // the particle space: a matrix the systems keep their axes / origin in, its stamp at +0x40
extern gowc::be<gowc::u32> g_007f0790;   // the shadow camera switch (shadow_volume.cpp)
extern gowc::be<gowc::u32> g_007f2e4c;   // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f2e50;   // 1: its draw tables are the second set (GOW1 0x6a0ffc)
extern gowc::be<gowc::u32> g_007f4378;   // the frame's draw tables (GOW1 0x6a24a4)
extern gowc::be<gowc::u32> g_007f2e60;   // the render server's scratch buffer (GOW1 0x6a0fd8) ...
extern gowc::be<gowc::u32> g_007f2e64;   // ... and the bytes of it used this frame (GOW1 0x6a0fdc)
extern gowc::be<gowc::u32> g_007f43f8;   // the scratch block's user (GOW1 0x6a2508; gen_stubs aliases the GOW1 name to it)
}

namespace gowc::engine {

using particle::ParticleBlock;

}  // namespace gowc::engine
namespace gowc::render { void shadow_camera(engine::Mat4* M); }   // src/gow2/render/shadow_volume.cpp
namespace gowc::engine {

f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)

// the force entries of the system being moved (GOW1 g_006a2114 +4; GOW2 keeps the global system list in the word
// before them, g_007f3fe8 in c13_record2.cpp)
ForceEntry g_c13_forces2[16];   // @gow2 007f3fec

namespace {

constexpr u32 kSubForce = 12;     // ObjHdr::id bits 16..27 of a force object
constexpr u32 kClassForce2 = 0x19;  // GOW2's number of GOW1's class 30

ParticleBlock* block_at(u32 a) { return ptr<ParticleBlock>(a); }
be<f32>* f4(u8* p) { return reinterpret_cast<be<f32>*>(p); }
u8* raw(void* p) { return static_cast<u8*>(p); }

// the c13 server's world level (+0x50) and its list of blocks freed this frame (+0x44)
be<u32>* freed_blocks(ObjClass* mgr) {
    return reinterpret_cast<be<u32>*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(raw(mgr) + 0x50))) + 0x44);
}

}  // namespace

// @gow2 0028c05c  a system's step this frame: its whole life (definition +0x44) when +0x188 is set (the first
// frame after an activation that asked for it), else its time rate in its group (+0x18a)
f32 c13_part_step2(C13Part* p) {
    if (u16(p->_188) != 0) return c13_def(p)->_44;
    return obj_time_rate2(p, s16(u16(p->_18a)));
}

// @gow2 0028e1d0  a block back to the server's pool (+0x54)
void c13_block_free2(ObjClass* mgr, u8* block) {
    mem::pool_free_counted(ptr<mem::Pool>(u32(*reinterpret_cast<be<u32>*>(raw(mgr) + 0x54))), block);
}

// @gow2 0028de94  a dead block onto the world level's freed list; it goes back to the pool at the next frame begin
void c13_block_retire2(ObjClass* mgr, u8* block) {
    be<u32>* list = freed_blocks(mgr);
    block_at(addr_of(block))->next = u32(*list);
    *list = addr_of(block);
}

// @gow2 0028bfec  (GOW1 c13_part_release 0x1959dc) every block on +0x17c retired (c13_block_retire2), none emitted
void c13_part_release2(C13Part* o) {
    for (u8* n = ptr<u8>(u32(o->block_head)); n;) {
        u8* next = ptr<u8>(*reinterpret_cast<be<u32>*>(n + 0x20));
        c13_block_retire2(o->mgr.get(), n);
        n = next;
    }
    o->emitted = 0;
    o->block_head = 0;
    o->block_tail = 0;
}

// @gow2 0028bf7c  (GOW1 c13_part_return_blocks 0x195934) every block on +0x17c given back to the server's pool at
// once (c13_block_free2), none emitted
void c13_part_return_blocks2(C13Part* o) {
    for (u8* n = ptr<u8>(u32(o->block_head)); n;) {
        u8* next = ptr<u8>(*reinterpret_cast<be<u32>*>(n + 0x20));
        c13_block_free2(o->mgr.get(), n);
        n = next;
    }
    o->emitted = 0;
    o->block_head = 0;
    o->block_tail = 0;
}

// @gow2 0028de5c  a system taken off the global list (g_007f3fe8, through its ObjHdr +0x14; the PS3 walks until it
// finds it)
void c13_global_remove2(ObjHdr* h) {
    const u32 link = h ? addr_of(h) + 0x14 : 0;
    be<u32>* at = reinterpret_cast<be<u32>*>(g_007f3fe8);
    while (u32(*at) != link) {
        if (!u32(*at)) return;   // (not on it: the PS3 would run off the end)
        at = ptr<be<u32>>(u32(*at));
    }
    *at = *ptr<be<u32>>(link);
}

// @gow2 0028c340 @gow2 0028c0f8  (GOW1 c13_part_destruct 0x1959a4) the system's destructor body: its blocks returned, off the
// global list when its definition is global (+0x54 bit 0x8000), unlinked
void c13_part_destruct2(C13Part* o) {
    c13_part_return_blocks2(o);
    const u8* def = reinterpret_cast<const u8*>(static_cast<Obj*>(static_cast<ObjHdr*>(o))->def.get());
    if (u32(*reinterpret_cast<const be<u32>*>(def + 0x54)) & 0x8000) c13_global_remove2(o);
    obj_detach(o);
}

// @gow2 0028e230  (GOW1 c13_obj_free 0x1977cc) slot 0x54: a particle system (type 0) is no longer its definition's
// shared instance (+0x74), is destroyed and freed; a handle (type 1) is unlinked and freed
void c13_obj_free2(ObjClass*, ObjHdr* o) {
    if (obj_type(u32(o->id)) == 0) {
        auto* p = static_cast<C13Part*>(o);
        u8* d = const_cast<u8*>(reinterpret_cast<const u8*>(static_cast<Obj*>(o)->def.get()));
        if (u32(*reinterpret_cast<be<u32>*>(d + 0x74)) == addr_of(p)) *reinterpret_cast<be<u32>*>(d + 0x74) = 0u;
        c13_part_destruct2(p);
        mem::free(p);
        return;
    }
    obj_detach(static_cast<Obj*>(o));
    mem::free_checked(o);
}

// @gow2 0028eacc  every system of the global list (g_007f3fe8, linked through ObjHdr +0x14) has its part let go
// (the next link read after the release, as the PS3 does)
void c13_global_parts_release2() {
    for (u32 link = *reinterpret_cast<be<u32>*>(g_007f3fe8); link;) {
        c13_part_release2(ptr<C13Part>(link - 0x14));
        link = *ptr<be<u32>>(link);
    }
}

// @gow2 0028ea34  slot 0x60 (GOW1 c13_obj_can_deactivate 0x197dfc): a type-0 object whose definition does not keep
// it (+0x54 bit 0x1000) lets its part go
bool c13_obj_can_deactivate2(ObjClass*, ObjHdr* o) {
    if (obj_type(u32(o->id)) == 0) {
        const u8* def = reinterpret_cast<const u8*>(static_cast<Obj*>(o)->def.get());
        if (!(u32(*reinterpret_cast<const be<u32>*>(def + 0x54)) & 0x1000)) c13_part_release2(reinterpret_cast<C13Part*>(o));
    }
    return true;
}

// @gow2 00290478  class 0x11's render frame begin (see the top of the file)
void c13_frame_begin2(ObjClass* mgr) {
    if (u32(g_0056ba44) != u32(g_008226d0)) {
        // a new frame: the blocks freed during the last one go back to the pool
        be<u32>* list = freed_blocks(mgr);
        for (u32 b = *list; b != 0;) {
            const u32 next = block_at(b)->next;
            c13_block_free2(mgr, ptr<u8>(b));
            *list = next;
            b = next;
        }
    }
    if (u16(mgr->hdr.state) & kObjStatePaused) return;

    // the sphere of the last block (registers on the PS3: the caller's until the first block)
    Sphere bounds = {0.0f, 0.0f, 0.0f, 0.0f};
    alignas(16) u8 scratch[0x10] = {};   // what a field on base 2 reads and writes

    for (ObjLink* l = mgr->active.get(); l;) {
        auto* p = reinterpret_cast<C13Part*>(obj_from_active_link(l));
        l = l->next.get();
        const u16 state = p->state;
        if (state & kObjStatePaused) continue;
        if (state & (kObjStateKill | kObjStateDestroy)) {
            mgr->vt->deactivate(mgr, p);
            continue;
        }
        if (((u32(p->id) >> 16) & 0xfff) != 0 || u32(p->block_head) == 0 || !node_joint_visible(p)) continue;

        const f32 step = c13_part_step2(p);
        p->_188 = 0;
        const u8* fmt = c13_format(p);
        const bool copies = (fmt[0xb] & 1) != 0;
        const C13Obj* def = c13_def(p);
        const s32 age_words = (fmt[0] & 3) < 2 ? s32(fmt[9 + (fmt[0] & 3)]) * 4 : 0;   // the age field's stride

        bool aged = false;
        if ((u32(def->flags) & 0x1000) == 0 && age_words != 0) {
            // drop the particles born more than the definition's life ago (their age field at or below)
            const f32 cut_off = f32(def->_44) - step;
            const u32 age_off = fmt[0] & 0xfc;
            const u32 stride = u32(age_words) * 4;
            for (u32 b = p->block_head; b != 0;) {
                ParticleBlock* blk = block_at(b);
                const s32 first = blk->_28, end = blk->used;
                const u32 next = blk->next;
                const u32 copy = copies ? u32(p->_158) : 0;
                s32 dropped = 0;
                if (first < end) {
                    const f32 limit = f32(blk->birth) - cut_off;
                    u8* rec = ptr<u8>(b) + 0x30 + copy * u32(s16(blk->qwords)) * 16 + u32(first * age_words) * 4 + age_off;
                    if (limit < f32(*f4(rec))) break;   // the oldest is alive: so is the rest
                    s32 i = first + 1;
                    for (rec += stride; i < end; ++i, rec += stride) {
                        if (limit < f32(*f4(rec))) break;
                    }
                    if (i < end) {
                        // the block lives on from particle i: its seed skips the dropped particles' draws
                        if (u32(def->pos_count) != 0) {
                            alignas(16) be<f32> seed[4];
                            const f32 in[4] = {blk->seed[0], blk->seed[1], blk->seed[2], blk->seed[3]};
                            particle::rand_stir(seed, in, s32(u32(def->pos_count)) * (i - first));
                            blk->seed[1] = f32(seed[1]);
                            blk->seed[0] = f32(seed[0]);
                            blk->seed[2] = f32(seed[2]);
                            blk->seed[3] = f32(seed[3]);
                        }
                        p->emitted = s32(p->emitted) - (i - s16(blk->_28));
                        blk->_28 = s16(i);
                        if (s16(blk->_2a) < i) blk->_2a = s16(i);
                        break;
                    }
                    dropped = i - first;
                }
                p->emitted = s32(p->emitted) - dropped;   // the whole block is dead
                p->block_head = blk->next;
                c13_block_retire2(mgr, ptr<u8>(b));
                b = next;
            }
            if (u32(p->block_head) == 0) {
                p->block_tail = 0;
                continue;
            }
            const f32 t = f32(p->_168) + step;
            p->_168 = t;
            if (t > 1000.0f) p->_168 = f32(def->_44);
            aged = true;
            if (!copies) {
                for (u32 b = p->block_head; b != 0; b = block_at(b)->next) {
                    block_at(b)->birth = step + f32(block_at(b)->birth);
                }
                p->_158 = u32(g_008226d0);
                continue;
            }
        }

        if (const C13PartFrameFn* f = p->frame_fn.get()) {
            f->fn(aged ? step : 0.0f, p->frame_arg, p);
            p->_158 = u32(g_008226d0);
            continue;
        }

        // the forces on the system: the force objects of its owner
        s32 forces = 0;
        Instance* owner = p->owner.get();
        for (u32 link = addr_of(owner->children[child_slot(kClassForce2)].get()); link != 0;) {
            auto* o = ptr<ObjHdr>(link - 0x14);
            if (((u32(o->id) >> 16) & 0xfff) == kSubForce) {
                forces += force_entry_make(reinterpret_cast<u8*>(o) - 8, &g_c13_forces2[forces]);
            }
            link = *ptr<be<u32>>(link);
            if (link == 0 || forces >= 16) break;
        }

        const s32 pos_qw = field_stride(fmt, fmt[1]);
        const s32 vel_qw = field_stride(fmt, fmt[2]);
        for (u32 b = p->block_head; b != 0; b = block_at(b)->next) {
            ParticleBlock* blk = block_at(b);
            if (aged) blk->birth = step + f32(blk->birth);
            const s16 mark = blk->_2a;
            const s16 end = blk->used;
            blk->_2a = end;
            const s32 first = blk->_28;
            const f32 t = blk->birth;
            const s32 old_n = mark - first;   // particles of earlier frames
            const s32 new_n = end - mark;     // born since

            // the field bases: [0]/[4] the scratch area, [1] this frame's stream-1 copy, [2] stream 0,
            // [3] the last frame's copy (both the one copy without the flag)
            u8* base[5];
            u8* data = ptr<u8>(b) + 0x30;
            const u32 qw = u32(s16(blk->qwords));
            base[0] = scratch;
            base[4] = scratch;
            base[2] = data + qw * 32;
            if (copies) {
                base[1] = data + qw * u32(g_008226d0) * 16;
                base[3] = data + qw * u32(p->_158) * 16;
            } else {
                base[1] = data;
                base[3] = data;
            }
            const u8 pc = fmt[1], vc = fmt[2];
            const u32 pos_at = u32(pos_qw * first + (pc >> 4)) * 16;
            const u32 vel_at = u32(vel_qw * first + (vc >> 4)) * 16;
            u8* pos_src = base[(pc & 3) + 2] + pos_at;   // read from the last frame's copy
            u8* pos_dst = base[2 - (pc & 3)] + pos_at;   // written to this frame's
            u8* vel_src = base[(vc & 3) + 2] + vel_at;
            u8* vel_dst = base[2 - (vc & 3)] + vel_at;
            u8* pos_src_new = pos_src + u32(pos_qw * old_n) * 16;
            u8* pos_dst_new = pos_dst + u32(pos_qw * old_n) * 16;
            u8* vel_src_new = vel_src + u32(vel_qw * old_n) * 16;
            u8* vel_dst_new = vel_dst + u32(vel_qw * old_n) * 16;
            g_007f43f8 = 5;
            u8* chain = static_cast<u8*>(mem::g_mem.scratch.get());   // GOW2 0x7f0338, the scratch block

            alignas(16) Vec4 out_old, out_new;
            Sphere s = bounds;
            if (forces == 0) {
                if (old_n != 0) {
                    particles_move(step, &out_old, pos_src, vel_src, pos_dst, vel_dst, pos_qw, vel_qw, old_n);
                    s = sphere_of(out_old);
                }
                if (new_n != 0) {
                    particles_place_new(t, &out_new, pos_src_new, vel_src_new, pos_dst_new, vel_dst_new, pos_qw,
                                        vel_qw, new_n);
                    s = old_n != 0 ? sphere_merge(s, sphere_of(out_new)) : sphere_of(out_new);
                }
            } else if (forces == 1) {
                const ForceEntry& e = g_c13_forces2[0];
                if (old_n != 0) {
                    e.old_fn(step, &out_old, e.a, e.b, pos_src, vel_src, pos_dst, vel_dst, pos_qw, vel_qw, old_n);
                    s = sphere_of(out_old);
                }
                if (new_n != 0) {
                    e.new_fn(t, &out_new, e.a, e.b, pos_src_new, vel_src_new, pos_dst_new, vel_dst_new, pos_qw,
                             vel_qw, new_n);
                    s = old_n != 0 ? sphere_merge(s, sphere_of(out_new)) : sphere_of(out_new);
                }
            } else {
                ForceEntry* ft = g_c13_forces2;
                const s32 all = end - first;
                ft[0].chain_first(ft[0].a, ft[0].b, pos_src, vel_src, chain, pos_qw, vel_qw, all);
                for (s32 i = 1; i < forces - 1; ++i) {
                    ft[i].chain_mid(ft[i].a, ft[i].b, pos_src, vel_src, chain, pos_qw, vel_qw, all);
                }
                const ForceEntry& e = ft[forces - 1];
                if (old_n != 0) {
                    e.end_old(step, &out_old, e.a, e.b, pos_src, vel_src, pos_dst, vel_dst, chain, pos_qw, vel_qw,
                              old_n);
                    s = sphere_of(out_old);
                }
                if (new_n != 0) {
                    e.end_new(t, &out_new, e.a, e.b, pos_src_new, vel_src_new, pos_dst_new, vel_dst_new,
                              chain + old_n * 16, pos_qw, vel_qw, new_n);
                    s = old_n != 0 ? sphere_merge(s, sphere_of(out_new)) : sphere_of(out_new);
                }
            }
            blk->radius = s.r;
            blk->center[0] = s.x;
            blk->center[1] = s.y;
            blk->center[2] = s.z;
            bounds = s;
        }
        p->_158 = u32(g_008226d0);
    }
}

// @gow2 0028bec4  the particle space set to the matrix m, its stamp a new g_xform_stamp
void c13_space_set2(const Mat4* m) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(g_007f3fa0 + 0x40) = u64(engine::g_xform_stamp);
    std::memcpy(g_007f3fa0, m, 0x40);
}

// @gow2 0028d50c  the particle space multiplied by m (space = space * m), its stamp a new g_xform_stamp
// (stored before the product, as the PS3 does)
void c13_space_mul2(const Mat4* m) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(g_007f3fa0 + 0x40) = u64(engine::g_xform_stamp);
    Mat4 t;
    render::mat4_mul(&t, reinterpret_cast<const Mat4*>(g_007f3fa0), m);
    std::memcpy(g_007f3fa0, &t, 0x40);
}

// @gow2 0028bf70  the particle space's stamp (0: none set)
u64 c13_space_stamp2() { return u64(*reinterpret_cast<be<u64>*>(g_007f3fa0 + 0x40)); }

// @gow2 0028d048  (GOW1 part_update_world 0x196968) the system's world matrix brought up to date; its translation
// noted at +0x11c. Unless the definition keeps them (flags 0x10 / 0x20), the rotation rows and the translation
// are the particle space's (GOW1: identity and the origin; GOW2 too while no space is set). A system that does
// not keep both is also redone when the space is newer than its world matrix.
bool part_update_world2(C13Part* p, u64 stamp) {
    const u32 flags = u32(c13_def(p)->flags);
    const u64 space = c13_space_stamp2();
    bool stale = false;
    if ((flags & 0x30) != 0x30) stale = space > u64(p->stamp);
    if (node_update_world(p, stamp)) {
        p->_11c = f32(p->world.m[12]);
        p->_120 = f32(p->world.m[13]);
        p->_124 = f32(p->world.m[14]);
    } else if (!stale) {
        return false;
    }
    be<f32>* m = p->world.m;
    if (space != 0) {
        const auto* s = reinterpret_cast<const be<f32>*>(g_007f3fa0);   // (0x28bebc returns it)
        if (!(flags & 0x10)) {
            for (int i = 0; i < 12; ++i) m[i] = f32(s[i]);
        }
        if (!(flags & 0x20)) {
            for (int i = 12; i < 16; ++i) m[i] = f32(s[i]);
        }
        return true;
    }
    if (!(flags & 0x10)) {   // world rows 0..2 back to identity: the particles keep world axes
        for (int i = 0; i < 12; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    if (!(flags & 0x20)) {   // and the translation to the origin
        m[12] = 0.0f;
        m[13] = 0.0f;
        m[14] = 0.0f;
        m[15] = 1.0f;
    }
    return true;
}

namespace {
// a 0x1c-byte draw entry from the render server's scratch buffer, linked at the tail of a draw list (GOW1 c13_frame.cpp)
struct DrawEntry2 {
    be<u32> key;               // 0x00
    be<u16> kind;              // 0x04
    u8 _06[2];
    be<u32> next;              // 0x08 (links point at +8)
    be<u32> prev;              // 0x0c
    be<u32> object;            // 0x10
    be<u32> packet;            // 0x14 the view's packet
    be<u32> view;              // 0x18
};
GOWC_SIZE(DrawEntry2, 0x1c);
}  // namespace

// @gow2 0028e2c4  (GOW1 c13_server_update_all 0x197860) every visible particle system of the view being drawn into
// the view's draw lists (layer +0xd4, kind +0x170), key 0x4000001a (GOW1 0x40000020), unless its sphere is outside
// the view's depth range or side planes. GOW2 also always draws systems with bit 52 of +0xc0, and with the shadow
// camera switch set the camera's inverse is made from the shadow camera.
void c13_update_all2(ObjClass* mgr) {
    auto* view = ptr<render::View>(u32(g_007f2e4c));
    auto* ring = reinterpret_cast<render::ViewLink*>(&view->cameras);
    render::ViewLink* first = view->cameras.next.get();
    if (first == ring || !first->camera) return;
    const u32 bits = view->_3b0;
    if ((*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(mgr) + 0x48) & bits) == 0) return;
    const u32 packet = view->_3b4;
    const u32 set = g_007f2e50;
    const u32 tables = g_007f4378;
    for (ObjLink* l = mgr->active.get(); l; l = l->next.get()) {
        auto* p = reinterpret_cast<C13Part*>(obj_from_active_link(l));
        if (obj_type(p->id) != 0) continue;
        if ((u32(p->mask) & bits) == 0) continue;
        if (!node_joint_visible(p)) continue;
        if (s32(p->emitted) == 0) continue;
        const C13Obj* def = c13_def(p);
        if ((u64(p->bits_c0) & 0x4010000000000000ull) == 0 && (u32(def->flags) & 0x8000) == 0) {
            if (u64(p->stamp) != u64(g_xform_stamp)) part_update_world2(p, g_xform_stamp);
            const f32 radius = std::bit_cast<f32>(u32(p->_128));
            const f32 x = p->_11c, y = p->_120, z = p->_124;
            if (radius >= 0.0f) {
                render::ViewLink* fl = view->cameras.next.get();
                Camera* cam = fl != ring ? fl->camera.get() : nullptr;
                const Mat4* src = &cam->local;
                if (s16(cam->joint) != kJointNone) {
                    if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
                    src = &cam->world;
                }
                Mat4 m = *src;
                if (u64(cam->_f0) < u64(cam->stamp)) {
                    if (u32(g_007f0790) != 0) render::shadow_camera(&m);
                    cam->_f0 = u64(cam->stamp);
                    Mat4 inv;
                    render::mat4_inverse_rigid(&inv, &m);
                    cam->projection = inv;
                    cam->dirty = u32(cam->dirty) | 1;
                }
                const be<f32>* v = cam->projection.m;   // world -> camera
                const f32 cw = std::fmaf(z, v[11], std::fmaf(x, v[3], y * v[7])) + f32(v[15]);
                const f32 cz = std::fmaf(z, v[10], std::fmaf(x, v[2], y * v[6])) + f32(v[14]);
                const f32 rw = radius * cw;
                if (cz - rw >= f32(view->near_plane)) continue;
                if (cz + rw <= f32(view->far_plane)) continue;
                const f32 cx = std::fmaf(z, v[8], std::fmaf(x, v[0], y * v[4])) + f32(v[12]);
                if (cz * f32(view->planes[0].z) <= std::fabs(cx * f32(view->planes[0].x)) - rw) continue;
                const f32 cy = std::fmaf(z, v[9], std::fmaf(x, v[1], y * v[5])) + f32(v[13]);
                if (cz * f32(view->planes[1].z) <= std::fabs(cy * f32(view->planes[1].y)) - rw) continue;
            }
        }
        if (u32(def->flags) & 0x80) {
            // an empty function (0x2973e8) gets the shader's +0x54 -> +0x44; only the reads are kept
            const u32 shader = u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(addr_of(p->class8.get()) + 8))));
            (void)u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(shader + 0x54)) + 0x44));
        }
        const u32 table = u32(p->sounds) * 7 + set * 35 + u32(p->mode);
        auto* counts = ptr<be<u32>>(tables);
        counts[table] = u32(counts[table]) + 1;
        auto* list = ptr<be<u32>>(tables + 0x118 + table * 8);   // {head, tail}: links at an entry's +8
        const u32 used = g_007f2e64;
        g_007f2e64 = used + sizeof(DrawEntry2);
        auto* e = ptr<DrawEntry2>(used + u32(g_007f2e60));
        const u32 link = addr_of(e) + 8;
        e->key = 0x4000001au;
        e->kind = 0x20;
        e->prev = 0;
        e->next = 0;
        e->object = addr_of(p);
        e->packet = packet;
        e->view = addr_of(view);
        if (const u32 tail = list[1]) *ptr<be<u32>>(tail) = link;
        else list[0] = link;
        *ptr<be<u32>>(link + 4) = u32(list[1]);
        list[1] = link;
    }
}

}  // namespace gowc::engine
