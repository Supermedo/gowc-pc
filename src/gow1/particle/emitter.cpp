// SuperMedo God of War Collection PC - decompiled GOW1: the cone particle emitters' frame (type list vtable
// 0x4d7c78, see emitter.h) and the emitter helpers the other emitter shapes share.
#include "gow1/particle/emitter.h"

#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step (1/60 s = 1)
// the other emitter shapes' matrix and emit functions, not decompiled yet
}

namespace gowc::particle {

using engine::C13Part;
using engine::Mat4;
using engine::Vec4;

// The particle system's format says which orientation field the particles have (a field code & 3 below 2 is
// in a stream; 2 means the field is not there): field 7 -> row 5, 8 -> row 4, 6 and 4 -> row 3, 6 -> row 1,
// 4 -> row 2, none -> row 0 (no writer).
// emitter_bind (0x1ed07c) moved to src/engine/particle/emitter_bind.cpp (GOW2 0x2ce0d4 is the same code with the GOW2 Emitter layout)
void emitter_bind(Emitter* o, C13Part* system);

// emitter_camera_fade (0x1ed280) moved to src/engine/particle/camera_fade.cpp (GOW2 0x2ce300)

// How many particles this frame: rate * step * scale (times the camera fade), plus last frame's fraction.
// An emitter whose owner animates (or is flagged 2) gets a motion record the first time.
// @gow1 001ed954
s32 emitter_count(Emitter* o) {
    engine::Instance* owner = emitter_owner(o);
    if (u32(owner->flags) & 8) o->flags = u32(o->flags) | kEmitterRestart;
    EmitterMotion* m = o->motion.get();
    if (!m) {
        owner = emitter_owner(o);
        const u32 anim = addr_of(owner->children[engine::child_slot(3)].get());
        if ((u32(owner->flags) & 2) || (anim != 0 && anim != 0x14)) {
            m = motion_create();
            o->motion = m;
        }
    }
    if (m) motion_add_time(m, g_0052b750);
    f32 n = (f32(o->params->rate) * f32(g_0052b750)) * f32(o->scale);
    if (u32(o->flags) & kEmitterFade) {
        f32 fade = emitter_camera_fade(o);
        if (fade != fade) fade = 1.0f;
        n = n * fade;
    }
    const f32 acc = n + f32(o->carry);
    const s32 count = s32(acc);
    o->carry = acc - f32(count);
    if (count != 0 && (u32(o->flags) & kEmitterRestart)) {
        if (EmitterMotion* mm = o->motion.get()) motion_reset(mm);
        o->flags = u32(o->flags) & ~u32(kEmitterRestart);
    }
    return count;
}

// emitter_system_matrix (0x1ee05c) and emitter_mesh_matrix (0x1e9328) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2cf138 / 0x2e8008 are the same code with the GOW2 layouts)

// emitter_scaled_matrix (0x1e97cc) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2e86c8)

// emitter_cone_matrix (0x1e9548) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2e8444)

// emitter_box_emit (0x1ea9ac), emitter_cylinder_emit (0x1ea06c), emitter_cone_solid_emit (0x1ecbec),
// emitter_ball_emit (0x1ea4e0) and emitter_torus_emit (0x1ec700) moved to src/engine/particle/emitter_shapes.cpp
// (GOW2 0x2ea308 / 0x2e99d8 / 0x2e9568 / 0x2e9e44 / 0x2e9084)

// emitter_cone_emit (0x1eadf0) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2ea744)

namespace {

void call_xform(void* xf, be<f32>* vel, Mat4* basis, be<f32>* dst) {
    reinterpret_cast<EmitterXform>(xf)(*reinterpret_cast<const Vec4*>(vel), basis, dst);
}

}  // namespace

// emitter_sphere_emit (0x1e9e50) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2e8228)

// emitter_mesh_emit (0x1eb13c) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2eb5b8)

// emitter_curve_matrix (0x1ec3a4) and emitter_curve_emit (0x1eb87c) moved to src/engine/particle/emitter_shapes.cpp (GOW2 0x2e8d28 / 0x2eaa90)

namespace {

void shape_matrix_97cc(Emitter* o) { emitter_scaled_matrix(o); }
// the shapes whose emit ignores the basis argument
template <void (*E)(Emitter*, be<f32>*, be<f32>*)>
void emit3(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { E(o, p, v); }
void emit_c700(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { emitter_torus_emit(o, p, v); }
void emit_cbec(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { emitter_cone_solid_emit(o, p, v); }
void emit_a06c(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { emitter_cylinder_emit(o, p, v); }
void emit_a4e0(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { emitter_ball_emit(o, p, v); }
void emit_a9ac(Emitter* o, be<f32>* p, be<f32>* v, be<f32>*) { emitter_box_emit(o, p, v); }

// The type lists' frame (one per emitter shape, the same code with the shape's matrix and emit): deactivate the killed emitters; for each live one bound to a particle system with
// a positive rate and a visible joint, emit this frame's particles into the system (spread along the
// frame's motion when the emitter moved), then restore the parameters from the definition.
// Emit gets the orientation it may write (the field itself without an orientation writer, else the basis
// the writer reads). Quirk: the cone / sphere emits never fill it, so their writers read a stack area the
// PS3 leaves as it is; here it is zeroed.
template <void (*Matrix)(Emitter*), void (*Emit)(Emitter*, be<f32>*, be<f32>*, be<f32>*)>
void list_update(EmitterList* l, engine::ObjClass* c) {
    ParticleScratch& s = g_particle_scratch;
    for (engine::ObjLink* link = l->head.get(); link;) {
        engine::ObjLink* const next = link->next.get();
        engine::ObjHdr* hdr = engine::obj_from_active_link(link);
        link = next;
        const u16 state = hdr->state;
        if (state & engine::kObjStatePaused) continue;
        if (state & (engine::kObjStateKill | engine::kObjStateDestroy)) {
            c->vt->deactivate(c, hdr);
            continue;
        }
        auto* o = reinterpret_cast<Emitter*>(reinterpret_cast<u8*>(hdr) - 8);
        C13Part* sys = o->system.get();
        if (!sys) continue;
        if (f32(o->params->rate) <= 0.0f || !engine::node_joint_visible(&o->node)) {
            o->flags = u32(o->flags) | kEmitterRestart;
            continue;
        }

        const s32 n = emitter_count(o);
        if (n != 0) {
            Matrix(o);
            EmitterMotion* m = o->motion.get();
            Mat4 basis{};
            ParticleWriter w;
            const u8* fmt;
            if (m && (motion_push(m, &s.cur), n > 1) && motion_moved(m)) {
                // spread over the motion: steps+1 positions along the curve this frame
                const f32 fn = f32(n);
                const f32 dtime = f32(g_0052b750) / fn;
                const s32 xfield0 = o->xform_field;
                void* const xf = o->xform.get();
                const bool add_vel = (u32(engine::c13_def(sys)->flags) & 0x10000) != 0;
                motion_fit(m);
                if (add_vel) {
                    Vec4 v;
                    motion_velocity(&v, m, 0.0f);
                    o->vel_offset.w = f32(v.w);
                    o->vel_offset.x = f32(v.x);
                    o->vel_offset.y = f32(v.y);
                    o->vel_offset.z = f32(v.z);
                }
                const s32 steps = motion_steps(m);
                f32 time = 0.0f, at = 0.0f, frac = 0.0f;
                const f32 fs = f32(steps + 1);
                const f32 per = fs / fn;
                const f32 sub = 1.0f / fs;
                writer_begin(&w, sys, n);
                be<f32>* dst = basis.m;
                while (s32(w.count) != 0) {
                    fmt = w.format.get();
                    be<f32>* pos = writer_field(w, fmt[1], 0xf0);
                    be<f32>* vel = writer_field(w, fmt[2], 0xf0);
                    if (xfield0 >= 0) dst = writer_field(w, fmt[s32(o->xform_field)], 0xf0);
                    frac = frac + per;
                    if (frac >= 1.0f) {
                        const f32 whole = f32(s32(frac));
                        at = std::fmaf(sub, whole, at);
                        frac = frac - whole;
                        motion_eval(at, m, &s.cur);
                        if (add_vel) {
                            Vec4 v;
                            motion_velocity(&v, m, at);
                            o->vel_offset.y = f32(v.y);
                            o->vel_offset.x = f32(v.x);
                            o->vel_offset.z = f32(v.z);
                            o->vel_offset.w = f32(v.w);
                        }
                    }
                    if (!xf) {
                        Emit(o, pos, vel, dst);
                    } else {
                        Emit(o, pos, vel, basis.m);
                        call_xform(xf, vel, &basis, dst);
                    }
                    time = time + dtime;
                    *writer_field(w, w.format.get()[0], 0xfc) = time + f32(w.birth);
                    writer_advance(w);
                }
            } else {
                const f32 dtime = f32(g_0052b750) / f32(n);
                void* const xf = o->xform.get();
                f32 time = 0.0f;
                if (s32(o->xform_field) < 0) {
                    writer_begin(&w, sys, n);
                    while (s32(w.count) != 0) {
                        time = time + dtime;
                        fmt = w.format.get();
                        Emit(o, writer_field(w, fmt[1], 0xf0), writer_field(w, fmt[2], 0xf0), basis.m);
                        *writer_field(w, w.format.get()[0], 0xfc) = time + f32(w.birth);
                        writer_advance(w);
                    }
                } else {
                    writer_begin(&w, sys, n);
                    while (s32(w.count) != 0) {
                        fmt = w.format.get();
                        be<f32>* pos = writer_field(w, fmt[1], 0xf0);
                        be<f32>* vel = writer_field(w, fmt[2], 0xf0);
                        be<f32>* dst = writer_field(w, fmt[s32(o->xform_field)], 0xf0);
                        if (!xf) {
                            Emit(o, pos, vel, dst);
                        } else {
                            Emit(o, pos, vel, basis.m);
                            call_xform(xf, vel, &basis, dst);
                        }
                        time = time + dtime;
                        *writer_field(w, w.format.get()[0], 0xfc) = time + f32(w.birth);
                        writer_advance(w);
                    }
                }
            }
        }
        if (u32(o->flags) & kEmitterOwnsParams)
            std::memcpy(o->params.get(), emitter_def(o) + 0x44, sizeof(EmitterParams));
    }
}

}  // namespace

// @gow1 003a8be8  the cone emitters
// @lib gow1 0031c028 memcpy
void emitter_list_update(EmitterList* l, engine::ObjClass* c) {
    list_update<emitter_cone_matrix, emit3<emitter_cone_emit>>(l, c);
}

// @gow1 003a8270  the mesh surface emitters
void emitter_mesh_list_update(EmitterList* l, engine::ObjClass* c) {
    list_update<emitter_mesh_matrix, emitter_mesh_emit>(l, c);
}

// @gow1 003a9560  the sphere emitters
void emitter_sphere_list_update(EmitterList* l, engine::ObjClass* c) {
    list_update<emitter_system_matrix, emit3<emitter_sphere_emit>>(l, c);
}

// the other shapes, their matrix (0x1e97cc) and emit functions not decompiled yet
// @gow1 003a6f80
void emitter_list_update_6f80(EmitterList* l, engine::ObjClass* c) { list_update<shape_matrix_97cc, emit_c700>(l, c); }
// @gow1 003abb44
void emitter_list_update_bb44(EmitterList* l, engine::ObjClass* c) { list_update<shape_matrix_97cc, emit_cbec>(l, c); }
// @gow1 003ab1cc
void emitter_list_update_b1cc(EmitterList* l, engine::ObjClass* c) { list_update<shape_matrix_97cc, emit_a06c>(l, c); }
// @gow1 003aa854
void emitter_list_update_a854(EmitterList* l, engine::ObjClass* c) { list_update<shape_matrix_97cc, emit_a4e0>(l, c); }
// @gow1 003a9edc
void emitter_list_update_9edc(EmitterList* l, engine::ObjClass* c) { list_update<shape_matrix_97cc, emit_a9ac>(l, c); }

// @gow1 003a78f8  the curve emitters
void emitter_curve_list_update(EmitterList* l, engine::ObjClass* c) {
    list_update<emitter_curve_matrix, emit3<emitter_curve_emit>>(l, c);
}

// @gow1 003a5dc8  the bone emitters (r54; their emit is in emitter_bones_b.cpp)
void emitter_bone_list_update(EmitterList* l, engine::ObjClass* c) {
    list_update<emitter_system_matrix, emitter_bone_emit>(l, c);
}

}  // namespace gowc::particle
