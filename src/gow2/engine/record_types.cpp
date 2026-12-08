// SuperMedo God of War Collection PC - decompiled GOW2: the level records' loader table. GOW1 keeps 20
// {type id, loader} sorted by id (src/gow1/engine/record_types.cpp); GOW2 indexes 23 loaders by a small type
// number (the level file's record ids are numbered 0..0x16 in GOW2), in a bigger state block (0x8226f0) that
// GOW2's level-file loader (src/gow2/engine/level_file.cpp) shares.
#include <cstring>

#include "gow1/engine/record_types.h"
#include "gow2/engine/level_file.h"
#include "gow1/mem/heap.h"
#include "gow1/scream/plugin.h"

extern "C" {
extern gowc::u8 g_008226f0[0x300];   // the record table and level-file loader state (data_static_init.cpp: a File at +0x64)
}

namespace gowc::engine {

void level_value_record(void* record, void*);         // src/engine/engine/record_loaders.cpp
void flash_record_load2(void* record, void*);          // 0x277548 (flash_player2.cpp)
void class_record_load(void* record, void* payload);   // 0x2b0a8c (src/gow1/engine/class_loader.cpp)
// 0xb .. 0x10: the named data modules (module_records2.cpp)
struct Module2;
void module_declare_record2(RecordHeader* rec, void*);
void module_data_record2(RecordHeader* rec, u8* payload);
void module_export_record2(RecordHeader* rec, u8* payload);
void module_link_record2(RecordHeader* rec, u8* payload);
void module_keep_record2(RecordHeader* rec, void*);


// @gow2 002b970c
void record_type_set(u32 type, RecordLoader* loader) { level_loader2().loaders[type] = loader; }
// @gow2 002b9724
RecordLoader* record_type_get(u32 type) { return level_loader2().loaders[type].get(); }

// @gow2 002b9f70
void record_types_init2() {
    mem::heap_push(mem::g_root_heap.get());
    auto* b = static_cast<RingBuffer*>(mem::alloc(0x14));
    ring_construct(b, 0x40000);
    level_loader2().scratch = b;
    mem::heap_pop();
    for (auto& l : level_loader2().loaders) l = nullptr;
    record_type_set(0, level_value_record);
    record_type_set(1, class_record_load);
    record_type_set(2, level_begin_record);
    record_type_set(3, level_end_record);
    record_type_set(4, empty_record);
    record_type_set(5, named_object_record);
    record_type_set(6, manager_slot_44_record);
    record_type_set(0x13, named_object_record);
    record_type_set(0x14, manager_slot_44_record);
    record_type_set(7, named_string_record);
    record_type_set(8, named_blob_record);
    record_type_set(9, named_heap_record);
    record_type_set(0x15, level_start_record2);
    record_type_set(0x16, level_done_record2);
    record_type_set(0x11, flash_record_load2);
    record_type_set(0xb, reinterpret_cast<RecordLoader*>(module_declare_record2));
    record_type_set(0xc, reinterpret_cast<RecordLoader*>(module_data_record2));
    record_type_set(0xd, reinterpret_cast<RecordLoader*>(module_export_record2));
    record_type_set(0xe, reinterpret_cast<RecordLoader*>(module_link_record2));
    record_type_set(0xf, reinterpret_cast<RecordLoader*>(module_keep_record2));
    record_type_set(0x10, reinterpret_cast<RecordLoader*>(module_keep_record2));
    const u32 heap = addr_of(mem::g_root_heap.get());
    level_loader2().ready = 1;
    level_loader2().heap = ptr<mem::Heap>(heap);
    snd::plugin_call5(0x534d5044, 0x1f, 0xffffffffu, 0, 0, 0, 0);   // 'SMPD' function 31 (a nop)
}

// a material record's data is kept in the table until the material is made (GOW1 kept it in g_types:
// material_server.cpp): +4 set, the bytes at +0xa0, their count at +0x1a0
// @gow2 002b9904
void* record_material_keep(const void* data, u32 size) {
    LevelLoader2& t = level_loader2();
    t.material_loaded = 1;
    std::memcpy(t.material, data, size);
    t.material_size = size;
    return t.material;
}
// @gow2 002b96fc
void record_material_done() { level_loader2().material_loaded = 0; }

}  // namespace gowc::engine
