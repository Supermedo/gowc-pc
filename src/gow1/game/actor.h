// SuperMedo God of War Collection PC - decompiled GOW1: the game's actor classes (0x47138.., 0x60970..0x6a984).
// An actor drives one Instance (+4). Class chain (PS3 vtables, 31 slots each):
//   ActorRoot 0x4d1af8 -> Actor 0x4d1a70 -> PhysActor 0x4d1498 -> PushObject 0x4d1be0 (PushPull's object)
// Unknown fields keep their offset in the name.
#pragma once
#include "gow1/engine/object.h"
#include "gow1/vfs/tweak_template.h"
#include "gowc/game.h"

namespace gowc::engine {

using ActorFn = void (*)();   // vtable slots (types differ per slot; cast at the call)

// Per-game layout: GOW2 (vtable 0x511750; its own code in src/gow2/game/creature2.cpp) adds the template words at
// +0x8, a word after _138, one after _170, one after _188, words around the listener and a block before the circle;
// the physics actor's part sits 0x34 later and is 0x14 longer. Offsets: GOW1 first, GOW2 in brackets. Evidence: the
// same code reading both displacements (work/b92_tally.py, work/b92_actorfit.py over shape pairs: actor_set_xform
// 0x60db4/0x65558, actor_point 0x46fb8/0x68684, phys_actor_reset 0x472fc/0x67dcc, phys_actor_follow_joint
// 0x47674/0x68504, actor_set_164 0x5f8bc/0x62228), GOW2's clears (actor_fields_clear2, phys_actor_fields_clear2)
// and GOW2's circle code (0x66874 reads +0x1d8).
struct Actor {
    bep<const ActorFn> vt;      // 0x000
    bep<Instance> instance;     // 0x004 the owner's instance
#if GOWC_GAME == 2
    bep<void> tmpl;             //       [0x008] the template given to the constructor
    bep<void> tmpl_record;      //       [0x00c] its level record (the world's default level)
#endif
    Vec4 basis[4];              // 0x008 [0x010] set by the init (0x6837c): right, up, forward, position
    Mat4 xf;                    // 0x048 [0x050] the current transform (actor_set_xform 0x60db4)
    Mat4 xf_prev;               // 0x088 [0x090] the previous one
    Vec4 pos_prev;              // 0x0c8 [0x0d0] its position row
    Vec4 vel;                   // 0x0d8 [0x0e0] 0 (actor_point 0x46fb8: scaled by the step)
    Vec4 _0e8;                  // 0x0e8 [0x0f0] 0
    Vec4 _0f8;                  // 0x0f8 [0x100] 0 (reset)
    Vec4 _108;                  // 0x108 [0x110] the basis position (reset)
    Vec4 size;                  // 0x118 [0x120] Push template +0x18 * 32, +0x1c * 16, +0x18 * 32, 0
    Vec4 point;                 // 0x128 [0x130] a point in the transform's frame (0, 6.4, 0, 0)
    be<f32> _138;               // 0x138 [0x140] size.y - 6.4
#if GOWC_GAME == 2
    u8 _144_g2[4];              //       [0x144]
#endif
    Vec4 _13c;                  // 0x13c [0x148] 1, 1, 1, 1
    u8 _14c[4];                 // 0x14c [0x158]
    be<f32> _150;               // 0x150 [0x15c] 0
    be<f32> _154;               // 0x154 [0x160] 1 (the init: length of the template's up vector)
    be<f32> _158;               // 0x158 [0x164] 1
    be<f32> _15c;               // 0x15c [0x168] -1 (GOW2's clear stores the word 0)
    be<u32> state;              // 0x160 [0x16c] 0; low 11 bits: the motion state (1 idle push object, 8 stopped)
    be<f32> _164;               // 0x164 [0x170] clamped to 0.._168 (0x5f8bc)
    be<f32> _168;               // 0x168 [0x174] 0
    u8 _16c[4];                 // 0x16c [0x178]
#if GOWC_GAME == 2
    be<u32> _17c_g2;            //       [0x17c] 0 (GOW2's actor reset 0x6733c, last)
#endif
    be<f32> _170;               // 0x170 [0x180] 0 (reset; GOW2's reset clears +0x180 where GOW1's clears +0x170)
    bep<Actor> link;            // 0x174 [0x184] an actor this one is tied to (0x5faac unties both)
    bep<Actor> link2;           // 0x178 [0x188] another (reset unties it too)
    be<s32> _17c;               // 0x17c [0x18c] -1
    be<u32> _180;               // 0x180 [0x190] 0; low byte: what the tie is (0x5faac)
    be<f32> _184;               // 0x184 [0x194] 0
    be<f32> _188;               // 0x188 [0x198] 0
#if GOWC_GAME == 2
    be<u32> _19c_g2;            //       [0x19c] 0
#endif
    bep<Obj> body;              // 0x18c [0x1a0] the instance's class 26 node (made if it has none)
    bep<Obj> body2;             // 0x190 [0x1a4] a second class 26 node (made by the init)
    bep<Obj> model;             // 0x194 [0x1a8] the instance's class 15 model part (actor_bind_model 0x60970)
    bep<Obj> c39;               // 0x198 [0x1ac] the instance's class 39 object (or null)
#if GOWC_GAME == 2
    be<u32> _1b0_g2;            //       [0x1b0] 0
#endif
    bep<void> listener;         // 0x19c [0x1b4] the behaviour listener driving it (PushPull); GOW2 not pinned yet
#if GOWC_GAME == 2
    be<u32> _1b8_g2;            //       [0x1b8] 0
#endif
    bep<void> frame;            // 0x1a0 [0x1bc] the level frame named by the instance def (+0xc)
#if GOWC_GAME == 2
    bep<void> hit_volumes;      //       [0x1c0] the hit volumes (GOW2 0xe448c)
    bep<void> group_link;       //       [0x1c4] the group link
    be<u32> _1c8_g2;            //       [0x1c8] 0
    u8 list_count;              //       [0x1cc] the template's +0x10 list: count
    u8 list[7];                 //       [0x1cd] its bytes
    be<u32> _1d4_g2;            //       [0x1d4] 0
#endif
    bep<Node> circle;           // 0x1a4 [0x1d8] the "goMiniGameCircle" marker (0x6112c; GOW2 0x66874)
    be<f32> _1a8;               // 0x1a8 [0x1dc] -1
};
GOWC_SIZE(Actor, GOWC_PICK(0x1ac, 0x1e0));

struct PhysActor : Actor {
    Mat4 xform;                 // 0x1ac [0x1e0] identity
    Vec4 _1ec;                  // 0x1ec [0x220] 0
    Vec4 _1fc;                  // 0x1fc [0x230] 0
    Vec4 _20c;                  // 0x20c [0x240] 0
    be<u32> _21c;               // 0x21c [0x250] g_0052bbc0 +0x28 (GOW2: g_0056bcb8)
    be<u32> _220, _224, _228, _22c, _230, _234, _238;   // 0x220.. [0x254..] 0
    be<s32> _23c;               // 0x23c [0x270] -1
    be<u32> _240, _244;         // 0x240 [0x274] 0
#if GOWC_GAME == 2
    be<u16> _27c_g2;            //       [0x27c] 0xffff
    u8 _27e_g2[0x12];           //       [0x27e]
#endif
};
GOWC_SIZE(PhysActor, GOWC_PICK(0x248, 0x290));

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
// GOW1's offsets (unchanged) and GOW2's
GOWC_OFFSET(Actor, instance, 0x004);
GOWC_OFFSET(Actor, basis, GOWC_PICK(0x008, 0x010));
GOWC_OFFSET(Actor, xf, GOWC_PICK(0x048, 0x050));
GOWC_OFFSET(Actor, xf_prev, GOWC_PICK(0x088, 0x090));
GOWC_OFFSET(Actor, pos_prev, GOWC_PICK(0x0c8, 0x0d0));
GOWC_OFFSET(Actor, vel, GOWC_PICK(0x0d8, 0x0e0));
GOWC_OFFSET(Actor, _0e8, GOWC_PICK(0x0e8, 0x0f0));
GOWC_OFFSET(Actor, _0f8, GOWC_PICK(0x0f8, 0x100));
GOWC_OFFSET(Actor, _108, GOWC_PICK(0x108, 0x110));
GOWC_OFFSET(Actor, size, GOWC_PICK(0x118, 0x120));
GOWC_OFFSET(Actor, point, GOWC_PICK(0x128, 0x130));
GOWC_OFFSET(Actor, _138, GOWC_PICK(0x138, 0x140));
GOWC_OFFSET(Actor, _13c, GOWC_PICK(0x13c, 0x148));
GOWC_OFFSET(Actor, _150, GOWC_PICK(0x150, 0x15c));
GOWC_OFFSET(Actor, _154, GOWC_PICK(0x154, 0x160));
GOWC_OFFSET(Actor, _158, GOWC_PICK(0x158, 0x164));
GOWC_OFFSET(Actor, _15c, GOWC_PICK(0x15c, 0x168));
GOWC_OFFSET(Actor, state, GOWC_PICK(0x160, 0x16c));
GOWC_OFFSET(Actor, _164, GOWC_PICK(0x164, 0x170));
GOWC_OFFSET(Actor, _168, GOWC_PICK(0x168, 0x174));
GOWC_OFFSET(Actor, _170, GOWC_PICK(0x170, 0x180));
GOWC_OFFSET(Actor, link, GOWC_PICK(0x174, 0x184));
GOWC_OFFSET(Actor, link2, GOWC_PICK(0x178, 0x188));
GOWC_OFFSET(Actor, _17c, GOWC_PICK(0x17c, 0x18c));
GOWC_OFFSET(Actor, _180, GOWC_PICK(0x180, 0x190));
GOWC_OFFSET(Actor, _184, GOWC_PICK(0x184, 0x194));
GOWC_OFFSET(Actor, _188, GOWC_PICK(0x188, 0x198));
GOWC_OFFSET(Actor, body, GOWC_PICK(0x18c, 0x1a0));
GOWC_OFFSET(Actor, body2, GOWC_PICK(0x190, 0x1a4));
GOWC_OFFSET(Actor, model, GOWC_PICK(0x194, 0x1a8));
GOWC_OFFSET(Actor, c39, GOWC_PICK(0x198, 0x1ac));
GOWC_OFFSET(Actor, listener, GOWC_PICK(0x19c, 0x1b4));
GOWC_OFFSET(Actor, frame, GOWC_PICK(0x1a0, 0x1bc));
GOWC_OFFSET(Actor, circle, GOWC_PICK(0x1a4, 0x1d8));
GOWC_OFFSET(Actor, _1a8, GOWC_PICK(0x1a8, 0x1dc));
GOWC_OFFSET(PhysActor, xform, GOWC_PICK(0x1ac, 0x1e0));
GOWC_OFFSET(PhysActor, _1ec, GOWC_PICK(0x1ec, 0x220));
GOWC_OFFSET(PhysActor, _1fc, GOWC_PICK(0x1fc, 0x230));
GOWC_OFFSET(PhysActor, _20c, GOWC_PICK(0x20c, 0x240));
GOWC_OFFSET(PhysActor, _21c, GOWC_PICK(0x21c, 0x250));
GOWC_OFFSET(PhysActor, _220, GOWC_PICK(0x220, 0x254));
GOWC_OFFSET(PhysActor, _238, GOWC_PICK(0x238, 0x26c));
GOWC_OFFSET(PhysActor, _23c, GOWC_PICK(0x23c, 0x270));
GOWC_OFFSET(PhysActor, _244, GOWC_PICK(0x244, 0x278));
#if GOWC_GAME == 2
GOWC_OFFSET(Actor, tmpl, 0x008);
GOWC_OFFSET(Actor, tmpl_record, 0x00c);
GOWC_OFFSET(Actor, hit_volumes, 0x1c0);
GOWC_OFFSET(Actor, group_link, 0x1c4);
GOWC_OFFSET(Actor, list_count, 0x1cc);
GOWC_OFFSET(PhysActor, _27c_g2, 0x27c);
#endif
#pragma clang diagnostic pop

// the small object at PushObject +0x278 (vtable 0x4d1c68)
struct PushLink {
    bep<const ActorFn> vt;      // 0x00
    be<u32> _04;                // 0x04 0
};

// the model joints "handle1".."handle8" a push object is grabbed by (0x38 bytes, vtable 0x4d1c78, from its own
// pool 0xd8d5c)
struct GrabHandles {
    bep<const ActorFn> vt;      // 0x00
    be<s32> joints[8];          // 0x04
    be<u32> count;              // 0x24
    be<f32> _28;                // 0x28 1
    be<f32> _2c;                // 0x2c 2
    be<f32> _30;                // 0x30 0.3
    be<f32> _34;                // 0x34 0 (0.5 for kind 5)
};
GOWC_SIZE(GrabHandles, 0x38);

struct PushObject : PhysActor {
    bep<vfs::TemplateInstance> tmpl;   // 0x248 the Push template entry
    be<u16> kind;               // 0x24c the entry's +0x14
    u8 _24e[2];
    be<f32> _250;               // 0x250 0
    bep<Obj> anim;              // 0x254 the instance model's animation player
    be<u32> _258;               // 0x258 0
    be<f32> clip_length;        // 0x25c the longest clip the player runs (1 without a player)
    be<f32> _260;               // 0x260 0 (kinds 3, 4)
    be<u32> _264;               // 0x264 0
    u8 _268[4];
    be<s32> arg;                // 0x26c the PushPull data's +4
    be<u32> _270;               // 0x270 0
    bep<GrabHandles> handles;   // 0x274
    PushLink link;              // 0x278
    be<u16> _280;               // 0x280 0x500 (init)
    u8 _282;                    // 0x282
    u8 always_on;               // 0x283 g_00539594 or a WadInfo prefill was running at construction
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PushObject, kind, GOWC_PICK(0x24c, 0x294));
GOWC_OFFSET(PushObject, arg, GOWC_PICK(0x26c, 0x2b4));
GOWC_OFFSET(PushObject, handles, GOWC_PICK(0x274, 0x2bc));
GOWC_OFFSET(PushObject, link, GOWC_PICK(0x278, 0x2c0));
GOWC_OFFSET(PushObject, always_on, GOWC_PICK(0x283, 0x2cb));
#pragma clang diagnostic pop
GOWC_SIZE(PushObject, GOWC_PICK(0x284, 0x2cc));   // GOW2: the fields 0x48 later (only 0x248 -> 0x290 seen)

// the level definition of a class 26 object
struct C26Def : ObjDef {
    be<u32> _10[5];             // 0x10 0
    be<u32> flags;              // 0x24 0x400
    be<u32> _28[7];             // 0x28 0
    u8 kind;                    // 0x44
    u8 _45;                     // 0x45 0
    be<u16> _46;                // 0x46 0
    be<f32> a;                  // 0x48
    be<f32> b;                  // 0x4c
    u8 _50;                     // 0x50 0
    u8 _51[3];
};
GOWC_SIZE(C26Def, 0x54);
void c26_def_init(C26Def* d, f32 a, f32 b, u8 kind);   // 0x1b0390
void c26_def_init_empty(C26Def* d);                     // 0x1b00e8
void c26_obj_mark_fixed(Obj* o);                        // 0x1b050c
void c26_obj_set_flags(Obj* o, u32 flags);              // 0x1aebc8
Node* actor_make_body(Instance* in, Node* src);         // 0x6310c
void actor_set_164(Actor* a, f32 v);                    // 0x5f8bc (src/engine/game/actor_fields.cpp)
void actor_set_xform(Actor* a, const Mat4* m);          // 0x60db4 (src/engine/game/actor_fields.cpp)
Vec4* actor_point(Vec4* out, Actor* a, Vec4 off, f32 t);   // 0x46fb8 (src/engine/game/actor_fields.cpp)
void instance_wake_parts(Instance* in);                 // 0x5fe1c
void actor_wake(PhysActor* a);                          // 0x61be0 its instance tree woken, aura shown

void actor_construct(Actor* a, Obj* owner);                                      // 0x635e8
void phys_actor_construct(PhysActor* a, Obj* owner);                             // 0x47138
void actor_destruct(Actor* a);                                                  // 0x615f4
void actor_destruct_body(Actor* a);                                             // 0x616ac
void actor_delete(Actor* a);                                                    // 0x61524
void phys_actor_destruct(PhysActor* a);                                         // 0x34f520
void phys_actor_delete(PhysActor* a);                                           // 0x34f5b4
void actor_reset(Actor* a);                                                     // 0x61764
void actor_place(Actor* a, const Mat4* m);                                      // 0x60f10 (slot 5)
void phys_actor_place(PhysActor* a, const Mat4* m);
Vec4* turn_flat(f32 t, Vec4* out, Vec4 from, Vec4 to, f32* turned);   // 0x4742c
f32 ease_speed(f32 target, f32 cur, f32 up, f32 down, f32 min_speed);   // 0x4724c
u32 actor_targetable(void* a);   // 0x5f900 the combat control's +0x1ac bit 0x200 (0: no control); set: NOT aimed at
Vec4* phys_actor_up(Vec4* out, PhysActor* a);                               // 0x47908 (slot 4)                             // 0x47394
void actor_bind_model(Actor* a);                                                 // 0x60970
void push_object_init(PushObject* o, vfs::TemplateInstance* t, s32 b);           // 0x6837c
void push_object_construct(PushObject* o, Obj* owner, vfs::TemplateInstance* t, s32 b);   // 0x68bb8
void push_object_set_progress(PushObject* o, f32 t);   // 0x67458 (0x3f7)
void push_object_stop(PushObject* o);                 // 0x668d8 (0x3f9: nothing)

// the actor root's and the PhysActor's tables (actor.cpp; rope/ code writes them back in its destructors)
extern const ActorFn k_actor_root_vt[5];    // 0x4d1af8
extern const ActorFn k_phys_actor_vt[31];   // 0x4d1498

struct CollHit;
void actor_hit_material(Actor* a, CollHit* hit);   // 0x46c2c a hit's material damages the actor

}  // namespace gowc::engine
