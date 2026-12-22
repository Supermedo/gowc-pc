// SuperMedo God of War Collection PC - decompiled GOW2: SCR_GrowTimer (0x101620-0x1023a4 and 0x102498; registered in tmove2.cpp). A creature that grows into something else: after a random time it runs a hit
// volume set (its "grow" move), its instance is scaled up while that move plays, then the creature is put to sleep and
// a spawn handler makes the grown thing in its place. GOW1 has no such script.
//
// The script's data (the script object's +0x6c):
//   +0x14 the time before the grow (seconds)   +0x18 a random extra time (times [0, 1))
//   +0x1c the effect's lowest rate   +0x20 the time left when the effect starts (its rate then falls from 1 to +0x1c)
//   +0x24 the scale the move adds over its length   +0x28 a self-relative link to the hit volume set (the move)
//   +0x2c a self-relative link to the spawn handler's name   +0x30 the effect's name hash (0: no effect)
// The state (0x10 bytes from the "GrowCharInstanceData" dyna pool g_0058cd9c of the level's heap):
//   +0x0 the time left   +0x4 the data   +0x8 the grown thing's instance, made inactive beforehand (null: not yet)
//   +0xc the effect's handle
// The class-4 handle the script makes keeps the state at +0x50, the creature's handle at +0x64 and the handle of the
// creature's instance (later the spawned one's) at +0x68.
#include <cstdio>
#include <cstring>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/mem/heap.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, live, object)
extern gowc::u8 g_0058cd9c[];             // the "GrowCharInstanceData" dyna descriptor (unit_inits.cpp)
extern gowc::be<gowc::u32> g_007eec6c;   // the script object being run (c4_level2.cpp)
extern gowc::be<gowc::u32> g_00576834;   // (the flow's) no-spawn flag
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
}

namespace gowc::engine {
ObjClass* c4_obj_parent_level(ObjHdr* o);                            // 0x24eed8 (instance_level.cpp)
Instance* instance_from_name2(const char* name);                    // 0x24ee58 (instance2.cpp)
void instance_def_release2(Instance* in);                           // 0x24ea98 (instance_put2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);  // 0x2347b4 (post_office.cpp)
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);               // 0x2abbb8 (dyna_pool.cpp)
void* find_named_hash2(u32 hash, u8* level);                        // 0x232f44 (named_find.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8* spawn_handler_find2(const char* name, u32 level);                                 // 0x1b910 (act_level_obj2.cpp)
void spawn_handler_params2(u8* h, u8* out);                                           // 0x2ce00 (act_level_obj2.cpp)
engine::Instance* spawn_handler_spawn2(u8* h, u8* data, const engine::Mat4* place);   // 0x2d630 (act_level_obj2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);                             // 0xec2e0 (reactive2.cpp)
void actor_sleep_tree2(u8* a);                                                        // 0x65c4c (creature2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::ObjClass* cls(u32 i) { return engine::obj_class_by_index(i); }
// a handle's table entry (handle, live, object), when the handle is an object handle that is still current
u8* handle_entry(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? e : nullptr;
}
u8* handle_obj(u32 h) {
    u8* e = handle_entry(h);
    return e ? p8(w(e, 8)) : nullptr;
}
bool handle_live(u32 h) {
    u8* e = handle_entry(h);
    return e && u32(w(e, 4)) != 0;
}
// a self-relative link (0: none)
u8* rel(u8* at_) {
    const u32 o = w(at_, 0);
    return o ? ptr<u8>(addr_of(at_) + o) : nullptr;   // (32-bit wrap: offsets may be negative)
}
// an instance's level (class 1, slot 20)
u8* level_of(u32 instance) {
    engine::ObjClass* c = cls(1);
    return static_cast<u8*>(c->vt->slot_50(c, ptr<engine::ObjHdr>(instance)));
}
// the first handle in an instance's owner list (+0xf4: a ring whose empty head points at itself)
u32 first_owner(u8* in) {
    const u32 head = w(in, 0xf4);
    if (!head) return 0u;
    const u32 first = w(p8(head), 0);
    return first == head ? 0u : u32(w(p8(first), 8));
}
void obj_end(u8* o) { at<be<u16>>(o, 4) = u16(u32(at<be<u16>>(o, 4)) | 3u); }
void effect_stop(u8* fx) {
    auto* h = reinterpret_cast<orb::FxHandle2*>(fx);
    w(fx, 4) = u32(w(fx, 4)) | orb::kFx2Stop;
    orb::fx_handle_set_rate2(h, 0.0f);
    orb::fx_handle_set_bones2(h, nullptr);
}

