// SuperMedo God of War Collection PC - decompiled GOW1: the registry of behaviour (HFSM) types.
//
// Every behaviour the level scripts can name ("DefaultHFSM", "Breakable", "BalanceGeom", ...) has one
// factory object, created by its file's static initializer and registered here. Level data refers to a
// behaviour by name; the game keeps the registry index.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/heap.h"

namespace gowc::behavior {

struct BehaviorType;

// PS3 vtable layout of BehaviorType (slot 2.. are pure virtual in the base)
struct BehaviorTypeVt {
    void (*dtor)(BehaviorType* self);              // 0x00
    void (*destroy)(BehaviorType* self);           // 0x04 dtor + free into the factory pool
    void* (*create)(BehaviorType* self);           // 0x08 new behaviour object
    const char* (*name)(BehaviorType* self);       // 0x0c
    u32 (*data_size)(BehaviorType* self);          // 0x10 bytes of per-instance data
};

struct BehaviorType {
    bep<const BehaviorTypeVt> vt;
};
GOWC_SIZE(BehaviorType, 4);

extern const BehaviorTypeVt g_behavior_type_vt;   // the abstract base's table (0x4d50d0)

constexpr int kMaxTypes = 128;

struct Registry {
    s8 count;                                // 0x698748; registration stops once it wraps to -128
    u8 _pad[3];
    bep<BehaviorType> types[kMaxTypes];      // 0x69874c
    bep<mem::Pool> factory_pool;             // 0x69894c factory objects live here
};
extern Registry g_registry;

bool register_type(BehaviorType* t);                 // 0x165c18
void construct(BehaviorType* t);                     // 0x165c50 / 0x165c60 (base constructor)
void destruct(BehaviorType* t);                      // 0x165eec / 0x165ef8 (base destructor)
void destroy(BehaviorType* t);                       // 0x165f04
u32 data_size(int index);                            // 0x165c70
const char* name(int index);                         // 0x165cc4
void* create(int index);                             // 0x165d18
void destroy_factory_pool();                         // 0x165d6c
void create_factory_pool();                          // 0x165da8
int find(const char* name);                          // 0x165e00, -1 if unknown

}  // namespace gowc::behavior
