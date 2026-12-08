// SuperMedo God of War Collection PC - decompiled GOW1: shared_ptr + connection flags used by
// the boost-style signal helpers living in this address range.
#pragma once
#include "gow1/render/shared_count.h"

namespace gowc::assets {

struct SharedHandle {
    bep<void> px;                      // 0x00
    bep<render::SharedCount> pn;       // 0x04
    u8 flag0;                          // 0x08  connected / owning
    u8 flag1;                          // 0x09  blocked / alternate
    u8 _0a[2];
};
GOWC_SIZE(SharedHandle, 0x0c);

void shared_handle_copy(SharedHandle* dst, const SharedHandle* src);                 // 0x2c8318 / 0x2c8354
void shared_handle_swap(SharedHandle* a, SharedHandle* b);                           // 0x2c8390 / 0x2c8540
void shared_handle_copy_clear_flag1(SharedHandle* dst, const SharedHandle* src);     // 0x2c83e4 / 0x2c85e8
void shared_handle_copy_flags(SharedHandle* dst, const SharedHandle* src);           // 0x2c8430 / 0x2c8594
void shared_handle_swap_flags(SharedHandle* a, SharedHandle* b);                     // 0x2c8484
SharedHandle* shared_handle_copy_set_flag1(SharedHandle* dst, SharedHandle* src);   // 0x2c8634
u8 shared_handle_px_less(const SharedHandle* a, const SharedHandle* b);             // 0x2c84f8
u8 shared_handle_px_equal(const SharedHandle* a, const SharedHandle* b);            // 0x2c8518

}  // namespace gowc::assets
