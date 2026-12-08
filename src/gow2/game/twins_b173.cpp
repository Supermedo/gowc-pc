// SuperMedo God of War Collection PC - decompiled GOW2: GOW2 copies of GOW1 functions below
// 0x100000 whose GOW1 files the gow2 target does not build (the code is the same; GOW2's globals and offsets are
// used). Each names its GOW1 twin.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/mem/heap.h"
#include "gow2/game/follow_cam2.h"
#include "gow2/engine/coll2.h"

#include <cstring>

extern "C" {
extern gowc::game::FollowVols2 g_follow_vols2;   // 0x576c6c (follow_cam2.cpp): +0 the follow camera's state
extern gowc::be<gowc::u32> g_00576c68;           // a pool (GOW1 bar soldiers' 0x53xxxx; breakable2.cpp: the falling pieces)
extern gowc::u8 g_00576868[0x28c];               // the hero statics: 32 slots of 0x14 (+0 the id)
extern gowc::u8 g_00577ea8[0x7c8];               // the save manager: +0 the save files' list (0x18 each, +0x10 the time)
extern gowc::be<gowc::s32> g_008226c8;           // the vertical-blank count
}

namespace gowc::game {

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 000e1e98  (GOW1 walker_set_matrix 0xd7ddc) the walker's matrix (+4) set
void walker_set_matrix2(u8* w, const engine::Mat4* m) { std::memcpy(w + 4, m, sizeof(engine::Mat4)); }

// @gow2 00056604  (GOW1 hero_cam_viewport_flag 0x50ff0) the follow camera's viewport (its +0xc, while +8 is set)
// told whether something covers it (its +0x3a8: 0 or 1)
void follow_cam_viewport_flag2(u32 on) {
    const u32 cam = g_follow_vols2.state;
    if (!cam || !word(ptr<u8>(cam), 8)) return;
    const u32 vp = word(ptr<u8>(cam), 0xc);
    if (!vp) return;
    *ptr<be<u32>>(vp + 0x3a8) = on ? 1u : 0u;
}

// @gow2 0005436c  (GOW1 creature_pool_destroy 0x812b8) the pool at 0x576c68 destroyed and cleared
void pool_576c68_destroy2() {
    mem::pool_destroy(ptr<mem::Pool>(u32(g_00576c68)));
    g_00576c68 = 0u;
}

// @gow2 00015278  (GOW1 name_hash_127 0x15e28) a name's hash: h = h * 127 + c over its (signed) characters
s32 name_hash_127_2(const char* s) {
    s32 h = 0;
    for (; *s != 0; s++) h = h * 127 + s32(s8(*s));
    return h;
}

// @gow2 000f403c  (GOW1 list_length 0xdb76c) the nodes of a ring list (+0 next)
s32 list_length2(const u8* head) {
    s32 n = 0;
    for (u32 l = word(head, 0); l != addr_of(head); l = word(ptr<u8>(l), 0)) ++n;
    return n;
}

// @gow2 00044ce4  (GOW1 hero_reset_slots 0x39be4) every hero static slot's id set to 0xffff; 0
u16 hero_reset_slots2() {
    for (u32 i = 0; i < 32; i++) *reinterpret_cast<be<u16>*>(g_00576868 + i * 0x14) = 0xffffu;
    return 0;
}

// @gow2 000ba9f8  (GOW1 save_file_mtime 0xa84f4) save file `i`'s time
s64 save_file_mtime2(s32 i) {
    return s64(u64(*ptr<be<u64>>(word(g_00577ea8, 0) + u32(i) * 0x18 + 0x10)));
}

// @gow2 00014e00  (GOW1 script_entity_unclaim 0x15a08) 1: the game made the entity (no level, +0x24); else it
// forgets its level and gives 0
u32 script_entity_unclaim2(u8* e) {
    auto* lvl = reinterpret_cast<be<u32>*>(e + 0x24);
    if (u32(*lvl) == 0) return 1;
    *lvl = 0u;
    return 0;
}

// @gow2 000b34ec  (GOW1 wait_blanks 0xa227c) waits until `blanks` more vertical blanks have passed
void wait_blanks2(s32 blanks) {
    const s32 until = s32(g_008226c8) + blanks;
    while (until > s32(__builtin_bswap32(*reinterpret_cast<volatile u32*>(&g_008226c8)))) {
    }
}

// @gow2 000cb5d8  (GOW1 music_channel_orphan 0xb8424) a channel left without its sound: special (+0x54), its
// master fade's target and time (+0x30 / +0x34) 0
void music_channel_orphan2(u8* c) {
    c[0x54] = 1;
    *reinterpret_cast<be<f32>*>(c + 0x30) = 0.0f;
    *reinterpret_cast<be<f32>*>(c + 0x34) = 0.0f;
}

// @gow2 000cb588  (GOW1 music_channel_fade_out 0xb8280) a channel fading (state 4 at +4) to `target` over `time`
// (+0xc / +0x10)
void music_channel_fade_out2(f32 target, f32 time, u8* c) {
    *reinterpret_cast<be<u32>*>(c + 4) = 4u;
    *reinterpret_cast<be<f32>*>(c + 0xc) = target;
    *reinterpret_cast<be<f32>*>(c + 0x10) = time;
}

}  // namespace gowc::game

