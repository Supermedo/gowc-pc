// SuperMedo God of War Collection PC - decompiled GOW1: the engine's object model (shared by most game code).
//
// GOW keeps the PS2 engine's object model inside C++:
//  * every runtime object starts with an ObjHdr: an id word (flags | type | class), state flags, the links
//    of its class manager's active list and a 0xdeadbeef guard word;
//  * scene objects (Obj) add a sibling link, an owner (the Instance they hang under) and their definition
//    from the level data;
//  * transform nodes (Node, WorldNode) add a local matrix, the parent joint and a cached world matrix;
//  * Instance is the main game object: a WorldNode with 14 lists of child objects (one per class slot);
//  * each class of object has one manager (ObjClass, a C++ class with a vtable) registered in g_obj_classes
//    by class index; it creates, activates, updates and destroys the instances of its class.
// Matrices are row-major 4x4 floats, rows = basis vectors, row 3 = translation (PS2 VU style).
#pragma once
#include "gowc/types.h"

namespace gowc::mem { struct Pool; }

namespace gowc::engine {

// ---------------------------------------------------------------------------------------------------------
// math

struct Mat4 {
    be<f32> m[16];
};
GOWC_SIZE(Mat4, 0x40);

struct Vec4 {
    be<f32> x, y, z, w;
};
GOWC_SIZE(Vec4, 0x10);

// A transform stored compactly in level data: a pointer whose low 2 bits say what follows.
//   0: identity (no data)   1: translation only (one Vec4)   2: rows 0..2 (0x30 bytes, row 3 = 0,0,0,1)
//   3: the full matrix
enum : u32 { kXfIdentity = 0, kXfTranslation = 1, kXfRotation = 2, kXfFull = 3 };
u32 pack_xform(const Mat4* m);                    // 0x156d80 allocates the data from the current heap
void unpack_xform(u32 packed, Mat4* out);         // 0x157a20

// ---------------------------------------------------------------------------------------------------------
// object header

// id word: [31..28] flags (always 4 for live objects) [27..16] type [15..0] class index
constexpr u32 kObjLive = 0x40000000;
inline u32 obj_type(u32 id) { return (id >> 16) & 0xfff; }
inline u32 obj_class(u32 id) { return id & 0xffff; }

// ObjHdr::state bits
enum : u16 {
    kObjStateActive = 0x0004,    // on its manager's active list
    kObjStateNew = 0x0020,       // set by every constructor
};

struct ObjHdr {
    be<u32> id;            // 0x00
    be<u16> state;         // 0x04
    be<u16> slot;          // 0x06 set by the manager's construct (its +0x20)
    bep<ObjHdr> next;      // 0x08 manager's active list
    bep<ObjHdr> prev;      // 0x0c
    be<u32> guard;         // 0x10 0xdeadbeef
};
GOWC_SIZE(ObjHdr, 0x14);

// Level-data definition of an object (the "def" every constructor receives; the real ones are longer).
struct ObjDef {
    be<u32> id;            // 0x00 type/class as in ObjHdr::id
    be<u32> _04;
    be<s16> joint;         // 0x08 parent joint (-1: none, -2/-3: special, see Node)
    be<s16> sub;           // 0x0a
    be<u32> xform;         // 0x0c packed local matrix (pack_xform)
};
GOWC_SIZE(ObjDef, 0x10);

// The unpacked form some level data uses to build an ObjDef (objdef_init_from).
struct ObjDefSrc {
    be<u32> id;            // 0x00
    be<u32> _04;
    be<s16> joint;         // 0x08
    be<s16> sub;           // 0x0a
    be<u32> _0c;
    Mat4 local;            // 0x10
};

void objdef_clear_xform(ObjDef* d);                               // 0x156d54
void objdef_init(ObjDef* d, u32 id, u32 b);                       // 0x156d60 / 0x157194
void objdef_init_from(ObjDef* d, const ObjDefSrc* src, u32 b);    // 0x157140 / 0x157214

struct Instance;

// An object that lives under an Instance (in one of its child lists).
struct Obj : ObjHdr {
    bep<Obj> sibling;      // 0x14 next object in the owner's child list (points at the sibling's +0x14)
    bep<Instance> owner;   // 0x18
    bep<const ObjDef> def; // 0x1c
};
GOWC_SIZE(Obj, 0x20);

inline Obj* obj_from_link(void* link) { return reinterpret_cast<Obj*>(static_cast<u8*>(link) - 0x14); }

// Writes the common header of a newly constructed object (inlined in every constructor).
void obj_header_init(ObjHdr* o, const ObjDef* def);

// ---------------------------------------------------------------------------------------------------------
// transform nodes

// Node::joint values below zero
constexpr s16 kJointNone = -1;      // parented to the owner itself
constexpr s16 kJointOwnerSkel = -2; // the owner's skeleton root
constexpr s16 kJointOwner = -3;     // the owner's world matrix (no skeleton)

struct Node : Obj {
    Mat4 local;            // 0x20
    be<s16> joint;         // 0x60 joint of the owner's skeleton this node follows
    be<s16> attach;        // 0x62 attachment id (see node_find_attachment)
    u8 _pad64[4];
    be<u64> stamp;         // 0x68 g_xform_stamp when the world matrix was last computed (0: never)
};
GOWC_SIZE(Node, 0x70);

struct WorldNode : Node {
    Mat4 world;            // 0x70
};
GOWC_SIZE(WorldNode, 0xb0);

// Every change of a local matrix takes a new stamp; world matrices older than their parent's get rebuilt.
extern be<u64> g_xform_stamp;   // 0x52b228 (starts at 1)

// stamp after a local matrix change: nodes with a parent joint get a fresh stamp, others 0
void node_touch(Node* n);

void node_init_identity(Node* n, const ObjDef* def);               // 0x15704c / 0x15792c
void node_init(Node* n, const ObjDef* def);                        // 0x157c40 / 0x157cb0
void node_set_from_def(Node* n, const ObjDef* def);                // 0x157bb0
void world_node_init(WorldNode* n, const ObjDef* def);             // 0x157d20 / 0x157da4
void world_node_init_identity(WorldNode* n, const ObjDef* def);    // 0x157e28 / 0x157eac
void objdef_get_xform(const ObjDef* d, Mat4* out);                 // 0x157ba8
bool node_update_world(WorldNode* n, u64 stamp);                   // 0x1572f4
void node_get_world(Node* n, Mat4* out);                           // 0x157770
u32 node_joint_visible(Node* n);                                   // 0x1571b4 nonzero: visible
u8* node_find_channel(Node* n);                                    // 0x157268 animation channel
void model_obj_reset(Obj* o);                                      // 0x18e0bc (model_record.cpp) class 15 reset
void c26_obj_bind_channel(Obj* o);                                 // 0x1af4f0 (level_sets.cpp) class 26 reset
void c26_obj_set_follow(Obj* o, u32 mode);                         // 0x1b0c94 (level_sets.cpp)
void c26_obj_release(Obj* o);                                      // 0x1b0f00 (level_sets.cpp)

// ---------------------------------------------------------------------------------------------------------
// the main game object

constexpr int kChildLists = 14;

// class indices (ObjHdr::id low 16 bits) the engine code names directly
enum : u32 {
    kClassInstance = 1,     // child instances
    kClassAnim = 3,         // the animation player
    kClassScript = 4,       // objects with a reset callback at +0x3c
    kClassList23 = 23,      // destroyed first
};

// level definition of an Instance (type 2 records; only the fields the engine reads)
struct InstanceDef {
    be<u32> id;            // 0x00
    be<u32> _04;
    bep<const u8> model_def;   // 0x08 type-4 model definition (or null)
    u8 _unk_0c[0x18];
    be<u16> node_id;       // 0x24 its id in its level's tree (what attach_to names)
    be<u16> flags;         // 0x26 initial Instance::flags
    Vec4 pos;              // 0x28
    be<f32> angles[3];     // 0x38
    be<f32> scale;         // 0x44
    u8 _unk_48[0x10];
    be<f32> start_time;    // 0x58 animation start time
    be<u16> start_clip;    // 0x5c
    u8 _pad5e[2];
    be<s16> attach_to;     // 0x60 the node_id of the instance it hangs from (-1: none)
    be<u16> attach_joint;  // 0x62 ... at this joint
    bep<Instance> instance;    // 0x64 set by the constructor
};
GOWC_OFFSET(InstanceDef, instance, 0x64);

struct Model;

struct Instance : WorldNode {
    be<u32> _b0;                       // 0xb0
    bep<void> scene_list;              // 0xb4 dlist sentinel (8 bytes), made when the first child attaches
    bep<void> children[kChildLists];   // 0xb8 lists of child objects, linked through Obj::sibling
                                       //      (list 13 is not walked by the reset code, which clears it)
    be<u32> flags;                     // 0xf0 inherited by child instances (instance_set_flags)
    bep<void> _f4;                     // 0xf4 dlist sentinel from the class's pool (+0x94)
    be<s32> _f8;                       // 0xf8 -1 after reset
    bep<Model> model;                  // 0xfc model/skeleton state (model.h)
    bfn<void(Instance*, u32 event, u32 arg)> callback;   // 0x100
    be<u32> callback_arg;              // 0x104
};
// offsetof on a derived struct is "conditionally supported"; GCC and Clang give the Itanium layout
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Instance, children, 0xb8);
GOWC_OFFSET(Instance, model, 0xfc);
#pragma clang diagnostic pop