// @gow2 000dddec  the instance's bone data "<name>_BD" in its level (0: none); bone_data_for2 (passive2.cpp) also
// makes it
u8* bone_data_find2(u8* in) {
    char name[0x50];
    std::snprintf(name, sizeof name, "%s_BD", reinterpret_cast<const char*>(p8(w(in, 0x1c)) + 8));
    return p8(engine::level_find(p8(w(level_of(addr_of(in)), 0x88)), name));
}

// @gow2 001017d4  a state from the level's "GrowCharInstanceData" pool (its heap +0x9c; no pool: null)
u8* grow_alloc2(u8* level) {
    mem::Pool* p = engine::dyna_pool_find(g_0058cd9c, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return p ? static_cast<u8*>(mem::pool_alloc(p)) : nullptr;
}

// @gow2 00101774  a state back to the pool of the heap holding it (0x101720 frees by a given level's heap; unused here)
void grow_free2(u8* s) {
    if (mem::Pool* p = engine::dyna_pool_find(g_0058cd9c, mem::heap_of(addr_of(s)))) mem::pool_free(p, s);
}

// the effect stopped (when its handle is still current) and the state's grown instance put back, unless the script
// object's level is being torn down; the state freed (the cleanup 0x102048 / 0x102498 / 0x1023a4 inline)
void grow_drop2(u8* s, bool stop_fx) {
    if (stop_fx)
        if (u8* fx = handle_obj(w(s, 0xc))) effect_stop(fx);
    w(s, 0xc) = 0u;
    if (const u32 in = w(s, 8)) {
        u8* lvl = reinterpret_cast<u8*>(engine::c4_obj_parent_level(ptr<engine::ObjHdr>(u32(g_007eec6c))));
        if (!(u32(at<be<u16>>(lvl, 8)) & 2)) {
            auto* hdr = ptr<engine::ObjHdr>(in);
            if (!(u32(hdr->state) & 4)) {
                engine::ObjClass* c = engine::obj_class_of(hdr);
                c->vt->activate(c, hdr);
            }
            engine::instance_def_release2(ptr<engine::Instance>(in));
        }
        w(s, 8) = 0u;
    }
    grow_free2(s);
}

// @gow2 00101620  the grown thing made beforehand: the spawn handler named by the data (+0x2c) in `level`, its
// template's instance definition (by the spawn data's hash) taken as an instance and deactivated (state +8)
void grow_prepare2(u8* s, u32 level) {
    u8* sh = spawn_handler_find2(reinterpret_cast<const char*>(rel(p8(w(s, 4)) + 0x2c)), level);
    if (!sh) return;
    u8 data[0x1c];
    spawn_handler_params2(sh, data);
    u8* d = static_cast<u8*>(engine::find_named_hash2(at<be<u32>>(data, 0), nullptr));
    u8* d1 = d ? rel(d) : nullptr;   // (the PS3 reads through a null link)
    const char* name = d1 ? reinterpret_cast<const char*>(rel(d1)) : nullptr;
    engine::Instance* in = engine::instance_from_name2(name);
    w(s, 8) = addr_of(in);
    if (!in) return;
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(in);
    engine::ObjClass* c = engine::obj_class_of(hdr);
    c->vt->deactivate(c, hdr);
}

// @gow2 00101c78  the time step (time group 0); once the time left is under the data's +0x20 the effect is made on
// the creature's instance (joint -3, its bone data, in the creature's level), then its rate falls from 1 to +0x1c
void grow_tick2(u8* s, u8* c) {
    f(s, 0) = f32(f(s, 0)) - f32(g_0056bafc[0]) * f32(g_0056baf0);
    u8* d = p8(w(s, 4));
    const f32 t = f(s, 0);
    if (!(t < f32(f(d, 0x20))) || !u32(w(d, 0x30))) return;
    if (u8* fx = handle_obj(w(s, 0xc))) {
        f32 rate = 1.0f;
        if (!(t < 0.0f)) {
            const f32 lo = f(d, 0x1c);
            rate = (1.0f - t / f32(f(d, 0x20))) * (1.0f - lo) + lo;
        }
        orb::fx_handle_set_rate2(reinterpret_cast<orb::FxHandle2*>(fx), rate);
        return;
    }
    const u32 in = w(c, 4);
    {   // the creature's level's record and the level itself made current
        u8* rec = p8(w(level_of(in), 0x88));
        auto* rh = reinterpret_cast<engine::ObjHdr*>(rec + 4);
        engine::ObjClass* rc = engine::obj_class_of(rh);
        rc->vt->slot_40(rc, rh);
        auto* lh = reinterpret_cast<engine::ObjHdr*>(level_of(in) + 4);
        engine::ObjClass* lc = engine::obj_class_of(lh);
        lc->vt->slot_40(lc, lh);
    }
    auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(d, 0x30)));
    engine::Mat4 m{};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    engine::ObjClass* c22 = cls(22);
    orb::FxHandle2* h = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
    if (h) orb::fx_handle_construct_def_at2(h, def, 1, m, ptr<engine::Instance>(in), -3);   // (no pool: the PS3
                                                                                              // builds at 0)
    cls(1)->vt->slot_44(cls(1));
    c22->vt->slot_44(c22);
    if (!h || s32(u32(h->flags)) < 0) return;
    if (u8* bd = bone_data_find2(p8(in))) orb::fx_handle_set_bones2(h, bd);
    h->flags = u32(h->flags) & ~0x10000000u;
    w(s, 0xc) = u32(h->handle);
}

