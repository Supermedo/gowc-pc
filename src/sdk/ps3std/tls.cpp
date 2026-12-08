// SuperMedo God of War Collection PC - the PS3 thread-local storage block (PT_TLS).
//
// lv2 gives every PPU thread its own copy of the executable's TLS segment and points r13 0x7000 past
// its start. Only the libc/Dinkumware runtime uses it in GOW1. Its accessors hand out addresses that
// game structures keep in 32-bit fields (num_put's _Cvt, ctype facets), so the block has to live in
// game memory rather than in the host's own thread-local area.
#include "sdk/ps3std/tls.h"

#include <cstring>

#include "sdk/libc.h"

namespace gowc::ps3std {

namespace {

const char kStrtokEmpty[] = "";   // 0x493560: strtok's initial position

struct TlsOwner {
    u8* block = nullptr;
    ~TlsOwner() {
        if (block) sdk::free(block);
    }
};
thread_local TlsOwner t_tls;

}  // namespace

u8* tls_block() {
    TlsOwner& o = t_tls;
    if (!o.block) {
        auto* b = static_cast<u8*>(sdk::malloc(kTlsSize));
        std::memset(b, 0, kTlsSize);
        // the 8-byte .tdata image (0x504dd0)
        *reinterpret_cast<be<u32>*>(b + 0) = 1u;
        *reinterpret_cast<be<u32>*>(b + kTlsStrtok) = addr_of(kStrtokEmpty);
        o.block = b;
    }
    return o.block;
}

}  // namespace gowc::ps3std
