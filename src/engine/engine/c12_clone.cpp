// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class 12 texture clones (moved from
// src/gow1/engine/pooled_server.cpp; GOW2 0x297e0c / 0x2983ec are the same code).
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// ---- class 12 clones (a texture and the two images it names, +0x10 and +0x14)

namespace {
template <class T> T& f(u8* o, u32 off) { return *reinterpret_cast<T*>(o + off); }

// the cloned id: class bits 0x40000000 over the source's type and index
u32 clone_id(u32 id) { return (id & 0x0fff0000u) | (id & 0xffffu) | 0x40000000u; }

// the clone map's pairs (from, to) from +0xc, their count at +4 (render::CloneMap)
u8* clone_map_find(u8* map, u32 from) {
    const u32 n = f<be<u32>>(map, 4);
    for (u32 i = 0; i < n; ++i)
        if (u32(f<be<u32>>(map, 0xc + i * 8)) == from) return map + 0xc + i * 8;
    return nullptr;
}

// a new class 12 image copied from img (on img's level's server, activated) and entered in the map
u8* c12_image_clone(u8* img, u8* map) {
    ObjClass* c = g_006cffd0[12].get();
    u8* server = static_cast<u8*>(c->vt->slot_50(c, reinterpret_cast<ObjHdr*>(img)));
    u8* n = static_cast<u8*>(mem::pool_alloc(f<bep<mem::Pool>>(server, 0x48).get()));
    f<be<u16>>(n, 4) = u16(f<be<u16>>(img, 4) & 0x30);
    f<be<u16>>(n, 6) = u16(f<be<u16>>(img, 6));
    f<be<u32>>(n, 0) = clone_id(f<be<u32>>(img, 0));
    f<be<u32>>(n, 0xc) = 0u;
    f<be<u32>>(n, 8) = 0u;
    for (u32 o = 0x10; o <= 0x20; o += 2) f<be<u16>>(n, o) = u16(f<be<u16>>(img, o));
    f<be<u16>>(n, 0x24) = 0;
    f<be<u16>>(n, 0x22) = 0;
    f<be<u16>>(n, 0x26) = u16(f<be<u16>>(img, 0x26));
    for (u32 o = 0x28; o <= 0x2c; ++o) n[o] = img[o];
    f<be<u32>>(n, 0x34) = u32(f<be<u32>>(img, 0x34));
    f<be<u32>>(n, 0x54) = addr_of(img);   // the source
    f<be<u16>>(n, 0x2e) = u16(f<be<u16>>(img, 0x2e));
    n[0x30] = 0;
    n[0x31] = img[0x31];
    f<be<u32>>(n, 0x38) = u32(f<be<u32>>(img, 0x38));
    f<be<u32>>(n, 0x50) = 0u;
    f<be<u32>>(n, 0x3c) = 0u;
    f<be<u16>>(n, 0x42) = 0;
    f<be<u16>>(n, 0x40) = 0;
    f<be<u32>>(n, 0x44) = 0u;
    f<be<u32>>(n, 0x4c) = 0u;
    f<be<u32>>(n, 0x48) = 0u;
    auto* sc = reinterpret_cast<ObjClass*>(server);
    sc->vt->activate(sc, reinterpret_cast<ObjHdr*>(n));
    const u32 at = f<be<u32>>(map, 4);
    f<be<u32>>(map, 0xc + at * 8) = addr_of(img);
    f<be<u32>>(map, 0x10 + at * 8) = addr_of(n);
    f<be<u32>>(map, 4) = at + 1;
    return n;
}

// the clone's image at off: with the map's flag `bit`, the map's earlier copy of the source's image or a new
// one; without it, the source's own (the palette, +0x14, is only cloned when there is one; the image is
// cloned regardless)
void c12_image_ref(u8* d, const u8* s, u32 off, u8* map, u32 bit) {
    const u32 img = f<be<u32>>(const_cast<u8*>(s), off);
    if ((off == 0x14 && !img) || !(u32(f<be<u32>>(map, 0)) & bit)) {
        f<be<u32>>(d, off) = img;
        return;
    }
    if (u8* p = clone_map_find(map, img)) {
        f<be<u32>>(d, off) = u32(f<be<u32>>(p, 4));
        if (u32(f<be<u32>>(d, off)) != 0) return;
    }
    f<be<u32>>(d, off) = 0u;
    f<be<u32>>(d, off) = addr_of(c12_image_clone(ptr<u8>(img), map));
}
}  // namespace

// @gow1 001a0cb0 @gow2 00297e0c @gow2 002983ec  a class 12 texture copied for a clone (render::texture_clone): id cloned, state bits 0x30
// kept, links cleared; its image (+0x10, map flag 4) and palette (+0x14, flag 8) cloned through the map,
// then its settings copied
void c12_texture_clone(u8* d, u32 source, u8* map) {
    u8* s = ptr<u8>(source);
    f<be<u16>>(d, 6) = u16(f<be<u16>>(s, 6));
    f<be<u32>>(d, 0) = clone_id(f<be<u32>>(s, 0));
    f<be<u16>>(d, 4) = u16(f<be<u16>>(s, 4) & 0x30);
    f<be<u32>>(d, 8) = 0u;
    f<be<u32>>(d, 0xc) = 0u;
    f<be<u64>>(d, 0x28) = 0;
    f<be<u64>>(d, 0x20) = 0;
    c12_image_ref(d, s, 0x10, map, 4);
    c12_image_ref(d, s, 0x14, map, 8);
    std::memcpy(d + 0x30, s + 0x30, 0x28);   // 0x30..0x57
    f<be<u32>>(d, 0x70) = u32(f<be<u32>>(s, 0x70));
    f<be<u32>>(d, 0x18) = u32(f<be<u32>>(s, 0x18));
    std::memcpy(d + 0x20, s + 0x20, 0x10);
    std::memcpy(d + 0x58, s + 0x58, 0x18);   // 0x58..0x6f
}

}  // namespace gowc::engine
