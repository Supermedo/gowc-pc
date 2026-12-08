// SuperMedo God of War Collection PC - decompiled GOW1: record type 0x1e, an object definition. The class
// named by the id's low half makes the object from the record; it is registered under the record's name and
// put on the list of the level being loaded. An empty record names an object made before.
#include "gowc/game.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d03e4;          // the level stack's top index (counts down from 16)
extern gowc::be<gowc::u32> g_006d03e8;          // set: the next object made starts a level
extern gowc::bep<void> g_006d03f0[16];          // the level stack
extern gowc::bep<gowc::mem::Pool> g_006cffc0;   // the link pool in use
}
#if GOWC_GAME == 2
namespace gowc::engine { void world_level_obj_add2(ObjClass* level, ObjHdr* o); }   // GOW2 0x2bab20 (src/gow2/engine/world_level2.cpp)
#endif

namespace gowc::engine {

// the world class's slot in the class table (GOW2 numbers its classes differently)
constexpr u32 kWorldClass = GOWC_PICK(27, 22);
// how many sub-levels a level holds at +0x50 (GOW2: 16)
constexpr u32 kSubLevels = GOWC_PICK(6, 16);


// @gow1 001bb960 @gow2 002b0740  the world's link pool, or the default (GOW2: the level's pool at +0xa0)
mem::Pool* link_pool() {
    auto* w = reinterpret_cast<u8*>(g_006cffd0[kWorldClass].get());   // (GOW1 g_006d003c)
    mem::Pool* p = reinterpret_cast<bep<mem::Pool>*>(w + 0xdc)->get();
    if (!p) {
        ObjClass* wc = g_006cffd0[kWorldClass].get();
        u32 level = wc->vt->slot_48(wc);
        p = level ? ptr<bep<mem::Pool>>(level + GOWC_PICK(0x78, 0xa0))->get() : nullptr;
        if (!p) p = mem::g_node_pool.get();
    }
    return p;
}

// @gow1 001bb9dc @gow2 002b07bc
void set_link_pool(mem::Pool* p) { g_006cffc0 = p; }
// @gow1 001bb9e8 @gow2 002b07dc
void link_free(void* l) { mem::pool_free(g_006cffc0.get(), l); }

namespace {

// a level's object list: a ring with a head that also names the pool its links come from
struct LevelLink {
    bep<LevelLink> next;   // 0x00
    bep<LevelLink> prev;   // 0x04
    bep<void> object;      // 0x08 (the head: its pool)
};

struct Level {
    be<u32> _00;
    bep<LevelLink> objects;   // 0x04
};

// @gow1 001bba18 @gow2 002b080c
LevelLink* link_alloc() { return static_cast<LevelLink*>(mem::pool_alloc(g_006cffc0.get())); }

// the object on the current level's list (at the tail), the list made on first use
void level_add(void* obj) {
    if (u32(g_006d03e4) >= 0x10) return;
    auto* level = static_cast<Level*>(g_006d03f0[u32(g_006d03e4)].get());
    LevelLink* head = level->objects.get();
    if (!head) {
        head = static_cast<LevelLink*>(mem::pool_alloc(link_pool()));
        head->prev = head;
        head->next = head;
        head->object = reinterpret_cast<void*>(link_pool());
        level->objects = head;
    }
    set_link_pool(static_cast<mem::Pool*>(head->object.get()));
    LevelLink* l = link_alloc();
    l->prev = nullptr;
    l->object = obj;
    LevelLink* tail = head->prev.get();
    l->next = head;
    head->prev = l;
    l->prev = tail;
    tail->next = l;
}

}  // namespace

// @gow1 001cedc4 @gow2 002baed8  a name in a level's registry or its sub-levels' (6 at +0x50)
u32 level_find(u8* level, const char* name) {
    void* frame = ptr<void>(u32(*reinterpret_cast<be<u32>*>(level + 0x4c)));
    u32 v = frame_find(frame, name);
    if (*static_cast<be<u32>*>(frame) == 0) return v;   // found here
    for (u32 i = 0; i < kSubLevels; ++i) {
        u32 sub = *reinterpret_cast<be<u32>*>(level + 0x50 + i * 4);
        if (!sub) break;
        if (u32 r = level_find(ptr<u8>(sub), name)) return r;
    }
    u32 r = frame_find(top_frame(), name);
    return *static_cast<be<u32>*>(top_frame()) == 0 ? r : 0;
}

// @gow1 001cefd4 @gow2 002bb0e8  removes the name from the level's registry, a sub-level's or the top frame's; false if
// none has it
bool level_forget(u8* level, const char* name) {
    void* frame = ptr<void>(u32(*reinterpret_cast<be<u32>*>(level + 0x4c)));
    if (frame_has(frame, name)) {
        frame_remove(frame, name);
        return true;
    }
    for (u32 i = 0; i < kSubLevels; ++i) {
        u32 sub = *reinterpret_cast<be<u32>*>(level + 0x50 + i * 4);
        if (!sub) break;
        if (level_forget(ptr<u8>(sub), name)) return true;
    }
    if (!frame_has(top_frame(), name)) return false;
    frame_remove(top_frame(), name);
    return true;
}

// @gow1 001cecec @gow2 002bae00  a hash in a level's registry or its sub-levels' (6 at +0x50)
u32 level_find_hash(u8* level, u32 hash) {
    void* frame = ptr<void>(u32(*reinterpret_cast<be<u32>*>(level + 0x4c)));
    u32 v = frame_find_hash(frame, hash);
    if (*static_cast<be<u32>*>(frame) == 0) return v;
    for (u32 i = 0; i < kSubLevels; ++i) {
        u32 sub = *reinterpret_cast<be<u32>*>(level + 0x50 + i * 4);
        if (!sub) break;
        if (u32 r = level_find_hash(ptr<u8>(sub), hash)) return r;
    }
    u32 r = frame_find_hash(top_frame(), hash);
    return *static_cast<be<u32>*>(top_frame()) == 0 ? r : 0;
}

// @gow1 001cee9c @gow2 002bafb0
s32 level_find_s(u8* level, const char* name, u32* found) {
    void* frame = ptr<void>(u32(*reinterpret_cast<be<u32>*>(level + 0x4c)));
    s32 v = s32(frame_find(frame, name));
    if (*static_cast<be<u32>*>(frame) == 0) {
        *found = 1;
        return v;
    }
    for (u32 i = 0; i < kSubLevels; ++i) {
        u32 sub = *reinterpret_cast<be<u32>*>(level + 0x50 + i * 4);
        if (!sub) break;
        v = level_find_s(ptr<u8>(sub), name, found);
        if (*found) return v;
    }
    v = s32(frame_find(top_frame(), name));
    if (*static_cast<be<u32>*>(top_frame()) == 0) {
        *found = 1;
        return v;
    }
    *found = 0;
    return 0;
}

// @gow1 001bdde0 @gow2 002b27b4  an object by name: the current frame, else the world's level
void* find_named(const char* name) {
    u32 v = frame_find(current_frame(), name);
    if (*static_cast<be<u32>*>(current_frame()) == 0) return ptr<void>(v);
    ObjClass* c = g_006cffd0[kWorldClass].get();
    if (c && c->vt->slot_48(c)) return ptr<void>(level_find(ptr<u8>(c->vt->slot_48(c)), name));
    return nullptr;
}

// @gow1 001bdbb0 @gow2 002b28a4  an object by name, with whether it was found: the current frame, else the world's level
s32 find_named_s(const char* name, u32* found) {
    const s32 v = s32(frame_find(current_frame(), name));
    if (*static_cast<be<u32>*>(current_frame()) == 0) {
        *found = 1;
        return v;
    }
    ObjClass* c = g_006cffd0[kWorldClass].get();
    if (c && c->vt->slot_48(c)) return level_find_s(ptr<u8>(c->vt->slot_48(c)), name, found);
    *found = 0;
    return 0;
}

// @gow1 001bdcf0 @gow2 002b26c4  an object by name hash: the current frame, else the world's level
void* find_hashed(u32 hash) {
    u32 v = frame_find_hash(current_frame(), hash);
    if (*static_cast<be<u32>*>(current_frame()) == 0) return ptr<void>(v);
    ObjClass* c = g_006cffd0[kWorldClass].get();
    if (c && c->vt->slot_48(c)) return ptr<void>(level_find_hash(ptr<u8>(c->vt->slot_48(c)), hash));
    return nullptr;
}

// @gow1 001bbc98 @gow2 002b0a8c
void class_record_load(void* record, void* payload) {
    auto* rec = static_cast<u8*>(record);
    const char* name = reinterpret_cast<const char*>(rec + 8);
    u32 existing = addr_of(find_named(name));
    void* obj;
    if (u32(*reinterpret_cast<be<u32>*>(rec + 4)) == 0) {
        if (!existing) return;
        obj = ptr<void>(existing);
        level_add(obj);
    } else {
        using Make = ObjHdr* (*)(ObjClass*, void*, void*);
        const u16 cls = *reinterpret_cast<be<u16>*>(static_cast<u8*>(payload) + 2);
        ObjClass* c = g_006cffd0[cls].get();
        ObjHdr* o = reinterpret_cast<Make>(c->vt->slot_28)(c, record, payload);
        obj = o;
        if (o) {
            const u32 id = o->id;
            if (name[0] != 0 && name[0] != ' ' && (s32(id) >= 0 || (id & 0xffff) == 1)) {
                if (existing && frame_has(current_frame(), name)) {
                    frame_set(current_frame(), name, addr_of(o));
                } else {
                    frame_register(current_frame(), name, addr_of(o));
#if GOWC_GAME == 2
                    // GOW2: a class-3 object of sub-type 1 is also handed to the level of class 22 (the world)
                    if ((id & 0xffff) == 3 && ((id >> 16) & 0xfff) == 1) {
                        ObjClass* wc = g_006cffd0[kWorldClass].get();
                        world_level_obj_add2(ptr<ObjClass>(u32(wc->vt->slot_48(wc))), o);
                    }
#endif
                }
            }
            level_add(o);
        }
    }
    if (u32(g_006d03e8)) {
        g_006d03e8 = 0;
        g_006d03e4 = u32(g_006d03e4) - 1;
        g_006d03f0[u32(g_006d03e4)] = obj;
    }
}

}  // namespace gowc::engine
