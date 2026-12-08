// SuperMedo God of War Collection PC - decompiled GOW2: small slots and getters below 0x100000. Most are GOW2's copies of GOW1 one-liners whose GOW1 files the gow2 target does not build (the GOW1 name is
// given). Several addresses on one function: the same code.
#include "gowc/types.h"
#include <bit>
#include <cmath>
#include <initializer_list>
#include "gow1/engine/object.h"
#include "gow1/render/video.h"
namespace gowc::game { extern void (*const k_ai_actor_vt_c19[])(); extern void (*const k_ai_actor38_vt_c19[])(); }   // 0x511bf8 / 0x511c60 (thunks_c15.cpp)

extern "C" {
extern gowc::be<gowc::f32> g_0057518c;    // the script time (0x570588 +0x4c04; script_frame2.cpp)
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (hero_stats2.cpp)
}

namespace gowc::game {
u8 hero_item_byte2(u32 item);   // 0x89a50 (hero_stats2.cpp)

namespace {
f32 fl(const void* p, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(p) + off); }
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// ---- nothing (GOW1 decision_tree_changed 0x13bac, enemy_steer 0x3a0d4, hero_camera 0x51048, default_shader
// 0x63700 / 0x6bcfc, behaviours 0xb8294). 0x108a8 is called from the static init 0x108ac, 0x79000 from 0x3ae940,
// 0x816a8 from 0x3afdb8, 0xcb5b0 from 0x29ad8.
// @gow2 000108a8 @gow2 0002e05c @gow2 0002e060 @gow2 0002f7a8 @gow2 000450a4 @gow2 0005afac @gow2 000722c0
// @gow2 00079000 @gow2 000816a8 @gow2 000c9d14 @gow2 000c9d18 @gow2 000c9d1c @gow2 000c9d28 @gow2 000cb5b0
void slot_nop_b173(void*) {}

// @gow2 0002f7a0 @gow2 000b45b8  (GOW1 0x2ca94, 0xa2ac8) "return 0" (table 0x51132c)
u32 slot_ret0_b173(void*) { return 0; }

// @gow2 000f413c  (GOW1 saved_spawn_data_offset 0xdb844) a saved record's data offset: 0xc (table 0x51217c)
u32 saved_data_offset_c_b173(void*) { return 0xc; }

// @gow2 000f414c  (GOW1 saved_chest_data_offset 0xdb874) ... 0x14 (table 0x51211c)
u32 saved_data_offset_14_b173(void*) { return 0x14; }

// @gow2 000f76dc @gow2 000f8d1c  (GOW1 hero_break_enter 0xdf384) a behaviour's enter: its state at +0xc (tables
// 0x512298, 0x512590)
u32 behaviour_enter_c_b173(u8* b, void*, void*) { return addr_of(b) + 0xc; }

// @gow2 000fae14  (GOW1 enemy1_data 0xdf4d0) the behaviour data of the HFSM's def (+0x20 -> +4); called from the
// reactive enter 0xfb09c
u32 hfsm_def_data_b173(const u8* h) { return word(ptr<u8>(word(h, 0x20)), 4); }

// @gow2 000152d8  (GOW1 level_script_obj_f8 0x15e60; GOW2 +0xf0) a level script object's word +0xf0
s32 level_script_obj_f0_2(const u8* o) { return s32(word(o, 0xf0)); }
// @gow2 000152e4  ... and +0xf4
s32 level_script_obj_f4_2(const u8* o) { return s32(word(o, 0xf4)); }

// @gow2 00017974  (GOW1 script_get_4154 0x187cc) the script time
f32 script_time_get2() { return f32(g_0057518c); }

// @gow2 00088538  (GOW1 gfx_aspect 0x1f000c's shape) a float at +0x50 (called from 0x843b8)
f32 float_50_b173(const u8* p) { return fl(p, 0x50); }
// @gow2 00088554  ... at +0x48 (called from 0x843b8)
f32 float_48_b173(const u8* p) { return fl(p, 0x48); }
// @gow2 00088540  (GOW1 number_f32 0x39475c's shape) the float at +0x28's +0x14 (called from 0x8877c, 0x8886c)
f32 float_28_14_b173(const u8* p) { return fl(ptr<u8>(word(p, 0x28)), 0x14); }

// @gow2 00089b28  the hero state's item byte for the item in its +0x93
u8 hero_item_byte_93_2() { return hero_item_byte2(g_005775b8[0x93]); }

}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_00575260[8];           // the script groups (a list head; records_save2.cpp)
}

