// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Modulate (no GOW1 counterpart). The script names an
// object (+0x64, an object handle) and a record (+0x6c: +0x14 a "stop" byte, +0x18 the target, +0x1c the rate per
// second); a class-4 child of the object's instance (its callback modulate_step2, +0x50 a 4-byte element holding the
// record) moves the object's float +0x160 toward the target each frame, killing itself once it gets there.
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/c4_object.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/c4_handle2.h"

#include <cmath>

extern "C" {
extern gowc::bep<void> g_00577518;   // the object handle table
extern gowc::u8 g_0058dc08[];        // the modulate element's dyna descriptor (4-byte elements)
}

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
}

namespace gowc::game {

void modulate_step2(engine::C4Obj* co);
void modulate_release2(engine::C4Obj* co);

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<u16>& h16(void* base, u32 off) { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u32 fn_addr(void (*fn)(engine::C4Obj*)) { return u32(uintptr_t(reinterpret_cast<void*>(fn))); }

// the object of handle h (null: a special or stale handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* ent = p8(addr_of(g_00577518.get()) + 8 + (h & 0x1ff) * 12);
    return u32(w(ent, 0)) == h ? p8(w(ent, 8)) : nullptr;
}
s32 sign(f32 v) { return v < 0.0f ? -1 : (v > 0.0f ? 1 : 0); }
}  // namespace

// @gow2 0011dd74  a modulate element from the pool of the level's heap (+0x9c); null when it has none
u8* modulate_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058dc08, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<u8*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 0011dd14  a modulate element back to its heap's pool
void modulate_free2(u8* e) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058dc08, mem::heap_of(addr_of(e)))) mem::pool_free(pool, e);
}

// @gow2 0011dbe4  the element takes the script's record
static s32 modulate_set2(u8* e, u32 rec) {
    w(e, 0) = rec;
    return 1;
}

// @gow2 0011dbf0  one step of the object's +0x160 toward the record's target (+0x18) at its rate (+0x1c) times `dt`:
// overshooting lands on the target. Done (1) when it overshot or the distance before the step was below 0.01; a
// record with +0x14 set never moves (0)
static s32 modulate_move2(u8* e, u8* obj, f32 dt) {
    u8* rec = p8(w(e, 0));
    if (rec[0x14]) return 0;
    const f32 target = f(rec, 0x18);
    const f32 cur = f(obj, 0x160);
    f32 before = target - cur;
    const s32 dir = sign(before);
    const f32 next = f32(dir) * f32(f(rec, 0x1c)) * dt + cur;   // (fmadds)
    f32 to = target;
    if (sign(target - next) == dir) to = next;
    else before = 0.0f;
    f(obj, 0x160) = to;
    return std::fabs(before) < 0.01f ? 1 : 0;   // (the float at 0x53c7b0)
}

// @gow2 0011ddc0  (the handle's callback) the object of the handle's +0x64 stepped by its time rate; the handle
// killed once it is done, or when it has no element or its object is gone
void modulate_step2(engine::C4Obj* co) {
    u8* h = reinterpret_cast<u8*>(co);
    if (u8* e = p8(w(h, 0x50))) {
        if (u8* obj = handle_obj(w(h, 0x64))) {
            const f32 dt = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(obj, 4))), 0);
            if (modulate_move2(e, obj, dt) == 0) return;
        }
    }
    h16(h, 4) = u16(h16(h, 4) | 3);
}

// @gow2 0011de88  (the handle's +0x48) its element freed
void modulate_release2(engine::C4Obj* co) {
    u8* h = reinterpret_cast<u8*>(co);
    if (const u32 e = w(h, 0x50)) {
        modulate_free2(p8(e));
        w(h, 0x50) = 0u;
    }
}

// @gow2 0011decc  (C4Obj run) SCR_Modulate: a modulate child already on the object's instance (class 4, callback
// 0x11ddc0) takes the script's record (+0x6c); else an element is made in the instance's level (entered when it is
// not the world's current one) and a new child (flags 0x1000, +0x2c 0x4000, +0x64 the script's handle, +0x48 the
// release, +0x50 the element) activated and added to the instance. The script itself is done (+0x2a -1).
void modulate_run2(engine::C4Obj* co) {
    u8* sc = reinterpret_cast<u8*>(co);
    u8* obj = handle_obj(w(sc, 0x64));   // assumed there (the PS3 reads through it)
    const u32 rec = w(sc, 0x6c);
    u8* in = p8(w(obj, 4));
    u8* found = nullptr;
    for (u32 link = w(in, 0xb8 + engine::child_slot(4) * 4); link; link = w(p8(link), 0)) {
        if (u32(w(p8(link - 0x14), 0x3c)) == fn_addr(modulate_step2)) {
            found = p8(link - 0x14);
            break;
        }
    }
    engine::ObjClass* world = engine::world_class();
    bool entered = false;
    u8* e;
    if (found) {
        e = p8(w(found, 0x50));
    } else {
        const u32 cur = world->vt->slot_48(world);
        engine::ObjClass* c1 = engine::class_by_type(engine::kClassInstance);
        u8* lvl = p8(w(static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in))), 0x88));
        if (addr_of(lvl) != cur) {
            entered = true;
            engine::ObjClass* lc = engine::class_by_type(h16(lvl, 6));
            lc->vt->slot_40(lc, ptr<engine::ObjHdr>(addr_of(lvl) + 4));
        }
        e = modulate_alloc2(p8(world->vt->slot_48(world)));
    }
    if (e) {
        if (modulate_set2(e, rec) != 0) {
            if (!found) {
                engine::ObjHdr* hd = c4_handle_create2(0x1000, reinterpret_cast<void*>(modulate_step2));
                u8* h = reinterpret_cast<u8*>(hd);
                w(h, 0x64) = u32(w(sc, 0x64));
                reinterpret_cast<bep<void>*>(h + 0x48)->operator=(reinterpret_cast<void*>(modulate_release2));
                w(h, 0x50) = addr_of(e);
                h16(h, 0x2c) = 0x4000;
                engine::ObjClass* c = engine::obj_class_of(hd);
                c->vt->activate(c, hd);
                engine::instance_add_child(ptr<engine::Instance>(addr_of(in)), reinterpret_cast<engine::Obj*>(hd));
            }
        } else if (found) {
            h16(found, 4) = u16(h16(found, 4) | 3);
        } else {
            modulate_free2(e);
        }
    }
    if (entered) world->vt->slot_44(world);
    h16(sc, 0x2a) = 0xffff;
}

}  // namespace gowc::game
