// SuperMedo God of War Collection PC - decompiled GOW1: trophies (see trophy.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::platform {

struct TrophyState {
    u8 failed;                 // 0x00 registration failed for lack of space, or was stopped by quitting
    u8 _01[3];
    be<u32> busy;              // 0x04 1 while the thread starts up (atomic)
    be<u64> required_space;    // 0x08 bytes
    u8 disabled;               // 0x10
    u8 ready;                  // 0x11
    u8 _12[2];
#if defined(GOWC_GAME) && GOWC_GAME == 2
    be<u32> requested[35];     // 0x14 an unlock was posted (GOW2 has 35 trophies)
    be<u32> port;              // 0xa0
    be<u32> queue;             // 0xa4
    be<u64> thread;            // 0xa8
    be<u32> context;           // 0xb0
    be<u32> handle;            // 0xb4
};
GOWC_SIZE(TrophyState, 0xb8);
#else
    be<u32> requested[36];     // 0x14 an unlock was posted
    be<u32> port;              // 0xa4
    be<u32> queue;             // 0xa8
    be<u32> _ac;
    be<u64> thread;            // 0xb0
    be<u32> context;           // 0xb8
    be<u32> handle;            // 0xbc
};
GOWC_SIZE(TrophyState, 0xc0);
#endif

struct TrophyStatus {
    be<s32> status;            // last status the registration reported (-1)
    be<s32> register_result;   // sceNpTrophyRegisterContext's result
};

extern TrophyState g_trophy;            // 0x562580
extern TrophyStatus g_trophy_status;    // 0x50e90c

const char* trophy_name(s32 id);        // 0xff110
bool trophy_initializing();             // 0xfdce4
s32 trophy_required_space_kb();         // 0xfdd28
s32 trophy_register_result();           // 0xfdd40
void trophy_disable();                  // 0xfdd50
void trophy_unlock(s32 id);             // 0xfdd60
void trophy_init();                     // 0xfde50
void trophy_shutdown();                 // 0xfe2b0

}  // namespace gowc::platform
