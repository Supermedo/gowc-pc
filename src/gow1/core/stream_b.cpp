// SuperMedo God of War Collection PC - decompiled GOW1: one more Stream writer next to A's stream.cpp
//: a string with its terminating zero. (0x10f560, the LEB128 number, is write_uleb in
// render/effect_file.cpp.)
#include "gow1/core/stream.h"

namespace gowc::assets {
be<s32>* reloc_marks_index(core::RelocMarkMap* m, const game::StdString* key);   // reloc_marks.cpp 0x3fc130
}

namespace gowc::core {

// A string's characters and its terminating zero (size + 1 bytes), as stream_write does it.
// @gow1 0010f6e4 @gow2 00187e5c
void stream_write_string(Stream* s, const game::StdString* str) {
    stream_write(s, str->myptr(), u32(str->size) + 1);
}

// ---- more ByteStream / RelocStream pieces that nothing in GOW1 calls

// @gow1 00264d4c @gow2 00184904  `n` copies of byte `v`
void stream_fill(Stream* s, s32 n, u8 v) {
    for (s32 i = 0; i < n; i++) stream_put(s, v);
}

// @gow1 00265320 @gow2 00184ed8  the collected bytes' vector reserved to `n` (the bytes moved to a new buffer of exactly n)
void byte_stream_reserve(ByteStream* s, u32 n) { s->data.reserve(n); }

// @gow1 00265718 @gow2 001860a8  the offset of mark `name`; -1 when there is none
s32 reloc_stream_mark_of(RelocStream* s, const game::StdString* name) {
    RelocMarkMap::Node* n = s->marks.find(name);
    return n == s->marks.head.get() ? -1 : s32(n->value.second);
}

// @gow1 00266aa0 @gow2 00187430  a u16 fixup (type 0) and its 0xfeed placeholder
void reloc_stream_fixup16(RelocStream* s, const game::StdString* name, const game::StdString* base) {
    reloc_stream_add_fixup(s, 0, name, base);
    stream_write_be<u16>(s, 0xfeed);
}

// @gow1 00266e64 @gow2 001877f4  marks[name] = tell() rounded up to `align` (a power of two)
void reloc_stream_mark_aligned(RelocStream* s, const game::StdString* name, s32 align) {
    const s32 at = (byte_stream_tell(s) + align - 1) & -align;
    *assets::reloc_marks_index(&s->marks, name) = at;
}

}  // namespace gowc::core