void grow_spawned_frame2(u8* o);

// @gow2 00102498  the grow move's frame: its progress p (the move's time / its clip's length) scales the creature's
// instance by 1 + p * data +0x24 every frame (rows 0..2, the world stamp raised); past 0.95 (or with no move) the
// creature is put to sleep, the state dropped and the spawn handler (+0x2c) makes the grown thing at its place
// (orthonormal, the creature's team), whose end is then waited for (0x101820). A dead creature ends it all.
void grow_move_frame2(u8* o) {
    u8* s = p8(w(o, 0x50));
    u8* c = handle_obj(w(o, 0x64));
    if (!handle_live(w(o, 0x68))) {
        if (s) grow_drop2(s, true);
        w(o, 0x50) = 0u;
        obj_end(o);
        return;
    }
    if (!c) return;
    u8* d = p8(w(s, 4));
    f32 scale;
    bool spawn;
    u8* mv = p8(w(p8(w(c, 0x1c0)), 0xb0));
    if (!mv) {
        scale = f32(f(d, 0x24)) + 1.0f;
        spawn = true;
    } else {
        u8* ap = p8(w(mv, 4));
        f32 len = 0.0f;
        if (const u32 clip = w(ap, 0x3c)) len = f(p8(clip), 0x14);
        const f32 p = f32(f(ap, 0xc)) / len;
        if (p <= 0.0f) {
            scale = f32(f(d, 0x24)) * 0.0f + 1.0f;
            spawn = false;
        } else if (p < 1.0f) {
            scale = p * f32(f(d, 0x24)) + 1.0f;
            spawn = !(p <= 0.95f);
        } else {
            scale = f32(f(d, 0x24)) + 1.0f;
            spawn = true;
        }
    }
    u8* in = p8(w(c, 4));
    engine::Mat4 m;
    std::memcpy(&m, in + 0x20, sizeof m);
    if (spawn) {
        const u32 lvl = w(level_of(addr_of(in)), 0x88);
        u8* sh = spawn_handler_find2(reinterpret_cast<const char*>(rel(d + 0x2c)), lvl);
        if (!sh) {
            obj_end(o);
        } else {
            u8 data[0x1c];
            spawn_handler_params2(sh, data);
            at<be<u16>>(data, 4) = at<be<u16>>(p8(w(c, 0x1b0)), 0x30);
            if (u8* fx = handle_obj(w(s, 0xc))) effect_stop(fx);
            actor_sleep_tree2(c);
            if (s) grow_drop2(s, false);
            w(o, 0x50) = 0u;
            engine::Mat4 place;
            engine::mat4_orthonormalize(&place, &m);
            engine::Instance* g = spawn_handler_spawn2(sh, data, &place);
            if (!g) {
                obj_end(o);
            } else {
                w(o, 0x68) = first_owner(reinterpret_cast<u8*>(g));
                at<bfn<void(u8*)>>(o, 0x3c) = grow_spawned_frame2;
            }
        }
    }
    for (u32 r = 0; r < 3; ++r)
        for (u32 k = 0; k < 4; ++k) f(in, 0x20 + r * 16 + k * 4) = f32(m.m[r * 4 + k]) * scale;
    for (u32 k = 0; k < 4; ++k) f(in, 0x50 + k * 4) = f32(m.m[12 + k]);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    at<be<u64>>(in, 0x68) = s16(at<be<s16>>(in, 0x60)) == -1 ? u64(engine::g_xform_stamp) : 0u;
}

