// SuperMedo God of War Collection PC - decompiled GOW1: boost::re_detail::raw_storage (boost::regex's
// growable byte buffer for the compiled expression).
#pragma once
#include "gowc/types.h"

namespace gowc::assets {

struct RawStorage {
    bep<u8> last;    // 0x00 end of the allocation
    bep<u8> start;   // 0x04 first byte
    bep<u8> end;     // 0x08 end of the used bytes
};
GOWC_SIZE(RawStorage, 0x0c);

void raw_storage_resize(RawStorage* self, u32 n);   // 0x2d1800

}  // namespace gowc::assets
