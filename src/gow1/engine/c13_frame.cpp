// SuperMedo God of War Collection PC - decompiled GOW1: class 19's render frame begin (slot 0x6c of the class
// 33 server 0x4d5da8). Every live particle system drops the particles that grew too old (oldest first: a
// block at a time), moves the rest one frame, and keeps a bounding sphere per block for the draw. Class 30's
// force objects (subtype 12) of the system's owner move the particles instead of the plain motion
// (position += velocity * time) when there are any; a system with a frame function hands it all of this.
//
// Positions and velocities are two particle fields (format bytes 1 and 2; see particle_writer.h). With the
// stream-1 copy flag (format[0xb] bit 0) stream 1 has two copies: the frame reads the copy of the last frame
// (C13Part +0x158) and writes the one of this frame (g_006d0a24).
#include "engine/render/draw_passes_shared.h"
#include <bit>
#include <cmath>
#include <cstring>

#include "engine/engine/c13_motion.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::u32> g_0052b564;            // g_006d0a24 at the last c13 frame begin (level_sets.cpp)
extern gowc::be<gowc::u32> g_006d0a24;            // which stream-1 copy this frame writes
extern gowc::be<gowc::f32> g_0052b750;            // the frame's scaled step
extern gowc::be<gowc::u32> g_006a2508;            // the class being updated
extern gowc::u8 g_006a2114[0x384];                // the forces of the system being moved (ForceTable)
extern gowc::bep<gowc::render::View> g_006a0fe0;   // the view being drawn (server_class.cpp)
extern gowc::be<gowc::u32> g_006a0ff4;              // its packet
extern gowc::be<gowc::u32> g_006a0ffc;              // 1: its draw tables are the second set
extern gowc::be<gowc::u32> g_006a24a4;              // the frame's draw tables (draw_system.cpp)
extern gowc::be<gowc::u32> g_006a0fd8;              // the render server's 40 KB scratch buffer ...
extern gowc::be<gowc::u32> g_006a0fdc;              // ... and the bytes of it used this frame
}