namespace gowc::game {
void script_groups_destroy2(u32 head, u32 level);   // 0x19a08 (records_save2.cpp)
void pool_fe0e0_b173(void* rec);                    // 0xfe0e0 an "SPartArray" back to its heap's pool (pools_b173.cpp)

namespace {
u8 flag_byte_24(const u8* o) { return ptr<u8>(*reinterpret_cast<const be<u32>*>(o + 0x24))[0]; }
}  // namespace

// @gow2 0008858c  bit 0 of the flag byte the object's +0x24 points to
u32 flags24_bit1_b173(const u8* o) { return flag_byte_24(o) & 1u; }
// @gow2 00088844  ... bit 1 (as 2)
s32 flags24_bit2_b173(const u8* o) { return s32(flag_byte_24(o) & 2u); }
// @gow2 00088858  ... bit 2 (as 4)
s32 flags24_bit4_b173(const u8* o) { return s32(flag_byte_24(o) & 4u); }

// @gow2 00072734  the actor's state word +0x168: its low half replaced by 2
void actor_state_set2_b173(u8* a) {
    auto* s = reinterpret_cast<be<u32>*>(a + 0x168);
    *s = (u32(*s) & 0xffff0000u) | 2u;
}

// @gow2 00089e64  the hero state's 8 bytes at +0x40 cleared
void hero_state_40_clear2() { *reinterpret_cast<be<u64>*>(g_005775b8 + 0x40) = 0ull; }

// @gow2 00089e50  `v` stored at +0x50 and the frame counter at +0x4c
void stamp_value_b173(u8* o, u32 v) {
    const u32 now = ::gowc::render::g_video.frame;
    *reinterpret_cast<be<u32>*>(o + 0x50) = v;
    *reinterpret_cast<be<u32>*>(o + 0x4c) = now;
}

// @gow2 000cb59c  the object's +0x64 set to `v` only while it is -3
void slot64_claim_b173(u32 v, u8* o) {
    auto* s = reinterpret_cast<be<s32>*>(o + 0x64);
    if (s32(*s) == -3) *s = s32(v);
}

// @gow2 00019bc4  the script groups of the list at the script variables' +0x4cd8 (0x575260) destroyed, `level` as
// in 0x19a08
void script_groups_destroy_main2(u32 level) { script_groups_destroy2(addr_of(g_00575260), level); }

// @gow2 000fe18c  the "SPartArray" record at +0x78 (if any) given back (0xfe0e0)
void spart_array_drop2(const u8* o) {
    if (const u32 r = *reinterpret_cast<const be<u32>*>(o + 0x78)) pool_fe0e0_b173(ptr<void>(r));
}

}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_00577c30[0x278];   // the game flow state (game_flow2.cpp)
extern gowc::u8 g_00576834[0x10];    // +0 the script start word
}

namespace gowc::game {
void game_mode_set2(u32 front_end);   // 0xb8210 (game_flow2.cpp)
void game_play_mode2();               // 0xb6680 (game_flow2.cpp)
void visited_levels_reset2();         // 0xf4410 (records_save2.cpp)
void handler_list_reset2();           // 0x19ff8 (script_vars.cpp)
void script_requests_clear2();        // 0x17c44 (save_snapshot2.cpp)

namespace {
// a self-relative offset at `at`: its target, or 0 when the offset is 0
u32 self_rel(u32 at) {
    const u32 v = *ptr<be<u32>>(at);
    return v ? v + at : 0u;
}
}  // namespace

// @gow2 000b94b0  the front end's mode (game_mode_set2(1)), the play mode, then the flow state's +0x1b8 = 10 and
// +0x264 = 1
void game_front_end_enter2() {
    game_mode_set2(1);
    game_play_mode2();
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 10u;
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x264) = 1u;
}

