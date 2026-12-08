// SuperMedo God of War Collection PC - decompiled GOW1: CFileUtils pieces that nothing in
// GOW1 calls (a file can be opened for reading / writing, a string written as a file, a file's size), and a
// word vector's byte shuffle.
#include <cstring>

#include "gow1/core/log.h"
#include "gow1/game/std_string.h"
#include "sdk/ps3_api.h"
#include "sdk/ps3std/vector.h"

// Dinkumware stdio, not decompiled yet
extern "C" {
void* fn_0031b530(const char* name, const char* mode);                          // fopen
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, void* f);     // fwrite
int fn_0031b150(void* f);                                                        // fclose
}

namespace gowc::core {

namespace {
bool can_open(const game::StdString* path, const char* mode) {
    void* f = fn_0031b530(path->myptr(), mode);
    if (f == nullptr) return false;
    fn_0031b150(f);
    return true;
}
}  // namespace

// @gow1 0010fa10 @gow2 00205e50  1: the file opens for reading ("rb")
s32 file_readable(const game::StdString* path) { return can_open(path, "rb") ? 1 : 0; }

// @gow1 0010fb90 @gow2 00205fd0  1: the file opens for writing ("wb", which creates / empties it)
s32 file_writable(const game::StdString* path) { return can_open(path, "wb") ? 1 : 0; }

// @gow1 0010fa70 @gow2 00205eb0  `text` written as the file `path` (without its zero); fwrite's count (1), -1 when the file
// does not open
s32 file_save_string(const char* path, const char* text) {
    const u32 n = u32(std::strlen(text));
    void* f = fn_0031b530(path, "wb");
    if (f == nullptr) return -1;
    const s32 r = s32(fn_0031bb88(text, n, 1, f));
    fn_0031b150(f);
    return r;
}

// @gow1 0010fb10 @gow2 00205f50  the file's size; -1 when it is missing (logged for any other error)
s64 file_size(const char* path) {
    ps3::CellFsStat st{};
    const s32 err = cellFsStat(path, &st);
    if (err == 0) return s64((u64(u32(st.st_size_hi)) << 32) | u32(st.st_size_lo));
    if (err != s32(0x80010006)) game_log("CFileUtils::GetFileSize: %s - PS3 Error: %d", path, err);
    return -1;
}

// @gow1 00269558 @gow2 0018a570  every word of the vector shuffled to bytes {0, b2 | b3, b1, b0} (a byte swap that drops
// the top byte and ORs the low two together, as the PS3 code does)
void word_vec_shuffle(ps3std::vector<be<u32>>* v) {
    if (v->first.get() == nullptr) return;
    const u32 n = v->size();
    for (u32 i = 0; i < n; i++) {
        const u32 w = v->first.get()[i];
        const u32 r16 = (w << 16) | (w >> 16), r24 = (w << 24) | (w >> 8), r8 = (w << 8) | (w >> 24);
        v->first.get()[i] = (w >> 24) | (r24 & 0xff00) | (r8 & 0xff0000) | (r16 & 0xff0000);
    }
}

// @gow1 0010b690 @gow2 001f2878  a string's first four characters as a big-endian word (the lower three sign-extended and
// ORed in, as the PS3 code does)
u32 string_fourcc(const game::StdString* s) {
    const auto* c = reinterpret_cast<const s8*>(s->myptr());
    return (u32(u8(c[0])) << 24) | (u32(s32(c[1])) << 16) | (u32(s32(c[2])) << 8) | u32(s32(c[3]));
}

}  // namespace gowc::core