namespace gowc::engine {

using particle::ParticleBlock;

// ForceSphereFn / ForceChainFn / ForceChainEndFn, ForceEntry: moved to src/engine/engine/c13_motion.h

struct ForceTable {
    u8 busy;                // 0x00 nonzero: no particle frame at all
    u8 _01[3];
    ForceEntry e[16];       // 0x04
};
GOWC_SIZE(ForceTable, 0x384);
// force_entry_make 0x1d60e0: moved to src/engine/engine/c13_motion.cpp (GOW2 0x235584)


namespace {

constexpr u32 kSubForce = 12;   // ObjHdr::id bits 16..27 of a class-30 force object

// Sphere, sphere_of, sphere_merge: src/engine/engine/c13_motion.h; rsqrt_est / sphere_grow: c13_motion.cpp

be<f32>* f4(u8* p) { return reinterpret_cast<be<f32>*>(p); }

}  // namespace

// particles_place_new 0x1d65dc and particles_move 0x1d676c: moved to src/engine/engine/c13_motion.cpp (GOW2 0x235a80 / 0x235c10)

namespace {

ParticleBlock* block_at(u32 a) { return ptr<ParticleBlock>(a); }

// the manager's shared free list (+0x50: {free list, pool})
be<u32>* shared_free_list(ObjClass* mgr) {
    return (*reinterpret_cast<bep<be<u32>>*>(reinterpret_cast<u8*>(mgr) + 0x50)).get();
}
mem::Pool* shared_pool(ObjClass* mgr) { return ptr<mem::Pool>(u32(shared_free_list(mgr)[1])); }
// field_stride: src/engine/engine/c13_motion.h

}  // namespace

// @gow1 0019776c  a block back to the shared pool (when it is the pool's)
void c13_block_return(ObjClass* mgr, u8* block) {
    if (mem::pool_owns(shared_pool(mgr), block)) mem::pool_free(shared_pool(mgr), block);
}

// @gow1 0019998c  class 19's render frame begin (see the top of the file)
void c13_server_frame_begin(ObjClass* mgr) {
    if (u32(g_0052b564) != u32(g_006d0a24)) {
        // a new frame: the blocks freed during the last one go back to the pool
        for (u32 b = shared_free_list(mgr)[0]; b != 0; b = shared_free_list(mgr)[0]) {
            const u32 next = block_at(b)->next;
            c13_block_return(mgr, ptr<u8>(b));
            shared_free_list(mgr)[0] = next;
        }
    }
    ForceTable& ft = *reinterpret_cast<ForceTable*>(g_006a2114);
    const f32 step = g_0052b750;
    if (ft.busy != 0) return;

    // the sphere of the last block (registers on the PS3: the caller's until the first block)
    Sphere bounds = {0.0f, 0.0f, 0.0f, 0.0f};
    alignas(16) u8 scratch[0x100] = {};   // what a field on base 2 reads and writes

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
                    if (f32(*f4(rec)) > limit) break;   // the oldest is alive: so is the rest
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
                c13_part_free_node(mgr, ptr<u8>(b));
                b = next;
            }
            if (u32(p->block_head) == 0) {
                p->block_tail = 0;
                continue;
            }
            f32 t = f32(p->_168) + step;
            p->_168 = t;
            if (t > 1000.0f) p->_168 = f32(def->_44);
            aged = true;
            if (!copies) {
                for (u32 b = p->block_head; b != 0; b = block_at(b)->next) {
                    block_at(b)->birth = step + f32(block_at(b)->birth);
                }
                p->_158 = u32(g_006d0a24);
                continue;
            }
        }

        if (const C13PartFrameFn* f = p->frame_fn.get()) {
            f->fn(aged ? step : 0.0f, p->frame_arg, p);
            p->_158 = u32(g_006d0a24);
            continue;
        }

        // the forces on the system: class 30's force objects of its owner
        s32 forces = 0;
        Instance* owner = p->owner.get();
        for (u32 link = addr_of(owner->children[child_slot(0x1e)].get()); link != 0;) {
            auto* o = ptr<ObjHdr>(link - 0x14);
            if (((u32(o->id) >> 16) & 0xfff) == kSubForce) {
                forces += force_entry_make(reinterpret_cast<u8*>(o) - 8, &ft.e[forces]);
            }
            link = *ptr<be<u32>>(link);
            if (link == 0 || forces > 15) break;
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
                base[1] = data + qw * u32(g_006d0a24) * 16;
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
            g_006a2508 = 5;
            u8* chain = static_cast<u8*>(mem::g_mem.scratch.get());   // 0x69dd64, the scratch block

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
                const ForceEntry& e = ft.e[0];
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
                const s32 all = end - first;
                ft.e[0].chain_first(ft.e[0].a, ft.e[0].b, pos_src, vel_src, chain, pos_qw, vel_qw, all);
                for (s32 i = 1; i < forces - 1; ++i) {
                    ft.e[i].chain_mid(ft.e[i].a, ft.e[i].b, pos_src, vel_src, chain, pos_qw, vel_qw, all);
                }
                const ForceEntry& e = ft.e[forces - 1];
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
        p->_158 = u32(g_006d0a24);
    }
}


// ---- class 19's draw (the update_all of the class 33 server, per view)