// @gow2 000888fc  +0x24 set to `p`; with none, to the self-relative record at the owner's (+0x20) +0x5e0 +0x10
void record_24_set2(u8* o, u32 p) {
    if (p) {
        *reinterpret_cast<be<u32>*>(o + 0x24) = p;
        return;
    }
    const u32 base = word(ptr<u8>(word(o, 0x20)), 0x5e0) + 0x10;
    *reinterpret_cast<be<u32>*>(o + 0x24) = self_rel(base);
}

// @gow2 000815a0  the float +0x18 of the self-relative record at +0x5e0 +0x14, times 16
f32 record_14_scaled2(const u8* o) {
    const u32 r = self_rel(word(o, 0x5e0) + 0x14);
    return fl(ptr<u8>(r), 0x18) * 16.0f;
}

// @gow2 0001a04c  the script start word (0x576834) set, then the visited levels, the handler list and the script
// requests reset
void script_start_reset2(u32 v) {
    *reinterpret_cast<be<u32>*>(g_00576834) = v;
    visited_levels_reset2();
    handler_list_reset2();
    script_requests_clear2();
}

}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_005761f8[0x638];   // the game (game_object2.cpp)
}

namespace gowc::game {
void script_groups_destroy_main2(u32 level);   // 0x19bc4 (above)
void game_flow_continue2();                     // 0xb87f0 (game_flow2.cpp)
void actor_bind_instance2(u8* a, engine::Instance* in);   // 0x64840 (creature2.cpp)
s32 area_index2(s32 slot, s32 i);               // 0x3df88 (level_queue2.cpp)

// @gow2 0003f2c0  the main script groups destroyed for the level at the game's +0x44c record's +0x14
void game_script_groups_destroy2() {
    script_groups_destroy_main2(word(ptr<u8>(word(g_005761f8, 0x44c)), 0x14));
}

// @gow2 0003df9c  the game's word for an area (its index: 0x3df88)
u32 game_area_word2(s32 slot, s32 i) { return word(g_005761f8, u32(area_index2(slot, i) * 4)); }

// @gow2 0003e1c0  the game flow continued (0xb87f0)
void game_flow_continue_b173() { game_flow_continue2(); }

// @gow2 00053c68  whether the mode byte (+0x16) of the record at +0x18 is 1 or 2
s32 record_mode_1_or_2_b173(const u8* o) { return u32(ptr<u8>(word(o, 0x18))[0x16]) - 1u <= 1u ? 1 : 0; }

// @gow2 00064968  the actor's instance (+4) taken from `src`'s +0x18, that instance's +0xf0 set to 2, then bound
// (0x64840)
void actor_take_instance2(u8* a, const u8* src) {
    *reinterpret_cast<be<u32>*>(a + 4) = word(src, 0x18);
    *ptr<be<u16>>(word(src, 0x18) + 0xf0) = 2;
    actor_bind_instance2(a, ptr<engine::Instance>(word(a, 4)));
}

// @gow2 00088510  the value at +0x38 eased down: by k (f2) times the smaller of value x rate (f1) and the cap +0x3c
void value_38_ease2(u8* o, f32 rate, f32 k) {
    auto* v = reinterpret_cast<be<f32>*>(o + 0x38);
    const f32 cur = *v;
    const f32 d = cur * rate;
    f32 m = fl(o, 0x3c);
    if (d < m) m = d;
    *v = cur - m * k;
}

}  // namespace gowc::game

