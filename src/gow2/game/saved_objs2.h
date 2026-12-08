// SuperMedo God of War Collection PC - GOW2: the saved objects' small table slots (records_save2.cpp), for the
// tables kept in the files of each kind (breakable2, chest2, io_tandf2, reactive2)
#pragma once
#include "gowc/types.h"

namespace gowc::game {
void saved_obj_dtor2(void* o);              // 0x3a7260 0x3a729c 0x3a72d8 0x3a7314: back to the base table
u32 saved_data_offset_c2(void*);            // 0xf4144 (0xc)
u32 saved_data_offset_14_2(void*);          // 0xf4154 0xf415c 0xf4164 (0x14)
void saved_broken_destroy2(void* o);        // 0x3a72e4 (entity pool 7)
void saved_chest_destroy2(void* o);         // 0x3a7230 (entity pool 5)
void saved_tandf_destroy2(void* o);         // 0x3a726c (entity pool 4)
void saved_reactive_destroy2(void* o);      // 0x3a72a8 (entity pool 3)
u32 saved_broken_kind2(void*);              // 0x3a706c (0x1b)
u32 saved_chest_kind2(void*);               // 0x3a708c (0x23)
u32 saved_tandf_kind2(void*);               // 0x3a709c (0x27)
u32 saved_reactive_kind2(void*);            // 0x3a70ac (0x2b)
u32 saved_broken_data_size2(void*);         // 0x3a7074 (2)
u32 saved_chest_data_size2(void*);          // 0x3a7094 (9)
u32 saved_tandf_data_size2(void*);          // 0x3a70a4 (6)
u32 saved_reactive_data_size2(void*);       // 0x3a70b4 (0x16)
void* saved_obj_none_a2(void*);             // 0x39b55c
void* saved_obj_none_b2(void*);             // 0x39b564
void saved_live_load2(void* o);             // 0x26054 0x26100 0x261ac 0x26258: data read back, taken (+0x10) set
u32 saved_broken_vt_addr2();                // the tables (their native addresses), for the record read
u32 saved_chest_vt_addr2();
u32 saved_tandf_vt_addr2();
u32 saved_reactive_vt_addr2();
u32 saved_spawn_vt_addr2();
u32 saved_level_obj_vt_addr2();
}  // namespace gowc::game
