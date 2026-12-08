// SuperMedo God of War Collection PC - decompiled GOW1: the small helpers at the end of the effects range
// (0x2c0d88..0x2c0e18): the asset system's verbosity flag / level pair at 0x81060c and two tiny setters.
#pragma once
#include "gow1/render/shared_count.h"
#include "gowc/types.h"

namespace gowc::fx {

// 0x81060c: one TOC anchor for the accessors below, the asset manager's log calls and the unit's
// iostream static-init bytes
struct AssetLogGlobals {
    u8 flag;          // +0x00
    u8 _01[3];
    be<s32> level;    // +0x04 (2 = verbose)
    u8 ios_init;      // +0x08 the unit's ios_base::Init (ios_static_init.cpp)
    u8 winit;         // +0x09 the unit's _Winit
    u8 _0a[2];
};
GOWC_SIZE(AssetLogGlobals, 0x0c);
extern AssetLogGlobals g_asset_log;   // 0x81060c

void zero_word(be<u32>* p);                                          // 0x2c0d88
void fx_tail_nop();                                                  // 0x2c0da0
void pair_with_shared(void* out, void* a, void* b, const render::SharedPtr<void>* src);   // 0x2c0da8
void asset_log_set_flag(u8 v);                                       // 0x2c0de8
u8 asset_log_flag();                                                 // 0x2c0df4
void asset_log_set_level(s32 v);                                     // 0x2c0e00
s32 asset_log_level();                                               // 0x2c0e0c

}  // namespace gowc::fx