namespace gowc::game {
namespace {
be<s32>& flow_slot(s32 a, s32 b) {
    return *reinterpret_cast<be<s32>*>(g_00577c30 + 0xb4 + s32((a * 6 + b) * 4));
}
}  // namespace

// @gow2 000b42d0  the flow state's table at +0xb4 (rows of 6 words): row a, word b set
void flow_table_set2(s32 a, s32 b, s32 v) { flow_slot(a, b) = v; }
// @gow2 000b42f8  ... read
s32 flow_table_get2(s32 a, s32 b) { return flow_slot(a, b); }

// @gow2 0008855c  the point (+4 .. +0xc) of the record at `o`'s +0x24, w 0, into `out`
u8* record_24_point2(u8* out, const u8* o) {
    const u8* p = ptr<u8>(word(o, 0x24));
    const f32 x = fl(p, 4), y = fl(p, 8), z = fl(p, 0xc);
    auto* d = reinterpret_cast<be<f32>*>(out);
    d[2] = z;
    d[0] = x;
    d[1] = y;
    *reinterpret_cast<be<u32>*>(out + 0xc) = 0u;
    return out;
}

// @gow2 0008874c  the vector at +0xb8 of the owner (+0x20) into `out`
u8* owner_vec_b8_2(u8* out, const u8* o) {
    const u8* r = ptr<u8>(word(o, 0x20));
    auto* d = reinterpret_cast<be<f32>*>(out);
    for (u32 i = 0; i < 4; i++) d[i] = fl(r, 0xb8 + 4 * i);
    return out;
}

}  // namespace gowc::game

namespace gowc::engine {
struct Mat4;
}

extern "C" {
extern gowc::u8 g_00543398[0xa4];   // the script defaults (+0x58 a forced entity id, -1: none)
}

namespace gowc::game {
engine::Mat4* handler_place2(engine::Mat4* out, u8* o);   // 0x294b4 (act_level_obj2.cpp)
s32 script_entity_id_of2(u32 instance);                   // 0x211c0 (script_spawn2.cpp)
u32 held_target2();                                       // 0x11f430 (camera_object2.cpp)
void held_target_set2(u32 t);                             // 0x11fb3c (camera_object2.cpp)
f32 damage_scale2(f32 v);                                 // 0x63bd4 (enemy_block2.cpp)

// @gow2 0002c0bc  a handler's place (0x294b4): its position (row 3) into `out`
u8* handler_pos2(u8* out, u8* o) {
    be<f32> m[16];
    handler_place2(reinterpret_cast<engine::Mat4*>(m), o);
    auto* d = reinterpret_cast<be<f32>*>(out);
    const f32 x = m[12], y = m[13], z = m[14], w = m[15];
    d[2] = z;
    d[3] = w;
    d[1] = y;
    d[0] = x;
    return out;
}

// @gow2 00021200  the forced entity id (the defaults' +0x58) when set, else the instance's entity id less 1234
s32 script_entity_index2(u32 instance) {
    const s32 forced = *reinterpret_cast<const be<s32>*>(g_00543398 + 0x58);
    if (forced >= 0) return forced;
    return s32(u16(script_entity_id_of2(instance))) - 0x4d2;
}

// @gow2 00010644  a pad binding's (`b`, null: no) button stored: at +4 when the binding has no mode bits (+2 & 3)
// or `force`; else at +6 when `alt`; 1 when stored
s32 binding_store2(u8* b, u16 v, s32 alt, s32 force) {
    if (!b) return 0;
    if ((u32(*reinterpret_cast<const be<u16>*>(b + 2)) & 3u) == 0 || force != 0) {
        *reinterpret_cast<be<u16>*>(b + 4) = v;
        return 1;
    }
    if (alt == 0) return 0;
    *reinterpret_cast<be<u16>*>(b + 6) = v;
    return 1;
}

// @gow2 000818ac  nothing held any more when `o` is the held target
void held_target_drop_if2(u32 o) {
    if (held_target2() == o) held_target_set2(0);
}

// @gow2 00081958  the damage scale (0x63bd4) of the float +8 of the self-relative record at the def's (+0x40) +8 (the
// PS3 also passes its second argument in r3, which 0x63bd4 does not read)
f32 def_damage_scaled2(const u8* o, s32) {
    const u32 at = word(o, 0x40) + 8;
    const u32 v = *ptr<be<u32>>(at);
    return damage_scale2(fl(ptr<u8>(v ? v + at : 0u), 8));
}

}  // namespace gowc::game

namespace gowc::engine {
void* find_named2(const char* name, u8* level);   // 0x23301c (named_find.cpp)
}

