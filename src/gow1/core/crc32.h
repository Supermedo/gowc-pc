// SuperMedo God of War Collection PC - decompiled GOW1: CRC-32 of names (used to look up parameters).
#pragma once
#include "gowc/types.h"

namespace gowc::crc {

extern const u32 g_crc32_table[256];   // 0x493148: the standard reflected table (polynomial 0xedb88320)

u32 crc32_string(const char* s);       // 0x446b04: 0 for a null or empty string
// 0x20e5f0 (renderer): bit-by-bit, no final inversion; 0xffffffff for a null or empty string
u32 crc32_name(const char* s);
// 0x2bdff8: table-driven like crc32_string, own copy of the table (0x479878); 0 for an empty string
u32 crc32_name_table(const char* s);
u32 crc32_name_upper(const char* s);   // 0x2be050: of the upper-cased name
// 0x2bdf90: same table/sign-extend quirk over `len` bytes; 0 when len <= 0
u32 crc32_bytes(const void* data, s32 len);
// 0x2be0d8: crc32_bytes over a Dinkumware std::string's characters
u32 crc32_std_string(const void* std_string);

}  // namespace gowc::crc