// ---------------------------------------------------------------------------------------------------------
// class managers

struct ObjClass;

// PS3 vtable layout of the class manager base (0x4d16f8); 27 slots
struct ObjClassVt {
    void (*dtor)(ObjClass* self);                                   // 0x00
    void (*destroy_self)(ObjClass* self);                           // 0x04 dtor + free
    void (*register_class)(ObjClass* self);                         // 0x08 g_obj_classes[type] = this
    void (*update_all)(ObjClass* self);                             // 0x0c
    void (*shutdown)(ObjClass* self);                               // 0x10 deactivate all, unregister
    ObjHdr* (*create)(ObjClass* self, const ObjDef* def);           // 0x14 find_existing / alloc + construct
    bool (*activate)(ObjClass* self, ObjHdr* o);                    // 0x18
    void (*update)(ObjClass* self, ObjHdr* o);                      // 0x1c
    bool (*deactivate)(ObjClass* self, ObjHdr* o);                  // 0x20
    void (*destroy)(ObjClass* self, ObjHdr* o);                     // 0x24 if can_free: free
    void (*slot_28)(ObjClass* self, ObjHdr* o);                     // 0x28 (some classes: (self, o, def))
    void (*slot_2c)(ObjClass* self);                                // 0x2c
    void (*pause_all)(ObjClass* self);                              // 0x30
    void (*resume_all)(ObjClass* self);                             // 0x34
    u32 (*slot_38)(ObjClass* self);                                 // 0x38
    void (*slot_3c)(ObjClass* self);                                // 0x3c
    void (*slot_40)(ObjClass* self, ObjHdr* o);                     // 0x40
    u32 (*slot_44)(ObjClass* self);                                 // 0x44
    u32 (*slot_48)(ObjClass* self);                                 // 0x48 a value or an address, by class
    ObjHdr* (*alloc)(ObjClass* self, const ObjDef* def);            // 0x4c
    void* (*slot_50)(ObjClass* self, ObjHdr* o);                    // 0x50 the level an object lives in
    void (*free)(ObjClass* self, ObjHdr* o);                        // 0x54
    bool (*construct)(ObjClass* self, ObjHdr* o, const ObjDef* d);  // 0x58
    bool (*can_free)(ObjClass* self);                               // 0x5c
    bool (*can_deactivate)(ObjClass* self, ObjHdr* o);              // 0x60
    bool (*can_activate)(ObjClass* self, ObjHdr* o);                // 0x64
    ObjHdr* (*find_existing)(ObjClass* self, const ObjDef* def);     // 0x68
};
static_assert(sizeof(ObjClassVt) == 27 * sizeof(void*), "ObjClassVt: 27 slots");