namespace gowc::game {
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);  // 0xec2e0 (reactive2.cpp)
u8* screen_obj2();                                         // 0x11f528 (camera_object2.cpp)

// @gow2 000817c4  whether `o` is in mode 2 (+0x5ee) and the held target
s32 is_held_in_mode2_b173(const u8* o) {
    if (u16(*reinterpret_cast<const be<u16>*>(o + 0x5ee)) != 2) return 0;
    screen_obj2();
    return held_target2() == addr_of(o) ? 1 : 0;
}

// @gow2 000ec4a8  the hit volumes' set changed (0xec2e0, at once when `now`) to the set named `name` in the level of
// the owner (+0x30's +0xc)
void hit_volumes_set_named2(u8* hv, const char* name, s32 now) {
    void* set = engine::find_named2(name, ptr<u8>(word(ptr<u8>(word(hv, 0x30)), 0xc)));
    hit_volumes_set2(-1.0f, hv, static_cast<u8*>(set), u32(now));
}

// @gow2 00061170  a blend started (+0x48 mode): a time below 0 takes the def's (+0x44) +0x2c / +0x30 / +0x34; a time
// of 0 is done at once (mode 2, +0x5c 1), else mode 1 from 0 (+0x4c, +0x5c) with the time, `b` and `c` at +0x50 ..
void blend_start2(u8* o, f32 t, f32 b, f32 c) {
    if (t < 0.0f) {
        const u8* d = ptr<u8>(word(o, 0x44));
        c = fl(d, 0x34);
        t = fl(d, 0x2c);
        b = fl(d, 0x30);
    }
    auto F = [&](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(o + off); };
    if (t == 0.0f) {
        F(0x5c) = 1.0f;
        *reinterpret_cast<be<u32>*>(o + 0x48) = 2u;
        return;
    }
    F(0x58) = c;
    F(0x50) = t;
    *reinterpret_cast<be<u32>*>(o + 0x48) = 1u;
    F(0x5c) = 0.0f;
    F(0x54) = b;
    F(0x4c) = 0.0f;
}

}  // namespace gowc::game

namespace gowc::engine {
void* find_named_hash2(u32 hash, u8* level);   // 0x232f44 (named_find.cpp)
}

namespace gowc::game {
s32 game_move_entry_find2(void* g, s32 id);   // 0x2f8d8 (game_object2.cpp)

// @gow2 0002f95c  whether the game's move entry found for `id` (0x2f8d8; table +0x1eb0, 4 bytes each) holds `id`
// at its +0xc
s32 game_move_entry_is2(u8* g, s32 id) {
    const s32 i = game_move_entry_find2(g, id);
    const u32 v = *reinterpret_cast<const be<u16>*>(g + s32(i * 4 + 0x1eb0) + 0xc);
    return u32(id) == v ? 1 : 0;
}

// @gow2 00081ad8  the creature's (+4) hit volumes (+0x1c0) changed (0xec2e0, at once when `now`) to the set of hash
// `hash` in the level at +0x44, when there is one
void creature_hit_set_hashed2(const u8* o, u32 hash, s32 now) {
    void* set = engine::find_named_hash2(hash, ptr<u8>(word(o, 0x44)));
    if (!set) return;
    hit_volumes_set2(-1.0f, ptr<void>(word(ptr<u8>(word(o, 4)), 0x1c0)), static_cast<u8*>(set), u32(now));
}

// @gow2 0008859c  the owner's (+0x20) plane (+0xa8 normal, +0xb4 distance) flipped, its normal made unit length
u8* owner_plane_flipped2(u8* out, const u8* o) {
    const u8* r = ptr<u8>(word(o, 0x20));
    f32 y = fl(r, 0xac), x = fl(r, 0xa8), z = fl(r, 0xb0);
    const f32 d = -fl(r, 0xb4);
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        z = z * k;
        x = x * k;
        y = y * k;
    }
    auto* v = reinterpret_cast<be<f32>*>(out);
    v[3] = d;
    v[0] = -x;
    v[1] = -y;
    v[2] = -z;
    return out;
}

}  // namespace gowc::game

