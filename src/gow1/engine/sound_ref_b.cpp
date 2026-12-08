// SuperMedo God of War Collection PC - decompiled GOW1: a sound definition's bank (the
// low four bits of its handle), next to level_sets.cpp's sound references; nothing in GOW1 calls it.
#include "gowc/types.h"

namespace gowc::engine {

struct SoundRef;   // level_sets.cpp: {id, handle, hash, target}
bool sound_is_ref(const SoundRef* s);   // level_sets.cpp 0x1b2804
bool sound_ref_resolve(SoundRef* s);    // level_sets.cpp 0x1b328c

// @gow1 001b34ac @gow2 002a6a34  a reference resolved first (whether or not that works), then handle (+4) & 0xf
u32 sound_ref_bank(SoundRef* s) {
    if (sound_is_ref(s)) sound_ref_resolve(s);
    return u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(s) + 4)) & 0xf;
}

}  // namespace gowc::engine