// the active-list link inside ObjHdr (+0x08 next, +0x0c prev): the list holds link addresses
struct ObjLink {
    bep<ObjLink> next;
    bep<ObjLink> prev;
};
inline ObjLink* obj_link(ObjHdr* o) { return reinterpret_cast<ObjLink*>(&o->next); }
inline ObjHdr* obj_from_active_link(ObjLink* l) { return reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(l) - 8); }

// ObjHdr::state bits the class managers use
enum : u16 {
    kObjStateKill = 0x0001,      // deactivate on the next update (with kObjStateDestroy: and destroy)
    kObjStateDestroy = 0x0002,   // destroy when deactivated
    kObjStatePaused = 0x0010,    // skipped by update_all (pause_all copies kObjStateNew into it)
};

struct ObjClass {
    bep<const ObjClassVt> vt;   // 0x00
    ObjHdr hdr;                 // 0x04 (type = this manager's index in g_obj_classes)
    be<u32> max_active;         // 0x18
    be<u32> _1c;                // 0x1c
    be<s32> _20;                // 0x20 -1; copied into ObjHdr::slot of new objects
    bep<ObjLink> active;        // 0x24 first active object's link
    bep<ObjLink> active_tail;   // 0x28
    be<u32> active_count;       // 0x2c
};
GOWC_SIZE(ObjClass, 0x30);

