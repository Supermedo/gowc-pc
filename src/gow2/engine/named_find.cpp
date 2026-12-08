// SuperMedo God of War Collection PC - decompiled GOW2: objects found by name. GOW2 registers a level's objects under
// the hash of "_DC" seeded with the hash of their name (GOW1 finds names directly: frame_registry.cpp find_named).
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"

namespace gowc::engine {

// @gow2 00232dc0  a name's hash (0: none or empty)
u32 name_hash_or0(const char* name) {
    if (!name || !name[0]) return 0;
    return name_hash(name, 0);
}

// @gow2 00232f44  the object registered under the name hash, in the level (and its sub-levels), else in the
// current frame or the world's level
void* find_named_hash2(u32 hash, u8* level) {
    if (!hash) return nullptr;
    const u32 key = name_hash("_DC", hash);
    if (level) return ptr<void>(level_find_hash(level, key));
    return find_hashed(key);
}

// @gow2 0023301c
void* find_named2(const char* name, u8* level) { return find_named_hash2(name_hash_or0(name), level); }

// @gow2 00232fd0
bool named_exists2(const char* name, u8* level) { return find_named_hash2(name_hash_or0(name), level) != nullptr; }

}  // namespace gowc::engine