namespace gowc::game {
// @gow2 000890f8  the owner's (+0x20) plane (+0x98 normal, +0xa4 distance) with its normal made unit length
u8* owner_plane_unit2(u8* out, const u8* o) {
    const u8* r = ptr<u8>(word(o, 0x20));
    const f32 y = fl(r, 0x9c), x = fl(r, 0x98), z = fl(r, 0xa0), d = fl(r, 0xa4);
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    auto* v = reinterpret_cast<be<f32>*>(out);
    v[3] = d;
    if (len == 0.0f) {
        v[2] = z;
        v[1] = y;
        v[0] = x;
        return out;
    }
    const f32 k = 1.0f / len;
    v[2] = k * z;
    v[0] = k * x;
    v[1] = k * y;
    return out;
}
}  // namespace gowc::game

namespace gowc::game {
f32 ease_hermite_inverse2(f32 y, f32 a, f32 b);   // 0x25b760 (camera_object2.cpp)
void blend_start2(u8* o, f32 t, f32 b, f32 c);    // 0x61170 (above)

// @gow2 00060b98  a blend's fade-out started (the counterpart of 0x61170): a time below 0 takes the def's (+0x44)
// +0x2c / +0x30 / +0x34; a time of 0 ends it at once (mode 5, +0x5c 0.00001); else the time, `b` and `c` at +0x50 ..
// and mode 4, its clock (+0x4c) from 0 -- or, while it was still fading in (mode 1), from where the fade-in's
// level (1 - +0x5c) sits on the new curve (0x25b760) times the time
void blend_stop2(u8* o, f32 t, f32 b, f32 c) {
    if (t < 0.0f) {
        const u8* d = ptr<u8>(word(o, 0x44));
        c = fl(d, 0x34);
        t = fl(d, 0x2c);
        b = fl(d, 0x30);
    }
    auto F = [&](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(o + off); };
    auto& mode = *reinterpret_cast<be<u32>*>(o + 0x48);
    if (t == 0.0f) {
        F(0x5c) = 0.00001f;
        mode = 5u;
        return;
    }
    const u32 was = mode;
    F(0x50) = t;
    F(0x54) = b;
    F(0x58) = c;
    if (was == 1) F(0x4c) = t * ease_hermite_inverse2(1.0f - f32(F(0x5c)), b, c);
    else F(0x4c) = 0.0f;
    mode = 4u;
}

// @gow2 0008a3d4  (player message 0x42c) the blend at the hero state's +0x3a4 faded out with its def's times
// (0x60b98, -1)
void hero_blend_3a4_stop2() {
    blend_stop2(ptr<u8>(word(g_005775b8, 0x3a4)), -1.0f, 0.0f, 0.0f);
}

// @gow2 0008a40c  (player message 0x42a) ... faded in (0x61170, -1)
void hero_blend_3a4_start2() {
    blend_start2(ptr<u8>(word(g_005775b8, 0x3a4)), -1.0f, 0.0f, 0.0f);
}
}  // namespace gowc::game

namespace gowc::game {
void cam_shake_at2(u32 cam, u8* def);   // 0x56794 (move_events2.cpp)

// @gow2 000567bc  the camera shake named `name` (none: "CSH_Default") started on `cam` (0x56794)
void cam_shake_named2(u32 cam, const char* name) {
    void* d = engine::find_named2(name, nullptr);
    if (!d) d = engine::find_named2("CSH_Default", nullptr);
    cam_shake_at2(cam, static_cast<u8*>(d));
}

// @gow2 00081828  the hit volume record's (+0x1fc) flag 2 (+0x1a) cleared when nothing or `o` is held or `o` is in
// mode 4 (+0x5ee), else set
void held_flag_update2(u8* o) {
    const u32 t = held_target2();
    u8* r = ptr<u8>(word(o, 0x1fc));
    if (t == 0 || t == addr_of(o) || u16(*reinterpret_cast<const be<u16>*>(o + 0x5ee)) == 4) r[0x1a] = u8(r[0x1a] & ~2u);
    else r[0x1a] = u8(r[0x1a] | 2u);
}
}  // namespace gowc::game