// the manager of class 0 (g_006cffd0[0], class_registry.cpp): its objects are the other managers
struct ClassRegistry : ObjClass {
    be<u32> pause_requested;    // 0x30 the frame pauses every class (cleared by pause_all)
    be<u32> resume_requested;   // 0x34 the frame resumes every class (cleared by resume_all)
};
GOWC_SIZE(ClassRegistry, 0x38);

// the class manager base (vtable 0x4d16f8; its root 0x4d1770 has only the destructors), obj_class.cpp
extern const ObjClassVt g_obj_class_vt;                                // 0x4d16f8
extern const ObjClassVt g_obj_class_root_vt;                           // 0x4d1770 (destructors only)
// the level link pool (class_loader.cpp)
mem::Pool* link_pool();                                                 // 0x1bb960
void set_link_pool(mem::Pool* p);                                      // 0x1bb9dc
void link_free(void* l);                                               // 0x1bb9e8
void pooled_register(ObjClass* c);                                     // 0x37f770 (the pooled manager 0x4d4380)
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef* def);      // 0x37f5c0
void obj_class_dtor(ObjClass* c);                                      // 0x351920 (root: 0x35048c)
void obj_class_destroy_self(ObjClass* c);                              // 0x35192c (root: 0x35094c)
void obj_class_register(ObjClass* c);                                  // 0x3502ac
void obj_class_update_all(ObjClass* c);                                // 0x350870
void obj_class_shutdown(ObjClass* c);                                  // 0x350740
ObjHdr* obj_class_create(ObjClass* c, const ObjDef* def);              // 0x34ff58
bool obj_class_activate(ObjClass* c, ObjHdr* o);                       // 0x35004c
void obj_class_update(ObjClass* c, ObjHdr* o);                         // 0x34fc88 nothing
bool obj_class_deactivate(ObjClass* c, ObjHdr* o);                     // 0x3509c0
void obj_class_destroy(ObjClass* c, ObjHdr* o);                        // 0x350208
void obj_class_pause_all(ObjClass* c);                                 // 0x3506fc
void obj_class_resume_all(ObjClass* c);                                // 0x35082c
// trivial slots of the base
void obj_class_slot_28(ObjClass* c, ObjHdr* o);
void obj_class_slot_2c(ObjClass* c);
u32 obj_class_slot_38(ObjClass* c);
void obj_class_slot_3c(ObjClass* c);
void obj_class_slot_40(ObjClass* c, ObjHdr* o);
u32 obj_class_slot_44(ObjClass* c);
u32 obj_class_slot_48(ObjClass* c);
ObjHdr* obj_class_alloc(ObjClass* c, const ObjDef* def);
void* obj_class_slot_50(ObjClass* c, ObjHdr* o);
ObjClass* c4_obj_parent_level(ObjHdr* o);   // 0x15ad84 instance.cpp: the level's +0x88
void obj_class_free(ObjClass* c, ObjHdr* o);
bool obj_class_construct(ObjClass* c, ObjHdr* o, const ObjDef* def);
bool obj_class_can_free(ObjClass* c);
bool obj_class_can_deactivate(ObjClass* c, ObjHdr* o);
bool obj_class_can_activate(ObjClass* c, ObjHdr* o);
ObjHdr* obj_class_find_existing(ObjClass* c, const ObjDef* def);

// managers by class index (0x6cffd0, owned by the object system at 0x34fc88)
}  // namespace gowc::engine

extern "C" gowc::bep<gowc::engine::ObjClass> g_006cffd0[];   // g_obj_classes
// class index -> Instance::children slot (0x698648)
extern "C" gowc::be<gowc::u32> g_00698648[];                 // g_child_slot

