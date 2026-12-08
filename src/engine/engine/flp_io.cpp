// SuperMedo God of War Collection PC - decompiled GOW1 + GOW2: the FLP record reader's stream and leaf readers
// (see flp_io.h; moved out of src/gow1/engine/flash_movie.cpp).
#include "engine/engine/flp_io.h"

#include <utility>

extern "C" {
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, void* f);   // fwrite
gowc::u32 fn_0031b8b4(void* p, gowc::u32 size, gowc::u32 n, void* f);         // fread
}

namespace gowc::engine::flp {

namespace {
void bswap_bytes(void* p, u32 n) {
    auto* b = static_cast<u8*>(p);
    if (n == 2) std::swap(b[0], b[1]);
    else if (n == 4) {
        std::swap(b[0], b[3]);
        std::swap(b[1], b[2]);
    }
}
}  // namespace

// the shared tail of the io functions below (each PS3 copy has it inline; the byte swaps are inline in the callers)
void xfer(FlpIo* s, void* dest, u32 n) {
    if (void* f = s->file.get()) {
        if (u32(s->load)) fn_0031b8b4(dest, n, 1, f);
        else fn_0031bb88(dest, n, 1, f);
        return;
    }
    s->cursor = s->cursor.get() + n;
}

// @gow1 0017bb1c @gow2 00271088 @gow1 0017bab8 @gow2 00271024 @gow1 0017ba54 @gow2 00270fc0 @gow1 0017bdd8 @gow2 00271344 @gow1 0017bd74 @gow2 002712e0 @gow1 0017bd10 @gow2 0027127c
void io_u32(FlpIo* s, void* p) {
    if (!u32(s->load)) bswap_bytes(p, 4);
    xfer(s, p, 4);
    bswap_bytes(p, 4);
}

// @gow1 0017bbe4 @gow2 00271150 @gow1 0017bb80 @gow2 002710ec @gow1 0017c63c @gow2 00271ba8 @gow1 0017bfac @gow2 00271518
void io_u16(FlpIo* s, void* p) {
    if (!u32(s->load)) bswap_bytes(p, 2);
    xfer(s, p, 2);
    bswap_bytes(p, 2);
}

// @gow1 0017bcac @gow2 00271218 @gow1 0017bc48 @gow2 002711b4 @gow1 0017d368 @gow2 002728d4 @gow1 0017cab8 @gow2 00272024 @gow1 0017b790 @gow1 0017b78c @gow2 00270bfc @gow2 00270c00
void io_u8(FlpIo* s, void* p) { xfer(s, p, 1); }

// @gow1 0017c914 @gow2 00271e80
void load_c914(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u16(s, o);
    io_u16(s, o + 2);
}

// @gow1 0017c3b8 @gow2 00271924
void load_c3b8(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u16(s, o);
    io_u16(s, o + 2);
    io_u16(s, o + 4);
    io_u16(s, o + 6);
}

// @gow1 0017c010 @gow2 0027157c
void load_c010(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u32(s, o);
    io_u32(s, o + 4);
    io_u32(s, o + 8);
    io_u32(s, o + 0xc);
    io_u16(s, o + 0x10);
    io_u16(s, o + 0x12);
}

// @gow1 0017c6a0 @gow2 00271c0c
void load_c6a0(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u16(s, o);
    io_u16(s, o + 2);
    io_u16(s, o + 4);
    io_u16(s, o + 6);
    io_u16(s, o + 8);
}

// @gow1 0017c5b8 @gow2 00271b24
void load_c5b8(FlpIo* s, int phase, u8* o) {
    if (phase) io_u16(s, o);
}

// @gow1 0017ca34 @gow2 00271fa0
void load_ca34(FlpIo* s, int phase, u8* o) {
    if (phase) io_u16(s, o);
}

// @gow1 0017be3c @gow2 002713a8
void load_be3c(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u32(s, o);
    io_u32(s, o + 4);
}

// @gow1 0017d3cc @gow2 00272938
void load_d3cc(FlpIo* s, int phase, u8* o) {
    if (phase) io_u8(s, o);
}

// @gow1 0017d2bc @gow2 00272828
void load_d2bc(FlpIo* s, int phase, u8* o) {
    if (phase) io_u8(s, o);
}

// @gow1 0017cb1c @gow2 00272088
void load_cb1c(FlpIo* s, int phase, u8* o) {
    if (!phase) return;
    io_u16(s, o);
    io_u16(s, o + 2);
    io_u16(s, o + 4);
    io_u16(s, o + 6);
    io_u32(s, o + 8);
    io_u16(s, o + 0xc);
    io_u16(s, o + 0xe);
    io_u16(s, o + 0x10);
    io_u16(s, o + 0x12);
    io_u16(s, o + 0x14);
    io_u16(s, o + 0x16);
    io_u16(s, o + 0x18);
    io_u16(s, o + 0x1a);
    io_u16(s, o + 0x1c);
    io_u8(s, o + 0x1e);
    io_u8(s, o + 0x1f);
}

}  // namespace gowc::engine::flp
