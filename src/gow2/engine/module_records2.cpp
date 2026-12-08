// SuperMedo God of War Collection PC - decompiled GOW2: the level records 0xb .. 0x10, named data modules (new in
// GOW2; GOW1 has no such records). Record 0xb declares a module by the record's name in the world level's module
// set (level +0x48: a list of {name hash, data}), 0xc gives it its data, 0xd exports places in the data under
// "<name>_DC" in the current frame, 0xe links places in the data to named objects (self-relative words); 0xf and
// 0x10 only keep their buffers. Each table record's payload: s32 count, then count x {u32 data offset, u32 name
// offset from the payload}.
#include <cstdio>
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/instance.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

void* find_named2(const char* name, u8* level);   // 0x23301c (named_find.cpp)

namespace {

// a module: its name's hash and its data
struct Module2 {
    be<u32> hash;    // 0x00
    bep<u8> data;    // 0x04
};
GOWC_SIZE(Module2, 8);

struct ModuleTableEntry {
    be<u32> offset;  // 0x00 into the module's data
    be<u32> name;    // 0x04 from the payload's start
};

// the module set: the world level's +0x48 (its first word is the list's head node)
bep<DList>* module_set() {
    ObjClass* w = world_class();
    const u32 level = w->vt->slot_48(w);
    return ptr<bep<DList>>(u32(*ptr<be<u32>>(level + 0x48)));
}

void keep_buffer(RecordHeader* rec) {
    if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(u16(rec->flags) | kRecordHeld);
}

}  // namespace

// @gow2 00232c80 @gow2 00232cc4
void module_init2(Module2* m, const char* name) {
    m->hash = name_hash(name, 0);
    m->data = nullptr;
}

// @gow2 00232d08  the module with the name's hash, else null
Module2* module_find2(bep<DList>* set, const char* name) {
    const u32 hash = name_hash(name, 0);
    DList* head = set->get();
    for (DList* n = head->next.get(); n != head; n = n->next.get()) {
        auto* m = static_cast<Module2*>(n->value.get());
        if (u32(m->hash) == hash) return m;
    }
    return nullptr;
}

// @gow2 00232e68  the named module, made and put at the set's end if new
Module2* module_add2(bep<DList>* set, const char* name) {
    if (Module2* m = module_find2(set, name)) return m;
    auto* m = static_cast<Module2*>(mem::alloc(8));
    module_init2(m, name);
    DList* head = set->get();
    auto* n = static_cast<DList*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->value = m;
    n->prev = nullptr;
    DList* tail = head->prev.get();
    n->next = head;
    head->prev = n;
    n->prev = tail;
    tail->next = n;
    return m;
}

// @gow2 00233050  record 0xb: a module declared
void module_declare_record2(RecordHeader* rec, void*) {
    module_add2(module_set(), rec->name);
    keep_buffer(rec);
}

// @gow2 00233614  record 0xc: the module's data (the record's own buffer, else a copy on the current heap)
void module_data_record2(RecordHeader* rec, u8* payload) {
    Module2* m = module_find2(module_set(), rec->name);
    if (u16(rec->flags) & kRecordOwnBuffer) {
        m->data = payload;
        rec->flags = u16(u16(rec->flags) | 0x5000);
        return;
    }
    m->data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), rec->size, 0x10));
    std::memcpy(m->data.get(), payload, rec->size);   // @lib gow2 0036ade0 memcpy
}

// @gow2 0023347c  record 0xd: places in the module's data registered as "<name>_DC" in the current frame
void module_export_record2(RecordHeader* rec, u8* payload) {
    keep_buffer(rec);
    Module2* m = module_find2(module_set(), rec->name);
    const s32 n = s32(*reinterpret_cast<be<s32>*>(payload));
    auto* e = reinterpret_cast<ModuleTableEntry*>(payload + 4);
    char name[0x28];
    for (s32 i = 0; i < n; ++i, ++e) {
        const u32 value = addr_of(m->data.get()) + u32(e->offset);
        std::sprintf(name, "%s_DC", reinterpret_cast<const char*>(payload + u32(e->name)));   // @lib gow2 00373638 sprintf
        void* frame = current_frame();
        if (frame_has(frame, name)) frame_set(frame, name, value);
        else frame_register(frame, name, value);
    }
}

// @gow2 00233364  record 0xe: places in the module's data set to the named objects (self-relative; unknown names
// leave them as they are)
void module_link_record2(RecordHeader* rec, u8* payload) {
    keep_buffer(rec);
    Module2* m = module_find2(module_set(), rec->name);
    const s32 n = s32(*reinterpret_cast<be<s32>*>(payload));
    auto* e = reinterpret_cast<ModuleTableEntry*>(payload + 4);
    for (s32 i = 0; i < n; ++i, ++e) {
        void* obj = find_named2(reinterpret_cast<const char*>(payload + u32(e->name)), nullptr);
        if (!obj) continue;
        auto* at = reinterpret_cast<be<u32>*>(m->data.get() + u32(e->offset));
        *at = addr_of(obj) - addr_of(at);
    }
}

// @gow2 002330f4 @gow2 002330d8  records 0xf and 0x10: their buffers kept
void module_keep_record2(RecordHeader* rec, void*) { keep_buffer(rec); }

// @gow2 00232c30 @gow2 00232c78 @gow2 00232c7c  a module's destructor: its data freed
void module_dtor2(Module2* m) {
    if (m->data) {
        mem::free(m->data.get());
        m->data = nullptr;
    }
}

// @gow2 00232d94  the named module's data freed (the module must be in the set: the PS3 code does not test it)
void module_free_named2(bep<DList>* set, const char* name) { module_dtor2(module_find2(set, name)); }

// @gow2 00233154  every module of the set taken out, destroyed and freed (the list nodes back to pool_12)
void module_set_clear2(bep<DList>* set) {
    for (;;) {
        DList* head = set->get();
        DList* n = head->next.get();
        if (n == head) return;
        n->prev->next = n->next;
        n->next->prev = n->prev;
        n->next = nullptr;
        n->prev = nullptr;
        auto* m = static_cast<Module2*>(n->value.get());
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        if (!m) continue;
        module_dtor2(m);
        mem::free_checked(m);
    }
}

// @gow2 0023322c @gow2 002332c8  a world level's module set taken down: its modules, then its list head freed
void module_set_free2(bep<DList>* set) {
    module_set_clear2(set);
    DList* head = set->get();
    if (!head) return;
    for (DList* n = head->next.get(); n != head;) {
        DList* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    head->prev = head;
    head->next = head;
    mem::free_checked(head);
}

}  // namespace gowc::engine
