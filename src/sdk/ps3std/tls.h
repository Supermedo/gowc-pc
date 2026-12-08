// SuperMedo God of War Collection PC - the PS3 thread-local storage block (PT_TLS).
#pragma once

#include "gowc/types.h"

namespace gowc::ps3std {

// The GOW1 PT_TLS segment: 0x1fc bytes per thread, r13 - 0x7000 points at its start. The image holds
// 8 initialized bytes (the rand seed 1 at +0 and strtok's saved pointer to "" at +4); the rest is zero.
inline constexpr u32 kTlsSize = 0x1fc;

// Offsets of the libc/Dinkumware per-thread objects that code takes the address of.
inline constexpr u32 kTlsStrtok = 0x04;   // strtok's saved position
inline constexpr u32 kTlsCtype = 0x94;    // _Getptables scratch (0x40 bytes: copied by setlocale)
inline constexpr u32 kTlsMbstate = 0xd4;  // the mbrtowc/mbrlen state (_Getpmbstate)
inline constexpr u32 kTlsWcstate = 0x154; // the wcrtomb/wctomb state (_Getpwcstate)

// This thread's block, made on its first use in game memory (below 4 GB, so a bep<> can hold an
// address inside it) and freed when the thread exits.
u8* tls_block();

}  // namespace gowc::ps3std
