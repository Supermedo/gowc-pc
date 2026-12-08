// SuperMedo God of War Collection PC - decompiled GOW1: the table of script object types ("SCR_..."),
// filled by the static initializers of the units that define them: {count, {name hash, factory}...}
// at 0x69843c.
#include "gowc/types.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_registry.h"

extern "C" {
extern gowc::u8 g_0069843c[];
}

namespace gowc::engine {

using ScriptFactory = void();
struct ScriptTypeEntry {
    be<u32> name_hash;
    bfn<ScriptFactory> factory;
};
struct ScriptTypeRegistry {
    be<s32> count;
    ScriptTypeEntry entries[1];   // as many as the units register
};

// @gow1 0015bd54 @gow2 00250054
void register_script_type(const char* name, ScriptFactory* factory) {
    auto* r = reinterpret_cast<ScriptTypeRegistry*>(g_0069843c);
    ScriptTypeEntry& e = r->entries[s32(r->count)];
    e.name_hash = name_hash(name, 0);
    e.factory = factory;
    r->count = s32(r->count) + 1;
}

void script_data_swap(void* data, u32 offset, u32 count) {
    auto* w = reinterpret_cast<be<u32>*>(static_cast<u8*>(data) + offset);
    for (u32 i = 0; i < count; ++i) w[i].raw = bswap(w[i].raw);
}

// @gow1 0015bc78 @gow2 0024ff78  the factory registered for `name` called with an object's data and flags
void script_type_setup(const char* name, void* data, u16 flags) {
    const u32 hash = name_hash(name, 0);
    auto* r = reinterpret_cast<ScriptTypeRegistry*>(g_0069843c);
    const s32 n = r->count;
    for (s32 i = 0; i < n; ++i) {
        if (u32(r->entries[i].name_hash) != hash) continue;
        reinterpret_cast<void (*)(void*, u16)>(r->entries[i].factory.get())(data, flags);
        return;
    }
}

// @gow1 00381c1c  SCR_Mirror's factory: with flag 0x10, its two words byte-swapped
void scr_mirror_setup(void* data, u16 flags) {
    if (!(flags & kScriptDataLittleEndian)) return;
    script_data_swap(data, 0, 2);
}

// @gow1 00143ae0
static void mirror_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) register_script_type("SCR_Mirror", reinterpret_cast<ScriptFactory*>(scr_mirror_setup));
}
// @gow1 00143b34 @gow2-open 0023826c
void scr_mirror_static_init() { mirror_init_and_destruction(1, 0xffff); }


// @gow1 0037d368 @gow2 00436264  SCR_Cloth's factory: the cloth data (version 0x102: its 8 header words, `points` words,
// then `links` 6-word links) byte-swapped in place
void scr_cloth_setup(void* data, u16) {
    auto* w = static_cast<be<u32>*>(data);
    if (bswap(u32(w[0])) != 0x102) return;   // stored the other way round
    script_data_swap(data, 0, 8);
    const u32 points = w[5];
    script_data_swap(data, 0x20, points);
    const u32 links = w[6];
    script_data_swap(data, 0x20 + 4 * points, links * 6);
}

// @gow1 001197e0 @gow2 002e1e14
static void cloth_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) register_script_type("SCR_Cloth", reinterpret_cast<ScriptFactory*>(scr_cloth_setup));
}
// @gow1 00119834 @gow2 002e1e68
void scr_cloth_static_init() { cloth_init_and_destruction(1, 0xffff); }

}  // namespace gowc::engine