extern "C" {
extern gowc::be<gowc::u32> g_007eec80;   // the child-list slot of class 3 (animation) (c26_server2.cpp)
}

namespace gowc::engine {
f32 anim_player_length2(void* anim);           // 0x20ea10 (class3_track2.cpp)
void anim_player_seek2(void* anim, f32 time);  // 0x20e36c (class3_track2.cpp)
}

namespace gowc::game {
// @gow2 000c6664  the animation player of the instance at +0x10 (its class-3 child, link at the player's +0x14)
// sought to `frac` of its length
void instance_anim_seek_frac2(const u8* o, f32 frac) {
    const u32 in = word(o, 0x10);
    const u32 l = *ptr<be<u32>>(in + 0xb8 + u32(g_007eec80) * 4);
    if (!l || l == 0x14) return;
    void* a = ptr<void>(l - 0x14);
    engine::anim_player_seek2(a, engine::anim_player_length2(a) * frac);
}
}  // namespace gowc::game

// The base destructor of the enemy-AI objects with a physics actor at +0x38 (the Pegasus screen's
// base, screen_dtor_c10.cpp)
extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0xc4 a self-relative table, 0x38-byte rows)
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty
}

namespace gowc::engine { void enemy_ai_base_destruct2(u8* a); }   // 0x479a0 (enemy1_2.cpp)

namespace gowc::game {
void held_target_drop_if2(u32 o);   // 0x818ac (above)
void hit_volumes_destruct2(u8* hv);   // 0xe5a24 (creature2.cpp)
void hit_volumes_free2(u8* hv);       // 0xe42c8 (creature2.cpp)
void actor_destruct2(u8* a);          // 0x670d4 = 0x67208 (creature2.cpp)

namespace {
be<u32>& w176(u8* o, u32 off) { return *reinterpret_cast<be<u32>*>(o + off); }
be<u16>& h176(u8* o, u32 off) { return *reinterpret_cast<be<u16>*>(o + off); }
}  // namespace

// @gow2 00081bd4  the object's held charge (+0x14 a record: +0x10 / +0x12 two costs, +0x14 a half-float) given back:
// the hero's hit volume set (player +4 -> +0x1c4) has its +0x12 / +0x14 lowered by the costs (to 0 at most); then
// +0x5e8 = the half-float x the GBL_Global +0xc4 row of the difficulty's +0x30, and the record let go (+0x14 0).
// Checked against the asm.
void ai_charge_return2(u8* o) {
    u8* e = ptr<u8>(u32(w176(o, 0x14)));
    if (!e) return;
    if (const u32 pl = u32(g_00577968)) {
        if (u8* hv = ptr<u8>(u32(w176(ptr<u8>(u32(w176(ptr<u8>(pl), 4))), 0x1c4)))) {
            for (u32 k : {0x10u, 0x12u}) {   // (+0x10 against the set's +0x12, +0x12 against +0x14)
                e = ptr<u8>(u32(w176(o, 0x14)));
                const u16 cost = u16(s16(u16(h176(e, k))));
                const u16 have = h176(hv, k + 2);
                h176(hv, k + 2) = cost > have ? u16(0) : u16(have - cost);
            }
            e = ptr<u8>(u32(w176(o, 0x14)));
        }
    }
    const u32 hf = u16(h176(e, 0x14));
    const f32 v = std::bit_cast<f32>(((hf << 16) & 0x80000000u) | ((hf << 13) & 0x0fffe000u)) /
                  std::bit_cast<f32>(0x07800000u);   // (a half-float: 2^-112 rebias)
    u8* gbl = ptr<u8>(u32(g_00576790)) + 0xc4;
    const s32 rel = s32(u32(w176(gbl, 0)));
    u8* tab = rel ? gbl + (rel >> 12) : nullptr;
    const s32 d = s16(u16(g_005434a0));
    // (PS3: a zero table word reads low memory; the table is always there, the port reads 0 instead)
    const f32 k = tab ? fl(tab + d * 0x38, 0x30) : 0.0f;
    *reinterpret_cast<be<f32>*>(o + 0x5e8) = v * k;
    w176(o, 0x14) = 0u;
}

u8* screen_obj2();   // 0x11f528 (camera_object2.cpp)

// @gow2 000816f8  the target `t` (its point +0xb8..+0xc0) within reach of the screen object's creature (+4, its point
// +0x80): its record's (+0x5e0 +0x10, a self-relative word: plain offset) reach +0x18, squared x 256, beyond the
// squared distance; no record: 0. Checked against the asm.
s32 target_in_screen_reach2(u8* t) {
    const f32 z = fl(t, 0xc0), y = fl(t, 0xbc), x = fl(t, 0xb8);
    u8* c = ptr<u8>(u32(w176(screen_obj2(), 4)));
    const f32 dx = x - fl(c, 0x80), dz = z - fl(c, 0x88), dy = y - fl(c, 0x84);
    const u32 rec = u32(w176(t, 0x5e0)) + 0x10;
    const u32 off = u32(w176(ptr<u8>(rec), 0));
    f32 lim = 0.0f;   // (0x53a644)
    if (off != 0 && rec + off != 0) {
        const f32 r = fl(ptr<u8>(rec + off), 0x18);
        lim = (r * r) * 256.0f;   // (0x53a654)
    }
    return lim > std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) ? 1 : 0;
}

