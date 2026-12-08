// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the object handle table (0x1808 bytes, made by
// slot_table_create 0x663cc) and obj_handle_create, moved from src/gow1/game/actor.cpp.
#pragma once
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"

namespace gowc::engine {

struct HandleEntry {
    be<u32> handle;             // 0x00 the live handle, or (free) the next free index | 0x80000000
    bep<Instance> instance;     // 0x04
    bep<void> obj;              // 0x08
};
struct HandleTable {
    be<u32> serial;             // 0x00 +0x1000 per handle
    be<s32> free;               // 0x04 first free entry
    HandleEntry entries[0x200]; // 0x08
};
GOWC_SIZE(HandleTable, 0x1808);

// the ring of an instance's handles (Instance::_f4), 12-byte nodes
struct HandleNode {
    bep<HandleNode> next;       // 0x00
    bep<HandleNode> prev;       // 0x04
    be<u32> handle;             // 0x08
};

be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind);   // 0x66600

}  // namespace gowc::engine
