// SuperMedo God of War Collection PC - decompiled GOW1: async asset load request (0x88 bytes).
// Heap instances are created by the factory at 0x314038 (xpath range) which calls into this TU's
// construct (0x2c82a8 / 0x2c7f24). Base subobject (string + shared block + flags) is built by
// 0x3143bc outside this directory.
#pragma once
#include "gow1/game/std_string.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3_api.h"
#include "sdk/ps3std/vector.h"

namespace gowc::assets {

struct AsyncLoadVt;

// Shared control block attached at +0x2c (boost/Dinkumware-style use/weak counts).
struct AsyncLoadShared {
    bep<const void> vt;   // 0x00
    be<u32> uses;         // 0x04
    be<u32> weaks;        // 0x08
    be<u32> _0c;
};

struct AsyncLoadSharedWords {
    be<u32> w0;
    be<u32> w1;
    be<u32> w2;
    bep<AsyncLoadShared> shared;
};

// Async load / package-read request sitting on the asset manager's pending list.
struct AsyncLoad {
    bep<const AsyncLoadVt> vt;          // 0x00  0x4d99b8 when derived
    game::StdString name;               // 0x04
    be<u32> w0;                         // 0x20
    be<u32> w1;                         // 0x24
    be<u32> w2;                         // 0x28
    bep<AsyncLoadShared> shared;        // 0x2c
    be<u32> field_30;                   // 0x30
    be<u32> field_34;                   // 0x34
    be<u32> flags;                      // 0x38  bit31 busy, bit30 cancel, bit28 ready, …
    be<s32> fd;                         // 0x3c  cellFs fd (-1 when closed)
    CellFsAio aio;                      // 0x40  the read of the whole file (user_data = this)
    be<s32> aio_id;                     // 0x68  cellFsAioRead's request id (-1 before)
    ps3std::vector<u8> data;            // 0x6c  the file's bytes
    be<u32> buffer_size;                // 0x7c  the file size (cellFsFstat)
    u8 build_done;                      // 0x80
    u8 _81[7];
};
GOWC_OFFSET(AsyncLoad, aio, 0x40);
GOWC_OFFSET(AsyncLoad, aio_id, 0x68);
GOWC_OFFSET(AsyncLoad, data, 0x6c);
GOWC_SIZE(AsyncLoad, 0x88);

struct AsyncLoadVt {
    void (*dtor)(AsyncLoad* self);       // 0x00 0x2c6de4
    void (*destroy)(AsyncLoad* self);    // 0x04 0x2c6cb8
    void (*start)(AsyncLoad* self);      // 0x08 0x2c7024 async_load_start
    s32 (*size_hint)(AsyncLoad* self);   // 0x0c 0x2c6a68
    void (*complete)(AsyncLoad* self);   // 0x10 0x2c7f90
};

extern const AsyncLoadVt g_async_load_vt;   // 0x4d99b8

void async_load_construct(AsyncLoad* self, const game::StdString* name, u32 field_34,
                          const AsyncLoadSharedWords* block, u32 field_30);   // 0x2c82a8 / 0x2c7f24

void async_load_start(AsyncLoad* self);   // 0x2c7024

// Flag helpers live at 0x313ff8.. (xpath TU); declared here for callers in this directory.
inline u32 async_flag_31(const AsyncLoad* self) { return u32(self->flags) >> 31; }
inline u32 async_flag_30(const AsyncLoad* self) { return (u32(self->flags) >> 30) & 1; }
inline u32 async_flag_28(const AsyncLoad* self) { return (u32(self->flags) >> 28) & 1; }
inline void async_set_flag_30(AsyncLoad* self) { self->flags = u32(self->flags) | 0x40000000u; }

}  // namespace gowc::assets