#include "gow1/engine/flash_player.h"
namespace gowc::game {
// @gow2 000301c0  (GOW1 game_flash_stop 0x2cfa0) the flash type-on text stopped
void game_flash_stop2(u8*) { engine::flash_type_on_stop(); }
}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_00581920[0xa000];   // the save data buffer (its last word: the checksum)
}

namespace gowc::game {
namespace {
// the save data buffer's checksum: the sum of its words but the last, which holds it
u32 save_data_sum2() {
    const auto* w = reinterpret_cast<const be<u32>*>(g_00581920);
    u32 sum = 0;
    for (u32 i = 0; i < 0x27ff; ++i) sum += u32(w[i]);
    return sum;
}
be<u32>& save_data_checksum2() { return *reinterpret_cast<be<u32>*>(g_00581920 + 0x9ffc); }
}  // namespace

// @gow2 000bac24  (GOW1 save_data_checksum_set 0xa85e4) the checksum written
void save_data_checksum_set2() { save_data_checksum2() = save_data_sum2(); }

// @gow2 000bac5c  (GOW1 save_data_checksum_ok 0xa861c) 1: the checksum matches, or none was written (0)
u32 save_data_checksum_ok2() {
    const u32 sum = save_data_sum2();
    const s32 stored = s32(u32(save_data_checksum2()));
    if (stored == s32(sum)) return 1;
    const s32 mag = (stored ^ (stored >> 31)) - (stored >> 31);   // (|stored| - 1) < 0 only for 0
    return u32(mag - 1) >> 31;
}

// @gow2 000bacb8  (GOW1 save_screens_done 0xa86b0) the save screens no longer busy (the save manager's +0x2b8)
void save_manager_2b8_clear2() {
    auto* v = reinterpret_cast<be<u32>*>(g_00577ea8 + 0x2b8);
    if (u32(*v) != 0) *v = 0u;
}

// @gow2 0005739c  (GOW1 hero_cam_last_volume_name 0x51970) the follow camera's last volume name (+0x148)
const char* follow_cam_last_volume_name2() { return ptr<const char>(u32(g_follow_vols2.state) + 0x148); }
// @gow2 000573b0  ... its volume name (+0x130)
const char* follow_cam_volume_name2() { return ptr<const char>(u32(g_follow_vols2.state) + 0x130); }

// @gow2 00011a24 @gow2 00011a34  (GOW1 pair_construct 0x23a800's shape) +0x44 and +0 cleared (0x11a34 is called
// from the reactive kind 8's constructors 0x71368 / 0x715f8)
void pair44_construct2(u8* p) {
    *reinterpret_cast<be<u32>*>(p + 0x44) = 0u;
    *reinterpret_cast<be<u32>*>(p) = 0u;
}

// @gow2 000bdb78  (GOW1 arrow_hit_report 0xaa6f0) the arrow hit report: the filter 0xbd6ec on the arrow in the
// collision query's user word (0x6b9cec +0x1c). 0x6b9cec is the port's engine::g_coll_query (coll_query2), where
// arrow_update_b181 puts the arrow; a separate stub for it was never written, so the filter read the arrow at 0.
s32 arrow_hit_filter2(u32 a);   // 0xbd6ec (arrow_filter_b178.cpp)
s32 arrow_hit_report2() { return arrow_hit_filter2(u32(coll_query2().data)); }

}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_00576af8;                // the debug mark's "viewport looked up" flag (GOW1 s_viewport_found)
extern gowc::be<gowc::u32> g_00576b00;     // its "The_Viewport" (GOW1 s_viewport)
}
namespace gowc::render {
struct View;
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x29af0c (gow2 view.cpp)
engine::Vec4* view_project2(engine::Vec4* out, View* v, engine::Vec4 p);     // 0x29ac24
}
namespace gowc::engine { void* find_named(const char* name); }   // 0x2b27b4

