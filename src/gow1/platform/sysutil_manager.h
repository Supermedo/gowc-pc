// SuperMedo God of War Collection PC - decompiled GOW1: the system-utility manager (0x30 bytes, made by the
// engine init): registers the system-event callback, loads the system modules the game uses, starts sceNp
// with a 128 KB pool and makes a 1 MB memory container. The base class (0x18) holds the flags the system
// events set; the one instance is g_sysutil (0x5626c8).
#pragma once
#include "gowc/types.h"

namespace gowc::platform {

struct SysutilBase;
struct SysutilBaseVt {
    void (*dtor)(SysutilBase* self);      // 0x00
    void (*destroy)(SysutilBase* self);   // 0x04 dtor + free
};

struct SysutilBase {
    bep<const SysutilBaseVt> vt;   // 0x00
    u8 exit_requested;             // 0x04 set by the "exit game" event (0x101)
    u8 _05;                        // 0x05 1 (0 while the trophy setup runs; the run loop exits only on 1)
    u8 pads_intercepted;           // 0x06 the system has the pads (cellPadGetInfo2 system_info bit 0)
    u8 _07;                        // 0x07 1
    u8 _08;                        // 0x08
    be<u32> _0c, _10;              // 0x0c
    u8 _14, _15;                   // 0x14 0, 1
};

struct SysutilManager : SysutilBase {
    be<u32> _18, _1c;              // 0x18
    bep<void> np_pool;             // 0x20 sceNp's 128 KB pool (malloc)
    be<u32> _24;
    be<u32> container;             // 0x28 1 MB memory container (-1 before)
    be<u32> container_used;        // 0x2c 1 while its one block is lent out
};
GOWC_SIZE(SysutilManager, 0x30);

extern bep<SysutilBase> g_sysutil;          // 0x5626c8
extern be<u64> g_last_system_event;         // 0x52ae08

void sysutil_base_construct(SysutilBase* s);      // 0x10292c
void sysutil_poll(SysutilBase* s);                // 0x102c7c system events, then the pads' intercepted state
void sysutil_manager_construct(SysutilManager* s);   // 0x1033f0
// lends the memory container's one block (size rounded up to 1 MB); null when it is lent out or too small
void* sysutil_container_alloc(SysutilManager* s, u32 size);   // 0x102b88
void sysutil_container_free(SysutilManager* s, void* p);      // 0x102c0c

}  // namespace gowc::platform
