// SuperMedo God of War Collection PC - decompiled GOW1 + GOW2: the FLP (Flash movie) record reader's stream and its
// leaf readers, which both games share (moved out of src/gow1/engine/flash_movie.cpp).
// The movie graph is little-endian. Load = xfer then bswap; save = bswap, xfer, bswap. file == null is in-place:
// xfer only advances the cursor (the destination already is the payload). A "phase" reader is called twice per
// element: phase 1 reads the element's own fields, phase 0 the arrays it points to.
#pragma once
#include "gowc/types.h"

namespace gowc::engine::flp {

struct FlpIo {
    bep<void> file;   // 0x00 fopen FILE, null = in-place
    bep<u8> cursor;   // 0x04
    bep<u8> base;     // 0x08
    be<u32> load;     // 0x0c 1 = load, 0 = save
};
GOWC_SIZE(FlpIo, 0x10);

inline u16 ru16(const void* p) { return u16(*static_cast<const be<u16>*>(p)); }
inline u32 ru32(const void* p) { return u32(*static_cast<const be<u32>*>(p)); }
inline void wu16(void* p, u16 v) { *static_cast<be<u16>*>(p) = v; }
inline u8* rp(void* p) { return static_cast<bep<u8>*>(p)->get(); }
inline void wp(void* p, u8* v) { *static_cast<bep<u8>*>(p) = v; }

void xfer(FlpIo* s, void* dest, u32 n);
void io_u32(FlpIo* s, void* p);
void io_u16(FlpIo* s, void* p);
void io_u8(FlpIo* s, void* p);

// the leaf readers (their fields only; phase 0 does nothing)
void load_c914(FlpIo* s, int phase, u8* o);   // 2 u16
void load_c3b8(FlpIo* s, int phase, u8* o);   // 4 u16
void load_c010(FlpIo* s, int phase, u8* o);   // 4 u32, 2 u16
void load_c6a0(FlpIo* s, int phase, u8* o);   // 5 u16
void load_c5b8(FlpIo* s, int phase, u8* o);   // u16
void load_ca34(FlpIo* s, int phase, u8* o);   // u16
void load_be3c(FlpIo* s, int phase, u8* o);   // 2 u32
void load_d3cc(FlpIo* s, int phase, u8* o);   // u8
void load_d2bc(FlpIo* s, int phase, u8* o);   // u8
void load_cb1c(FlpIo* s, int phase, u8* o);   // 4 u16, u32, 9 u16, 2 u8

}  // namespace gowc::engine::flp