namespace gowc::game {
// @gow2 000491b8  (GOW1 enemy_ai_debug_mark 0x3ccdc; no direct callers) marks a point on screen: the point raised by
// height + 32, projected through "The_Viewport" and, when it is in front (depth <= -1), projected there
void enemy_ai_debug_mark2(f32 height, engine::Vec4 p) {
    if (!g_00576af8) {
        g_00576b00 = addr_of(engine::find_named("The_Viewport"));
        g_00576af8 = 1;
    }
    const engine::Vec4 q{f32(p.x) + 0.0f, (height + 32.0f) + f32(p.y), f32(p.z) + 0.0f, f32(p.w) + 0.0f};
    engine::Vec4 screen;
    render::view_to_camera2(&screen, ptr<render::View>(u32(g_00576b00)), q);
    if (!(f32(screen.z) <= -1.0f)) return;
    engine::Vec4 drawn;
    render::view_project2(&drawn, ptr<render::View>(u32(g_00576b00)), screen);
}
}  // namespace gowc::game

#include "gow1/engine/frame_registry.h"
namespace gowc::engine { void c26_obj_play2(void* emitter, u32 sound); }   // 0x2a3f68 (c26_server2.cpp)
namespace gowc::game {
// @gow2 000bd15c  (GOW1 arrow_play_sound 0xaa6fc; GOW2: the arrow's instance at +0x30, the sound objects' loudness
// +0xc0) a named sound (in the level of the arrow's instance) on the arrow's sound objects (class 26): the first
// louder than 25, else the last. Checked against the asm.
void arrow_play_sound2(u8* a, const char* name) {
    if (!name[0]) return;
    auto* in = ptr<engine::Instance>(word(a, 0x30));
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    u8* level = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    const u32 sound = engine::level_find(ptr<u8>(word(level, 0x88)), name);
    if (!sound) return;
    u32 l = word(in, 0xb8 + engine::child_slot(26) * 4);
    if (!l) return;
    u8* o = nullptr;
    for (; l; l = word(ptr<u8>(l), 0)) {
        o = l == 0x14 ? nullptr : ptr<u8>(l - 0x14);
        if (o && f32(*reinterpret_cast<const be<f32>*>(o + 0xc0)) > 25.0f) break;
    }
    if (!o) return;
    engine::c26_obj_play2(o, sound);
}
}  // namespace gowc::game

#include <bit>
namespace gowc::game {
namespace {
f32 rad2(f32 d) { return d / 180.0f * std::bit_cast<f32>(0x40490fdbu); }   // (GOW2's pi)
}  // namespace

// @gow2 0005aea8  (GOW1 cam_mat_from_angles 0x586c0's shape, another order) the rotation for the angles (degrees):
// about x, then y, then z. Checked against the asm.
void cam_mat_from_angles_xyz2(f32 x, f32 y, f32 z, engine::Mat4* m) {
    for (int i = 0; i < 16; ++i) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    engine::mat_rotate_x(m, rad2(x));
    engine::mat_rotate_y(m, rad2(y));
    engine::mat_rotate_z(m, rad2(z));
}

// @gow2 0005ac38  (GOW1 cam_angles_axes 0x58a64, GOW2's pi) the look direction (-z row) and the up axis (y row) for
// the angles
void cam_angles_axes2(f32 yaw, f32 pitch, engine::Vec4* dir, engine::Vec4* up) {
    engine::Mat4 m;
    engine::mat_from_angles(rad2(pitch), rad2(yaw), 0.0f, &m);
    *dir = engine::Vec4{-f32(m.m[8]), -f32(m.m[9]), -f32(m.m[10]), -f32(m.m[11])};
    *up = engine::Vec4{m.m[4], m.m[5], m.m[6], m.m[7]};
}
}  // namespace gowc::game

namespace gowc::engine {
void* find_named2(const char* name, u8* level);   // 0x23301c (named_find.cpp)
}

