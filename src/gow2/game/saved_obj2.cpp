// SuperMedo God of War Collection PC - decompiled GOW2: the saved object of a level entity
// whose level goes away (GOW1 script_entity_saved_obj 0x24b84). GOW2 reads more behaviours: "PegasusEnemy" keeps
// nothing, "Pegasus" and "Reactive" give spawn records of their own, "Enemy1" fills a longer state.
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_007eec74[];     // the instances' child-list slots by class
extern gowc::be<gowc::u32> g_00577518;       // the handle table (12-byte entries from +8)
extern gowc::be<gowc::u32> g_00577968;       // the player
extern gowc::be<gowc::u32> g_00572178;       // the object whose code runs (GOW1 eval_obj)
extern gowc::be<gowc::f32> g_0056baf0;       // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];     // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00575200[15];   // the entity pools: [12] level object records, [13] spawn records
extern gowc::u8 g_0057524c[];                // SCR_Entities' lists (+0x58 the scripts' anim starter, 0x5752a4)
}

namespace gowc::behavior { int find2(const char* type_name); }   // 0x25bb7c (hfsm_types2.cpp)

namespace gowc::engine {
f32 anim_player_time2(void* anim);              // 0x20f250 (class3_track2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);       // 0x24be88 (class3_track2.cpp)
u32 enemy_ai_held_back2(u8* a);                 // 0x46514 (enemy1_2.cpp)
}

namespace gowc::game {
s32 anim_player_clip2(engine::Obj* anim);       // 0x183bc (script_handlers2.cpp)
u8* screen_obj2();                               // 0x11f528 (camera_object2.cpp)
void place_pack(const engine::Mat4* m, be<f32>* x, be<f32>* y, be<f32>* z, be<u16>* scale, s8* qx, s8* qy,
                s8* qz, s8* qw);                // 0x2334c (engine/game/place_pack.cpp)
engine::Mat4* place_unpack(f32 x, f32 y, f32 z, engine::Mat4* out, u16 scale, s8 bx, s8 by, s8 bz, s8 bw);
void saved_spawn_construct2(u8* s, u16 handler_id, const engine::Mat4* place, const be<u32>* data, u16 entity_id);
void saved_level_obj_construct2(u8* s, u16 handler_id, const engine::Mat4* place, const char* name, s16 clip,
                                u32 anim_flags, f32 anim_time, f32 anim_rate, u8 script_anim, u16 listener,
                                u32 hash, u8 kind, s16 state);   // 0x23528 (act_level_obj2.cpp)
}


namespace gowc::game {
namespace {
using engine::Instance;
using engine::Mat4;
template <class T> T& at(void* p, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + off); }
u8* p8(u32 a) { return a ? ptr<u8>(a) : nullptr; }
u32 w(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }

// the first of the instance's handles (the ring +0xf4, nodes {next, prev, handle}) with its top 3 bits clear; 0 if none
u32 first_actor_handle(u8* in) {
    u8* head = p8(w(in, 0xf4));
    if (!head) return 0;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0)))
        if ((w(n, 8) & 0xe0000000u) == 0) return w(n, 8);
    return 0;
}
// a handle's table entry's object (null: a kind set, a stale handle or no object)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return w(e, 0) == h ? p8(w(e, 8)) : nullptr;
}
// the instance's place: its world matrix when it follows a joint (brought up to date), else its local one
const Mat4* instance_place2(Instance* in) {
    if (s32(s16(in->joint)) == -1) return &in->local;
    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
    return &in->world;
}
// the place packed and unpacked with its scale over `s` (the actor's own scale taken out); the PS3 passes the
// quaternion bytes and axes in a different order per caller, the same both ways
void place_unscale(Mat4* m, f32 s) {
    be<f32> x, y, z;
    be<u16> scale;
    s8 q[4];
    place_pack(m, &x, &y, &z, &scale, &q[0], &q[1], &q[2], &q[3]);
    const u16 k = u16(s32(f32(u32(scale)) / s));
    Mat4 out;
    place_unpack(x, y, z, &out, k, q[0], q[1], q[2], q[3]);
    *m = out;
}
// a self-relative word (0: null)
u8* rel(u8* p) { const u32 v = w(p, 0); return v ? ptr<u8>(addr_of(p) + v) : nullptr; }

template <class R, class... A> R vcall_slot(u8* o, u32 slot, A... a) { return engine::vcall<R>(o, slot, a...); }

void* pool_alloc_n(u32 i) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[i]))); }
}  // namespace

// @gow2 00077724  a chest's open flag (bit 1 of +0x210) in a static byte (its guard 0x577550 set once)
u8* chest_open_flag2(u8* chest) {
    static u8 s_open;
    s_open = u8((w(chest, 0x210) >> 1) & 1);
    return &s_open;
}

// @gow2 000199a8  a level object record from entity pool 12 (0x575230)
void* entity_pool12_alloc2(u32) { return pool_alloc_n(12); }
// @gow2 000199d8  a spawn record from entity pool 13 (0x575234)
void* entity_pool13_alloc2(u32) { return pool_alloc_n(13); }

