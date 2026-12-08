// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the level record loaders both games
// register (record_types.h). Moved verbatim from src/gow1/engine/record_types.cpp, out of
// its anonymous namespace, so gow2's record table (src/gow2/engine/record_types.cpp) can name them.
#include <cstring>
#include "gow1/engine/record_types.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d03e4;          // the level stack's top index (counts down from 16)
extern gowc::be<gowc::u32> g_006d03e8;          // set: the next object made starts a level
extern gowc::bep<void> g_006d03f0[16];   // the level stack
}

namespace gowc::engine {

// (port accessors, not PS3 code: src/gow2 files name placeholders by GOW2 addresses, so the GOW2 level file loader
// (src/gow2/engine/level_file.cpp, 0x2ba148) reaches the level stack words through these)
be<u32>& level_stack_top_word() { return g_006d03e4; }
be<u32>& level_begin_word() { return g_006d03e8; }

// @gow1 001cda7c @gow2 002b996c  record 0x18 (GOW2 type 0): a name in the current frame for a value, carried in the size word (the
// record then has no payload)
void level_value_record(void* record, void*) {
    auto* r = static_cast<RecordHeader*>(record);
    frame_register(current_frame(), r->name, r->size);
    r->size = 0;
}

// @gow1 001bb8cc @gow2 002b06ac  0x28: the next object loaded starts a level (it pushes itself on the level stack)
void level_begin_record(void*, void*) { g_006d03e8 = 1; }
// @gow1 001bb8dc @gow2 002b06bc  0x32: the level on top ends (its manager's slot 0x2c), and comes off the stack
void level_end_record(void* rec, void*) {
    auto* top = static_cast<ObjHdr*>(g_006d03f0[u32(g_006d03e4)].get());
    ObjClass* c = obj_class_of(top);
    using Slot2c = void (*)(ObjClass*, void*, ObjHdr*);
    reinterpret_cast<Slot2c>(c->vt->slot_2c)(c, rec, top);
    g_006d03e4 = u32(g_006d03e4) + 1;
}
// @gow1 001bbbd0 @gow2 002b09c4  0x46, 0x29a: an object made from the named definition (+8), then its manager's slot 0x40
void named_object_record(void* rec, void*) {
    auto* def = ptr<ObjHdr>(frame_get(current_frame(), static_cast<const char*>(rec) + 8));
    ObjClass* c = obj_class_of(def);
    ObjHdr* o = c->vt->create(c, reinterpret_cast<const ObjDef*>(def));
    ObjClass* m = obj_class_of(o);
    m->vt->slot_40(m, o);
}
// @gow1 001bbb80 @gow2 002b0974  0x50, 0x309: the payload's manager, slot 0x44
void manager_slot_44_record(void*, void* payload) {
    ObjClass* c = obj_class_of(static_cast<ObjHdr*>(payload));
    c->vt->slot_44(c);
}

// @gow1 001cd4bc @gow2 002b963c  0x3c: nothing
void empty_record(void*, void*) {}

// @gow1 001cdc54 @gow2 002b9cf4  0x6e: a named C string of the payload
// @lib gow1 0031c028 memcpy
void named_string_record(void* record, void* payload) {
    auto* r = static_cast<RecordHeader*>(record);
    const u32 n = r->size;
    auto* copy = static_cast<char*>(mem::alloc(n + 1));
    std::memcpy(copy, payload, n);
    copy[n] = 0;
    frame_register(current_frame(), r->name, addr_of(copy));
}

// @gow1 001cdba0 @gow2 002b9c40  0x6f: {size, data, 0} under the record's name
// @lib gow1 0031c028 memcpy
void named_blob_record(void* record, void* payload) {
    auto* r = static_cast<RecordHeader*>(record);
    const u32 n = r->size;
    auto* copy = static_cast<u8*>(mem::alloc(n + 5));
    *reinterpret_cast<be<u32>*>(copy) = n;
    std::memcpy(copy + 4, payload, n);
    copy[4 + n] = 0;
    frame_register(current_frame(), r->name, addr_of(copy));
}

// @gow1 001cdacc @gow2 002b9b6c  0x70: a named copy on the current heap, skipped if the name is already there
// @lib gow1 0031c028 memcpy
void named_heap_record(void* record, void* payload) {
    auto* r = static_cast<RecordHeader*>(record);
    if (find_named(r->name)) return;
    const u32 n = r->size;
    void* copy = mem::heap_alloc(mem::heap_current(), n, 0x10);
    std::memcpy(copy, payload, n);
    frame_register(current_frame(), r->name, addr_of(copy));
}

}  // namespace gowc::engine
