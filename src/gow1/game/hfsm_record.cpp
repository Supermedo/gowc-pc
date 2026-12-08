// SuperMedo God of War Collection PC - decompiled GOW1: class 23's level records (slot 28 of 0x4d4590).
// The payload is an HFSM definition: a name at +4 (15 chars, else "DefaultHFSM"), a half at +0x1c, and
// optional per-type data at +0x20. A matching behaviour-setup (g_behaviour_setups) runs on that data.
#include <cstring>
#include <utility>

#include "gow1/core/behavior_types.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/statics.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }

}  // namespace

// @gow1 0013a474 @gow2-twin 0022cd4c
void hfsm_swap_flags(u8* p) { swap16(p + 0x1c); }

// @gow1 0013bc8c
void hfsm_apply_setup(const char* name, void* data) {
    const u32 h = name_hash(name, 0);
    auto& r = game::g_behaviour_setups;
    if (s32(r.count) < 1) return;
    for (s32 i = 0; i < s32(r.count); ++i) {
        if (u32(r.entries[i].name_hash) == h) {
            r.entries[i].setup.get()(addr_of(data));
            return;
        }
    }
}

// @gow1 0013af1c @gow1 0013b780
// @lib gow1 0031c028 memcpy
void hfsm_def_construct(HfsmDef* o, u8* p) {
    o->id = *reinterpret_cast<be<u32>*>(p);
    int type = behavior::find(reinterpret_cast<char*>(p + 4));
    if (type == -1) type = behavior::find("DefaultHFSM");
    o->type = s8(type);
    o->kind = 1;
    const u32 size = behavior::data_size(type);
    if (size == 0) {
        o->data = nullptr;
    } else {
        u8* data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
        o->data = data;
        std::memcpy(data, p + 0x20, size);
        hfsm_apply_setup(reinterpret_cast<char*>(p + 4), data);
    }
    o->flags = *reinterpret_cast<be<u16>*>(p + 0x1c);
    o->owned = 0;
}

// @gow1 0013b8c8  a def made by the game (owned by its Hfsm): the behaviour type by name, with a copy of
// data; a name that is no behaviour type is looked up as an object (kind 0 when it is one)
void hfsm_def_init(HfsmDef* d, const char* name, const void* data, u16 flags) {
    d->id = 0x17;
    const int type = behavior::find(name);
    d->type = s8(type);
    if (s8(type) == -1) {
        u32 found = 0;
        const s32 v = find_named_s(name, &found);
        if (found) {
            d->type = s8(v);
            d->kind = 0;
        }
    } else {
        const u32 size = behavior::data_size(s8(type));
        d->kind = 1;
        if (size != 0 && data) {
            void* copy = mem::heap_alloc(mem::heap_current(), size, 8);
            d->data = static_cast<u8*>(copy);
            std::memcpy(copy, data, size);
            d->flags = flags;
            d->owned = 1;
            return;
        }
    }
    d->flags = flags;
    d->data = nullptr;
    d->owned = 1;
}

// @gow1 0013be40  (GOW2 0x22e5a0: src/gow2/game/hfsm_types2.cpp)
ObjHdr* hfsm_record_load(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    hfsm_swap_flags(p);
    auto* o = static_cast<HfsmDef*>(mem::alloc(sizeof(HfsmDef)));
    hfsm_def_construct(o, p);
    return reinterpret_cast<ObjHdr*>(o);
}

}  // namespace gowc::engine