// @gow2 00081e4c  the parts let go without destroying the object (the Pegasus rider, pegasus_c9.cpp): the charge
// given back (0x81bd4), no longer the held target, +0x5dc (slot 1), +0x5d8 (slot 2), the hit volume set +0x1f8
// (destroyed, freed) and +0x1fc (slot 1), each pointer cleared after. Checked against the asm.
void ai_parts_release2(u8* o) {
    ai_charge_return2(o);
    held_target_drop_if2(addr_of(o));
    if (u8* x = ptr<u8>(u32(w176(o, 0x5dc)))) engine::vcall<void>(x, 1);
    w176(o, 0x5dc) = 0u;
    if (u8* x = ptr<u8>(u32(w176(o, 0x5d8)))) engine::vcall<void>(x, 2);
    w176(o, 0x5d8) = 0u;
    if (u8* hv = ptr<u8>(u32(w176(o, 0x1f8)))) {
        hit_volumes_destruct2(hv);
        hit_volumes_free2(hv);
    }
    w176(o, 0x1f8) = 0u;
    if (u8* x = ptr<u8>(u32(w176(o, 0x1fc)))) engine::vcall<void>(x, 1);
    w176(o, 0x1fc) = 0u;
}

// @gow2 00081f68 @gow2 000826d0 (true twin, same callees)  the destructor body: the object's tables (0x511bf8, +0x38 0x511c60) set, the charge given back
// (0x81bd4), no longer the held target, the objects at +0x5dc (slot 1) and +0x5d8 (slot 2) told, the hit volume set
// (+0x1f8) destroyed and freed, +0x1fc's slot 1, then the physics actor at +0x38 (table 0x511800) and the enemy-AI
// base destroyed. Checked against the asm.
void ai_actor_base_destruct2(u8* o) {
    w176(o, 0x38) = addr_of(k_ai_actor38_vt_c19);   // 0x511c60
    w176(o, 0) = addr_of(k_ai_actor_vt_c19);        // 0x511bf8
    ai_charge_return2(o);
    held_target_drop_if2(addr_of(o));
    if (u8* x = ptr<u8>(u32(w176(o, 0x5dc)))) engine::vcall<void>(x, 1);
    if (u8* x = ptr<u8>(u32(w176(o, 0x5d8)))) engine::vcall<void>(x, 2);
    if (u8* hv = ptr<u8>(u32(w176(o, 0x1f8)))) {
        hit_volumes_destruct2(hv);
        hit_volumes_free2(hv);
    }
    if (u8* x = ptr<u8>(u32(w176(o, 0x1fc)))) engine::vcall<void>(x, 1);
    w176(o, 0x38) = 0x00511800u;   // the physics actor's table
    actor_destruct2(o + 0x38);
    engine::enemy_ai_base_destruct2(o);
}

}  // namespace gowc::game