// @gow2 00101820  waits for the spawned thing (+0x68) to be gone, then tells the creature (event 0x405) and ends
void grow_spawned_frame2(u8* o) {
    if (handle_live(w(o, 0x68))) return;
    if (u8* c = handle_obj(w(o, 0x64))) {
        engine::InstanceEvent ev{};
        ev.type = 0x405;
        engine::message_post2(cls(19), p8(w(c, 4)), &ev);
    }
    obj_end(o);
}

// @gow2 00102048  the waiting frame: the creature asked (slot 28) whether to hold; the grown thing made beforehand
// (unless g_00576834), then the timer runs; at 0 the grow move (data +0x28) starts at once (0x102498 from then on).
// A dead creature (+0x68 gone) ends it.
void grow_wait_frame2(u8* o) {
    u8* c = handle_obj(w(o, 0x64));
    u8* s = p8(w(o, 0x50));
    if (!handle_live(w(o, 0x68))) {
        if (s) grow_drop2(s, true);
        w(o, 0x50) = 0u;
        obj_end(o);
        return;
    }
    if (!c) return;
    if (engine::vcall<u32>(c, 28)) return;
    if (!u32(w(s, 8))) {
        if (!u32(g_00576834)) grow_prepare2(s, w(level_of(w(c, 4)), 0x88));
        return;
    }
    grow_tick2(s, c);
    if (!(f32(f(s, 0)) < 0.0f)) return;
    hit_volumes_set2(-1.0f, p8(w(c, 0x1c0)), rel(p8(w(s, 4)) + 0x28), 1);
    at<bfn<void(u8*)>>(o, 0x3c) = grow_move_frame2;
}

// @gow2 001023a4  the release: the state dropped (the effect left running)
void grow_release2(u8* o) {
    if (u8* s = p8(w(o, 0x50))) {
        grow_drop2(s, false);
        w(o, 0x50) = 0u;
    }
}
}  // namespace

// @gow2 00101a04  SCR_GrowTimer's run: a state (time = data +0x14 + random x +0x18) and a class-4 handle running
// grow_wait_frame2 (flags 0x1000) for the creature (+0x64); the object never runs again
void scr_grow_timer2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    u8* d = p8(w(o, 0x6c));
    engine::ObjClass* c22 = cls(22);
    u8* s = grow_alloc2(p8(c22->vt->slot_48(c22)));
    if (!s) {   // (no pool: the PS3 writes the state at address 0)
        at<be<s16>>(o, 0x2a) = -1;
        return;
    }
    w(s, 4) = addr_of(d);
    w(s, 8) = 0u;
    const f32 base = f(d, 0x14);
    f(s, 0) = engine::rng_next(&engine::g_rng) * f32(f(p8(w(s, 4)), 0x18)) + base;
    w(s, 0xc) = 0u;
    auto* h = reinterpret_cast<u8*>(c4_handle_spawn2(0x1000, reinterpret_cast<void*>(grow_wait_frame2)));
    w(h, 0x50) = addr_of(s);
    at<bfn<void(u8*)>>(h, 0x48) = grow_release2;
    w(h, 0x64) = u32(w(o, 0x64));
    at<be<s16>>(o, 0x2a) = -1;
    w(h, 0x68) = c ? first_owner(p8(w(c, 4))) : 0u;   // (the PS3 reads a null creature's +4)
}

}  // namespace gowc::game