namespace gowc::engine {

inline ObjClass* obj_class_of(const ObjHdr* o) { return g_006cffd0[obj_class(o->id)]; }
inline ObjClass* obj_class_by_index(u32 cls) { return g_006cffd0[cls]; }   // (for src/gow2)
inline ObjClass* class_by_type(u32 i) { return g_006cffd0[i]; }   // (src/gow2 code names no GOW1 placeholder)
inline u32 child_slot(u32 cls) { return g_00698648[cls]; }

// Calls virtual slot n (PS3 byte offset 4*n) of a game C++ object whose class is not decompiled yet. A
// native vtable is an array of native function pointers in slot order.
template <class R, class... A>
R vcall(void* obj, u32 slot, A... args) {
    void* const* vt = static_cast<bep<void* const>*>(obj)->get();
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(obj, args...);
}

// child lists
void instance_add_child(Instance* owner, Obj* child);                 // 0x157fc8
// class 21 (system_class.cpp): a message for an instance, delivered at the end of the update
void message_post(ObjClass* sys, void* instance, const void* msg);    // 0x1414b4
void message_forget(ObjClass* sys, void* instance);                   // 0x14137c queued, timed, handler
void message_handlers_drop(ObjClass* sys, void* instance);            // 0x1410b8
void instance_remove_child(Instance* owner, Obj* child);              // 0x157ffc
void obj_detach(Obj* o);                                              // 0x158040
Obj* instance_find_child(Instance* owner, const ObjDef* def, u32 cls); // 0x15839c
Obj* instance_find_child_any(Instance* owner, const ObjDef* def);     // 0x158934 (first 13 lists)
void instance_destroy_children(Instance* owner, u32 slot);            // 0x157f30
void instance_destroy_all_children(Instance* owner);                  // 0x15840c
void instance_set_flags(Instance* in, u32 bits);                      // 0x1580cc (and child instances)
void instance_clear_flags(Instance* in, u32 bits);                    // 0x15814c
void instance_def_release(void* def);                                   // 0x15a774 (instance.cpp)
void instance_set_callback(Instance* in, void (*cb)(Instance*, u32, u32), u32 arg);   // 0x158058
auto instance_get_callback(Instance* in, u32* arg) -> void (*)(Instance*, u32, u32);   // 0x158064
// an event handed to an instance's callback (by address)
struct InstanceEvent {
    be<u16> type;          // 0x00
    u8 _02[2];
    be<u32> a, b, c, d;    // 0x04
};
GOWC_SIZE(InstanceEvent, 0x14);
constexpr u16 kEventPlaced = 0x78;   // instance_level_place: the level's instances are in place
constexpr u16 kEventActivate = 0x79; // instance can_activate: this instance (and each scene child)

void instance_notify(Instance* in, u32 event);                        // 0x15807c
void instance_activate_anims(Instance* owner);                        // 0x158478
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out);                 // 0x1cce14 identity, Rx, Ry, Rz
void mat_rotation(f32 x, f32 y, f32 z, Mat4* out);                    // 0x1ccf1c Rx Ry Rz into rows 0..2
void mat_rotate_z(Mat4* m, f32 a);                                     // 0x1cc748 the rows rotated about z
// 0x1cc808: the view matrix looking from eye at at (columns side, up, -forward; the translation row
// (-eye.side, -eye.up, eye.forward)), rolled by -roll about z when roll is not 0; inv (may be null) gets the
// camera's own matrix: rows side, up, -forward and eye
void mat_look_at(Mat4* out, Vec4 eye, Vec4 at, Vec4 up, f32 roll, Mat4* inv);
void mat_rotate_xyz(Mat4* m, f32 x, f32 y, f32 z);                    // 0x1ccec4 about x, then y, then z
void mat_rotate_x(Mat4* m, f32 a);                                    // 0x1ccd50 the rows about x (in place)
void mat_rotate_y(Mat4* m, f32 a);                                    // 0x1ccc8c the rows about y (in place)
void instance_local_from_def(Instance* in);                           // 0x1581cc
void instance_reset(Instance* in, u32 quiet);                         // 0x158534
void anim_player_reset(Obj* anim, u32 a, u32 b);                       // 0x117590
void anim_player_notify_all(Obj* anim, s32 a);                         // 0x11703c
u32 anim_channel_flags(u8* ch);                                        // 0x12072c
u32 anim_player_flags(Obj* anim);                                      // 0x1177c0
void anim_player_restart(Obj* anim);                                   // 0x116d44
void anim_player_update(Obj* anim);                                    // 0x117178
u32 anim_play_clip(Obj* anim, u32 clip, bep<Obj>* out, u32 max, s32 a, s32 b);   // 0x117e28
// anim_clip_evals.cpp: the live evals of one clip
s32 anim_player_clip_evals(Obj* anim, u32 idx, u32 layer, bep<u8>* out, s32 max);   // 0x117a58 the layer's channel
void anim_player_clip_start_at(f32 t, Obj* anim, u32 idx);              // 0x117aec every channel
s32 anim_channel_clip_evals(u8* ch, u32 idx, u32 unused, bep<u8>* out, s32 max);   // 0x1218a8
void anim_channel_clip_start_at(f32 t, u8* ch, u32 idx);               // 0x1235a0
f32 anim_player_length(Obj* anim);                                     // 0x117504
f32 anim_player_time(Obj* anim);                                       // 0x117d9c the latest channel time
u8* anim_player_channel(Obj* anim, u32 layer);                         // 0x116f64 its channel on a layer (0: none)
u8* anim_first_busy(u8* channel);                                      // 0x11f638 (level_sets.cpp)
bool sound_loops(const ObjDef* sound);                                 // 0x1b34fc (level_sets.cpp)
void anim_player_clear_eval_flags(Obj* anim, u32 mask);                // 0x11763c
void anim_player_set_eval_flags(Obj* anim, u32 mask);                  // 0x1178c4
void anim_player_seek(Obj* anim, f32 time);                            // 0x117c8c
// class 3 channels (world_class.cpp)
void class3_channel_clear_eval_flags(u8* ch, u32 mask);               // 0x1207ec
void class3_channel_set_eval_flags(u8* ch, u32 mask);                 // 0x1208ac
f32 class3_channel_length(u8* ch);                                     // 0x12146c
f32 class3_channel_time(u8* ch);                                       // 0x120668
void class3_channel_seek(u8* ch, f32 time);                            // 0x1231b4
void flag_eval_advance(u8* e, f32 t0, f32 t1);                         // 0x378530 (anim_flags.cpp) kind 6 eval slot 2
void float_eval_advance(u8* e, f32 t0, f32 t1);                        // 0x376f88 (anim_flags.cpp) kind 3 eval slot 2
void fixed_eval_advance(u8* e, f32 t0, f32 t1);                        // 0x3799f8 (anim_flags.cpp) kind 8 eval slot 2
void step_eval_advance(u8* e, f32 t0, f32 t1);                         // 0x375fc8 (anim_flags.cpp) kind 11 eval slot 2
void pose_eval_advance(u8* e, f32 t0, f32 t1);  // 0x12f420 (anim_pose.cpp) pose eval slot 2
// class 3 pose composers (out = ch+0x60 joints, skel = ch+0x80, ch)
void pose_compose_pos(u8* out, u8* skel, u8* ch);  // 0x1265d4 (anim_compose.cpp)
void pose_compose_rot(u8* out, u8* skel, u8* ch);  // 0x127dd8 (anim_compose.cpp)
void pose_compose_rot_bind_scale(u8* out, u8* skel, u8* ch);  // 0x127690 (anim_compose.cpp)
void pose_compose_rot_pos(u8* out, u8* skel, u8* ch);  // 0x12cc34 (anim_compose.cpp)
void pose_compose_rot_pos_bind_scale(u8* out, u8* skel, u8* ch);  // 0x12c674 (anim_compose.cpp)
void pose_compose_scale(u8* out, u8* skel, u8* ch);  // 0x1281d0 (anim_compose.cpp)
void pose_compose_rot_scale(u8* out, u8* skel, u8* ch);  // 0x12d0a0 (anim_compose.cpp)
void pose_compose_pos_scale(u8* out, u8* skel, u8* ch);  // 0x12c04c (anim_compose.cpp)
void pose_compose_all(u8* out, u8* skel, u8* ch);  // 0x12b874 (anim_compose.cpp)
void pose_compose_rot_parent(u8* out, u8* skel, u8* ch);  // 0x12b414 (anim_compose.cpp)
void pose_compose_rot_bind_scale_parent(u8* out, u8* skel, u8* ch);  // 0x12ae9c (anim_compose.cpp)
void pose_compose_rot_pos_parent(u8* out, u8* skel, u8* ch);  // 0x1294fc (anim_compose.cpp)
void pose_compose_rot_pos_bind_scale_parent(u8* out, u8* skel, u8* ch);  // 0x128eb0 (anim_compose.cpp)
void pose_compose_scale_parent(u8* out, u8* skel, u8* ch);  // 0x12a824 (anim_compose.cpp)
void pose_compose_rot_scale_parent(u8* out, u8* skel, u8* ch);  // 0x12a194 (anim_compose.cpp)
void pose_compose_pos_scale_parent(u8* out, u8* skel, u8* ch);  // 0x129a44 (anim_compose.cpp)
void pose_compose_all_parent(u8* out, u8* skel, u8* ch);  // 0x128750 (anim_compose.cpp)
f32 class3_eval_dt(u8* e);                                             // 0x133a14
void class3_pose_joint_matrix(Mat4* out, void* pose_eval, s32 joint);    // 0x12df3c a joint's local matrix

}  // namespace gowc::engine