namespace {

// a 0x1c-byte draw entry from the render server's scratch buffer, linked at the tail of a draw list
struct DrawEntry {
    be<u32> key;              // 0x00 0x40000000 | kind
    be<u16> kind;             // 0x04 0x20: a particle system
    u8 _06[2];
    bep<DrawEntry> next;      // 0x08 (links point at +8)
    bep<DrawEntry> prev;      // 0x0c
    bep<void> object;         // 0x10
    be<u32> packet;           // 0x14 the view's packet
    bep<render::View> view;   // 0x18
};
GOWC_SIZE(DrawEntry, 0x1c);

struct DrawList {
    bep<u8> head;   // a DrawEntry's +8
    bep<u8> tail;
};
// g_006a24a4: per set (two: the view's first pass and the rest) 5 layers x 7 kinds: counts, then lists
struct DrawTables {
    be<u32> counts[2 * 35];   // 0x000
    DrawList lists[2 * 35];   // 0x118
};
GOWC_SIZE(DrawTables, 0x348);

void draw_list_add(render::View* view, u32 table, void* object, u32 kind, u32 packet) {
    auto* t = ptr<DrawTables>(u32(g_006a24a4));
    t->counts[table] = u32(t->counts[table]) + 1;
    DrawList& list = t->lists[table];
    const u32 used = g_006a0fdc;
    g_006a0fdc = used + sizeof(DrawEntry);
    auto* e = ptr<DrawEntry>(used + u32(g_006a0fd8));
    u8* link = reinterpret_cast<u8*>(e) + 8;
    e->kind = u16(kind);
    e->key = (kind & 0x0fff0000u) | (kind & 0xffffu) | 0x40000000u;
    e->prev = nullptr;
    e->next = nullptr;
    e->object = object;
    e->packet = packet;
    e->view = view;
    if (u8* tail = list.tail.get()) *reinterpret_cast<bep<u8>*>(tail) = link;
    else list.head = link;
    *reinterpret_cast<bep<u8>*>(link + 4) = list.tail.get();
    list.tail = link;
}

// the camera's world matrix (rebuilt when stale)
const Mat4* camera_world_of(Camera* cam) {
    if (s16(cam->joint) == kJointNone) return &cam->local;
    if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
    return &cam->world;
}

}  // namespace

// part_shader_hook 0x19fac8: src/engine/render/draw_passes_shared.cpp

// @gow1 00197860  every visible particle system of the view being drawn goes into the view's draw lists
// (layer +0xd4, kind +0x170), unless its sphere (+0x11c, radius +0x128) is outside the view's depth range or
// its side planes (systems flagged bit 62, or whose definition says 0x8000, or with a negative radius are
// always drawn)
void c13_server_update_all(ObjClass* mgr) {
    render::View* view = g_006a0fe0.get();
    auto* ring = reinterpret_cast<render::ViewLink*>(&view->cameras);
    render::ViewLink* first = view->cameras.next.get();
    if (first == ring || !first->camera) return;
    const u32 bits = view->_3b0;
    if ((*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(mgr) + 0x48) & bits) == 0) return;
    const u32 packet = g_006a0ff4;
    const u32 set = g_006a0ffc;
    for (ObjLink* l = mgr->active.get(); l; l = l->next.get()) {
        auto* p = reinterpret_cast<C13Part*>(obj_from_active_link(l));
        if (obj_type(p->id) != 0) continue;
        if ((u32(p->mask) & bits) == 0) continue;
        if (!node_joint_visible(p)) continue;
        if (s32(p->emitted) == 0) continue;
        const C13Obj* def = c13_def(p);
        if ((u64(p->bits_c0) & (1ull << 62)) == 0 && (u32(def->flags) & 0x8000) == 0) {
            if (u64(p->stamp) != u64(g_xform_stamp)) particle::part_update_world(p, g_xform_stamp);
            const f32 radius = std::bit_cast<f32>(u32(p->_128));
            const f32 x = p->_11c, y = p->_120, z = p->_124;
            if (radius >= 0.0f) {
                render::ViewLink* fl = view->cameras.next.get();
                Camera* cam = fl != ring ? fl->camera.get() : nullptr;
                const Mat4* world = camera_world_of(cam);
                if (u64(cam->_f0) < u64(cam->stamp)) {
                    cam->_f0 = u64(cam->stamp);
                    Mat4 inv;
                    render::mat4_inverse_rigid(&inv, world);
                    cam->projection = inv;
                    cam->dirty = 1;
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
            auto* shader = ptr<u8>(u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(addr_of(p->class8.get()) + 8)))));
            part_shader_hook(*reinterpret_cast<be<u32>*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(shader + 0x64))) + 0x38));
        }
        const u32 table = u32(p->sounds) * 7 + set * 35 + u32(p->mode);
        draw_list_add(view, table, p, 0x20, packet);
    }
}

}  // namespace gowc::engine
