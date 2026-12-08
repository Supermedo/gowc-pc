// SuperMedo God of War Collection PC - FILE helpers under the public @lib stdio surface.
// Public fopen/ftell/… return host FILE*; these inners are also @lib'd to host so iostream
// wrappers outside this range (e.g. 0x342d3c → ftell_inner) stay consistent.
#include <cstdio>
#include <cstring>

#include "gowc/types.h"
#include "sdk/libc.h"

extern "C" {
gowc::s32* fn_0031b108();
}

namespace gowc::ps3std {

// Saturating distance: max(0, hi - lo).
// @gow1 0031f904 @gow2 0036e6bc
s32 clamp_diff(u32 /*unused*/, u32 lo, u32 hi) {
    if (lo < hi) return s32(hi - lo);
    return 0;
}

// ftell guts. When `out` is null return the position; else store and return 0.
// @lib gow1 0031f91c ftell @lib gow2 0036e6d4 ftell
s32 ftell_inner(void* f, s32* out) {
    if (!f) return -1;
    long pos = std::ftell(static_cast<FILE*>(f));
    if (pos < 0) return -1;
    if (out) {
        out[0] = s32(pos);
        return 0;
    }
    return s32(pos);
}

// Allocate a 0x68-byte FILE object (PS3 size); unused by host fopen but kept for callers.
// @gow1 0031fb0c @gow2 0036e8c4
void* file_alloc() {
    void* p = sdk::malloc(0x68);
    if (!p) {
        s32* err = fn_0031b108();
        if (err) *err = s32(0x80010004);
        return nullptr;
    }
    std::memset(p, 0, 0x68);
    *static_cast<be<u16>*>(p) = 0x80;
    return p;
}

// Tear down a FILE object.
// @gow1 0031fba4 @gow2 0036e95c
void file_tidy(void* f) {
    if (!f) return;
    auto* flags = static_cast<be<u16>*>(f);
    if ((u16(*flags) & 0x80) == 0) {
        std::memset(f, 0, 0x68);
        *reinterpret_cast<be<s16>*>(static_cast<u8*>(f) + 4) = -1;
        return;
    }
    sdk::free(f);
}

// Open - host fopen; return the host FILE* for the @lib chain.
// @lib gow1 0031fc8c fopen_inner @lib gow2 0036ea44 fopen_inner
void* fopen_inner(const char* path, const char* mode, void* /*slot*/, u16 /*fd_hint*/) {
    if (!path || !mode) return nullptr;
    return std::fopen(path, mode);
}

// Ensure read buffer has data. Host FILE is already buffered.
// @lib gow1 0031ff34 @lib gow2 0036ecec
s32 file_prepare_read(void* f) { return f ? 1 : -1; }

// fseek guts.
// @lib gow1 00320258 fseek @lib gow2 0036f010 fseek
s32 fseek_inner(void* f, s64* pos_inout, s64 off, u32 whence) {
    if (!f) return -1;
    long abs_off = long(off);
    if (pos_inout) abs_off = long(*pos_inout + off);
    if (std::fseek(static_cast<FILE*>(f), abs_off, int(whence)) != 0) return -1;
    return 0;
}

// Ensure write buffer space.
// @lib gow1 00320688 @lib gow2 0036f440
s32 file_prepare_write(void* f) { return f ? 0 : -1; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_0031f904(gowc::u32 a, gowc::u32 lo, gowc::u32 hi) {
    return gowc::ps3std::clamp_diff(a, lo, hi);
}
gowc::s32 fn_0031f91c(void* f, gowc::s32* out) { return gowc::ps3std::ftell_inner(f, out); }
void* fn_0031fb0c() { return gowc::ps3std::file_alloc(); }
void fn_0031fba4(void* f) { gowc::ps3std::file_tidy(f); }
void* fn_0031fc8c(const char* path, const char* mode, void* slot, gowc::u16 hint) {
    return gowc::ps3std::fopen_inner(path, mode, slot, hint);
}
gowc::s32 fn_0031ff34(void* f) { return gowc::ps3std::file_prepare_read(f); }
gowc::s32 fn_00320258(void* f, gowc::s64* pos, gowc::s64 off, gowc::u32 whence) {
    return gowc::ps3std::fseek_inner(f, pos, off, whence);
}
gowc::s32 fn_00320688(void* f) { return gowc::ps3std::file_prepare_write(f); }
}
