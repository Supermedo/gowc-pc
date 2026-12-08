// SuperMedo God of War Collection PC - decompiled GOW1: boost::regex support code (see regex_support.cpp).
#pragma once
#include "gow1/assets/std_error.h"

namespace gowc::assets {

// boost::re_detail::mem_block_cache: a list of free 4 KB blocks (each block's first word links the next)
struct MemBlockNode {
    bep<MemBlockNode> next;
};
struct MemBlockCache {
    bep<MemBlockNode> next;     // 0x00
    be<u32> cached_blocks;      // 0x04
};
GOWC_SIZE(MemBlockCache, 8);
extern MemBlockCache g_mem_block_cache;   // 0x810630

void* get_mem_block();          // 0x2d0210
void put_mem_block(void* p);    // 0x2d010c

// boost::regex_error : std::runtime_error (0x28 bytes)
struct RegexError : StdError {
    be<s32> code;       // 0x20 regex_constants::error_type
    be<s32> position;   // 0x24 where in the expression
};
GOWC_SIZE(RegexError, 0x28);
extern const ps3std::ExceptionVt g_regex_error_vt;   // 0x4d9ae8

void regex_error_construct(RegexError* self, const ps3std::string* s, s32 code, s32 position);   // 0x2d03d4
void regex_error_construct(RegexError* self, s32 code);                                            // 0x2d06ec
void regex_error_destruct(RegexError* self);                                                       // 0x2d0294
void regex_error_delete(RegexError* self);                                                         // 0x2d0348
void raise_runtime_error(const StdError* ex);                                                      // 0x2d0270

const char* get_default_syntax(u8 n);              // 0x2d2270
const char* get_default_error_string(s32 n);       // 0x2d22e4
bool is_combining_implementation(u16 c);           // 0x2d2310

}  // namespace gowc::assets
