// SuperMedo God of War Collection PC - decompiled GOW1: the loaders of the level file's record types, a
// table of 20 {type id, loader} kept sorted by id (0x6d0a40), and the scratch buffer they load through.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/ring_buffer.h"

namespace gowc::mem { struct Heap; }

namespace gowc::engine {

using RecordLoader = void(void* record, void* payload);   // payload: record + 0x20

struct RecordType {
    be<u32> type;   // 0x7fffffff: free
    bfn<RecordLoader> loader;
};

// 0x6d0a40: the record types and the level file loader's state (level_file.cpp)
struct RecordTypes {
    be<s32> count;                 // 0x00
    RecordType types[20];          // 0x04
    be<s32> pending;               // 0xa4 bytes of the file read in flight into the scratch ring
    bep<RingBuffer> scratch;       // 0xa8 0x40000 bytes
    be<u32> hold;                  // 0xac set (record 0x378 starts a level frame): the pump ignores its time slice
    be<u32> ready;                 // 0xb0
    bep<mem::Heap> heap;           // 0xb4
    be<u32> material_loaded;       // 0xb8 a material record was loaded (pooled_server.cpp)
    be<u32> stop;                  // 0xbc set: the loader returns at once and keeps big records' buffers
    char level_name[0x40];         // 0xc0 the level file being loaded
    u8 material[0x100];            // 0x100 the last material record's data
};
GOWC_OFFSET(RecordTypes, scratch, 0xa8);
GOWC_OFFSET(RecordTypes, level_name, 0xc0);
GOWC_SIZE(RecordTypes, 0x200);
extern RecordTypes g_types;        // 0x6d0a40

void record_type_add(u32 type, RecordLoader* loader);   // 0x1cd578
RecordLoader* record_type_find(u32 type);               // 0x1cd61c null if none
RecordLoader* record_type_get(u32 type);                // GOW2 0x2b9724 by type number (src/gow2/engine/record_types.cpp)
void record_types_init();                               // 0x1cde34

// loaders both games register (src/engine/engine/record_loaders.cpp)
void level_begin_record(void* rec, void* payload);      // 0x1bb8cc 0x28
void level_end_record(void* rec, void* payload);        // 0x1bb8dc 0x32
void named_object_record(void* rec, void* payload);     // 0x1bbbd0 0x46, 0x29a
void manager_slot_44_record(void* rec, void* payload);  // 0x1bbb80 0x50, 0x309
void empty_record(void* rec, void* payload);            // 0x1cd4bc 0x3c
void named_string_record(void* rec, void* payload);     // 0x1cdc54 0x6e
void named_blob_record(void* rec, void* payload);       // 0x1cdba0 0x6f
void named_heap_record(void* rec, void* payload);       // 0x1cdacc 0x70

}  // namespace gowc::engine
