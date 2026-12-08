// SuperMedo God of War Collection PC - decompiled GOW1: world levels (the default level's objects, 0x1a4
// bytes) with the per-class pools their objects share, and node levels (classes 1 and 4); world_class.cpp.
#pragma once
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/system_class.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// a ring of {next, prev, Pool*}: a class's pools in a world level, oldest first
struct PoolRing {
    bep<PoolRing> next, prev;
    bep<mem::Pool> pool;   // (not in the head)
};

struct SelfRing {
    bep<SelfRing> next, prev;
};
struct WorldLevel : System {
    be<u32> _2c;                    // 0x2c 1
    be<u32> _30;                    // 0x30
    bep<LevelObjDef> def;           // 0x34 its definition (world_level_make_def)
    SelfRing ring;                  // 0x38 (self-linked)
    bep<ObjClass> parent;           // 0x40 the world's level when it was made
    be<u32> _44;                    // 0x44
    bep<u8> registry;               // 0x48 its name registry (the level heap's)
    bep<u8> sounds;                 // 0x4c
    be<u32> _50[6];                 // 0x50 levels current when it was made (world_level_note_current)
    be<u32> _68;                    // 0x68 the definition's +0x4c
    be<u32> _6c;                    // 0x6c the definition's +0x50
    bep<u8> memory;                 // 0x70
    bep<mem::Heap> heap;            // 0x74
    be<u32> nodes;                  // 0x78 node pool: the world's new one, else the parent level's
    SelfRing ring2;                 // 0x7c (self-linked)
    bep<PoolRing> pools[64];        // 0x84 per class: the pools its objects come from (world_pool_create)
    bep<WorldLevel> outer;          // 0x184 the level it was loaded inside (0x6d0cc8): pools come from the outermost
    SkipMap instances;              // 0x188
    be<u32> _19c, _1a0;             // 0x19c
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(WorldLevel, registry, 0x48);
GOWC_OFFSET(WorldLevel, instances, 0x188);
#pragma clang diagnostic pop
GOWC_SIZE(WorldLevel, 0x1a4);

// a buffer owned on a heap (vtable 0x4d50b0 over 0x4d50c0: destructors only)
struct HeapBuffer;
struct HeapBufferVt {
    void (*dtor)(HeapBuffer* b);
    void (*destroy_self)(HeapBuffer* b);
};
struct HeapBuffer {
    bep<const HeapBufferVt> vt;   // 0x00
    be<u32> size;                 // 0x04
    bep<u8> data;                 // 0x08 freed with it
    bep<mem::Heap> heap;          // 0x0c the heap current when it was made
};
GOWC_SIZE(HeapBuffer, 0x10);

extern const HeapBufferVt g_heap_buffer_vt;        // 0x4d50b0
extern const HeapBufferVt g_heap_buffer_base_vt;   // 0x4d50c0

// an instance level's root node definition (0x44 bytes): class 1, no dependencies, an empty buffer
struct LevelRootDef {
    be<u32> id;          // 0x00 1
    bep<void> deps;      // 0x04 named parent, or 0
    be<u32> _08;         // 0x08
    char name[0x18];     // 0x0c the record's name
    HeapBuffer buffer;   // 0x24 16-byte items from the payload
    bep<u32> hashes;     // 0x34 name hashes after those items
    bep<u8> geom;        // 0x38 endian-swapped geometry copy
    be<u32> _3c;         // 0x3c payload +0x20
    be<u32> _40;         // 0x40 payload +0x24
};
GOWC_SIZE(LevelRootDef, 0x44);

// slot 28 of g_instance_level_obj_vt: a type-2 InstanceDef, else a LevelRootDef
ObjHdr* instance_record_load(ObjClass* c, void* rec, void* payload);   // 0x15ee28

// an instance level's tree: the root node and every Instance keep their children in a ring at +0xb4
// ({next, prev, Instance*}; Instance::scene_list)
struct LevelNodeRing {
    bep<LevelNodeRing> next, prev;
    bep<Instance> node;
};
// the root: a world node with the Instance layout up to its ring
struct LevelNode : WorldNode {
    be<u32> _b0;                    // 0xb0
    bep<LevelNodeRing> children;    // 0xb4 (self-linked head, 8 bytes)
};
GOWC_SIZE(LevelNode, 0xb8);

// a pre-order walk of a tree's instances (the PS3's 32-deep stack of {ring head, cursor}); the walk
// steps past a node, into its children first, before the caller looks at it
struct NodeWalk {
    struct Frame {
        LevelNodeRing* head;
        LevelNodeRing* cursor;
    };
    Frame stack[32];
    s32 top = -1;