namespace gowc::game {
void cam_mode_reset2(u8* m);           // 0x5da2c (follow_cam2.cpp)
void actor_fields_clear2(u8* a);       // 0x61ffc (creature2.cpp)
void phys_actor_fields_clear2(u8* a);  // 0x67594 (creature2.cpp)

// @gow2 0005de34 @gow2 0005de4c  a camera mode's construct: +0 / +4 cleared, then reset (0x5da2c)
void cam_mode_construct2(u8* m) {
    *reinterpret_cast<be<u32>*>(m + 4) = 0u;
    *reinterpret_cast<be<u32>*>(m + 0) = 0u;
    cam_mode_reset2(m);
}

// @gow2 00062f98 @gow2 00063cdc  (the actor's construct) its base table 0x5117f0, then its own 0x511750, +4 cleared,
// the state words cleared (0x61ffc)
void actor_base_init2(u8* a) {
    *reinterpret_cast<be<u32>*>(a) = 0x005117f0u;
    *reinterpret_cast<be<u32>*>(a) = 0x00511750u;
    *reinterpret_cast<be<u32>*>(a + 4) = 0u;
    actor_fields_clear2(a);
}

// @gow2 000677d0 @gow2 00067b08  the physics actor's construct: the actor's (0x62f98), the table 0x511800, its own
// fields cleared (0x67594)
void phys_actor_base_init2(u8* a) {
    actor_base_init2(a);
    *reinterpret_cast<be<u32>*>(a) = 0x00511800u;
    phys_actor_fields_clear2(a);
}

// @gow2 000fb7a8 @gow2 000fb7dc  24 bytes copied from `src` (the third argument) to `dst`
u8* copy24_b173(u8* dst, void*, const u8* src) {
    auto* d = reinterpret_cast<be<u32>*>(dst);
    const auto* s = reinterpret_cast<const be<u32>*>(src);
    const u32 a = s[0], b = s[1], c = s[2], e = s[3];
    d[0] = a; d[1] = b; d[2] = c; d[3] = e;
    const u32 x = s[5], y = s[4];
    d[5] = x; d[4] = y;
    return dst;
}

// @gow2 000e4640 @gow2 000e4678  the object named `name` in the level of the owner's +0x30 (its +0xc)
void* find_named_in_owner_level2(const u8* o, const char* name) {
    return engine::find_named2(name, ptr<u8>(word(ptr<u8>(word(o, 0x30)), 0xc)));
}
}  // namespace gowc::game

namespace gowc::engine {
void instance_def_release2(Instance* in);   // 0x24ea98 (instance_put2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
}

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::u8 g_00821fc8[0x414];       // the engine's class table (+0x4c the post office)
}

namespace gowc::game {
void handle_release2(u32 t, u32 handle);   // 0x7240c (creature2.cpp)
extern const orb::GameHandleVt k_arrow_handle_vt_b181;   // 0x511e70 (arrow_flight_b181.cpp)

// @gow2 000bd0ac @gow2 000bd63c  (table 0x511e70's destructor) its own table, the instance at +0x30 handed back
// (0x24ea98), the base table 0x511e90, then the handle at +8 let go when the handle table's entry still holds it
// and is live (its +8)
void handle_owner_destruct2(u8* o) {
    auto* vt = reinterpret_cast<be<u32>*>(o);
    const u32 in = word(o, 0x30);
    reinterpret_cast<orb::GameHandle*>(o)->vt = &k_arrow_handle_vt_b181;   // (table 0x511e70)
    if (in) engine::instance_def_release2(ptr<engine::Instance>(in));
    const u32 h = word(o, 8);
    *vt = 0x00511e90u;
    const u32 t = g_00577518;
    const u32 e = t + (h & 0x1ff) * 0xc + 8;
    if (u32(*ptr<be<u32>>(e)) != h) return;
    if (u32(*ptr<be<u32>>(e + 8)) == 0) return;
    handle_release2(t, h);
}

// @gow2 00045854 @gow2 00081904  message 0x411 (all words zero) posted to the owner's (+4) instance (+4) through the
// post office class at 0x821fc8 +0x4c
void post_msg_411_b173(const u8* o) {
    struct {
        be<u16> type;
        u8 _pad[2];
        be<u32> a, b, c, d;
    } msg;
    msg.d = 0u;
    msg.type = 0x411;
    msg.a = 0u;
    msg.b = 0u;
    msg.c = 0u;
    engine::message_post2(ptr<engine::ObjClass>(word(g_00821fc8, 0x4c)), ptr<void>(word(ptr<u8>(word(o, 4)), 4)), &msg);
}
}  // namespace gowc::game
