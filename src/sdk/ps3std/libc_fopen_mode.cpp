// SuperMedo God of War Collection PC - fopen mode-bit → cellFs flags (0x32dd78).
#include "gowc/types.h"

extern "C" {
gowc::s32 fn_00327520(const char* path, gowc::s32 flags, gowc::s32 mode);
}

namespace gowc::ps3std {

// Table at 0x47b0d8: mode&3 → base flags; then OR O_APPEND/O_TRUNC/O_CREAT bits.
// @gow1 0032dd78 @gow2 0037cb30
s32 fopen_open_flags(const char* path, u32 mode) {
    // Host fopen already owns the public path; this remains for non-@lib callers.
    static constexpr s32 k_base[4] = {
        0,       // r
        1,       // w  (O_WRONLY-ish)
        2,       // a / r+ family - RDWR
        2,
    };
    s32 flags = k_base[mode & 3];
    if (mode & 4) flags |= 0x400;   // O_APPEND
    if (mode & 8) flags |= 0x200;   // O_TRUNC
    if (mode & 0x10) flags |= 0x40; // O_CREAT
    return fn_00327520(path, flags, 0x1b6);
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_0032dd78(const char* path, gowc::u32 mode) {
    return gowc::ps3std::fopen_open_flags(path, mode);
}
}
