// SuperMedo God of War Collection PC - decompiled GOW1: asset entries and the handles that point at them.
//
// An entry (0x30 bytes) holds one asset object, loaded on demand: handles count references (+4); a handle
// that is "locked" also counts a lock (+8), and the first lock of an entry with no object asks its owner's
// loader for it. The last unlock (or the last release of an unlocked entry) destroys the object, or
// cancels a load in flight. Handles are {vtable, entry, locked}; their class only differs by vtable (one
// per asset type) and every member is inline in the game code.
#pragma once
#include "gow1/game/std_string.h"

namespace gowc::assets {

struct AssetObject;
struct AssetObjectVt {
    void (*dtor)(AssetObject* self);
    void (*destroy)(AssetObject* self);   // 0x04 deleting destructor
};
struct AssetObject {
    bep<const AssetObjectVt> vt;
};

struct AssetEntry {
    bep<AssetObject> object;   // 0x00 null until loaded
    be<s32> refs;              // 0x04
    be<s32> locks;             // 0x08
    be<u32> flags;             // 0x0c bit 0: a load was requested; bit 1: the object is a plain allocation
    bep<void> owner;           // 0x10 what loads it (vtable slot 0x1c: the loader)
    game::StdString name;      // 0x14
};
GOWC_SIZE(AssetEntry, 0x30);

struct AssetHandleVt {
    void (*dtor)(void* self);
    void (*destroy)(void* self);
};
struct AssetHandle {
    bep<const AssetHandleVt> vt;   // 0x00
    bep<AssetEntry> entry;         // 0x04
    u8 locked, _09[3];             // 0x08
};
static_assert(sizeof(AssetHandle) == 12);

// the handle classes (only the vtables differ)
extern const AssetHandleVt g_handle_base_vt;      // 0x4d39e0
extern const AssetHandleVt g_handle_ctxr_vt;      // 0x4d7d08 textures
extern const AssetHandleVt g_handle_cfon_vt;      // 0x4d7ce0 fonts
extern const AssetHandleVt g_handle_cfx_vt;       // 0x4d7d18 effects
extern const AssetHandleVt g_handle_font_vt;      // 0x4d7cd0 (the renderer's font list)

void entry_construct(AssetEntry* e, AssetObject* object);   // 0x1099fc
void entry_destruct(AssetEntry* e);                         // 0x106b00
void entry_reload(AssetEntry* e);                           // 0x106b58 destroy and load again
void entry_lock(AssetEntry* e);                             // 0x1065f0
void entry_unlock(AssetEntry* e);                           // 0x106ed0
// the object, loading it now when it is not there yet (clears the load-requested flag)
// an entry owned by `owner` under `name`
void entry_construct_named(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name);   // 0x107f30
AssetObject* entry_get(AssetEntry* e);                      // 0x1066c8
s32 entry_release(AssetEntry* e);                           // 0x1070d0 the references left

// the inline handle members
void handle_init(AssetHandle* h, const AssetHandleVt* vt, AssetEntry* e);          // {e, unlocked}, e->refs++
void handle_copy(AssetHandle* h, const AssetHandleVt* vt, const AssetHandle& from);   // takes the lock too
void handle_destruct(AssetHandle* h);    // unlock, release, delete the entry with its last reference
void handle_derived_destruct(void* h);   // a derived handle's destructor (vtable slot 0)
void handle_derived_delete(void* h);     // its deleting destructor (slot 1)

}  // namespace gowc::assets
