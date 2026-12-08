// SuperMedo God of War Collection PC - decompiled GOW1: Instance construction, children, activation and the
// instance cache (the types are in object.h).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// node of the small doubly linked lists the engine allocates from the 12-byte pool
struct DList {
    bep<DList> next;   // 0x00
    bep<DList> prev;   // 0x04
    bep<void> value;   // 0x08 (list nodes only; a list head is just next/prev)
};
GOWC_SIZE(DList, 0xc);

// skip list keyed by a 32-bit value (the code at 0x35c350, owned by the container library)
struct SkipNode {
    bep<void> value;           // 0x00
    be<u32> key;               // 0x04
    be<u32> level;             // 0x08
    bep<SkipNode> next[1];     // 0x0c level+1 links
};
struct SkipMap {
    be<u32> level;             // 0x00
    be<u32> max_level;         // 0x04
    be<u32> made;              // 0x08 1 once made
    bep<SkipNode> head;        // 0x0c
    bep<SkipNode> update;      // 0x10
};
void skipmap_init(SkipMap* m, u32 max_level);   // 0x35c85c
void skipmap_free(SkipMap* m);                  // 0x382f34
void* skipmap_find(SkipMap* m, const be<u32>* key);                 // 0x35c51c
void skipmap_insert(SkipMap* m, const be<u32>* key, void* value);   // 0x35c740
u32 skipmap_remove(SkipMap* m, const be<u32>* key, void* value);   // 0x35c590 1: it was there

// cached instances of one definition (0x14 bytes)
struct CacheEntry {
    be<s32> created;           // 0x00
    be<s32> free_count;        // 0x04
    be<s32> max;               // 0x08
    DList list;                // 0x0c free instances (head: next/prev only, value unused)
};
static_assert(offsetof(CacheEntry, list) == 0xc);

extern be<s32> g_instance_cache_max;   // 0x698438

void instance_construct(Instance* in, const ObjDef* def, ObjClass* mgr);   // 0x158a5c / 0x158bf4
void instance_destruct(Instance* in);                                      // 0x158d8c / 0x1595a0
void instance_attach(Instance* in, Node* child, s16 joint);                // 0x158ef4
void instance_detach(Instance* in, Node* child);                           // 0x1593f8
void instance_activate_children(Instance* in);                             // 0x159090
DList* list_pop_front(DList* head);   // (inline helper; src/engine/engine/instance_cache.cpp)
void instance_deactivate_children(Instance* in);                           // 0x159488
void instance_activate_class(Instance* in, u32 cls);                       // 0x159334
void instance_deactivate_class(Instance* in, u32 cls);                     // 0x1591b4
void instance_deactivate_anims(Instance* in);                              // 0x159278

void instance_cache_init(SkipMap* cache);                                  // 0x159a5c
void instance_cache_prefill(SkipMap* cache, const ObjDef* def, s32 count); // 0x159a84
void instance_cache_prefill_hash(u32 hash, s32 count);                     // 0x15aac8
void instance_cache_prefill_named(const char* name, s32 count);           // 0x15a908
void node_reparent(Instance* parent, Node* child);                          // 0x382c98
void node_unparent(Instance* in, Node* child);                              // 0x382dc0
CacheEntry* instance_cache_find_named(const char* name);                    // 0x15a7e0
s32 instance_cache_free_named(const char* name);                            // 0x15a8a0
s32 instance_cache_has_named(const char* name);                             // 0x15a8d4
s32 instance_cache_available(const ObjDef* def);                            // 0x15a9a0
Instance* instance_cache_get(SkipMap* cache, const ObjDef* def, u32 relink);   // 0x159c38
Instance* instance_from_def(const ObjDef* def);                            // 0x15ab60
Instance* instance_from_name(const char* name);                            // 0x15ad04
void instance_cache_put(SkipMap* cache, Instance* in);                     // 0x15a188
void instance_cache_destroy(SkipMap* cache);                               // 0x159ff4

}  // namespace gowc::engine