// @gow2 00018338  (GOW1 anim_player_starter) the starter (+0x44) of the first busy channel that has one, 0 if none
u32 anim_player_starter2(engine::Obj* anim) {
    for (u32 layer = 0; layer != 0x11; ++layer) {
        u8* ch = engine::anim_player_channel(anim, layer);
        if (!ch) continue;
        u8* busy = engine::anim_first_busy(ch);
        if (!busy) continue;
        if (const u32 s = w(busy, 0x44)) return s;
    }
    return 0;
}

// @gow2 00027ed4  (GOW1 script_entity_saved_obj 0x24b84) the saved object of a level entity whose level goes away
// (`level`: the level script handler it came from; none: nothing kept). The instance's behaviours (child class 20)
// are read in order: "PegasusEnemy" keeps nothing; "Pegasus" makes a spawn record (the player's stage +0x504 and
// rider state) and reading goes on; "Enemy1" and "Reactive" give a spawn record with the live actor's state put in
// (an Enemy1 that is dead keeps nothing); "PushPull" (kind 2), "IO_CSM" (kind 3, with its chest's open flag 0x8000),
// "Breakable" (kind 1) and "SavePoint" give their words. A Pegasus record made is returned; otherwise a level object
// record: the place, the name, the animation (clip, time, rate over the frame step, flags, started by the scripts).
u32 script_entity_saved_obj2(u32 level, ScriptEntity* e) {
    static const s32 k_enemy1 = s8(behavior::find2("Enemy1"));
    static const s32 k_reactive = s8(behavior::find2("Reactive"));
    static const s32 k_pegasus_enemy = s8(behavior::find2("PegasusEnemy"));
    static const s32 k_pegasus = s8(behavior::find2("Pegasus"));
    static const s32 k_push_pull = s8(behavior::find2("PushPull"));
    static const s32 k_breakable = s8(behavior::find2("Breakable"));
    static const s32 k_io_csm = s8(behavior::find2("IO_CSM"));
    static const s32 k_save_point = s8(behavior::find2("SavePoint"));
    u8* lv = p8(level);
    u8* eb = reinterpret_cast<u8*>(e);
    const u16 id = at<be<u16>>(eb, 0x22);
    auto* in = ptr<Instance>(w(eb, 0x18));
    u8* ib = reinterpret_cast<u8*>(in);
    s32 type = -1;
    u32 value = 0, kind = 0, state = 0;
    u32 result = 0;
    alignas(8) u8 buf[0x1c];
    Mat4 place;

    for (u32 link = w(ib, 0xb8 + u32(g_007eec74[20]) * 4); link; link = w(ptr<u8>(link), 0)) {
        u8* child = link == 0x14 ? nullptr : ptr<u8>(link - 0x18);
        u8* bd = p8(w(child, 0x20));   // its behaviour: +4 data, +8 type
        if (!bd) continue;
        type = s8(at<u8>(bd, 8));
        u8* data = p8(w(bd, 4));
        if (type == k_pegasus_enemy) return 0;
        if (type == k_pegasus) {
            std::memcpy(buf, data, sizeof buf);
            at<be<u16>>(buf, 4) = u16(w(screen_obj2(), 0x504));
            u8* player = p8(u32(g_00577968));
            if (player && (w(p8(w(player, 4)), 0x168) & 0x4000)) {
                at<be<u16>>(buf, 0xc) = 0;
                at<be<u32>>(buf, 8) = 0u;
                at<u8>(buf, 0x18) = at<u8>(screen_obj2(), 0x6cc);
            } else {
                at<be<u32>>(buf, 8) = 0u;
                u8* so = screen_obj2();
                if (u8* r = p8(w(so, 0x1f8)); r && p8(w(r, 0xb0)) && w(p8(w(r, 0xb0)), 0x6c))
                    at<be<u32>>(buf, 8) = w(p8(w(p8(w(r, 0xb0)), 0x6c)), 0xc);
                at<be<u16>>(buf, 0xc) = 1;
                at<u8>(buf, 0x18) = 0xff;
            }
            place = *instance_place2(in);
            const u16 handler = lv ? u16(at<be<u16>>(lv, 0x46)) : u16(0);
            auto* s = static_cast<u8*>(entity_pool13_alloc2(0x40));
            if (s) saved_spawn_construct2(s, handler, &place, reinterpret_cast<const be<u32>*>(buf), id);
            result = s ? addr_of(s) : 0u;
            continue;
        }
        if (type == k_enemy1 || type == k_reactive) {
            if (!lv) return 0;
            std::memcpy(buf, data, sizeof buf);
            place = *instance_place2(in);
            if (u8* actor = handle_obj(first_actor_handle(ib))) {
                at<be<u16>>(buf, 0x14) = u16(s32(f32(at<be<f32>>(actor, 0x170)) + 0.5f));
                at<be<u32>>(buf, 0x10) = w(actor, 0x19c);
                u8* st = p8(w(actor, 0x1b0));
                if (type == k_reactive) {
                    if (!(w(st, 0x18) & 8)) at<be<u32>>(buf, 8) = 0u;
                    at<u8>(buf, 0x18) = u8(vcall_slot<u32>(st, 9));
                    place_unscale(&place, at<be<f32>>(actor, 0x160));
                } else {
                    const u32 fl = at<be<u16>>(st, 0x78);
                    if (fl & 0x200) return 0;   // (dead: nothing kept)
                    if (!(w(st, 0x64) & 0x40)) at<be<u32>>(buf, 8) = 0u;
                    auto& mode = at<be<u16>>(buf, 0xc);
                    if (fl & 4) {
                        mode = 0;
                    } else if (fl & 2) {
                        mode = 1;
                    } else if (fl & 0x20) {
                        mode = engine::enemy_ai_held_back2(st) ? 4 : 2;
                        at<be<u16>>(buf, 0xe) = at<be<u16>>(st, 0x34);
                    } else if (fl & 0x4000) {
                        mode = 6;
                    } else {
                        const u16 v = at<be<u16>>(st, 0x88);
                        mode = (v == 2 || v == 7 || v == 9) ? u16(0) : v;
                    }
                    if (engine::enemy_ai_held_back2(st)) mode = u16(u32(mode) | 0x1000);
                    if (vcall_slot<u32>(actor, 28)) mode = (w(st, 0x64) & 0x100) ? 10 : 5;
                    at<u8>(buf, 0x16) = 0;
                    const u32 hs[2] = {w(actor, 0x1b4), w(actor, 0x1b8)};
                    for (u32 i = 0; i < 2; ++i) {
                        u8* o = handle_obj(hs[i]);
                        if (!o) continue;
                        at<u8>(buf, 0x16) = u8(i + 1);
                        u8* d = rel(p8(w(o, 8) + 8));
                        at<u8>(buf, 0x17) = at<u8>(d, 0xc);
                        break;
                    }
                    at<be<u16>>(buf, 4) = at<be<u16>>(st, 0x30);
                    const u8 b = at<u8>(actor, 0x3e8);
                    at<u8>(buf, 0x18) = (w(actor, 0x168) & 0x800) ? u8(b | 4) : u8(b & ~4);
                    place_unscale(&place, at<be<f32>>(rel(p8(w(st, 0x3c))), 0x18));
                }
            }
            auto* s = static_cast<u8*>(entity_pool13_alloc2(0x40));
            if (s) saved_spawn_construct2(s, at<be<u16>>(lv, 0x46), &place, reinterpret_cast<const be<u32>*>(buf), id);
            if (s) return addr_of(s);
            result = 0;
            break;   // (none: the level object record)
        }
        if (type == k_push_pull) {
            kind = 2;
            state = w(data, 4);
            value = w(data, 0);
        } else if (type == k_io_csm) {
            state = w(data, 4);
            value = w(data, 0);
            if (u8* chest = handle_obj(first_actor_handle(ib)); chest && *chest_open_flag2(chest)) state |= 0x8000;
            kind = 3;
        } else if (type == k_breakable) {
            kind = 1;
            value = w(data, 0);
        } else if (type == k_save_point) {
            state = w(data, 0);
        }
    }
    if (result) return result;
    if (!lv) return 0;

    s32 clip = -1;
    u32 anim_flags = 0;
    f32 anim_time = 0.0f, anim_rate = 1.0f;
    u32 script_anim = 0;
    const u32 anim_link = w(ib, 0xb8 + u32(g_007eec74[3]) * 4);
    if (anim_link && anim_link != 0x14) {
        auto* ap = ptr<engine::Obj>(anim_link - 0x14);
        u8* a = reinterpret_cast<u8*>(ap);
        clip = anim_player_clip2(ap);
        anim_time = engine::anim_player_time2(ap);
        const f32 rate = at<be<f32>>(a, 0x2c);
        const f32 group_rate = engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(ap), s16(at<be<u16>>(a, 0x2a)));
        const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
        bool fixed = false;
        if (type == -1) {
            auto& code = at<be<s32>>(lv, 0xd0);
            if (s32(code) != -1) {
                g_00572178 = level;
                at<be<u32>>(lv, 0xd4) = engine::script_eval(&at<be<u32>>(lv, 0x60),
                                                            w(lv, 0x60) + u32(s32(code)), engine::kScriptInt);
            }
            fixed = w(lv, 0xd4) == 0x2a;
        }
        if (fixed) {
            anim_flags = 0xffffffffu;
            anim_rate = 4242.0f;
        } else {
            anim_rate = (rate * group_rate) / step;
            anim_flags = engine::anim_player_flags(ap);
        }
        script_anim = anim_player_starter2(ap) == addr_of(g_0057524c + 0x58);
    }
    const Mat4* pl = instance_place2(in);
    const u16 handler = at<be<u16>>(lv, 0x46);
    const char* name = reinterpret_cast<const char*>(p8(w(ib, 0x1c)) + 8);
    auto* s = static_cast<u8*>(entity_pool12_alloc2(0x40));
    if (!s) return 0;
    saved_level_obj_construct2(s, handler, pl, name, s16(clip), anim_flags, anim_time, anim_rate, u8(script_anim), id,
                               value, u8(kind), s16(state));
    return addr_of(s);
}

}  // namespace gowc::game
