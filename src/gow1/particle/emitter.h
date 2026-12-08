// SuperMedo God of War Collection PC - decompiled GOW1: particle emitters (class 30's 0xd0-byte objects,
// built by engine/c30_factory.cpp). An emitter is a node under an instance, bound by name to a class-19
// particle system (engine/c13_part.h); every frame its type list emits rate * step particles into the
// system through a ParticleWriter, spread over the frame's motion when the emitter moves.
#pragma once
#include "gowc/types.h"
#include "gowc/game.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/object.h"
#include "gow1/particle/emitter_motion.h"

namespace gowc::particle {

// the emitter's 0x58-byte parameters (definition +0x44; reset copies it back each time)
struct EmitterParams {
    be<f32> dir[3];      // 0x00 the cone axis (local)
    be<f32> cone;        // 0x0c the cone's half angle, a fraction of 90 degrees
    be<f32> speed;       // 0x10 mean start speed (PS2 units, x16)
    be<f32> speed_var;   // 0x14 its full spread
    be<f32> radius_min;  // 0x18 start distance from the emitter along the particle's direction (x16)
    be<f32> radius_max;  // 0x1c
    be<f32> rate;        // 0x20 particles per frame step (<= 0: off)
    u8 _24[0x34];
};
GOWC_SIZE(EmitterParams, 0x58);

// what the type list calls for each new particle: (the velocity just written, a basis, the particle's
// orientation field). The cone emitter passes an uninitialised basis (see emitter_list_update).
using EmitterXform = void (*)(engine::Vec4 vel, engine::Mat4* basis, be<f32>* dst);

struct Emitter;
struct EmitterVt {
    void (*dtor)(Emitter* o);          // 0x00
    void (*destroy)(Emitter* o);       // 0x04
    void (*on_activate)(Emitter* o);   // 0x08
    void (*slot_0c)(Emitter* o);       // 0x0c
    void (*reset)(Emitter* o);         // 0x10
};

// flags (+0xbc)
enum : u32 {
    kEmitterOwnsParams = 1,   // params is a private copy (reset copies the definition back into it)
    kEmitterRestart = 2,      // hidden/stopped: the motion restarts with the next emission
    kEmitterFade = 4,         // the emission rate fades with the camera distance
};

struct Emitter {
    bep<const EmitterVt> vt;       // 0x00
    be<u32> _04;
    engine::Node node;             // 0x08 (owner instance at +0x20, definition at +0x24)
#if GOWC_GAME == 1
    be<u32> list;                  // 0x78 (GOW2 has neither word: every field below sits 8 bytes lower there)
    be<u32> kind;                  // 0x7c definition +0x10
#endif
    engine::Vec4 offset;           // 0x80 added to every particle's position
    engine::Vec4 vel_offset;       // 0x90 added to every particle's velocity (the motion's, flags 0x10000)
    bep<EmitterParams> params;     // 0xa0
    bep<EmitterMotion> motion;     // 0xa4
    bep<engine::C13Part> system;   // 0xa8
    bep<u8> sibling;               // 0xac a type-13 class-30 object of the same owner, bound by name
    be<u32> type;                  // 0xb0
    be<f32> scale;                 // 0xb4 rate scale (1)
    be<f32> carry;                 // 0xb8 the fraction of a particle left from the last frame
    be<u32> flags;                 // 0xbc
    be<s32> xform_field;           // 0xc0 format byte index of the field the xform writes (-1: none)
    bep<void> xform;               // 0xc4 EmitterXform (PS3: an OPD from 0x531798)
    be<u32> xform_kind;            // 0xc8 column of the xform table (GOW2 0xc0)
#if GOWC_GAME == 1
    u8 _cc[4];
#endif
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Emitter, node, 0x08);
GOWC_OFFSET(Emitter, offset, GOWC_PICK(0x80, 0x78));
GOWC_OFFSET(Emitter, params, GOWC_PICK(0xa0, 0x98));
GOWC_OFFSET(Emitter, motion, GOWC_PICK(0xa4, 0x9c));
GOWC_OFFSET(Emitter, system, GOWC_PICK(0xa8, 0xa0));
GOWC_OFFSET(Emitter, sibling, GOWC_PICK(0xac, 0xa4));
GOWC_OFFSET(Emitter, type, GOWC_PICK(0xb0, 0xa8));
GOWC_OFFSET(Emitter, flags, GOWC_PICK(0xbc, 0xb4));
GOWC_OFFSET(Emitter, xform_field, GOWC_PICK(0xc0, 0xb8));
GOWC_OFFSET(Emitter, xform_kind, GOWC_PICK(0xc8, 0xc0));
#pragma clang diagnostic pop
GOWC_SIZE(Emitter, GOWC_PICK(0xd0, 0xc8));

inline engine::Instance* emitter_owner(Emitter* o) { return o->node.owner.get(); }
inline const u8* emitter_def(Emitter* o) { return reinterpret_cast<const u8*>(o->node.def.get()); }

// the class-30 type list of the cone emitters (12 bytes, vtable 0x4d7c78)
struct EmitterList {
    bep<void> vt;                 // 0x00
    bep<engine::ObjLink> head;    // 0x04
    bep<engine::ObjLink> tail;    // 0x08
};

void emitter_list_update(EmitterList* l, engine::ObjClass* c);   // 0x3a8be8 the cone emitters
void emitter_sphere_list_update(EmitterList* l, engine::ObjClass* c);   // 0x3a9560
void emitter_mesh_list_update(EmitterList* l, engine::ObjClass* c);     // 0x3a8270 (emits off the sibling's mesh)
void emitter_list_update_6f80(EmitterList* l, engine::ObjClass* c);     // 0x3a6f80 (shape 0x1e97cc)
void emitter_list_update_bb44(EmitterList* l, engine::ObjClass* c);     // 0x3abb44
void emitter_list_update_b1cc(EmitterList* l, engine::ObjClass* c);     // 0x3ab1cc
void emitter_list_update_a854(EmitterList* l, engine::ObjClass* c);     // 0x3aa854
void emitter_list_update_9edc(EmitterList* l, engine::ObjClass* c);     // 0x3a9edc
void emitter_curve_list_update(EmitterList* l, engine::ObjClass* c);   // 0x3a78f8 (off the sibling's curve)
void emitter_bone_list_update(EmitterList* l, engine::ObjClass* c);    // 0x3a5dc8 (along the owner's bones)
void emitter_bone_emit(Emitter* o, be<f32>* pos, be<f32>* vel, be<f32>* basis);   // 0x1d80d4 (emitter_bones_b.cpp)
void emitter_curve_matrix(Emitter* o);                           // 0x1ec3a4
void emitter_curve_emit(Emitter* o, be<f32>* pos, be<f32>* vel); // 0x1eb87c
void emitter_sphere_emit(Emitter* o, be<f32>* pos, be<f32>* vel);      // 0x1e9e50
void emitter_bind(Emitter* o, engine::C13Part* system);         // 0x1ed07c
s32 emitter_count(Emitter* o);                                   // 0x1ed954 particles to emit this frame
f32 emitter_camera_fade(Emitter* o);                             // 0x1ed280
void emitter_system_matrix(Emitter* o);                          // 0x1ee05c scratch.cur = world * system^-1
void emitter_mesh_matrix(Emitter* o);                            // 0x1e9328 scratch.cur = the sibling's world * system^-1
void emitter_mesh_emit(Emitter* o, be<f32>* pos, be<f32>* vel, be<f32>* orient);   // 0x1eb13c
void emitter_box_emit(Emitter* o, be<f32>* pos, be<f32>* vel);   // 0x1ea9ac one particle out of the box
void emitter_cylinder_emit(Emitter* o, be<f32>* pos, be<f32>* vel);   // 0x1ea06c one particle out of the cylinder
void emitter_torus_emit(Emitter* o, be<f32>* pos, be<f32>* vel);   // 0x1ec700 one particle out of the torus
void emitter_ball_emit(Emitter* o, be<f32>* pos, be<f32>* vel);   // 0x1ea4e0 one particle out of the ball
void emitter_cone_solid_emit(Emitter* o, be<f32>* pos, be<f32>* vel);   // 0x1ecbec one particle out of the solid cone
void emitter_scaled_matrix(Emitter* o);                          // 0x1e97cc scratch.cur / .vel for the scaled shapes
void emitter_cone_matrix(Emitter* o);                            // 0x1e9548 scratch.cur = cone basis * that
void emitter_cone_emit(Emitter* o, be<f32>* pos, be<f32>* vel);  // 0x1eadf0

extern const EmitterXform g_emitter_xforms[36];                  // 0x531798 6 rows x 6 kinds

}  // namespace gowc::particle
