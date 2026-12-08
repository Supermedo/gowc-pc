// SuperMedo God of War Collection PC - decompiled GOW2: class 9's level records, the camera definitions (slot 0x28
// of the camera server, src/gow2/engine/camera_server2.cpp; GOW1 src/gow1/engine/camera.cpp camera_server_load_def
// 0x16f510, a different layout). GOW2's definition is 0xb0 bytes: the payload's +0x80..+0xe4 copied to +0x10, a
// curve by name, the name "RCM_<record name>", a list of 0x18-byte names from +0x98, and the payload's 0x28-byte
// entries (+0xe8) copied to the heap.
#include <cstring>
#include <utility>

#include "gow1/engine/camera.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}

be<f32>& real(u8* o, u32 off) { return *reinterpret_cast<be<f32>*>(o + off); }
be<u32>& word(u8* o, u32 off) { return *reinterpret_cast<be<u32>*>(o + off); }

// a 0x18-byte name, its last character cleared
void name_copy(u8* dst, const char* src) {
    char buf[0x18];
    std::strncpy(buf, src, 0x18);
    buf[0x17] = 0;
    std::memcpy(dst, buf, 0x18);
}

}  // namespace

// @gow2 00264810  a name joins the definition's list at +0x98 (after the names there; an empty name is ignored).
// (The list has room for one name inside the 0xb0 bytes; the PS3 counts and writes past it the same way.)
void camera_def2_add_name(u8* o, const char* name) {
    if (!name || !*name) return;
    u32 n = 0;
    if (o[0x98] != 0) {
        const u8* q = o + 0xb0;
        char c;
        do {
            c = char(*q);
            ++n;
            q += 0x18;
        } while (c != 0);
    }
    name_copy(o + 0x98 + n * 0x18, name);
}

// @gow2 002648e8 @gow2 00264b7c
// @lib gow2 00372eec strncpy
void camera_def2_construct(u8* o, u8* rec, u8* p) {
    objdef_init_from(reinterpret_cast<ObjDef*>(o), reinterpret_cast<const ObjDefSrc*>(p), 0);
    std::memcpy(o + 0x10, p + 0x80, 100);
    if (f32(real(o, 0x3c)) < f32(real(o, 0x40))) real(o, 0x40) = f32(real(o, 0x3c));
    if (f32(real(o, 0x48)) < f32(real(o, 0x44))) real(o, 0x44) = f32(real(o, 0x48));
    if (f32(real(o, 0x24)) < f32(real(o, 0x28))) real(o, 0x28) = f32(real(o, 0x24));
    if (f32(real(o, 0x2c)) < f32(real(o, 0x30))) real(o, 0x30) = f32(real(o, 0x2c));
    word(o, 0x94) = addr_of(camera_curve_find(reinterpret_cast<char*>(p + 0x50)));
    std::strcpy(reinterpret_cast<char*>(o + 0x74), reinterpret_cast<char*>(rec + 8));
    o[0x77] = '_';
    o[0x74] = 'R';
    o[0x75] = 'C';
    o[0x76] = 'M';
    name_copy(o + 0x98, "");   // (0x4c8fe0: an empty string)
    camera_def2_add_name(o, reinterpret_cast<char*>(p + 0x68));
    word(o, 0x90) = 0;
    const s32 n = s32(u32(word(p, 0xe4)));
    word(o, 0x8c) = u32(n);
    if (n == 0) return;
    u8* entries = static_cast<u8*>(mem::alloc(u32(n) * 0x28));
    word(o, 0x90) = addr_of(entries);
    for (s32 i = 0; i < s32(u32(word(o, 0x8c))); ++i) std::memcpy(entries + i * 0x28, p + 0xe8 + i * 0x28, 0x28);
}

// @gow2 00265100  slot 0x28 of the camera server. GOW2 swaps the id word twice (it ends as it was).
ObjHdr* camera_record_load2(ObjClass*, void* rec, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p);
    swap32(p);
    swap32(p + 0xc);
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32s(p + 0x10, 16);
    swap32s(p + 0x80, 3);
    swap16(p + 0x8e);
    swap16(p + 0x8c);
    swap32s(p + 0x90, 17);
    swap32s(p + 0xd4, 3);
    swap32(p + 0xe0);
    swap32(p + 0xe4);
    const s32 n = s32(u32(word(p, 0xe4)));
    for (s32 i = 0; i < n; ++i) swap32s(p + 0x100 + i * 0x28, 4);
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0xb0, 0x10));
    camera_def2_construct(o, static_cast<u8*>(rec), p);
    return reinterpret_cast<ObjHdr*>(o);
}

}  // namespace gowc::engine