    explicit NodeWalk(LevelNodeRing* children) { enter(children); }
    bool done() const { return top < 0; }
    Instance* node() const { return stack[top].cursor->node; }
    void advance();

private:
    bool enter(LevelNodeRing* ring) {
        if (!ring || ring->next.get() == ring) return false;
        ++top;
        stack[top] = {ring, ring->next};
        return true;
    }
};

// a node level (bases 0x4d4f58/0x4d4ee0, then 0x4d4e68 for class 1 and 0x4d4b30 for class 4): its objects
// ring at +0x80; a stack of nodes it places them under
struct NodeLevel {
    bep<const ObjClassVt> vt;       // 0x00
    ObjHdr hdr;                     // 0x04
    be<u32> max_active;             // 0x18
    be<u32> _1c;                    // 0x1c
    be<s32> _20;                    // 0x20 its slot in the level set
    bep<const ObjDef> root_def;     // 0x24 its root node's definition (slot 0x38)
    bep<void> root;                 // 0x28 its root node (class 1: a LevelNode, class 4: a C4Node)
    bep<void> nodes[16];            // 0x2c the node stack (root first); register writes nodes[0] here
    be<s32> node_top;               // 0x6c -1: empty
    be<u32> _70;                    // 0x70
    be<u32> _74;                    // 0x74 1
    be<u32> _78;                    // 0x78
    bep<LevelObjDef> def;           // 0x7c its definition
    bep<LevelLinkRing> ring_next;   // 0x80 ring head (self-linked): its sub-levels; see tell_level_classes
    bep<LevelLinkRing> ring_prev;   // 0x84
    bep<ObjClass> parent;           // 0x88 the world's level when it was made
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(NodeLevel, node_top, 0x6c);
GOWC_OFFSET(NodeLevel, ring_next, 0x80);
#pragma clang diagnostic pop
GOWC_SIZE(NodeLevel, 0x8c);

// the shared constructor: the header from def, the type its own class, an empty node stack and ring
void node_level_init(NodeLevel* l, const ObjDef* def, const ObjClassVt* vt);
void world_level_base_dtor(ObjClass* c);          // 0x3974f4
void world_level_base_destroy_self(ObjClass* c);  // 0x397410
void world_level_dtor(ObjClass* c);               // 0x1d0508
void world_level_empty(WorldLevel* l);           // 0x1d01c0 emptied in place, kept loaded
void world_level_destroy_self(ObjClass* c);       // 0x1d0bd0
void node_level_dtor(ObjClass* c);           // 0x387758 / 0x384968
void node_level_destroy_self(ObjClass* c);   // 0x3879e8 / 0x384bbc
// slot 0x58 of their default levels: a bank slot, its parent's ring, the objects its definition lists
bool node_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def);   // 0x383e30

// an instance level (class 1's levels, 0xa4 bytes; vtable 0x4d4df0), made from three pools shared through
// the outermost world level
struct InstanceLevel : NodeLevel {
    bep<mem::Pool> pools[3];        // 0x8c 0x108-, 0xa0- and 8-byte objects (class 1's pools, in order)
    be<u32> _98;                    // 0x98 the definition's +0x4c
    be<u32> _9c, _a0;               // 0x9c
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(InstanceLevel, pools, 0x8c);
#pragma clang diagnostic pop
GOWC_SIZE(InstanceLevel, 0xa4);

// a new instance level's instances hang from the instances (or the default context level's) their
// definitions name, their matrices made relative to that joint; then they are told
void instance_level_place(InstanceLevel* l);                                          // 0x160238
void instance_level_set_callback(InstanceLevel* l, u32 fn, u32 arg);                    // 0x15d4e4
// the instance of a level (made under parent) whose definition has this node id
Instance* instance_level_find_node(InstanceLevel* l, ObjClass* parent, u16 node_id);  // 0x160004
// the i-th instance of class 1's default level (its instance levels in order, each tree in pre-order)
Instance* instance_set_nth(ObjClass* set_class, u32 i);                              // 0x15fb50
u32 instance_set_count(ObjClass* set_class);                                        // (inline) their number
// class 26 (sound emitters on instances), level_sets.cpp
struct C26Obj;
void c26_obj_stop_all(C26Obj* o);                  // 0x1ae9a4 every voice stops looping
void c26_obj_set_mode(C26Obj* o, s32 mode);        // 0x1aeac0
// the instance level of a default level made in the world level `world` whose _98 is key
InstanceLevel* instance_level_find(LevelClass* l, ObjClass* world, u32 key);                // 0x15d7ac
// a world level of a default level (its objects) by its definition's name, case ignored
WorldLevel* level_class_find(LevelClass* l, const char* name);                       // 0x1cf108

// class 4 object construct (level_sets.cpp); class 30's copy is the same
bool c4_obj_construct(ObjClass* c, ObjHdr* o, const ObjDef* def);                 // 0x383bb8 / 0x39e8d0

// class 30's levels (world_class.cpp)
ObjHdr* c30_level_alloc(ObjClass* c, const ObjDef* def);                          // 0x1d7a7c
bool c30_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def);           // 0x39fc8c
ObjHdr* c30_level_find_existing(ObjClass* c, const ObjDef* def);                   // 0x39ea9c
bool c30_level_can_activate(ObjClass* c, ObjHdr* o);                               // 0x39f8ac
bool c30_level_can_deactivate(ObjClass* c, ObjHdr* o);                             // 0x39ede8
bool c30_level_can_free(ObjClass* c, ObjHdr* o);                                   // 0x3a0470
// what every level's slot 0x5c does (inlined) once its last definition is gone (world_class.cpp)
void level_free_common(ObjClass* c, ObjHdr* o, LevelLinkRing* head, s32 slot, LevelObjDef* def);

// the outermost level's pool ring for a class (null: none yet)
PoolRing* world_pools(WorldLevel* l, u32 cls);                                               // 0x37f774 (from l->outer)
// a new pool for a class on the outermost level's heap, added at the end of its ring
mem::Pool* world_pool_create(WorldLevel* l, u32 cls, u32 size, u32 count, u16 grow, u32 align);   // 0x1ceb58
// the world's current level's first pool for a class (through its outermost level), made if none yet
mem::Pool* world_shared_pool(u32 cls, u32 size, u32 count, u16 grow, u32 align);

void* class3_channel_open_track(u8* ch, u8* data, u32 mode);   // 0x11fa94
void class3_eval_fade_out(u8* e, f32 time);   // 0x133a98 an evaluator starts fading out (+0x38 time, flag 0x80)
void class3_eval_fade_stop(u8* e);             // 0x133af0 an evaluator stops fading (flags 0x90 cleared)
void class3_track_fade_out(u8* t, f32 time);   // 0x1347d0 a track starts fading out (+0x1c time, flag 0x80)
void class3_channel_free_track(u8* ch, u8* track);             // 0x11f778
void* class3_track_bind_frame(u8* track, u8* data, u32 mode);  // 0x134b88
void* class3_channel_add_track(u8* ch, u32 flags);              // 0x11f5a0 (src/engine/engine/class3_track.cpp)
u32* class3_sized_info(void* obj);                              // 0x116e50 {unit, ..., +0x14 pools}
void class3_channel_apply(u8* ch);                             // 0x120278 channel slot 3
void class3_pose_channel_apply(u8* ch);                        // 0x127ba0 model.cpp
void class3_pose_channel_hold(u8* ch, u32 on);                 // 0x37da44 model.cpp
void world_level_note_current(WorldLevel* l, u32 cur);         // 0x1ce98c
void world_level_notes_clear(WorldLevel* l);                   // 0x1cea40
void world_level_enter(WorldLevel* l);                         // 0x1cfd08

// class 3's set (the animation players' class; world_class.cpp)
struct Class3Set : LevelSet {
    be<u32> late_count;          // 0xd8 cleared every frame
    bep<Obj> late[0x100];        // 0xdc animation players the render frame runs once more (late_update)
};
GOWC_SIZE(Class3Set, 0x4dc);

// (inlined) an animation player listed for class 3's late update
inline void class3_late_push(Obj* anim) {
    auto* s = reinterpret_cast<Class3Set*>(g_006cffd0[kClassAnim].get());
    const u32 n = s->late_count;
    s->late_count = n + 1;
    s->late[n] = anim;
}

}  // namespace gowc::engine
