// SuperMedo God of War Collection PC - decompiled GOW2: the follow camera (the unit 0x56444-0x5a3e4), the state of the
// follow handle that game_follow_init2 makes (game_systems2.cpp). GOW1's nearest is the hero camera
// (src/gow1/game/hero_camera.cpp, hero_handle_run 0x352454: a 0x8e4-byte state with a ring of 4 modes); GOW2's state is
// 0x1f4 bytes: the camera volumes ("RCM_<name>" definitions) the frame asked for are weighed (g_follow_vols2), a mode
// (0xd0 bytes, pool +0x90) is kept per definition and blended in by a list of blends (0x2c bytes, pool +0x94).
//
// The state (offsets):
//   +0x000 u8   reset this frame (set by the reset, cleared at the frame's end)
//   +0x002 s16  1 (the stick does not turn the camera when 1)       +0x004 s16  1 (... nor when 3)
//   +0x008 the game camera (0x118 bytes, on "The_Viewport")           +0x00c the view
//   +0x010 the look (0x3c; reset by 0x5d9e8): +0x10 the focus point, +0x40 fov, +0x44 the viewport's fov scale,
//          +0x48 the told object's distance (x16)
//   +0x050 Mat4 the modes' matrix          +0x090 the modes' pool       +0x094 the blends' pool
//   +0x098 the modes' ring (next, prev)    +0x0a0 the first blend, +0x0a4 a blend, +0x0a8 the last blend
//   +0x0b4 the stick turn (a quaternion, eased 0.1 a frame)
//   +0x0c4 / +0x0d4 four words kept before the volumes are weighed
//   +0x0e4 u8   a volume pushed at once (+0x0e8 an identity Mat4 then)
//   +0x128 the under-water level (0..its definition's)
//   +0x12c char[0x18] the record's (the definition's) name; +0x144 the one before
//   +0x15c the current mode   +0x160 the told object (g_00821cbc)
//   +0x164 a local matrix kept (+0x168 Mat4) for the next frame's start
//   +0x1a8 Mat4 the shakes' matrix this frame (+0x1e8 u8: set)   +0x1ec the shake slot (definition, time)
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>

#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/channel_set.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/hero_camera.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"
#include "gow2/game/follow_cam2.h"
#include "platform/pc_camera.h"
#include "gow2/engine/coll2.h"
#include "gow2/render/effects.h"


extern "C" {
gowc::game::FollowVols2 g_follow_vols2;      // @gow2 00576c6c @gow2 00577000 (+0x394)
gowc::be<gowc::u32> g_cam_volumes_on2 = 1;   // @gow2 005434b8 the record's +0 (1 for the default)
gowc::be<gowc::u32> g_cam_changes2;          // @gow2 005774ec blends pushed that change the camera (a blend keeps the count)
gowc::game::CamCurveState2 g_cam_curve2;     // @gow2 005773a4
gowc::be<gowc::f32> g_cam_stick_yaw_speed2 = -1.0f;   // @gow2 005434d8 the right stick's yaw speed (degrees a 60th)
gowc::be<gowc::f32> g_cam_stick_pitch_speed2 = 1.0f;  // @gow2 005434dc its pitch speed
gowc::be<gowc::f32> g_cam_stick_zoom_speed2 = -4.0f;  // @gow2 005434e0 its zoom speed
gowc::u8 b130_fade_dump(gowc::f32* out);   // TEMP b130 (screen_fade2.cpp)
extern gowc::be<gowc::u32> g_00821cbc;       // the object told the camera (class 26's root node, game_systems2.cpp)
extern gowc::be<gowc::u32> g_00577968;       // the player (+4 its instance link, +8 its pad channels)
extern gowc::be<gowc::u32> g_pad_channels2;  // the pad channels when there is no player (player_controls2.cpp)
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads (+0x70 / +0x74 the right stick)
extern gowc::be<gowc::f32> g_0056baf0;       // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056baec;       // the frame step in seconds (GOW1 0x52b750)
extern gowc::be<gowc::f32> g_0056bafc[];     // the time-scale groups' rates
extern gowc::be<gowc::u32> g_0058cd98;       // the CameraSway effect (camera_scripts.cpp)
extern gowc::be<gowc::u32> g_0058cd94;       // the scripted camera object in use (camera_object2.cpp)
extern gowc::be<gowc::u32> g_006b9ce8;       // the default collision level (GOW1 0x563984)
extern gowc::u8 g_005775b8[0x3b4];           // the hero state (+0xa0 flags; bit 3 = hero_ctl_locked)
extern gowc::u8 g_00570588[0x364];           // the faders (script_frame2.cpp); +0x35c / +0x360 a frame count and its end
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00576758;                            // set: no control turn on a camera change
extern gowc::be<gowc::u32> g_0057795c;       // the followed entity (script_frame2.cpp)
extern gowc::u8 g_005774f0[0x10];            // the follow list (follow_list2.cpp)
extern "C++" { extern int g_eyelog_frames2;   // (n1 test aid: camera_object2.cpp sets it when a cut camera ends)
extern int g_ptdbg2;   // (n1 test aid: coll_level.cpp prints a point query's candidates while set)

namespace gowc::game { gowc::f32 cam_curve_search_c12(CamCurveState2* s, gowc::f32 total, gowc::f32 a, gowc::f32 b,
    gowc::s32 n, gowc::engine::Vec4 look, gowc::engine::Vec4 back, gowc::u8 now); } }   // 0x39f718 (cam_search_c12.cpp)
extern "C++" { namespace gowc::game { void follow_list_point2(gowc::engine::Vec4* out, gowc::u8* list, gowc::u32 mask, gowc::u8* mode); } }   // 0x612d4 (below)
// the curve searches and the roll (not decompiled yet; GOW2-only)
extern gowc::be<gowc::f32> g_005434ec;   // the roll search's weight of the near-plane overlap (100)
extern gowc::be<gowc::u32> g_00821e50;       // the SND_Globals object (sound_banks.cpp 0x2a7808): +0x10..+0x1c the
                                             // under-water sound, +0x20 the camera distance cap, +0x24 its factor
}

namespace gowc::engine {
void camera_construct2(void* cam, const ObjDef* def);   // 0x264594 (src/gow2/engine/camera_server2.cpp)
void camera_destruct2(void* cam);                       // 0x26446c (src/gow2/engine/camera_server2.cpp)
Obj* camera_owner_anim2(const void* o);                 // 0x264228 (src/gow2/engine/camera_server2.cpp)
u32 level_find_hash(u8* level, u32 hash);                // 0x2bae00 (GOW1 class_loader.cpp, shared)
}  // namespace gowc::engine
extern "C" gowc::u8 g_007f06e0[0xb0];   // the null camera definition (camera_def.cpp)

namespace gowc::render {
struct View;
void view_add_camera(View* v, engine::Camera* cam, u32 priority);     // 0x298d80 (src/engine/render/view_cameras.cpp)
void view_remove_camera(View* v, engine::Camera* cam);                // 0x298f98 (src/engine/render/view_cameras.cpp)
void view_set_viewport(f32 x0, f32 y0, f32 x1, f32 y1, f32 fov_scale, f32 aspect_scale, View* v);   // 0x298c1c
f32 gfx_aspect_now();                                                 // 0x2b70d4 (src/gow2/render/shadow_volume.cpp)
u32 effect_find2(const char* name, engine::ObjClass* level);         // 0x278508 (src/gow2/render/effects.cpp)
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x2b7cc0
void mat4_inverse_rigid(engine::Mat4* out, const engine::Mat4* in);              // 0x2b86a0
struct CameraSwayFx;                                                            // camera_scripts.cpp
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p);      // 0x29af0c (gow2 view.cpp)
}  // namespace gowc::render

namespace gowc::snd {
void sound_buses_set(s32 mask, f32 level, s32 v);   // 0x2a336c (src/gow2/sound/sound_set.cpp)
}

namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {
void peg_proj_cam_c10(u8* def, u8* look, u8* mat);   // 0x122e8c the "PegProjCam" camera (pegasus_cams_c10.cpp)
void peg_camera01_c11(u8* def, u8* look, u8* mat);   // 0x123b2c the "PegCamera01" camera (pegasus_cams_c10.cpp)

// the curve searches (below cam_mode_follow2): out.xyz the best point, out.w the parameter found
engine::Vec4* curve_near_limits2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped);
engine::Vec4* curve_near_clamped2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped);
engine::Vec4* curve_near_range2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped);
engine::Vec4* curve_near_roll2(engine::Vec4* out, const CamCurveState2* s, f32 t0, f32 total, f32 v, f32 eps, u32 looped);
engine::Vec4* curve_near_state2(engine::Vec4* out, const CamCurveState2* s, f32 t0, f32 total, f32 v, f32 eps, u32 looped);

struct PadDesc2;
extern const PadDesc2 g_pad_desc2;                 // 0x56bf64 (player_controls2.cpp)
void follow_handle_run2(u8* handle);               // 0x61f78 (follow_list2.cpp)
void word_pair_clear(u8* p);                       // 0x56770 (unit_inits.cpp)
void camera_object_reset2();                       // 0xfee4c (camera_object2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
void camera_sway_frame2(render::CameraSwayFx* e);   // 0x10121c (camera_scripts.cpp)
void player_controls_turn2(void* set, f32 a, const u8* mat);   // 0x97548 (player_controls2.cpp)
f32 ease_hermite2(f32 t, f32 a, f32 b);            // 0x25b6d0 (camera_object2.cpp)
f32 angle_lerp_deg(f32 a, f32 b, f32 t);           // 0x5d974 (src/gow1/game/camera_b.cpp)

namespace {
be<u32>& w32(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
be<f32>& f32at(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }
be<s16>& h16(u8* p, u32 off) { return *reinterpret_cast<be<s16>*>(p + off); }
engine::Mat4* mat_at(u8* p, u32 off) { return reinterpret_cast<engine::Mat4*>(p + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u32 fn_addr(void (*f)(u8*)) { return static_cast<u32>(reinterpret_cast<uintptr_t>(f)); }

void set_identity(engine::Mat4* m) {
    for (int i = 0; i < 16; ++i) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

engine::Camera* game_cam(u8* s) { return ptr<engine::Camera>(u32(w32(s, 8))); }

// the game camera's local matrix changed: a new stamp, its projection redone (+0x100 bit 0), +0xf0 cleared
void cam_local_set2(engine::Camera* c, const engine::Mat4& m) {
    c->local = m;
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    c->dirty = u32(c->dirty) | 1;
    c->_f0 = 0;
    c->stamp = s16(c->joint) == -1 ? stamp : 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the modes and blends

// @gow2 00056444  the blends walked to their end (nothing is done with them)
void blend_walk2(u8* s) {
    for (u32 b = w32(s, 0xa0); b;) b = w32(p8(b), 0);
}

// @gow2 00056700  the current mode
void follow_set_mode2(u8* s, u8* mode) { w32(s, 0x15c) = addr_of(mode); }

// @gow2 0005d9e8  a look reset: no focus, -90 and 200 at +0x10 / +0x20
void cam_look_reset2(u8* l) {
    w32(l, 0xc) = 0u;
    w32(l, 0) = 0u;
    w32(l, 4) = 0u;
    w32(l, 8) = 0u;
    w32(l, 0x38) = 0u;
    f32at(l, 0x10) = -90.0f;
    f32at(l, 0x20) = 200.0f;
    w32(l, 0x14) = 0u;
    w32(l, 0x1c) = 0u;
    w32(l, 0x18) = 0u;
    w32(l, 0x24) = 0u;
    w32(l, 0x30) = 0u;
    w32(l, 0x34) = 0u;
}

// @gow2 0005b000  the curve search's lists readied from the follow list (0x5774f0): its first two entries flagged
// 0x10 (+0x24) at +0xb0 (their count +0x138) and its first 32 flagged 2 at +0xb8 (count +0x13c), the rest zeroed
void cam_curve_lists2(CamCurveState2* st) {
    u8* s = reinterpret_cast<u8*>(st);
    u32 n10 = 0, n2 = 0;
    for (u32 e = w32(g_005774f0, 0); e; e = w32(p8(e), 0)) {
        const u32 fl = w32(p8(e), 0x24);
        if ((fl & 0x10) && n10 <= 1) w32(s, 0xb0 + 4 * n10++) = e;
        if ((fl & 2) && n2 <= 0x1f) w32(s, 0xb8 + 4 * n2++) = e;
    }
    w32(s, 0x13c) = n2;
    w32(s, 0x138) = n10;
    for (u32 i = n10; i <= 1; i++) w32(s, 0xb0 + 4 * i) = 0u;
    for (u32 i = n2; i <= 0x1f; i++) w32(s, 0xb8 + 4 * i) = 0u;
}

// @gow2 0005da2c  a mode reset: identity at +8, no definition, its look reset (+0x90)
void cam_mode_reset2(u8* m) {
    f32at(m, 8) = 1.0f;
    w32(m, 0) = 0u;
    w32(m, 4) = 0u;
    f32at(m, 0x14) = 0.0f;
    f32at(m, 0xc) = 0.0f;
    f32at(m, 0x10) = 0.0f;
    f32at(m, 0x18) = 0.0f;
    f32at(m, 0x24) = 0.0f;
    f32at(m, 0x1c) = 1.0f;
    f32at(m, 0x20) = 0.0f;
    f32at(m, 0x28) = 0.0f;
    f32at(m, 0x34) = 0.0f;
    f32at(m, 0x2c) = 0.0f;
    f32at(m, 0x30) = 1.0f;
    f32at(m, 0x38) = 0.0f;
    f32at(m, 0x44) = 1.0f;
    f32at(m, 0x3c) = 0.0f;
    f32at(m, 0x40) = 0.0f;
    w32(m, 0x8c) = 0u;
    f32at(m, 0x54) = -1.0f;
    f32at(m, 0x64) = 0.0f;
    f32at(m, 0x88) = 0.05f;
    w32(m, 0x48) = 0u;
    w32(m, 0x4c) = 0u;
    w32(m, 0x50) = 0u;
    m[0x58] = 0;
    w32(m, 0x5c) = 0u;
    f32at(m, 0x60) = 0.0f;
    cam_look_reset2(m + 0x90);
}

}  // namespace gowc::game
namespace gowc::engine { void instance_deactivate_anims2(Instance* in); }   // 0x24cc44 (instance2.cpp)
namespace gowc::game {

// @gow2 0005ddcc  a mode's user count down; at 0 (true) a mode that played its definition (+0x58) stops the
// definition's instance's animations
bool cam_mode_unuse2(u8* m) {
    const s32 n = s32(u32(w32(m, 0x48))) - 1;
    w32(m, 0x48) = u32(n);
    if (n != 0) return false;
    if (m[0x58] && w32(m, 0x4c))
        engine::instance_deactivate_anims2(ptr<engine::Instance>(u32(w32(p8(w32(m, 0x4c)), 0x18))));
    return true;
}

// @gow2 00056d6c  a blend taken off the list (+0xa0 first, +0xa4, +0xa8 last; next +0, prev +4); its mode let go
// (when its last user: off the modes' ring and freed) and the blend freed
void blend_remove2(u8* s, u8* b) {
    const u32 ba = addr_of(b);
    if (u32(w32(s, 0xa4)) == ba) w32(s, 0xa4) = u32(w32(b, 0));
    if (u32(w32(s, 0xa0)) == ba) w32(s, 0xa0) = u32(w32(b, 0));
    if (u32(w32(s, 0xa8)) == ba) w32(s, 0xa8) = u32(w32(b, 4));
    const u32 prev = w32(b, 4);
    if (prev) w32(p8(prev), 0) = u32(w32(b, 0));
    if (const u32 next = w32(b, 0)) w32(p8(next), 4) = prev;
    u8* m = p8(w32(b, 0x14));
    if (cam_mode_unuse2(m)) {
        if (u32(w32(s, 0x15c)) == addr_of(m)) w32(s, 0x15c) = 0u;
        u8* mp = p8(w32(m, 4));
        w32(mp, 0) = u32(w32(m, 0));
        u8* mn = p8(w32(m, 0));
        w32(m, 0) = 0u;
        w32(mn, 4) = addr_of(mp);
        w32(m, 4) = 0u;
        mem::pool_free(ptr<mem::Pool>(u32(w32(s, 0x90))), m);
    }
    mem::pool_free(ptr<mem::Pool>(u32(w32(s, 0x94))), b);
}

// @gow2 00056eb0  a new mode at the ring's tail (the oldest blends dropped until the pool has room)
u8* cam_mode_alloc2(u8* s) {
    blend_walk2(s);
    u8* m;
    while (!(m = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(w32(s, 0x90))))))) {
        blend_remove2(s, p8(w32(s, 0xa0)));
        blend_walk2(s);
    }
    cam_mode_reset2(m);
    w32(m, 0) = addr_of(s + 0x98);
    const u32 tail = w32(s, 0x9c);
    w32(s, 0x9c) = addr_of(m);
    w32(m, 4) = tail;
    w32(p8(tail), 0) = addr_of(m);
    return m;
}

// @gow2 0005e028  a mode's settings from a camera record (+0x30.. its look, +0x70 at +0x54) and its matrix made
void cam_mode_from_record2(u8* m, const u8* rec) {
    u8* r = const_cast<u8*>(rec);
    w32(m, 0x54) = u32(w32(r, 0x70));
    std::memcpy(m + 0x90, rec + 0x30, 0x40);
    cam_look_to_mat(mat_at(m, 8), reinterpret_cast<const CamLook*>(m + 0x90));
}

// @gow2 0005dca8 @gow2 0005dc60  a blend set up: its mode (+0x14), 0 / -1 / a / b / c at +0x18..+0x28, the time now (+8), on (+0x10)
void blend_init2(u8* b, u8* mode, f32 x, f32 y, f32 z) {
    w32(b, 0x14) = addr_of(mode);
    f32at(b, 0x1c) = x;
    f32at(b, 0x24) = y;
    f32at(b, 0x28) = z;
    f32at(b, 0x20) = -1.0f;
    w32(b, 4) = 0u;
    w32(b, 8) = u32(g_cam_changes2);
    w32(b, 0xc) = 0u;
    b[0x10] = 1;
    w32(b, 0x18) = 0u;
    w32(b, 0) = 0u;
}

void hero_point2(engine::Vec4* out);   // 0x8a390 (hero_stats2.cpp)

// @gow2 00060974  an entity's point for the camera: the mode's kept point (+0x68) when the entity is the followed one
// (0x57795c), else the entity's +0x64
void cam_entity_point2(engine::Vec4* out, u32 ent, u8* mode) {
    if (mode && ent == u32(g_0057795c)) {
        std::memcpy(out, mode + 0x68, 0x10);
        return;
    }
    std::memcpy(out, p8(ent) + 0x64, 0x10);
}

// @gow2 00060958  a follow list entry counts while its +0x48 is not 0
bool follow_entry_on2(u32 e) { return s32(*ptr<be<s32>>(e + 0x48)) != 0; }

// @gow2 000612d4  the follow list's point: the weighted mean of the points (cam_entity_point2) of the entries that
// count and share a bit with `mask` (+0x24), each weighed by +0x20 x +0x5c x +0x60 (no weight at all: the PS3
// divides 1 by 0). Checked against the asm.
void follow_list_point2(engine::Vec4* out, u8* list, u32 mask, u8* mode) {
    f32 total = 0.0f;
    f32 x = 0.0f, y = 0.0f, z = 0.0f, ww = 0.0f;
    for (u32 e = *reinterpret_cast<be<u32>*>(list); e; e = *ptr<be<u32>>(e)) {
        if (!follow_entry_on2(e) || !(mask & u32(*ptr<be<u32>>(e + 0x24)))) continue;
        const f32 wt = (f32(*ptr<be<f32>>(e + 0x20)) * f32(*ptr<be<f32>>(e + 0x5c))) * f32(*ptr<be<f32>>(e + 0x60));
        engine::Vec4 p;
        cam_entity_point2(&p, e, mode);
        y = std::fmaf(wt, f32(p.y), y);
        x = std::fmaf(wt, f32(p.x), x);
        z = std::fmaf(wt, f32(p.z), z);
        ww = std::fmaf(wt, f32(p.w), ww);
        total = total + wt;
    }
    const f32 k = 1.0f / total;
    *out = engine::Vec4{x * k, y * k, z * k, ww * k};
}

// @gow2 0005b50c  the roll: each follow entity of the search (+0xb8, +0x13c of them, last first) is put on screen
// from `pos` (its point drawn toward the point looked at by its +0x5c x +0x60, through the inverse at +0x30) as yaw /
// pitch angles with its radius (+0x28) as an angle around them; at the end of each group (+0x40) the angles turn
// (*yaw, *pitch) to fit its spread into the screen window (+0x78..+0x84; wider than +0x70 / +0x74: split halfway).
// Returns what is left outside the window, by group weight (+0x40 x +0x20). Checked against the asm.
f32 cam_roll_angles2(CamCurveState2* s, engine::Vec4 pos, f32* pitch, f32* yaw) {
    u8* sb = reinterpret_cast<u8*>(s);
    auto ent = [&](s32 i) { return u32(*reinterpret_cast<be<u32>*>(sb + 0xb8 + i * 4)); };
    auto ef = [](u32 e, u32 off) { return f32(*ptr<be<f32>>(e + off)); };
    auto sf = [&](u32 off) { return f32(*reinterpret_cast<be<f32>*>(sb + off)); };
    auto m = [&](u32 k) { return f32(s->inv[k]); };
    const f32 kPi = 3.14159274f, kDeg = 180.0f, kHalf = 0.5f;   // TOC 0x53a01c, 0x53a020, 0x53a028
    f32 yhi[0x21], xlo[0x21], xhi[0x21], ylo[0x21];
    const s32 n = s32(u32(*reinterpret_cast<be<u32>*>(sb + 0x13c)));
    for (s32 i = n - 1; i >= 0; --i) {
        const u32 e = ent(i);
        const f32 py0 = sf(0xa0), px0 = sf(0x9c), pw0 = sf(0xa8), pz0 = sf(0xa4);
        const f32 k = ef(e, 0x5c) * ef(e, 0x60);
        engine::Vec4 p;
        cam_entity_point2(&p, e, ptr<u8>(u32(s->mode)));
        const f32 dy = std::fmaf(k, f32(p.y) - py0, py0) - f32(pos.y);
        const f32 dx = std::fmaf(k, f32(p.x) - px0, px0) - f32(pos.x);
        const f32 dz = std::fmaf(k, f32(p.z) - pz0, pz0) - f32(pos.z);
        const f32 dw = std::fmaf(k, f32(p.w) - pw0, pw0) - f32(pos.w);
        const f32 vz = std::fmaf(dw, m(14), std::fmaf(dz, m(10), std::fmaf(dx, m(2), dy * m(6))));
        const f32 nvx = -std::fmaf(dw, m(12), std::fmaf(dz, m(8), std::fmaf(dx, m(0), dy * m(4))));
        const f32 vy = std::fmaf(dw, m(13), std::fmaf(dz, m(9), std::fmaf(dx, m(1), dy * m(5))));
        const f32 ax = math::atan2_xy(nvx, -vz) / kPi * kDeg;
        const f32 ay = math::atan2_xy(-vy, -vz) / -kPi * kDeg;
        const f32 r = k * (math::atan_poly(ef(e, 0x28) / vz) / -kPi * kDeg);
        ylo[i] = ay - r;
        xlo[i] = ax - r;
        xhi[i] = ax + r;
        yhi[i] = ay + r;
        if (i != 0 && *ptr<be<u32>>(e + 0x40) == *ptr<be<u32>>(ent(i - 1) + 0x40)) continue;
        const f32 y0 = *yaw;
        const f32 ya = sf(0x84) - y0, yb = sf(0x80) - y0;
        const f32 p0 = *pitch;
        const f32 pa = p0 + sf(0x7c), pb = p0 + sf(0x78);
        if (ya > xlo[i] || yb < xhi[i]) {
            if (xhi[i] - xlo[i] > sf(0x70)) *yaw = std::fmaf((ya - xlo[i]) - (xhi[i] - yb), kHalf, y0);
            else if (ya > xlo[i]) *yaw = y0 + (ya - xlo[i]);
            else *yaw = y0 - (xhi[i] - yb);
        }
        if (pa > ylo[i] || pb < yhi[i]) {
            if (yhi[i] - ylo[i] > sf(0x74)) *pitch = std::fmaf((yhi[i] - pb) - (pa - ylo[i]), kHalf, *pitch);
            else if (pa > ylo[i]) *pitch = *pitch - (pa - ylo[i]);
            else *pitch = *pitch + (yhi[i] - pb);
        }
    }
    const f32 y0 = *yaw, p0 = *pitch;
    const f32 pa = p0 + sf(0x7c), ya = sf(0x84) - y0, pb = p0 + sf(0x78), yb = sf(0x80) - y0;
    auto out = [](f32 v) { return v > 0.0f ? v : 0.0f; };
    f32 sum = 0.0f;
    for (s32 j = 0; j < n; ++j) {
        const u32 e = ent(j);
        f32 t = out(xhi[j] - yb) + out(ya - xlo[j]);
        t = out(yhi[j] - pb) + t;
        t = out(pa - ylo[j]) + t;
        t = t * f32(double(s32(u32(*ptr<be<u32>>(e + 0x40)))));
        sum = std::fmaf(t, ef(e, 0x20), sum);
    }
    return sum;
}

// @gow2 0005ba68  the roll search's cost at t (the search state's count +0x24 goes up): the point pivot + t x dir;
// w = t + the roll's out-of-window cost (cam_roll_angles2) + 100 (0x5434ec) x how far the nearest follow entity
// (its point, +0xb8.., +0x13c of them) comes inside +0x2c along the inverse's depth row (column 2; none: 1e6),
// at least 0. Checked against the asm.
engine::Vec4* cam_roll_cost2(engine::Vec4* out, const CamCurveState2* cs, f32 t) {
    auto* s = const_cast<CamCurveState2*>(cs);
    s->zero = u32(s->zero) + 1;
    out->x = std::fmaf(t, f32(s->dir[0]), f32(s->pivot[0]));
    out->y = std::fmaf(t, f32(s->dir[1]), f32(s->pivot[1]));
    out->z = std::fmaf(t, f32(s->dir[2]), f32(s->pivot[2]));
    out->w = std::fmaf(t, f32(s->dir[3]), f32(s->pivot[3]));
    f32 pitch = 0.0f, yaw = 0.0f;
    const f32 roll = cam_roll_angles2(s, *out, &pitch, &yaw);
    f32 nearest = 1000000.0f;
    const u8* sb = reinterpret_cast<const u8*>(s);
    const s32 n = s32(u32(*reinterpret_cast<const be<u32>*>(sb + 0x13c)));
    for (s32 i = 0; i < n; ++i) {
        engine::Vec4 p;
        cam_entity_point2(&p, u32(*reinterpret_cast<const be<u32>*>(sb + 0xb8 + i * 4)), ptr<u8>(u32(s->mode)));
        const f32 a = (p.y - out->y) * f32(s->inv[6]);
        const f32 b = std::fmaf(p.x - out->x, f32(s->inv[2]), a);
        const f32 c = std::fmaf(p.z - out->z, f32(s->inv[10]), b);
        const f32 d = -std::fmaf(p.w - out->w, f32(s->inv[14]), c);
        if (nearest > d) nearest = d;
    }
    f32 in = f32(s->near_) - nearest;
    if (in < 0.0f) in = 0.0f;
    out->w = t + std::fmaf(in, f32(g_005434ec), roll);
    return out;
}

// ---------------------------------------------------------------------------------------------------------
// the follow mode of a flag-0x100 definition (GOW2's version of GOW1 cam_mode_follow 0x5b4d8)

namespace {

const f32 kPi2 = std::bit_cast<f32>(0x40490fdbu);   // GOW2's pi

f32 cosd2(f32 d) { return math::sin_cos(d / 180.0f * kPi2, 1); }
f32 elm(const engine::Mat4& m, int i) { return m.m[i]; }
V4 rowm(const engine::Mat4& m, int r) { return {elm(m, 4 * r), elm(m, 4 * r + 1), elm(m, 4 * r + 2), elm(m, 4 * r + 3)}; }
V4 negv(const V4& v) { return {-v.x, -v.y, -v.z, -v.w}; }
// d in the matrix's frame: its dot with a row (y first, then x, z, w as the PS3 code adds them)
f32 dot_rowm(const V4& d, const engine::Mat4& m, int r) {
    return d.w * elm(m, 4 * r + 3) + (d.z * elm(m, 4 * r + 2) + (d.x * elm(m, 4 * r) + d.y * elm(m, 4 * r + 1)));
}
// x kept between lo and hi the way the PS3 code tests it (lo wins a tie, then hi)
f32 clamp_lo_hi(f32 x, f32 lo, f32 hi) {
    if (lo >= x) return lo < hi ? lo : hi;
    return x >= hi ? hi : x;
}
const engine::Mat4& node_world2(engine::WorldNode* n) {
    if (s16(n->joint) == -1) return n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world;
}
// the curve segment for t: the first whose end is at or past t (the last one otherwise)
u32 curve_segment2(const engine::CameraCurve* c, f32 t) {
    const s32 n = s32(u32(c->count));
    const be<f32>* knots = c->knots.get();
    u32 i = 0;
    while (s32(i) < n - 1 && !(f32(knots[i]) >= t)) ++i;
    return i;
}
// the curve's point at t (the rational cubic of its segment)
V4 curve_point2(const engine::CameraCurve* c, f32 t) {
    const f32 t2 = t * t, t3 = t * t2;
    const engine::Mat4& s = c->segments.get()[curve_segment2(c, t)];
    const f32 w = t * elm(s, 11) + (t3 * elm(s, 3) + t2 * elm(s, 7)) + elm(s, 15);
    const f32 x = t * elm(s, 8) + (t3 * elm(s, 0) + t2 * elm(s, 4)) + elm(s, 12);
    const f32 y = t * elm(s, 9) + (t3 * elm(s, 1) + t2 * elm(s, 5)) + elm(s, 13);
    const f32 z = t * elm(s, 10) + (t3 * elm(s, 2) + t2 * elm(s, 6)) + elm(s, 14);
    const f32 k = 1.0f / w;
    return {x * k, y * k, z * k, w * k};
}
f32 curve_total(const engine::CameraCurve* c) { return c->knots.get()[u32(c->count) - 1]; }

// the search state for a 0x1800000 / 0x400000 search: the point's screen angles, the definition's flags, the camera
// matrix's inverse, the curve and the pivot
void curve_state_fill2(CamCurveState2& cs, const u8* d, f32 p_hi, f32 p_lo, f32 y_hi, f32 y_lo, u32 roll,
                       const engine::Mat4* x, u32 curve, const V4& p) {
    cs.p_hi = p_hi;
    cs.zero = 0u;
    cs.p_lo = p_lo;
    cs.y_hi = y_hi;
    cs.y_lo = y_lo;
    cs.pitch_span = p_hi - p_lo;
    cs.yaw_span = y_hi - y_lo;
    const u32 flags = *reinterpret_cast<const be<u32>*>(d + 8);
    cs.no_800000 = (flags & 0x800000) ? 0u : 1u;
    cs.no_1000000 = (flags & 0x1000000) ? 0u : 1u;
    cs.d60 = f32(*reinterpret_cast<const be<f32>*>(d + 0x60));
    cs.roll = roll;
    engine::Mat4 inv;
    render::mat4_inverse_rigid(&inv, x);
    for (int i = 0; i < 16; ++i) cs.inv[i] = inv.m[i];
    cs.curve = curve;
    cs.pivot[0] = p.x;
    cs.pivot[1] = p.y;
    cs.pivot[2] = p.z;
    cs.pivot[3] = p.w;
}

}  // namespace

// @gow2 0005e17c  the follow camera of a flag-0x100 definition d (the record's +0x10): the point kept on screen (the
// definition's view limits as fractions of the half view; with flag 0x400000, the roll, the point is kept straight
// ahead instead), the pivot ahead of the camera at its old horizontal distance, the angles each axis takes (mode 0: as
// turned, 1: the volume's, 2/3: from the target to the pivot; 0 and 4: the right stick, the pitch kept within +-90),
// the distance (the pivot's follow factor, capped) and the camera kept within the volume's pitch / yaw range. Along
// the definition's curve (+0x50, mode 3) the target is the curve's point at a parameter that follows the searched one
// (+0x54; its last step +0x88 at least 0.0005 and at most a quarter segment; while +0x8c counts down the found one is
// taken as is); flags 0x1800000 search with the state 0x5773a4. With 0x400000 the distance comes from a search too
// and the camera is turned by the angles 0x5b50c finds.
void cam_mode_follow2(u8* m) {
    CamLook& L = *reinterpret_cast<CamLook*>(m + 0x90);
    engine::Mat4* X = mat_at(m, 8);
    u8* d = p8(w32(p8(w32(m, 0x4c)), 0x1c)) + 0x10;
    auto prm = [d](u32 off) { return f32(f32at(d, off)); };

    f32 hd = f32(L.dist) * (cosd2(L.tyaw) * cosd2(L.tpitch));   // the old horizontal distance
    const f32 half = f32(f32at(m, 0xc0)) * 0.5f;
    L.roll = 0.0f;
    const u32 flags = w32(d, 8);
    const u32 roll_on = flags & 0x400000;

    // the point's limits on screen as angles
    const f32 cs = math::sin_cos(half, 1);
    const f32 tn = math::sin_cos(half, 0) / cs;
    const f32 tv = tn * 0.75f;
    const f32 p_hi = math::atan_poly(tv * prm(0x2c)) / kPi2 * 180.0f;
    f32 p_lo = math::atan_poly(tv * prm(0x30)) / kPi2 * 180.0f;
    const f32 y_hi = math::atan_poly(tn * prm(0x34)) / kPi2 * -180.0f;
    f32 y_lo = math::atan_poly(tn * prm(0x38)) / kPi2 * -180.0f;
    if (!(p_hi >= p_lo)) p_lo = p_hi;
    if (!(y_hi >= y_lo)) y_lo = y_hi;

    {
        const engine::Mat4& x = *X;
        const V4 dp = {f32(L.point[0]) - elm(x, 12), f32(L.point[1]) - elm(x, 13), f32(L.point[2]) - elm(x, 14),
                       f32(L.point[3]) - elm(x, 15)};
        const V4 c = {dot_rowm(dp, x, 0), dot_rowm(dp, x, 1), dot_rowm(dp, x, 2), dot_rowm(dp, x, 3)};
        L.dist = std::sqrt(c.z * c.z + (c.x * c.x + c.y * c.y));
        if (!roll_on) {
            f32 ty, tp;
            cam_dir_angles(c, ty, tp);
            L.tyaw = ty;
            L.tpitch = tp;
            const f32 p = L.tpitch, y = L.tyaw;
            if (!(p_lo <= p) || p_hi < p || y_lo > y || !(y_hi >= y)) {
                L.tpitch = clamp_lo_hi(p, p_lo, p_hi);
                L.tyaw = clamp_lo_hi(y, y_lo, y_hi);
                cam_look_to_mat(X, &L);
            }
        } else if (f32(L.tyaw) != 0.0f || f32(L.tpitch) != 0.0f) {
            // the roll keeps the point straight ahead
            L.tyaw = 0.0f;
            L.tpitch = 0.0f;
            cam_look_to_mat(X, &L);
        }
    }
    CamCurveState2& st = g_cam_curve2;
    st.mode = addr_of(m);
    for (int i = 0; i < 4; ++i) st.point[i] = f32(L.point[i]);

    const s16 pm = h16(d, 0xc);
    const u16 ym = u16(h16(d, 0xe));
    const bool any3 = pm == 3 || ym == 3;
    const bool any2 = pm == 2 || ym == 2;
    const bool any1 = pm == 1 || ym == 1;
    const bool any0 = pm == 0 || ym == 0;
    const bool limited = prm(0x28) < 180.0f || prm(0x24) < 90.0f;

    // the pivot: ahead of the camera at its horizontal distance
    const f32 hd2 = f32(L.dist) * (cosd2(L.tyaw) * cosd2(L.tpitch));
    const V4 r1 = rowm(*X, 1), r2 = rowm(*X, 2), r3 = rowm(*X, 3);
    const V4 P = {r3.x - hd2 * r2.x, r3.y - hd2 * r2.y, r3.z - hd2 * r2.z, r3.w - hd2 * r2.w};
    const engine::Mat4& Vw = node_world2(reinterpret_cast<engine::WorldNode*>(p8(w32(m, 0x4c))));
    const bool reset = p8(u32(g_follow_vols2.state))[0] != 0;
    f32 yaw_b = 0.0f, pitch_b = 0.0f;
    if (any1 || limited || reset) cam_dir_angles_up(negv(rowm(Vw, 2)), rowm(Vw, 1), yaw_b, pitch_b);   // the volume

    V4 T = rowm(Vw, 3);
    const u32 curve_addr = w32(m, 0x50);
    if (curve_addr && any3) {
        const auto* curve = ptr<engine::CameraCurve>(curve_addr);
        f32 v = f32at(m, 0x88);
        const f32 t0 = f32at(m, 0x54);
        if (!(v >= 0.0005f) && v > -0.0005f) v = v < 0.0f ? -0.0005f : 0.0005f;
        const f32 total = curve_total(curve);
        const f32 lim = total / (f32(s32(u32(curve->count))) * 4.0f);
        if (!(v > -lim)) v = -lim;
        if (!(v < lim)) v = lim;
        engine::Vec4 out;
        if (flags & 0x1800000) {
            curve_state_fill2(st, d, p_hi, p_lo, y_hi, y_lo, roll_on, X, curve_addr, P);
            st.hd = hd;
            cam_curve_lists2(&st);
            const auto* c2 = ptr<engine::CameraCurve>(w32(m, 0x50));
            const u32 looped = u32(c2->_04) & 1;
            if (!looped) {
                // past an end: the step turned back (half a unit)
                const f32 s = v + t0;
                if (s < 0.0f || !(curve_total(c2) >= s)) v = v < 0.0f ? 0.5f : f32(-s32(v > 0.0f)) * 0.5f;
            }
            curve_near_state2(&out, &st, t0, curve_total(c2), v, 0.0015f, looped);
        } else {
            CurveArgs2 a;
            for (int i = 0; i < 4; ++i) a.pivot[i] = (&P.x)[i];
            a.curve = curve_addr;
            a.near_ = prm(0x18) * 16.0f;
            a.far_ = prm(0x14) * 16.0f;
            const u32 looped = u32(curve->_04) & 1;
            if (!limited) {
                curve_near_range2(&out, &a, t0, total, v, 0.0015f, looped);
            } else {
                const u32 f = w32(d, 8);
                a.pitch_lo = pitch_b - prm(0x24);
                a.pitch_hi = pitch_b + prm(0x24);
                a.yaw_lo = yaw_b - prm(0x28);
                a.yaw_hi = yaw_b + prm(0x28);
                a.tangent = f & 0x400;
                if (f & 0x200)
                    curve_near_limits2(&out, &a, t0, total, v, 0.0015f, looped);
                else
                    curve_near_clamped2(&out, &a, t0, total, v, 0.0015f, looped);
            }
        }
        const f32 found = out.w;
        const auto* c = ptr<engine::CameraCurve>(w32(m, 0x50));
        const f32 tot = curve_total(c);
        const bool looped = u32(c->_04) & 1;
        f32 t;
        if (const u32 hold = w32(m, 0x8c)) {
            t = found;
            w32(m, 0x8c) = hold - 1;
        } else {
            f32 delta = found - t0;
            if (looped) {
                // a looped curve the short way round
                const f32 ad = std::fabs(delta);
                if (!(tot * 0.5f >= ad)) delta = delta <= 0.0f ? tot - ad : ad - tot;
                t = delta * (1.0f - prm(0x3c)) + t0;
                if (t < 0.0f) t += tot;
                if (t > tot) t -= tot;
            } else {
                t = delta * (1.0f - prm(0x3c)) + t0;
            }
        }
        const f32 step = found - t;
        f32at(m, 0x88) = step;
        if (looped) {
            const f32 as = std::fabs(step);
            if (!(tot * 0.5f >= as)) f32at(m, 0x88) = step <= 0.0f ? tot - as : as - tot;
        }
        f32at(m, 0x54) = t;
        T = curve_point2(c, t);
    }

    const f32 follow = prm(0x10);
    const V4 D = {P.x - T.x, P.y - T.y, P.z - T.z, P.w - T.w};
    const V4 Dn = follow < 0.0f ? negv(D) : D;
    f32 yaw_a = 0.0f, pitch_a = 0.0f, yaw_c = 0.0f, pitch_c = 0.0f;
    if (any2 || any3) cam_dir_angles_up(Dn, r1, yaw_a, pitch_a);   // from the target to the pivot
    if (any0) {
        if (!reset) {
            cam_dir_angles_up({P.x - r3.x, P.y - r3.y, P.z - r3.z, P.w - r3.w}, r1, yaw_c, pitch_c);   // as turned
        } else {
            yaw_c = yaw_b;
            pitch_c = pitch_b;
        }
    }
    if (pm == 1)
        L.pitch = pitch_b;
    else if (pm == 0)
        L.pitch = pitch_c;
    else if (pm == 2 || pm == 3)
        L.pitch = pitch_a;
    const s16 ys = s16(ym);
    if (ys == 1)
        L.yaw = yaw_b;
    else if (ys == 0)
        L.yaw = yaw_c;
    else if (ys == 2 || ys == 3)
        L.yaw = yaw_a;
    if (static const bool el = std::getenv("GOWC_RAILLOG") != nullptr; el && ys == 3) {   // (n1 test aid: the rail camera's search)
        static u32 n = 0;
        if (++n % 20 == 0)
            std::fprintf(stderr, "[rail] t %.3f step %.4f T %.1f %.1f %.1f P %.1f %.1f %.1f cam %.1f %.1f %.1f yaw a %.1f b %.1f pitch a %.1f b %.1f\n",
                         f32(f32at(m, 0x54)), f32(f32at(m, 0x88)), T.x, T.y, T.z, P.x, P.y, P.z, r3.x, r3.y, r3.z, yaw_a, yaw_b, pitch_a, pitch_b);
    }

    // the right stick on the free axes (the state's +4 input mode: 0 zoom, 1 pitch, 2 both, 3 none; not while its +2
    // is set); the pitch then stays within +-90
    const bool pfree = pm == 0 || pm == 4;
    const bool yfree = ys == 0 || ys == 4;
    if (pfree || yfree) {
        f32 dp = 0.0f, dz = 0.0f, dy = 0.0f;
        u8* fs = p8(u32(g_follow_vols2.state));
        const u16 held = u16(h16(fs, 2));
        const s16 input = h16(fs, 4);
        if (held == 0 && input != 3) {
            const f32 frames = f32(g_0056baec) * 60.0f;
            const f32 sx = *reinterpret_cast<be<f32>*>(g_00822544 + 0x70);
            const f32 sy = *reinterpret_cast<be<f32>*>(g_00822544 + 0x74);
            if (pfree) {
                if (input == 0) {
                    dz = frames * (sy * f32(g_cam_stick_zoom_speed2));
                } else if (input == 2) {
                    dz = frames * (sy * f32(g_cam_stick_zoom_speed2));
                    dp = frames * (sy * f32(g_cam_stick_pitch_speed2));
                } else if (input == 1) {
                    dp = frames * (-sy * f32(g_cam_stick_pitch_speed2));
                }
            } else {
                dz = frames * (sy * f32(g_cam_stick_zoom_speed2));
            }
            if (yfree) dy = frames * (sx * f32(g_cam_stick_yaw_speed2));
        }
        f32 p = dp + f32(L.pitch);
        if (!(p > -90.0f))
            p = -90.0f;
        else if (!(p < 90.0f))
            p = 90.0f;
        hd = hd + dz;
        L.pitch = p;
        L.yaw = dy + f32(L.yaw);
    }

    // the distance
    const f32 ex = T.x - P.x, ey = T.y - P.y, ez = T.z - P.z;
    const f32 len = std::sqrt(ez * ez + (ex * ex + ey * ey));
    f32 dist = hd;
    if (roll_on) {
        curve_state_fill2(st, d, p_hi, p_lo, y_hi, y_lo, roll_on, X, w32(m, 0x50), P);
        cam_curve_lists2(&st);
        st.zero = 0u;
        st.dir[0] = ex / len;
        st.dir[2] = ez / len;
        st.dir[3] = (T.w - P.w) / len;
        st.dir[1] = ey / len;
        st.near_ = prm(0x18) * 16.0f;
        engine::Vec4 out;
        curve_near_roll2(&out, &st, hd, len, 0.5f, 0.01f, 0);
        dist = out.w;
    } else if (any2) {
        f32 keep = len * (1.0f - follow);
        if (!any3) {
            const f32 mx = prm(0x14) * 16.0f;
            if (!(keep < mx)) keep = mx;
            const f32 mn = prm(0x18) * 16.0f;
            if (!(keep > mn)) keep = mn;
        }
        dist = len - keep;
    } else if (any3) {
        dist = len - len * (1.0f - follow);
    }
    if (prm(0x10) < 0.0f) {
        const f32 lo = prm(0x1c) * -16.0f;
        if (!(dist > lo)) dist = lo;
        const f32 hi = prm(0x20) * -16.0f;
        if (!(dist < hi)) dist = hi;
    } else {
        const f32 mx = prm(0x1c) * 16.0f;
        if (!(dist < mx)) dist = mx;
        const f32 mn = prm(0x20) * 16.0f;
        if (!(dist > mn)) dist = mn;
    }
    dist = std::fabs(dist);

    if (!limited) {
        L.dist = dist / (cosd2(L.tpitch) * cosd2(L.tyaw));
    } else if (!(w32(m, 0x50) && any3 && (u32(w32(d, 8)) & 0x400))) {
        // within the volume's pitch / yaw range
        L.dist = dist;
        engine::Mat4 tmp;
        cam_look_to_mat(&tmp, &L);
        const f32 lo = pitch_b - prm(0x24), hi = pitch_b + prm(0x24);
        f32 pc = L.pitch;
        const V4 keep = rowm(tmp, 3);
        if (!(lo < pc)) pc = lo;
        if (!(pc < hi)) pc = hi;
        const f32 yc = cam_angle_clamp(L.yaw, yaw_b - prm(0x28), yaw_b + prm(0x28));
        engine::mat_from_angles(pc / 180.0f * kPi2, yc / 180.0f * kPi2, 0.0f, &tmp);
        tmp.m[12] = keep.x;
        tmp.m[13] = keep.y;
        tmp.m[14] = keep.z;
        tmp.m[15] = keep.w;
        cam_look_from_mat(&tmp, &L);
    } else {
        // along the curve: the range is taken in the frame of the curve's tangent
        L.dist = dist;
        const auto* curve = ptr<engine::CameraCurve>(w32(m, 0x50));
        const f32 t = f32at(m, 0x54);
        const f32 t2 = t + t;
        const f32 t3 = t * (t * 3.0f);
        const engine::Mat4& S = curve->segments.get()[curve_segment2(curve, t)];
        const f32 zero = 0.0f;
        const f32 gx = elm(S, 12) * zero + ((t3 * elm(S, 0) + t2 * elm(S, 4)) + elm(S, 8));
        const f32 gy = elm(S, 13) * zero + ((t3 * elm(S, 1) + t2 * elm(S, 5)) + elm(S, 9));
        const f32 gz = elm(S, 14) * zero + ((t3 * elm(S, 2) + t2 * elm(S, 6)) + elm(S, 10));
        const f32 gw = elm(S, 15) * zero + ((t3 * elm(S, 3) + t2 * elm(S, 7)) + elm(S, 11));
        engine::Mat4 tmp;
        cam_look_to_mat(&tmp, &L);
        // n: the tangent, s: up x tangent, u: n x s (all normalized when not zero)
        f32 nx = gx, ny = gy, nz = gz;
        if (const f32 l = std::sqrt(gz * gz + (gx * gx + gy * gy)); l != zero) {
            const f32 k = 1.0f / l;
            nz = gz * k;
            nx = gx * k;
            ny = gy * k;
        }
        f32 sx = gz - gy * zero, sy = gx * zero - gz * zero, sz = gy * zero - gx;
        if (const f32 l = std::sqrt(sz * sz + (sx * sx + sy * sy)); l != zero) {
            const f32 k = 1.0f / l;
            sz = sz * k;
            sx = sx * k;
            sy = sy * k;
        }
        f32 uy = sx * nz - sz * nx, ux = sz * ny - sy * nz, uz = sy * nx - sx * ny;
        if (const f32 l = std::sqrt(uz * uz + (ux * ux + uy * uy)); l != zero) {
            const f32 k = 1.0f / l;
            uz = uz * k;
            ux = ux * k;
            uy = uy * k;
        }
        const f32 fx = -elm(tmp, 8), fy = -elm(tmp, 9), fz = -elm(tmp, 10), fw = -elm(tmp, 11);
        const V4 a = {(fz * sz + (fx * sx + fy * sy)) + fw * zero, fw * zero + (fz * uz + (fx * ux + fy * uy)),
                      gw * fw + (fz * nz + (fx * nx + fy * ny)), fw + (fz * zero + (fx * zero + fy * zero))};
        f32 yaw_s, pitch_s;
        cam_dir_angles(a, yaw_s, pitch_s);
        const f32 lo = pitch_b - prm(0x24), hi = pitch_b + prm(0x24);
        f32 pc = pitch_s;
        if (!(lo < pc)) pc = lo;
        if (!(pc < hi)) pc = hi;
        const f32 yc = cam_angle_clamp(yaw_s, yaw_b - prm(0x28), yaw_b + prm(0x28));
        V4 dir;
        cam_angles_dir(yc, pc, &dir);
        const f32 bx = -dir.x, by = -dir.y, bz = -dir.z, bw = -dir.w;
        // back to the world: the camera's new z row, then x = up x z, y = z x x
        const f32 wx = (bz * nx + (bx * sx + by * ux)) + bw * zero;
        const f32 wy = bw * zero + (bz * ny + (bx * sy + by * uy));
        const f32 wz = bw * zero + (bz * nz + (bx * sz + by * uz));
        const f32 ww = bw + (gw * bz + (bx * zero + by * zero));
        f32 r0x = wz - wy * zero, r0y = wx * zero - wz * zero, r0z = wy * zero - wx;
        if (const f32 l = std::sqrt(r0z * r0z + (r0x * r0x + r0y * r0y)); l != zero) {
            const f32 k = 1.0f / l;
            r0z = r0z * k;
            r0x = r0x * k;
            r0y = r0y * k;
        }
        tmp.m[8] = wx;
        tmp.m[9] = wy;
        tmp.m[10] = wz;
        tmp.m[11] = ww;
        tmp.m[0] = r0x;
        tmp.m[1] = r0y;
        tmp.m[2] = r0z;
        tmp.m[3] = 0.0f;
        tmp.m[4] = r0z * wy - r0y * wz;
        tmp.m[5] = r0x * wz - r0z * wx;
        tmp.m[6] = r0y * wx - r0x * wy;
        tmp.m[7] = 0.0f;
        cam_look_from_mat(&tmp, &L);
    }
    cam_look_to_mat(X, &L);
    if (!roll_on) return;

    // the roll: the camera turned by the angles 0x5b50c finds for its place
    engine::Mat4 inv;
    render::mat4_inverse_rigid(&inv, X);
    for (int i = 0; i < 16; ++i) st.inv[i] = inv.m[i];
    f32 rp = 0.0f, ry = 0.0f;
    cam_roll_angles2(&st, engine::Vec4{elm(*X, 12), elm(*X, 13), elm(*X, 14), elm(*X, 15)}, &rp, &ry);
    engine::Mat4 r;
    cam_mat_from_angles(rp, -ry, 0.0f, &r);
    engine::Mat4 out;
    render::mat4_mul(&out, &r, X);
    *X = out;
    cam_look_from_mat(X, &L);
    L.roll = 0.0f;
    cam_look_to_mat(X, &L);
}

// @gow2 0005dad0  the followed point's height for a mode (+0x5c state, +0x60 the drop, +0x64 the height held): the
// point `p` lowered by the drop. While the hero's creature (+0x168) is off the ground (0x104c without 0x40) and the
// definition flags say so (0x800, or 0x4000 with the creature's +0x16c 0x01000000), the height `kept` had is held
// (state 1) and the drop follows the point down from it (never below 0), until the creature leaves the 0x01000000 state
// (no 0x4000): state 2, the drop eases out by 0.95 a frame. Otherwise the drop is taken once more (state 0 after a
// hold) or eases out by 0.9 a frame.
void cam_point_height2(engine::Vec4* out, u8* m, engine::Vec4 p, engine::Vec4 kept, u32 flags) {
    u8* c = p8(w32(p8(u32(g_00577968)), 4));
    const u32 cf = w32(c, 0x168);
    const f32 py = p.y;
    auto drop_to_hold = [&]() {
        f32 d = py - f32(f32at(m, 0x64));
        if (d < 0.0f) d = 0.0f;
        f32at(m, 0x60) = d;
        return d;
    };
    f32 drop = 0.0f;
    bool held = false;
    if ((cf & 0x104c) && !(cf & 0x40)) {
        if (flags & 0x800) held = true;
        else if ((flags & 0x4000) && (u32(w32(c, 0x16c)) & 0x01000000u)) held = true;
    }
    if (held) {
        s32 st = s32(u32(w32(m, 0x5c)));
        if (st == 0) {
            f32at(m, 0x64) = f32(kept.y);
            w32(m, 0x5c) = 1u;
            st = 1;
        }
        if (st == 1) {
            if ((u32(w32(c, 0x16c)) & 0x01000000u) && !(flags & 0x4000)) {
                f32at(m, 0x64) = f32(kept.y);
                w32(m, 0x5c) = 2u;
                st = 2;
            } else {
                drop = drop_to_hold();
            }
        }
        if (st == 2) {
            drop = f32(f32at(m, 0x60)) * engine::pc_decay2(0.95f);
            f32at(m, 0x60) = drop;
        } else if (st != 1) {
            drop = f32at(m, 0x60);
        }
    } else if (u32(w32(m, 0x5c)) != 0) {
        drop = drop_to_hold();
        w32(m, 0x5c) = 0u;
    } else {
        drop = f32(f32at(m, 0x60)) * engine::pc_decay2(0.9f);
        f32at(m, 0x60) = drop;
    }
    out->w = f32(p.w);
    out->z = f32(p.z);
    out->x = f32(p.x);
    out->y = py - drop;
}

// @gow2 0005fd60  a mode's frame: the followed entity's point kept again (as cam_mode_start2); the point looked at
// found again (+0xc0 the definition's +0xf8); the matrix (+8) and look (+0x90): "PegCamera01" and "PegProjCam"
// definitions run their own (0x123b2c / 0x122e8c); flag 0x100 ones 0x5e17c; others take the definition's matrix as
// the camera and their look from it. +0xc8: the camera's distance from the point x (1 - the definition's +0x50, or
// the camera table's +0x24 without flag 0x100000) / 16, capped at the table's +0x20 (not with flag 0x80000)
void cam_mode_frame2(u8* m) {
    u8* d = p8(w32(m, 0x4c));
    if (!d) return;
    u8* d10 = p8(w32(d, 0x1c)) + 0x10;
    const u32 flags = w32(d10, 8);
    if (g_00577968) {
        engine::Vec4 q;
        cam_entity_point2(&q, g_0057795c, nullptr);
        engine::Vec4 r;
        cam_point_height2(&r, m, q, *reinterpret_cast<engine::Vec4*>(m + 0x78), u32(w32(d10, 8)));
        std::memcpy(m + 0x68, &r, 0x10);
        std::memcpy(m + 0x78, &q, 0x10);
        d = p8(w32(m, 0x4c));
    }
    if (!(flags & 0x100) && (flags & 0x40000)) {
        auto* node = reinterpret_cast<engine::WorldNode*>(d);
        const engine::Mat4* wm = &node->local;
        if (s16(node->joint) != -1) {
            if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
            wm = &node->world;
        }
        const f32 oy = f32(f32at(d10, 0x58)) * 16.0f;
        const f32 ox = f32(f32at(d10, 0x54)) * 16.0f;
        const f32 oz = f32(f32at(d10, 0x5c)) * 16.0f;
        for (int c = 0; c < 4; ++c) {
            const f32 v = std::fmaf(oz, wm->m[8 + c], std::fmaf(ox, wm->m[c], oy * wm->m[4 + c]));
            f32at(m, 0x90 + 4 * c) = v + f32(wm->m[12 + c]);
        }
    } else if (u32(w32(p8(w32(d, 0x1c)), 0x18)) & 0x10000) {
        engine::Vec4 t;
        follow_list_point2(&t, g_005774f0, 1, m);
        std::memcpy(m + 0x90, &t, 0x10);
    } else if (g_00577968) {
        engine::Vec4 t;
        cam_entity_point2(&t, g_0057795c, m);
        std::memcpy(m + 0x90, &t, 0x10);
    }
    d = p8(w32(m, 0x4c));
    u8* rec = p8(w32(d, 0x1c));
    f32at(m, 0xc0) = f32(f32at(d, 0xf8));
    const char* name = reinterpret_cast<const char*>(rec + 0x78);
    if (sdk::stricmp(name, "PegCamera01") == 0) {
        peg_camera01_c11(d, m + 0x90, m + 8);
    } else if (sdk::stricmp(name, "PegProjCam") == 0) {
        peg_proj_cam_c10(d, m + 0x90, m + 8);
    } else if (u32(w32(rec, 0x18)) & 0x100) {
        cam_mode_follow2(m);
    } else {
        auto* node = reinterpret_cast<engine::WorldNode*>(d);
        const engine::Mat4* wm = &node->local;
        if (s16(node->joint) != -1) {
            if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
            wm = &node->world;
        }
        *mat_at(m, 8) = *wm;
        cam_look_from_mat(mat_at(m, 8), reinterpret_cast<CamLook*>(m + 0x90));
    }
    u8* r10 = p8(w32(p8(w32(m, 0x4c)), 0x1c)) + 0x10;
    const u32 f2 = w32(r10, 8);
    const f32 k = (f2 & 0x100000) ? f32(f32at(r10, 0x40)) : f32(f32at(p8(g_00821e50), 0x24));
    const f32 dy = f32(f32at(m, 0x3c)) - f32(f32at(m, 0x94));
    const f32 dx = f32(f32at(m, 0x38)) - f32(f32at(m, 0x90));
    const f32 dz = f32(f32at(m, 0x40)) - f32(f32at(m, 0x98));
    f32 v = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) * (1.0f - k) * 0.0625f;
    if (!(f2 & 0x80000)) {
        const f32 cap = f32at(p8(g_00821e50), 0x20);
        if (!(v < cap)) v = cap;
    }
    f32at(m, 0xc8) = v;
}

// ---------------------------------------------------------------------------------------------------------
// the curve parameter a new mode starts at (GOW2 only): the curve sampled, the camera put at each sample, the best
// sample taken

namespace {

// the curve's point at t (its rational cubic; the PS3 code's fused adds)
V4 curve_point_fma2(const engine::CameraCurve* c, f32 t) {
    const engine::Mat4& s = c->segments.get()[curve_segment2(c, t)];
    const f32 t2 = t * t, t3 = t * t2;
    const f32 w = std::fmaf(t, elm(s, 11), std::fmaf(t3, elm(s, 3), t2 * elm(s, 7))) + elm(s, 15);
    const f32 x = std::fmaf(t, elm(s, 8), std::fmaf(t3, elm(s, 0), t2 * elm(s, 4))) + elm(s, 12);
    const f32 y = std::fmaf(t, elm(s, 9), std::fmaf(t3, elm(s, 1), t2 * elm(s, 5))) + elm(s, 13);
    const f32 z = std::fmaf(t, elm(s, 10), std::fmaf(t3, elm(s, 2), t2 * elm(s, 6))) + elm(s, 14);
    const f32 k = 1.0f / w;
    return {x * k, y * k, z * k, w * k};
}

// the distance cost of d: how far it lies inside near or past far
f32 curve_range_cost2(const CurveArgs2* a, f32 d) {
    if (d < f32(a->near_)) return f32(a->near_) - d;
    const f32 r = d - f32(a->far_);
    return r >= 0.0f ? r : 0.0f;
}

// v normalized when it has a length (x, y, z)
void norm3(f32& x, f32& y, f32& z) {
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        x *= k;
        y *= k;
        z *= k;
    }
}

}  // namespace

// @gow2 0005c2f8  a curve sample's cost without view limits: out.xyz the curve's point at t, out.w how far the
// pivot's distance from it lies outside the range
engine::Vec4* curve_cost_range2(engine::Vec4* out, const CurveArgs2* a, f32 t) {
    const V4 p = curve_point_fma2(ptr<engine::CameraCurve>(u32(a->curve)), t);
    out->x = p.x;
    out->y = p.y;
    out->z = p.z;
    out->w = p.w;
    const f32 dy = f32(a->pivot[1]) - p.y, dx = f32(a->pivot[0]) - p.x, dz = f32(a->pivot[2]) - p.z;
    out->w = curve_range_cost2(a, std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))));
    return out;
}

// @gow2 0005c4ac  (GOW1 curve_score_limits 0x59ce8's form, 100 for 1000) a curve sample's cost with view limits:
// out.xyz the curve's point at t; out.w the larger of the distance cost and 100 x how far the pivot's direction from
// the point lies outside the pitch / yaw range, in the frame of the curve's tangent (flag +0x2c; else straight +z)
engine::Vec4* curve_cost_limits2(engine::Vec4* out, const CurveArgs2* a, f32 t) {
    const auto* c = ptr<engine::CameraCurve>(u32(a->curve));
    f32 tx = 0.0f, ty = 0.0f, tz = 1.0f, tw = 0.0f;
    if (u32(a->tangent)) {
        // the numerator's derivative (the PS3 code adds each last row's word times 0)
        const engine::Mat4& s = c->segments.get()[curve_segment2(c, t)];
        const f32 t2x = t + t, t23 = t * (t * 3.0f);
        tw = std::fmaf(elm(s, 15), 0.0f, std::fmaf(t23, elm(s, 3), t2x * elm(s, 7)) + elm(s, 11));
        tx = std::fmaf(elm(s, 12), 0.0f, std::fmaf(t23, elm(s, 0), t2x * elm(s, 4)) + elm(s, 8));
        ty = std::fmaf(elm(s, 13), 0.0f, std::fmaf(t23, elm(s, 1), t2x * elm(s, 5)) + elm(s, 9));
        tz = std::fmaf(elm(s, 14), 0.0f, std::fmaf(t23, elm(s, 2), t2x * elm(s, 6)) + elm(s, 10));
    }
    const V4 p = curve_point_fma2(c, t);
    out->x = p.x;
    out->y = p.y;
    out->z = p.z;
    out->w = p.w;
    const f32 dy = f32(a->pivot[1]) - p.y, dx = f32(a->pivot[0]) - p.x, dz = f32(a->pivot[2]) - p.z;
    const f32 dw = f32(a->pivot[3]) - p.w;
    const f32 range = curve_range_cost2(a, std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))));
    // the frame: n the tangent, s = up x n, u = n x s (each normalized when it has a length)
    f32 nx = tx, ny = ty, nz = tz;
    norm3(nx, ny, nz);
    f32 sx = tz - ty * 0.0f, sy = std::fmaf(tx, 0.0f, -(tz * 0.0f)), sz = ty * 0.0f - tx;
    norm3(sx, sy, sz);
    f32 ux = std::fmaf(sz, ny, -(sy * nz)), uy = std::fmaf(sx, nz, -(sz * nx)), uz = std::fmaf(sy, nx, -(sx * ny));
    norm3(ux, uy, uz);
    const f32 along = std::fmaf(tw, dw, std::fmaf(dz, nz, std::fmaf(dx, nx, dy * ny)));
    const f32 side = std::fmaf(dz, sz, std::fmaf(dx, sx, dy * sy)) + dw * 0.0f;
    const f32 up = dw * 0.0f + std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
    const f32 pitch = math::atan2_xy(up, std::sqrt(std::fmaf(side, side, along * along))) / kPi2 * 180.0f;
    const f32 yaw = math::atan2_xy(-side, -along) / kPi2 * 180.0f;
    const f32 ey = cam_angle_excess(yaw, a->yaw_lo, a->yaw_hi);
    f32 ep;
    if (pitch < f32(a->pitch_lo)) {
        ep = f32(a->pitch_lo) - pitch;
    } else {
        ep = pitch - f32(a->pitch_hi);
        if (!(ep > 0.0f)) ep = 0.0f;
    }
    const f32 s = (ep + ey) * 100.0f;
    out->w = range > s ? range : s;
    return out;
}

// @gow2 0005c9b8  a curve sample's cost with the view clamped: out.xyz the curve's point at t; out.w the distance
// cost of the pivot's offset projected on its direction clamped into the pitch / yaw range (in the frame of the
// curve's tangent, flag +0x2c; else straight +z)
engine::Vec4* curve_cost_clamped2(engine::Vec4* out, const CurveArgs2* a, f32 t) {
    const auto* c = ptr<engine::CameraCurve>(u32(a->curve));
    f32 tx = 0.0f, ty = 0.0f, tz = 1.0f, tw = 0.0f;
    if (u32(a->tangent)) {
        const engine::Mat4& s = c->segments.get()[curve_segment2(c, t)];
        const f32 t2x = t + t, t23 = t * (t * 3.0f);
        tw = std::fmaf(elm(s, 15), 0.0f, std::fmaf(t23, elm(s, 3), t2x * elm(s, 7)) + elm(s, 11));
        tx = std::fmaf(elm(s, 12), 0.0f, std::fmaf(t23, elm(s, 0), t2x * elm(s, 4)) + elm(s, 8));
        ty = std::fmaf(elm(s, 13), 0.0f, std::fmaf(t23, elm(s, 1), t2x * elm(s, 5)) + elm(s, 9));
        tz = std::fmaf(elm(s, 14), 0.0f, std::fmaf(t23, elm(s, 2), t2x * elm(s, 6)) + elm(s, 10));
    }
    const V4 p = curve_point_fma2(c, t);
    out->x = p.x;
    out->y = p.y;
    out->z = p.z;
    out->w = p.w;
    const f32 dy = f32(a->pivot[1]) - p.y, dx = f32(a->pivot[0]) - p.x, dz = f32(a->pivot[2]) - p.z;
    const f32 dw = f32(a->pivot[3]) - p.w;
    f32 nx = tx, ny = ty, nz = tz;
    norm3(nx, ny, nz);
    f32 sx = tz - ty * 0.0f, sy = std::fmaf(tx, 0.0f, -(tz * 0.0f)), sz = ty * 0.0f - tx;
    norm3(sx, sy, sz);
    f32 ux = std::fmaf(sz, ny, -(sy * nz)), uy = std::fmaf(sx, nz, -(sz * nx)), uz = std::fmaf(sy, nx, -(sx * ny));
    norm3(ux, uy, uz);
    const f32 along = std::fmaf(tw, dw, std::fmaf(dz, nz, std::fmaf(dx, nx, dy * ny)));
    const f32 side = std::fmaf(dz, sz, std::fmaf(dx, sx, dy * sy)) + dw * 0.0f;
    const f32 up = dw * 0.0f + std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
    f32 pitch = math::atan2_xy(up, std::sqrt(std::fmaf(side, side, along * along))) / kPi2 * 180.0f;
    const f32 yaw = math::atan2_xy(-side, -along) / kPi2 * 180.0f;
    if (!(pitch > f32(a->pitch_lo))) pitch = f32(a->pitch_lo);
    if (!(pitch < f32(a->pitch_hi))) pitch = f32(a->pitch_hi);
    V4 dir;
    cam_angles_dir(cam_angle_clamp(yaw, a->yaw_lo, a->yaw_hi), pitch, &dir);
    // the clamped direction in the world (rows s, u, n), the offset projected on it
    const f32 wx = std::fmaf(nx, dir.z, std::fmaf(sx, dir.x, ux * dir.y)) + dir.w * 0.0f;
    const f32 wy = std::fmaf(ny, dir.z, std::fmaf(sy, dir.x, uy * dir.y)) + dir.w * 0.0f;
    const f32 wz = std::fmaf(nz, dir.z, std::fmaf(sz, dir.x, uz * dir.y)) + dir.w * 0.0f;
    const f32 proj = std::fmaf(dz, wz, std::fmaf(dx, wx, dy * wy));
    out->w = curve_range_cost2(a, proj);
    return out;
}

// @gow2 0005cf8c  the camera for the curve's parameter t: from the curve's point toward `look` (its distance times the
// cosines of the angles a and b), turned by b (about x) and a (about y) in the frame whose +z faces the look point;
// kept as the arguments' pivot and returned in out
engine::Vec4* curve_camera_at2(engine::Vec4* out, CurveArgs2* a, f32 t, f32 yaw, f32 pitch, engine::Vec4 look) {
    const V4 p = curve_point_fma2(ptr<engine::CameraCurve>(u32(a->curve)), t);
    const f32 ry = yaw / 180.0f * kPi2;
    const f32 rp = pitch / 180.0f * kPi2;
    const f32 dy = look.y - p.y, dx = look.x - p.x, dz = look.z - p.z;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    const f32 dist = len * (math::sin_cos(ry, 1) * math::sin_cos(rp, 1));
    f32 nx = dx, ny = dy, nz = dz;
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        nz = dz * k;
        ny = dy * k;
        nx = dx * k;
    }
    // the frame: row 0 = up x d, row 1 = n x row 0, row 2 = n (w: the look's w less the point's)
    f32 sx = dz - dy * 0.0f, sy = std::fmaf(dx, 0.0f, -(dz * 0.0f)), sz = dy * 0.0f - dx;
    norm3(sx, sy, sz);
    f32 ux = std::fmaf(sz, ny, -(sy * nz)), uy = std::fmaf(nz, sx, -(sz * nx)), uz = std::fmaf(sy, nx, -(sx * ny));
    norm3(ux, uy, uz);
    engine::Mat4 frame;
    const f32 fr[16] = {sx, sy, sz, 0.0f, ux, uy, uz, 0.0f, nx, ny, nz, look.w - p.w, 0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 16; ++i) frame.m[i] = fr[i];
    engine::Mat4 r;
    engine::mat_from_angles(rp, ry, 0.0f, &r);
    engine::Mat4 rt;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) rt.m[4 * i + j] = r.m[4 * j + i];
    engine::Mat4 m;
    render::mat4_mul(&m, &rt, &frame);
    a->pivot[0] = std::fmaf(dist, elm(m, 8), p.x);
    a->pivot[1] = std::fmaf(dist, elm(m, 9), p.y);
    a->pivot[2] = std::fmaf(dist, elm(m, 10), p.z);
    a->pivot[3] = std::fmaf(dist, elm(m, 11), p.w);
    out->x = a->pivot[0];
    out->y = a->pivot[1];
    out->z = a->pivot[2];
    out->w = a->pivot[3];
    return out;
}

// @gow2 0005b14c  the search state's camera at t (curve_camera_at2 with the angles toward `look`, kept as the
// state's pivot and returned in out) and its view: the frame of rows s = up x n, u = n x s, n = the camera toward the
// curve's point at t (w: the point's w less the camera's) and that point itself, inverted (rigid) into the state's
// +0x30. Checked against the asm.
void cam_curve_view2(engine::Vec4* out, CamCurveState2* s, f32 t, f32 yaw, f32 pitch, engine::Vec4 look) {
    curve_camera_at2(out, reinterpret_cast<CurveArgs2*>(s), t, yaw, pitch, look);
    const V4 p = curve_point_fma2(ptr<engine::CameraCurve>(u32(s->curve)), t);
    const f32 cw = out->w;
    f32 nx = p.x - out->x, ny = p.y - out->y, nz = p.z - out->z;
    norm3(nx, ny, nz);
    f32 sx = nz - ny * 0.0f, sy = std::fmaf(nx, 0.0f, -(nz * 0.0f)), sz = ny * 0.0f - nx;
    norm3(sx, sy, sz);
    f32 ux = std::fmaf(sz, ny, -(nz * sy)), uy = std::fmaf(nz, sx, -(sz * nx)), uz = std::fmaf(sy, nx, -(sx * ny));
    norm3(ux, uy, uz);
    const f32 fr[16] = {sx, sy, sz, 0.0f, ux, uy, uz, 0.0f, nx, ny, nz, p.w - cw, p.x, p.y, p.z, p.w};
    engine::Mat4 m, inv;
    for (int i = 0; i < 16; ++i) m.m[i] = fr[i];
    render::mat4_inverse_rigid(&inv, &m);
    for (int i = 0; i < 16; ++i) s->inv[i] = f32(inv.m[i]);
}

// @gow2 0005bc4c  the 0x1800000 search's cost at t (the state's count +0x24 goes up): the state's view at t
// (cam_curve_view2 toward its point +0x9c, no angles; the camera kept as its pivot). out = the curve's point at t,
// w = the roll's out-of-window cost (cam_roll_angles2) x g_cam_curve2 +0x144 plus, with both follow entities
// (+0xb0, +0xb4): 5 (0x5434ec +4) x how far their direction from each other comes within +0x1c of straight ahead
// (the near part unless +0x18) or straight back (unless +0x14), plus g_cam_curve2 +0x140 x the overlap of their
// screen spans (yaw +- the radius +0x28 as an angle; none when +0x14 and the first is nearer, or +0x18 and it is
// farther), with the roll (+0x20) plus 50 (+8) x how far the joint span is wider than +0x70. Checked against the asm.
engine::Vec4* cam_curve_state_cost2(engine::Vec4* out, const CamCurveState2* cs, f32 t) {
    auto* s = const_cast<CamCurveState2*>(cs);
    const be<f32>* k = &g_005434ec;   // (100, 5, 50, 1)
    auto kf = [&](int i) { return f32(k[i]); };
    auto gf = [](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(&g_cam_curve2) + off)); };
    s->zero = u32(s->zero) + 1;
    const engine::Vec4 look{f32(s->point[0]), f32(s->point[1]), f32(s->point[2]), f32(s->point[3])};
    engine::Vec4 cam;
    cam_curve_view2(&cam, s, t, 0.0f, 0.0f, look);
    s->pivot[0] = cam.x;
    s->pivot[1] = cam.y;
    s->pivot[2] = cam.z;
    s->pivot[3] = cam.w;
    const V4 p = curve_point_fma2(ptr<engine::CameraCurve>(u32(s->curve)), t);
    out->x = p.x;
    out->y = p.y;
    out->z = p.z;
    out->w = p.w;
    const u8* sb = reinterpret_cast<const u8*>(s);
    const u32 e0 = u32(*reinterpret_cast<const be<u32>*>(sb + 0xb0));
    const u32 e1 = u32(*reinterpret_cast<const be<u32>*>(sb + 0xb4));
    auto iv = [&](int i) { return f32(s->inv[i]); };
    // the inverse's x (column 0) and depth (column 2) rows of an offset, negated
    auto side = [&](f32 dx, f32 dy, f32 dz, f32 dw) {
        return -std::fmaf(dw, iv(12), std::fmaf(dz, iv(8), std::fmaf(dx, iv(0), dy * iv(4))));
    };
    auto depth = [&](f32 dx, f32 dy, f32 dz, f32 dw) {
        return -std::fmaf(dw, iv(14), std::fmaf(dz, iv(10), std::fmaf(dx, iv(2), dy * iv(6))));
    };
    f32 cost = 0.0f;
    if (e0 && e1) {
        u8* mode = ptr<u8>(u32(s->mode));
        engine::Vec4 a, b;
        cam_entity_point2(&a, e0, mode);
        cam_entity_point2(&b, e1, mode);
        const f32 ra = f32(*ptr<be<f32>>(e0 + 0x28)), rb = f32(*ptr<be<f32>>(e1 + 0x28));
        f32 base = 0.0f;
        const f32 d60 = f32(s->d60);
        if (d60 != 0.0f && !(u32(s->no_800000) && u32(s->no_1000000))) {
            const f32 dy = a.y - b.y, dx = a.x - b.x, dz = a.z - b.z, dw = a.w - b.w;
            const f32 ang = std::fabs(math::atan2_xy(side(dx, dy, dz, dw), depth(dx, dy, dz, dw))) / kPi2 * 180.0f;
            f32 ahead = d60 - ang;
            if (!(ahead > 0.0f)) ahead = 0.0f;
            f32 back = d60 - (180.0f - ang);
            if (!(back > 0.0f)) back = 0.0f;
            if (u32(s->no_1000000)) ahead = 0.0f;
            if (u32(s->no_800000)) back = 0.0f;
            base = (ahead + back) * kf(1);
        }
        const f32 ady = a.y - p.y, adx = a.x - p.x, adz = a.z - p.z, adw = a.w - p.w;
        const f32 da = depth(adx, ady, adz, adw);
        const f32 ya = math::atan2_xy(side(adx, ady, adz, adw), da) / -kPi2 * 180.0f;
        const f32 wa = math::atan_poly(ra / da) / kPi2 * 180.0f;
        const f32 bdy = b.y - p.y, bdx = b.x - p.x, bdz = b.z - p.z, bdw = b.w - p.w;
        const f32 db = depth(bdx, bdy, bdz, bdw);
        const f32 yb = math::atan2_xy(side(bdx, bdy, bdz, bdw), db) / -kPi2 * 180.0f;
        const f32 wb = math::atan_poly(rb / db) / kPi2 * 180.0f;
        const f32 ahi = ya + wa, bhi = yb + wb, alo = ya - wa, blo = yb - wb;
        const f32 hi = bhi > ahi ? bhi : ahi;
        const f32 lo = blo < alo ? blo : alo;
        f32 ov = bhi - alo;
        if (!(ov < ahi - blo)) ov = ahi - blo;
        if (!(ov > 0.0f)) ov = 0.0f;
        if (u32(s->no_800000) && da < db) ov = 0.0f;
        if (u32(s->no_1000000) && da > db) ov = 0.0f;
        ov = ov * gf(0x140);
        if (!u32(s->roll)) {
            cost = base + (ov + 0.0f);
        } else {
            f32 ex = (hi - lo) - f32(s->yaw_span);
            if (!(ex > 0.0f)) ex = 0.0f;
            cost = base + std::fmaf(ex, kf(2), ov);
        }
    }
    f32 pitch = 0.0f, yaw = 0.0f;
    const f32 roll = cam_roll_angles2(s, *out, &pitch, &yaw);
    out->w = std::fmaf(roll, gf(0x144), cost);
    return out;
}

namespace {

using CurveCost2 = engine::Vec4* (*)(engine::Vec4* out, const CurveArgs2* a, f32 t);

// (0x39fc40 / 0x39f9b0, the same code with their own cost) the curve sampled n + 1 times over its length: the camera
// put at each sample (curve_camera_at2) and the sample's cost; with `now`, 100 x how much the camera's direction from
// the curve's point turns toward `back` added. The parameter of the cheapest sample (the first on a tie; 0 for n < 0).
f32 curve_search_samples2(CurveArgs2* a, f32 total, s32 n, engine::Vec4 look, f32 yaw, f32 pitch, engine::Vec4 back,
                          u8 now, CurveCost2 cost) {
    f32 best_t = 0.0f;
    if (n < 0) return best_t;
    const f32 bx = -f32(back.x), by = -f32(back.y), bz = -f32(back.z);
    f32 best = 0.0f;
    s32 best_i = -1;
    const f32 fn = f32(f64(n));
    for (s32 i = 0; i <= n; ++i) {
        const f32 t = (f32(f64(i)) * total) / fn;
        engine::Vec4 cam, pt;
        curve_camera_at2(&cam, a, t, yaw, pitch, look);
        cost(&pt, a, t);
        f32 score = pt.w;
        if (now) {
            f32 dx = f32(cam.x) - f32(pt.x), dy = f32(cam.y) - f32(pt.y), dz = f32(cam.z) - f32(pt.z);
            norm3(dx, dy, dz);
            score = std::fmaf(std::fmaf(dz, bz, std::fmaf(dx, bx, dy * by)), 100.0f, score);
        }
        if (best_i < 0 || score < best) {
            best = score;
            best_i = i;
            best_t = t;
        }
    }
    return best_t;
}

}  // namespace

// @gow2 0039fc40  the sampled search with view limits (curve_cost_limits2)
f32 curve_search_limits2(CurveArgs2* a, f32 total, s32 n, engine::Vec4 look, f32 yaw, f32 pitch, engine::Vec4 back,
                         u8 now) {
    return curve_search_samples2(a, total, n, look, yaw, pitch, back, now, curve_cost_limits2);
}

// @gow2 0039f9b0  the sampled search without view limits (curve_cost_range2)
f32 curve_search_range2(CurveArgs2* a, f32 total, s32 n, engine::Vec4 look, f32 yaw, f32 pitch, engine::Vec4 back,
                        u8 now) {
    return curve_search_samples2(a, total, n, look, yaw, pitch, back, now, curve_cost_range2);
}

namespace {

// @gow2 0005d944  t brought into [0, total] by whole lengths (a looped curve)
f32 curve_wrap2(f32 t, f32 total) {
    if (t > total) {
        do t = t - total; while (total < t);
    }
    if (t >= 0.0f) return t;
    do t = t + total; while (t < 0.0f);
    return t;
}

using CurveCostAny2 = engine::Vec4* (*)(engine::Vec4* out, const void* a, f32 t);

int sign_of(f32 x) { return x < 0.0f ? -1 : x > 0.0f ? 1 : 0; }

// (0x39fed0 / 0x3a0138 / 0x3a03a0 / 0x3a0608 / 0x3a0870, one code with five costs) the parameter near t0 that costs
// least: steps from t0 by v (turned toward the end in range unless looped); a cheaper point (or as cheap, stepping
// away from t0's side) doubles the step until the first dearer one, which turns it back at -0.3 times; it stops once
// two points lie within eps or the step is 0. out: the best point, w the parameter (wrapped / clamped to the curve).
engine::Vec4* curve_near2(engine::Vec4* out, const void* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped,
                          CurveCostAny2 cost) {
    f32 next = t0 + v;
    if (next > total && !looped) {
        v = -v;
        next = t0 + v;
    }
    f32 step = (!(total >= next) && !looped) ? -v : v;
    const f32 eps2 = eps * eps;
    f32 best_t = t0;
    bool grow = true;
    f32 k = 2.0f;
    cost(out, a, t0);
    for (;;) {
        const f32 cand = step + best_t;
        f32 t;
        if (looped) {
            t = curve_wrap2(cand, total);
        } else {
            t = cand;
            if (!(cand > 0.0f)) t = 0.0f;
            if (!(t < total)) t = total;
        }
        engine::Vec4 c;
        cost(&c, a, t);
        const f32 ox = out->x, oy = out->y, oz = out->z, ow = out->w;
        const f32 cw = c.w;
        const int sb = sign_of(best_t - t0), sd = sign_of(step);
        bool worse;
        if (cw > ow) worse = true;
        else if (cw != ow) worse = false;
        else worse = sb == sd || sb == 0;
        if (!worse) {
            step = step * k;
            out->w = cw;
            best_t = cand;
            out->x = c.x;
            out->y = c.y;
            out->z = c.z;
        } else {
            step = step * -0.3f;
            if (grow) {
                grow = false;
                k = 1.0f;
            }
        }
        const f32 dy = oy - f32(c.y), dx = ox - f32(c.x), dz = oz - f32(c.z);
        const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (!(d2 > eps2)) break;
        if (!(std::fabs(step) > 0.0f)) break;
    }
    f32 r = best_t;
    if (looped) {
        r = curve_wrap2(r, total);
    } else {
        if (!(r > 0.0f)) r = 0.0f;
        if (!(r < total)) r = total;
    }
    out->w = r;
    return out;
}

template <class A>
CurveCostAny2 any_cost(engine::Vec4* (*f)(engine::Vec4*, const A*, f32)) {
    return reinterpret_cast<CurveCostAny2>(f);
}

}  // namespace

// @gow2 0039fed0  the local search with view limits (flag 0x200: curve_cost_limits2)
engine::Vec4* curve_near_limits2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, a, t0, total, v, eps, looped, any_cost<CurveArgs2>(curve_cost_limits2));
}

// @gow2 003a0138  the local search with view limits, the clamped cost (0x5c9b8)
engine::Vec4* curve_near_clamped2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, a, t0, total, v, eps, looped, any_cost<CurveArgs2>(curve_cost_clamped2));
}

// @gow2 003a03a0  the local search without view limits (curve_cost_range2)
engine::Vec4* curve_near_range2(engine::Vec4* out, const CurveArgs2* a, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, a, t0, total, v, eps, looped, any_cost<CurveArgs2>(curve_cost_range2));
}

// @gow2 003a0608  the roll's distance search (0x5ba68 on the search state)
engine::Vec4* curve_near_roll2(engine::Vec4* out, const CamCurveState2* s, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, s, t0, total, v, eps, looped, any_cost<CamCurveState2>(cam_roll_cost2));
}

// @gow2 003a0870  the search of flags 0x1800000 (0x5bc4c on the search state)
engine::Vec4* curve_near_state2(engine::Vec4* out, const CamCurveState2* s, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, s, t0, total, v, eps, looped, any_cost<CamCurveState2>(cam_curve_state_cost2));
}

namespace {
// the point t of the way from seg +0x00 to seg +0x10 (w too), inlined in 0x3a0ad8
engine::Vec4* seg_lerp_cost2(engine::Vec4* out, const u8* seg, f32 t) {
    const auto* p = reinterpret_cast<const be<f32>*>(seg);
    const f32 x0 = p[0], y0 = p[1], z0 = p[2], w0 = p[3];
    out->y = std::fmaf(t, f32(p[5]) - y0, y0);
    out->z = std::fmaf(t, f32(p[6]) - z0, z0);
    out->w = std::fmaf(t, f32(p[7]) - w0, w0);
    out->x = std::fmaf(t, f32(p[4]) - x0, x0);
    return out;
}
}  // namespace

// @gow2 003a0ad8  the local search on a straight segment (two Vec4s; the cost is the lerped point's w), called by 0x5e0e8
engine::Vec4* curve_near_segment_c16(engine::Vec4* out, const u8* seg, f32 t0, f32 total, f32 v, f32 eps, u32 looped) {
    return curve_near2(out, seg, t0, total, v, eps, looped, any_cost<u8>(seg_lerp_cost2));
}

// @gow2 0005d3f0  where a mode on the curve starts (cam_mode_start2, a group mode with no weight on a stick-free pitch
// or yaw mode 3): the definition's view limits as angles (as cam_mode_follow2's), the look's point angles kept within
// them, and the curve sampled (16 per knot with view limits, else 4) for the camera that keeps them; with `now` the
// camera is also turned toward `back`. Flags 0x1800000 first ready the search state and run 0x39f718 (its result is
// not used).
f32 cam_curve_start2(u8* def, u32 curve_addr, const u8* look, engine::Vec4 back, u8 now) {
    u8* d10 = p8(w32(def, 0x1c)) + 0x10;
    const engine::Mat4& w = node_world2(reinterpret_cast<engine::WorldNode*>(def));
    f32 yaw_v, pitch_v;   // the volume's
    cam_dir_angles_up(negv(rowm(w, 2)), rowm(w, 1), yaw_v, pitch_v);
    const f32 half = f32(f32at(def, 0xf8)) * 0.5f;
    const auto* curve = ptr<engine::CameraCurve>(curve_addr);
    const s32 n4 = s32(u32(curve->count)) << 2;
    const f32 total = curve->knots.get()[u32(curve->count) - 1];
    const f32 near_ = f32(f32at(d10, 0x18)) * 16.0f;
    const f32 far_ = f32(f32at(d10, 0x14)) * 16.0f;
    const f32 prange = f32at(d10, 0x24), yrange = f32at(d10, 0x28);
    const u32 flags = w32(d10, 8);
    // the point's limits on screen as angles
    const f32 tn = math::sin_cos(half, 0) / math::sin_cos(half, 1);
    const f32 tv = tn * 0.75f;
    const f32 p_hi = math::atan_poly(tv * f32(f32at(d10, 0x2c))) / kPi2 * 180.0f;
    f32 p_lo = math::atan_poly(tv * f32(f32at(d10, 0x30))) / kPi2 * 180.0f;
    const f32 y_hi = math::atan_poly(tn * f32(f32at(d10, 0x34))) / kPi2 * -180.0f;
    f32 y_lo = math::atan_poly(tn * f32(f32at(d10, 0x38))) / kPi2 * -180.0f;
    if (!(p_hi >= p_lo)) p_lo = p_hi;
    if (!(y_hi >= y_lo)) y_lo = y_hi;
    const auto& L = *reinterpret_cast<const CamLook*>(look);
    f32 tp = f32(L.tpitch);
    if (!(p_lo < tp)) tp = p_lo;
    if (!(tp < p_hi)) tp = p_hi;
    f32 ty = f32(L.tyaw);
    if (!(y_lo < ty)) ty = y_lo;
    if (!(ty < y_hi)) ty = y_hi;
    if (flags & 0x1800000) {
        CamCurveState2& st = g_cam_curve2;
        st.y_lo = y_lo;
        st.zero = 0u;
        st.p_hi = p_hi;
        st.p_lo = p_lo;
        st.y_hi = y_hi;
        st.yaw_span = y_hi - y_lo;
        st.pitch_span = p_hi - p_lo;
        st.no_800000 = (flags & 0x800000) ? 0u : 1u;
        st.no_1000000 = (flags & 0x1000000) ? 0u : 1u;
        st.d60 = f32(f32at(d10, 0x60));
        st.curve = curve_addr;
        st.roll = (flags >> 22) & 1;
        cam_curve_lists2(&st);
        cam_curve_search_c12(&st, total, 0.0f, 0.0f, n4, *reinterpret_cast<const engine::Vec4*>(look), back, now);
    }
    engine::Vec4 at;
    std::memcpy(&at, look, 0x10);
    CurveArgs2 a;
    for (auto& v : a.pivot) v = 0.0f;
    a.curve = curve_addr;
    a.near_ = near_;
    a.far_ = far_;
    if (yrange < 180.0f || prange < 90.0f) {
        a.pitch_lo = pitch_v - prange;
        a.pitch_hi = pitch_v + prange;
        a.yaw_lo = yaw_v - yrange;
        a.yaw_hi = yaw_v + yrange;
        a.tangent = flags & 0x400;
        return curve_search_limits2(&a, total, n4 << 2, at, ty, tp, back, now);
    }
    return curve_search_range2(&a, total, n4, at, ty, tp, back, now);
}

// @gow2 000602f4  a mode set up for the definition def (its look from the follow camera's, w: the weight a mode of the
// same group (+0x50) had, -1 none): the followed entity's point kept (+0x68 the definition's filter of it, +0x78 as
// it is); the point looked at is the definition's offset (+0x54.. x16) through its matrix (flag 0x40000 without 0x100),
// the follow list's point (flag 0x10000) or the followed entity's; the matrix made; its instance's animation restarted
// (flag 0x1000, a camera with an owner animation, +0x58 set); a group mode with no weight on a stick-free pitch or yaw
// (mode 3) finds its weight (+0x54) and +0x8c (now: 1, else 3); then the mode's frame runs twice
void cam_mode_start2(f32 w, u8* m, u8* def, const u8* look, u32 group, u32 /*unused*/, u32 now) {
    std::memcpy(m + 0x90, look, 0x40);
    w32(m, 0x4c) = addr_of(def);
    w32(m, 0x50) = group;
    f32at(m, 0x54) = w;
    engine::Vec4 p = {0.0f, 0.0f, 0.0f, 0.0f};
    if (g_00577968) cam_entity_point2(&p, g_0057795c, nullptr);
    std::memcpy(m + 0x78, &p, 0x10);
    std::memcpy(m + 0x68, &p, 0x10);
    u8* d = p8(w32(m, 0x4c));
    u8* d10 = p8(w32(d, 0x1c)) + 0x10;
    const u32 flags = w32(d10, 8);
    if (g_00577968) {
        engine::Vec4 q;
        cam_entity_point2(&q, g_0057795c, nullptr);
        engine::Vec4 r;
        cam_point_height2(&r, m, q, *reinterpret_cast<engine::Vec4*>(m + 0x78), u32(w32(d10, 8)));
        std::memcpy(m + 0x68, &r, 0x10);
        std::memcpy(m + 0x78, &q, 0x10);
        d = p8(w32(m, 0x4c));
    }
    if (!(flags & 0x100) && (flags & 0x40000)) {
        // the definition's offset through its matrix (its world one when it hangs from a joint)
        auto* node = reinterpret_cast<engine::WorldNode*>(d);
        const engine::Mat4* wm = &node->local;
        if (s16(node->joint) != -1) {
            if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
            wm = &node->world;
        }
        const f32 oy = f32(f32at(d10, 0x58)) * 16.0f;
        const f32 ox = f32(f32at(d10, 0x54)) * 16.0f;
        const f32 oz = f32(f32at(d10, 0x5c)) * 16.0f;
        for (int c = 0; c < 4; ++c) {
            const f32 v = std::fmaf(oz, wm->m[8 + c], std::fmaf(ox, wm->m[c], oy * wm->m[4 + c]));
            f32at(m, 0x90 + 4 * c) = v + f32(wm->m[12 + c]);
        }
    } else if (u32(w32(p8(w32(d, 0x1c)), 0x18)) & 0x10000) {
        engine::Vec4 t;
        follow_list_point2(&t, g_005774f0, 1, m);
        std::memcpy(m + 0x90, &t, 0x10);
    } else if (g_00577968) {
        engine::Vec4 t;
        cam_entity_point2(&t, g_0057795c, m);
        std::memcpy(m + 0x90, &t, 0x10);
    }
    cam_look_to_mat(mat_at(m, 8), reinterpret_cast<const CamLook*>(m + 0x90));
    u8* dd = p8(w32(def, 0x1c)) + 0x10;
    m[0x58] = 0;
    w32(m, 0xc0) = 0u;
    f32at(m, 0xc4) = f32(f32at(dd, 4));
    if ((u32(w32(def, 0x100)) & 2) && !(u16(*ptr<be<u16>>(addr_of(engine::camera_owner_anim2(def)) + 4)) & 4) &&
        (u32(w32(dd, 8)) & 0x1000)) {
        engine::anim_player_restart(engine::camera_owner_anim2(def));
        engine::instance_activate_anims(ptr<engine::Instance>(u32(w32(def, 0x18))));
        m[0x58] = 1;
    }
    if (const u32 grp = w32(m, 0x50); grp && f32(f32at(m, 0x54)) < 0.0f &&
                                      (u16(h16(dd, 0xc)) == 3 || u16(h16(dd, 0xe)) == 3)) {
        const engine::Vec4 back = {-f32(f32at(m, 0x28)), -f32(f32at(m, 0x2c)), -f32(f32at(m, 0x30)), -f32(f32at(m, 0x34))};
        f32at(m, 0x54) = cam_curve_start2(p8(w32(m, 0x4c)), grp, m + 0x90, back, u8(now));
        w32(m, 0x8c) = u8(now) ? 1u : 3u;
    }
    cam_mode_frame2(m);
    cam_mode_frame2(m);
}

// @gow2 00056994  a blend to the mode of definition def pushed at the list's end: the mode set up from def on its first
// use (from a mode on the ring with the same definition's +0x94 group, its +0x8c kept), its users counted; *changed is
// set (and g_cam_changes2 counted) unless the last blend's mode shares def's group (+0x60, flag 0x200000) and is
// on; the "camera changed" event 0x40d posted with the definition's +0x78
u8* blend_push2(u8* s, u8* mode, u8* def, f32 x, f32 y, f32 z, u8* changed) {
    s32 users = s32(u32(w32(mode, 0x48)));
    if (users == 0) {
        const u32 group = w32(p8(w32(def, 0x1c)), 0x94);
        f32 w = -1.0f;
        if (group) {
            for (u32 n = w32(s, 0x98); n != addr_of(s + 0x98); n = w32(p8(n), 0)) {
                u8* other = p8(n);
                if (u32(w32(other, 0x50)) == group && f32(f32at(other, 0x54)) > 0.0f) {
                    w32(mode, 0x8c) = u32(w32(other, 0x8c));
                    w = f32at(other, 0x54);
                    break;
                }
            }
        }
        cam_mode_start2(w, mode, def, s + 0x10, group, 0, x > 0.0f);   // (r7 is not set by the PS3 code)
        users = s32(u32(w32(mode, 0x48)));
    }
    w32(mode, 0x48) = u32(users + 1);
    bool same = false;
    if (const u32 last = w32(s, 0xa8)) {
        u8* ld = p8(w32(p8(w32(p8(w32(p8(last), 0x14)), 0x4c)), 0x1c));
        u8* md = p8(w32(p8(w32(mode, 0x4c)), 0x1c));
        same = (u32(w32(ld, 0x18)) & 0x200000) && (u32(w32(md, 0x18)) & 0x200000) &&
               u32(w32(ld, 0x60)) == u32(w32(md, 0x60)) && p8(last)[0x10];
    }
    if (!same) {
        *changed = 1;
        g_cam_changes2 = u32(g_cam_changes2) + 1;
    }
    u8* b = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(w32(s, 0x94)))));
    blend_init2(b, mode, x, y, z);
    u32 prev = 0;
    if (const u32 last = w32(s, 0xa8)) {
        w32(p8(last), 0) = addr_of(b);
        prev = w32(s, 0xa8);
    } else {
        w32(s, 0xa0) = addr_of(b);
    }
    w32(b, 4) = prev;
    w32(s, 0xa8) = addr_of(b);
    blend_walk2(s);
    script_event_post2(0x40d, u32(w32(def, 0x1c)) + 0x78, 0, 0, 0);
    return b;
}

// ---------------------------------------------------------------------------------------------------------
// the volumes

// @gow2 0005665c  a volume asked for this frame with weight w (added to its weight when already asked for)
void follow_volume_add2(u32 obj, f32 w) {
    FollowVols2& g = g_follow_vols2;
    const s32 n = g.count;
    for (s32 i = 0; i < n; ++i) {
        if (u32(g.vols[i].obj) == obj) {
            g.vols[i].weight = w + f32(g.vols[i].weight);
            return;
        }
    }
    g.count = n + 1;
    g.vols[n].mode = 0u;
    g.vols[n].obj = obj;
    g.vols[n].weight = w;
}

// @gow2 00057028  a camera definition by name ("RCM_" put in front when it is not there)
void* cam_def_find2(const char* name) {
    if (sdk::strnicmp(name, "RCM_", 4) != 0) {
        char rcm[0x20];
        std::memcpy(rcm, "RCM_", 5);
        std::strncpy(rcm + 4, name, 0x1b);
        rcm[0x1f] = 0;
        return engine::find_named(rcm);
    }
    return engine::find_named(name);
}

// @gow2 00056650  (GOW1 hero_cam_set_volumes 0x5103c) the camera volumes looked up (or not) at the hero's point
void hero_cam_set_volumes2(u32 on) { g_cam_volumes_on2 = on; }

// @gow2 00059704  the definition named asked for with weight w; kind 1: at once (+0xe4 set, +0xe8 identity)
void follow_volume_add_named2(const char* name, s32 kind, f32 w) {
    void* def = cam_def_find2(name);
    if (!def) return;
    follow_volume_add2(addr_of(def), w);
    if (kind != 1) return;
    u8* s = p8(g_follow_vols2.state);
    s[0xe4] = u8(kind);
    set_identity(mat_at(p8(g_follow_vols2.state), 0xe8));
}

// ---------------------------------------------------------------------------------------------------------
// the reset

// @gow2 000597ec  the follow camera reset to a camera record (null: the "follow" definition): every blend dropped,
// the look reset; a record (+0 the volumes switch, +4 its count, +0x10 entries of 0x80: the definition's name at +0,
// its level's name at +0x18, a priority at +0x74) pushes each definition found with its level entered, the one of
// the highest priority current
void follow_cam_reset2(u8* s, const u8* rec) {
    g_follow_vols2.kept_count = 0;
    s[0xe4] = 0;
    f32at(s, 0x128) = 0.0f;
    w32(s, 0xac) = 0u;
    f32at(s, 0xb0) = 0.0f;
    set_identity(mat_at(s, 0x50));
    for (u32 off = 0xc4; off <= 0xd0; off += 4) f32at(s, off) = 0.0f;
    s[0x1e8] = 0;
    while (const u32 b = w32(s, 0xa0)) blend_remove2(s, p8(b));
    w32(s, 0xa8) = 0u;
    w32(s, 0xa4) = 0u;
    cam_look_reset2(s + 0x10);
    blend_walk2(s);
    bool pushed = false;
    if (std::getenv("GOWC_EYELOG"))   // (n1 test aid: the camera put back, from a saved record or not)
        std::fprintf(stderr, "[camreset] rec %p volumes %u blends %d first %.24s level %.24s\n", static_cast<const void*>(rec),
                     rec ? u32(w32(const_cast<u8*>(rec), 0)) : 9u, rec ? s32(u32(w32(const_cast<u8*>(rec), 4))) : -1,
                     rec ? reinterpret_cast<const char*>(rec + 0x10) : "-", rec ? reinterpret_cast<const char*>(rec + 0x28) : "-");
    if (rec) {
        u8* r = const_cast<u8*>(rec);
        g_cam_volumes_on2 = u32(w32(r, 0));
        if (s32(u32(w32(r, 4))) > 0) {
            engine::ObjClass* c22 = engine::class_by_type(22);
            f32 best = -1.0f;
            s32 i = 0;
            u8* e = r + 0x10;
            do {
                ++i;
                std::memcpy(s + 0x12c, e, 0x18);
                // the current world level's class: the record's level entered while its definition is found
                u8* cls = reinterpret_cast<u8*>(engine::class_by_type(22));
                const u32 idx = w32(cls, 0x44);
                u8* entry = p8(w32(p8(u32(w32(cls, 0x24)) + idx * 12), 0));
                const u32 lw = w32(entry, 4 * u32(w32(cls, 0xd4)));
                auto* lc = lw ? ptr<engine::LevelClass>(lw - 4) : nullptr;
                u8* level = reinterpret_cast<u8*>(engine::level_class_find(lc, reinterpret_cast<const char*>(e + 0x18)));
                if (std::getenv("GOWC_EYELOG"))   // (n1 test aid)
                    std::fprintf(stderr, "[camreset]   %.24s in %.24s: level %p def %p\n", reinterpret_cast<const char*>(e),
                                 reinterpret_cast<const char*>(e + 0x18), static_cast<void*>(level),
                                 level ? engine::find_named(reinterpret_cast<const char*>(e)) : nullptr);
                if (level) {
                    auto* lh = reinterpret_cast<engine::ObjHdr*>(level + 4);
                    engine::ObjClass* lcls = engine::class_by_type(engine::obj_class(u32(lh->id)));
                    lcls->vt->slot_40(lcls, lh);
                    if (void* def = engine::find_named(reinterpret_cast<const char*>(e))) {
                        u8* m = cam_mode_alloc2(s);
                        pushed = true;
                        u8 changed = 0;
                        u8* b = blend_push2(s, m, static_cast<u8*>(def), 0.0f, 0.0f, 0.0f, &changed);
                        f32at(b, 0xc) = f32at(e, 0x74);
                        cam_mode_from_record2(m, e);
                        const f32 pri = f32at(e, 0x74);
                        if (best < pri) {
                            best = pri;
                            follow_set_mode2(s, m);
                        }
                    }
                    c22->vt->slot_44(c22);
                }
                e += 0x80;
            } while (s32(u32(w32(r, 4))) > i);
        }
        follow_handle_run2(nullptr);
    }
    if (!pushed) {
        g_cam_volumes_on2 = 1u;
        follow_volume_add_named2("follow", 1, 0.0f);
    }
    s[0] = 1;
    camera_object_reset2();
}

// @gow2 00059b70  GOW1 hero_cam_follow_place 0x53bc8: the follow camera carried along when the player is put
// somewhere else: the follow handles run, the camera reset (when a volume is named), flagged moved (+0xe4) with the
// move (to * inverse(from)) at +0xe8
void hero_cam_follow_place2(const engine::Mat4* from, const engine::Mat4* to, const char* volume) {
    follow_handle_run2(nullptr);
    if (!u32(g_follow_vols2.state)) return;
    if (volume && volume[0]) follow_cam_reset2(p8(g_follow_vols2.state), nullptr);
    u8* s = p8(g_follow_vols2.state);
    s[0xe4] = 1;
    engine::Mat4 inv;
    render::mat4_inverse_rigid(&inv, from);
    render::mat4_mul(reinterpret_cast<engine::Mat4*>(s + 0xe8), to, &inv);
}

// @gow2 0005a14c @gow2 00059eb4  the follow camera made: no modes or blends, their pools (8 modes of 0xd0, 0x40 blends of 0x2c), the
// game camera (the null definition) activated and put on "The_Viewport" (priority 0x200), the told object (g_00821cbc)
// given it; then reset to the "follow" definition
void follow_cam_construct2(u8* s) {
    w32(s, 8) = 0u;
    w32(s, 0xc) = 0u;
    w32(s, 0x9c) = addr_of(s + 0x98);
    w32(s, 0x98) = addr_of(s + 0x98);
    f32at(s, 0xc0) = 1.0f;
    f32at(s, 0xbc) = 0.0f;
    f32at(s, 0xb8) = 0.0f;
    f32at(s, 0xb4) = 0.0f;
    w32(s, 0x15c) = 0u;
    w32(s, 0x160) = 0u;
    w32(s, 0x164) = 0u;
    word_pair_clear(s + 0x1ec);
    h16(s, 4) = 1;
    h16(s, 2) = 1;
    set_identity(mat_at(s, 0x1a8));
    g_follow_vols2.state = addr_of(s);
    w32(s, 0xa0) = 0u;
    w32(s, 0xa8) = 0u;
    w32(s, 0xa4) = 0u;
    w32(s, 0x90) = addr_of(mem::pool_create(mem::heap_current(), 0xd0, 8, 0, 0x10));
    w32(s, 0x94) = addr_of(mem::pool_create(mem::heap_current(), 0x2c, 0x40, 0, 8));
    engine::Camera* cam = engine::camera_alloc();
    engine::camera_construct2(cam, reinterpret_cast<const engine::ObjDef*>(g_007f06e0));
    w32(s, 8) = addr_of(cam);
    engine::ObjClass* c9 = engine::class_by_type(9);
    auto* mgr = ptr<engine::ObjClass>(c9->vt->slot_48(c9));
    mgr->vt->construct(mgr, reinterpret_cast<engine::ObjHdr*>(cam), nullptr);
    auto* ch = reinterpret_cast<engine::ObjHdr*>(game_cam(s));
    engine::ObjClass* cc = engine::obj_class_of(ch);
    cc->vt->activate(cc, ch);
    u8* vp = static_cast<u8*>(engine::find_named("The_Viewport"));
    w32(s, 0xc) = addr_of(vp);
    w32(vp, 0x3b4) = 0x45u;
    render::view_add_camera(ptr<render::View>(u32(w32(s, 0xc))), game_cam(s), 0x200);
    const u32 told = g_00821cbc;
    w32(s, 0x160) = told;
    w32(p8(told), 0xc) = u32(w32(s, 8));   // NB the PS3 code writes it unchecked
    std::memcpy(s + 0x12c, "None", 5);
    follow_cam_reset2(s, nullptr);
}

// @gow2 00056f68 @gow2 00058128  the follow camera taken down: its game camera off the view and out of the player's instance,
// deactivated and destructed; no follow camera
void follow_cam_destruct2(u8* s) {
    render::view_remove_camera(ptr<render::View>(u32(w32(s, 0xc))), game_cam(s));
    if (const u32 pl = g_00577968)
        engine::instance_remove_child(ptr<engine::Instance>(u32(w32(p8(w32(p8(pl), 4)), 4))),
                                      reinterpret_cast<engine::Obj*>(game_cam(s)));
    auto* ch = reinterpret_cast<engine::ObjHdr*>(game_cam(s));
    engine::ObjClass* cc = engine::obj_class_of(ch);
    cc->vt->deactivate(cc, ch);
    if (engine::Camera* cam = game_cam(s)) engine::camera_destruct2(cam);
    g_follow_vols2.state = 0u;
}

// ---------------------------------------------------------------------------------------------------------
// the frame

// @gow2 0005672c  the pad channels the camera reads: the player's (+8), else g_pad_channels2
engine::ChannelSet* follow_pad_channels2() {
    if (const u32 pl = g_00577968) return ptr<engine::ChannelSet>(u32(w32(p8(pl), 8)));
    return ptr<engine::ChannelSet>(u32(g_pad_channels2));
}

// @gow2 000581e8  the game camera's local matrix put back (when one was kept: the shake undone)
void follow_cam_restore_local2(u8* s) {
    if (!u32(w32(s, 0x164))) return;
    w32(s, 0x164) = 0u;
    cam_local_set2(game_cam(s), *mat_at(s, 0x168));
}

// @gow2 0005859c  the game camera's local matrix kept (+0x168) for the next frame's start (+0x164 set)
void follow_cam_keep_local2(u8* s) {
    w32(s, 0x164) = 1u;
    std::memcpy(s + 0x168, &game_cam(s)->local, sizeof(engine::Mat4));
}

// @gow2 00056784  a shake started in a slot: its definition, no time in
void cam_shake_start2(u8* slot, u32 def) {
    w32(slot, 0) = def;
    w32(slot, 4) = 0u;
}

// @gow2 00057f44  a shake slot's frame (+0 its definition, +4 the time in): the time runs on (time-scale group 0);
// a definition with a length (+8 above 0) ends there (false) and fades k over it; three waves (+0xc / +0x14 / +0x1c
// amounts in degrees for x / y and 1/16ths for the lift, +0x10 / +0x18 / +0x20 their rates a second) make out
bool cam_shake_frame2(u8* slot, engine::Mat4* out, f32 k) {
    if (!w32(slot, 0)) return false;
    const u8* d = p8(w32(slot, 0));
    const f32 t = std::fmaf(f32(g_0056bafc[0]), f32(g_0056baf0), f32(f32at(slot, 4)));
    f32at(slot, 4) = t;
    const f32 len = *reinterpret_cast<const be<f32>*>(d + 8);
    if (len > 0.0f) {
        if (t >= len) {
            w32(slot, 0) = 0u;
            return false;
        }
        k = k * ((len - t) / len);
    }
    auto rd = [&](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p8(w32(slot, 0)) + off)); };
    constexpr f32 kTwoPi = 6.2831855f;   // 0x40c90fdb
    f32 x = k * rd(0xc);
    const f32 cx = math::sin_cos(f32(f32at(slot, 4)) * kTwoPi * rd(0x10), 1);
    f32 y = k * rd(0x14);
    x = x * cx;
    const f32 cy = math::sin_cos(f32(f32at(slot, 4)) * kTwoPi * rd(0x18), 1);
    f32 lift = k * rd(0x1c);
    y = y * cy;
    const f32 cl = math::sin_cos(f32(f32at(slot, 4)) * kTwoPi * rd(0x20), 1);
    y = y / 180.0f;
    x = x / 180.0f;
    lift = lift * cl;
    engine::mat_from_angles(x * 3.1415927f, y * 3.1415927f, 0.0f, out);
    lift = lift * 16.0f;
    out->m[12] = 0.0f;
    out->m[15] = 1.0f;
    out->m[14] = 0.0f;
    out->m[13] = lift;
    return true;
}

// @gow2 00058c60  a shake's matrix put on the follow camera's shakes (+0x1a8 = m * it; +0x1e8 set)
void cam_shake_add2(const engine::Mat4* m) {
    u8* s = p8(g_follow_vols2.state);
    if (!s) return;
    engine::Mat4 r;
    render::mat4_mul(&r, m, mat_at(s, 0x1a8));
    *mat_at(s, 0x1a8) = r;
    p8(g_follow_vols2.state)[0x1e8] = 1;
}

// @gow2 00058d78  the shakes: the follow camera's own slot (+0x1ec) added, then (when any) the game camera's local
// matrix is their matrix times it, and they are cleared
void follow_cam_shake2(u8* s) {
    engine::Camera* cam = game_cam(s);
    engine::Mat4 m;
    if (cam_shake_frame2(s + 0x1ec, &m, 1.0f)) cam_shake_add2(&m);
    if (!s[0x1e8]) return;
    engine::Mat4 r;
    render::mat4_mul(&r, mat_at(s, 0x1a8), &cam->local);
    cam_local_set2(game_cam(s), r);
    set_identity(mat_at(s, 0x1a8));
    s[0x1e8] = 0;
}

// @gow2 000152b0  the fader frame count (+0x35c) one short of its end (+0x360) or past it
bool fader_count_due2() {
    const u32 n = *reinterpret_cast<const be<u32>*>(g_00570588 + 0x35c);
    const u32 end = *reinterpret_cast<const be<u32>*>(g_00570588 + 0x360);
    return n + 1 >= end;
}

// @gow2 0005dd78  the level a mode's definition object (+0x4c) lives in: its world level's class (+0x44)
engine::ObjClass* cam_mode_level2(u8* m) {
    engine::ObjClass* c9 = engine::class_by_type(9);
    auto* lvl = static_cast<u8*>(c9->vt->slot_50(c9, ptr<engine::ObjHdr>(u32(w32(m, 0x4c)))));
    return ptr<engine::ObjClass>(u32(w32(lvl, 0x44)));
}

// @gow2 000564c8  the player's state as camera-definition bits (0xff without a player): 1 a target held (its +0x1c4
// +0xc's +0x1a8), 2 / 4 / 8 / 0x10 / 0x20 / 0x40 / 0x80 from its instance's state word (+0x168)
u32 follow_player_bits2() {
    if (!g_00577968) return 0xff;
    u8* in = p8(w32(p8(g_00577968), 4));
    u32 bits = 0;
    if (const u32 t = w32(p8(w32(in, 0x1c4)), 0xc)) bits = p8(t)[0x1a8] != 0 ? 1 : 0;
    const u32 st = w32(in, 0x168);
    if (st & 3) bits |= 2;
    if ((st & 0x400) || (st & 0x8000)) bits |= 4;
    if ((st & 0x20) || (st & 0x10) || (st & 0x800)) bits |= 8;
    if ((st & 0x40) || (st & 0x4000) || (st & 0x1000)) bits |= 0x10;
    if (st & 0x380) bits |= 0x20;
    if (st & 4) bits |= 0x40;
    if (st & 8) bits |= 0x80;
    return bits;
}

namespace {
CamVol2* vol_find(CamVol2* v, s32 n, u32 obj) {
    for (s32 i = 0; i < n; ++i)
        if (u32(v[i].obj) == obj) return &v[i];
    return nullptr;
}
u32 def_flags(u32 obj) { return w32(p8(w32(p8(obj), 0x1c)), 0x18); }
u32 mode_obj(u8* blend) { return w32(p8(w32(blend, 0x14)), 0x4c); }
}  // namespace

// @gow2 00056be4  the camera volumes at the player's point: the default level's camera volume table (sphere table 2)
// is asked for the point and every volume found is asked for with weight (depth + sum) * scale. (The follow camera,
// the first argument, is not used.)
void follow_volumes_at2(u8* /*s*/, engine::Vec4 p) {
    CollHitList2 hits;
    const s32 count = coll_level_point_query2(2, 0, p, 1, &hits);
    for (s32 i = 0; i < count; ++i) {
        const CollHitEntry2& e = hits.e[i];
        const u32 o = engine::level_find_hash(ptr<u8>(u32(e.group)), u32(e.mat_id));
        if (o) follow_volume_add2(o, (f32(e.depth) + f32(e.sum)) * f32(e.scale));
    }
    if (static const bool vl = std::getenv("GOWC_CAMVOLLOG") != nullptr; vl) {   // (n1 test aid: the camera volumes at the hero, when they change)
        static u64 last = ~0ull;
        u64 sig = u64(count);
        for (s32 i = 0; i < count; ++i) sig = sig * 1000003u + u32(hits.e[i].mat_id);
        if (sig != last) {
            last = sig;
            std::fprintf(stderr, "[camvol] at %.1f %.1f %.1f: %d volumes", f32(p.x), f32(p.y), f32(p.z), count);
            for (s32 i = 0; i < count; ++i) {
                const CollHitEntry2& e = hits.e[i];
                const u32 o = engine::level_find_hash(ptr<u8>(u32(e.group)), u32(e.mat_id));
                const u32 d = o ? u32(w32(p8(o), 0x1c)) : 0u;
                std::fprintf(stderr, " %08x/%08x %s w %g", u32(e.group), u32(e.mat_id), d ? reinterpret_cast<const char*>(p8(d) + 0x74) : "-",
                             (f32(e.depth) + f32(e.sum)) * f32(e.scale));
            }
            std::fprintf(stderr, "\n");
            CollHitList2 again;
            g_ptdbg2 = 1;
            coll_level_point_query2(2, 0, p, 1, &again);
            g_ptdbg2 = 0;
        }
    }
}

// @gow2 00057414  the volumes weighed. The volumes asked for this frame (with +2 at 0: "goFollow" alone) take their
// definition's priority and values (a sub-record named like the current record's name overrides them; one marked
// +0x24 is not wanted); those the player's bits (follow_player_bits2) do not allow are not wanted. The best priority's
// volumes join the kept ones (kept volumes no longer asked for, or not wanted, drop out while the priority stays). From
// the last group start (flag 0x200000 runs) on, the heaviest kept volume is the current definition; each gets its mode
// (an on blend's, a listed blend's, or a new one) and a blend. Then runs of blends made by one push (+8) are weighed:
// a run that is no group, or has a mode asked for, takes its weights (+0xc) and becomes +0xa4; other group blends go
// off. A change turns the controls with the camera (unless held: +0x390 frames)
void follow_volumes_weigh2(u8* s) {
    FollowVols2& g = g_follow_vols2;
    constexpr s32 kNone = INT32_MIN;
    blend_walk2(s);
    s32 best = kNone;
    u32 bits;
    s32 n;
    if (h16(s, 2) == 0) {
        g.count = 1;
        g.vols[0].obj = u32(g.follow_obj);
        g.vols[0].mode = 0u;
        g.vols[0].weight = 0.0f;
        std::memcpy(s + 0xd4, s + 0xc4, 0x10);
        bits = follow_player_bits2();
        n = g.count;
    } else {
        if (u32(g_cam_volumes_on2) && g_00577968) {
            engine::Vec4 p;
            hero_point2(&p);
            f32at(s, 0xc4) = f32(p.x);
            f32at(s, 0xc8) = f32(p.y);
            f32at(s, 0xcc) = f32(p.z);
            f32at(s, 0xd0) = f32(p.w);
            follow_volumes_at2(s, *reinterpret_cast<engine::Vec4*>(s + 0xc4));
        }
        std::memcpy(s + 0xd4, s + 0xc4, 0x10);
        bits = follow_player_bits2();
        n = g.count;
    }
    if (n > 0) {
        for (s32 i = 0; i < n; ++i) {
            blend_walk2(s);
            CamVol2& v = g.vols[i];
            u8* d = p8(w32(p8(v.obj), 0x1c));
            v.priority = s32(u32(w32(d, 0x60)));
            v.a = f32(f32at(d, 0x54));
            v.b = f32(f32at(d, 0x58));
            v.c = f32(f32at(d, 0x5c));
            if (!(bits & u32(w32(d, 0x18)))) {
                v.priority = kNone;
                continue;
            }
            d = p8(w32(p8(v.obj), 0x1c));
            const s32 subs = s32(u32(w32(d, 0x8c)));
            u8* sub = p8(w32(d, 0x90));
            for (s32 j = 0; j < subs; ++j, sub += 0x28) {
                if (sdk::stricmp(reinterpret_cast<const char*>(sub), reinterpret_cast<const char*>(s + 0x12c)) != 0) continue;
                v.a = f32(f32at(sub, 0x18));
                v.b = f32(f32at(sub, 0x1c));
                v.c = f32(f32at(sub, 0x20));
                if (w32(sub, 0x24)) v.priority = kNone;
                break;
            }
            if (s32(v.priority) >= best) best = v.priority;
        }
    }
    if (best == kNone) g.count = 0;
    // the kept volumes: dropped when the best priority changed; else those no longer asked for (or not wanted) go
    const s32 kc0 = g.kept_count;
    if (kc0 != 0 ? best != s32(g.kept[0].priority) : best != kNone) {
        g.kept_count = 0;
    } else if (kc0 > 0) {
        const s32 asked = g.count;
        s32 kc = kc0;
        for (s32 j = 0; j < kc; ++j) {
            const CamVol2* v = asked > 0 ? vol_find(g.vols, asked, g.kept[j].obj) : nullptr;
            if (v && s32(v->priority) != kNone) continue;
            for (s32 k = j + 1; k < kc; ++k) g.kept[k - 1] = g.kept[k];
            --kc;
            --j;
        }
        g.kept_count = kc;
    }
    // the best priority's volumes kept (replacing their old entries)
    if (const s32 asked = g.count; asked > 0) {
        s32 kc = g.kept_count;
        for (s32 i = 0; i < asked; ++i) {
            const CamVol2& v = g.vols[i];
            if (s32(v.priority) != best) continue;
            CamVol2* k = kc > 0 ? vol_find(g.kept, kc, v.obj) : nullptr;
            if (!k) k = &g.kept[kc++];
            *k = v;
        }
        g.kept_count = kc;
    }
    // the last group start
    const s32 kc = g.kept_count;
    s32 first = 0;
    if (kc > 0) {
        bool in_group = false;
        for (s32 j = 0; j < kc; ++j) {
            if (!(def_flags(g.kept[j].obj) & 0x200000)) {
                first = j;
                in_group = false;
            } else if (!in_group) {
                first = j;
                in_group = true;
            }
        }
    }
    // the heaviest from there
    f32 a = 0.0f, b = 0.0f, c = 0.0f;
    u32 chosen = 0;
    if (first < kc) {
        f32 w = -1.0f;
        for (s32 j = first; j < kc; ++j) {
            blend_walk2(s);
            const CamVol2& e = g.kept[j];
            if (f32(e.weight) > w) {
                w = e.weight;
                chosen = e.obj;
                c = e.c;
                a = e.a;
                b = e.b;
            }
        }
    }
    u8 changed = 0;
    if (kc > first) {
        for (s32 j = first; s32(g.kept_count) > j; ++j) {
            CamVol2& e = g.kept[j];
            blend_walk2(s);
            e.mode = 0u;
            // an on blend from +0xa4 on with this definition's mode
            if (const u32 from = w32(s, 0xa4)) {
                for (u32 x = from; x; x = w32(p8(x), 0))
                    if (p8(x)[0x10] && mode_obj(p8(x)) == u32(e.obj)) e.mode = u32(w32(p8(x), 0x14));
            }
            if (!u32(e.mode)) {
                // a blend before +0xa4 with it: pushed again; else a new mode
                const u32 stop = w32(s, 0xa4);
                u32 x = w32(s, 0xa0);
                for (; x != stop; x = w32(p8(x), 0))
                    if (mode_obj(p8(x)) == u32(e.obj)) break;
                bool fresh = true;
                if (x != stop) {
                    u8* m = p8(w32(p8(x), 0x14));
                    e.mode = addr_of(m);
                    blend_push2(s, m, p8(e.obj), a, b, c, &changed);
                    fresh = !u32(e.mode);
                }
                if (fresh) {
                    blend_walk2(s);
                    u8* m = cam_mode_alloc2(s);
                    e.mode = addr_of(m);
                    blend_push2(s, m, p8(e.obj), a, b, c, &changed);
                    blend_walk2(s);
                }
            }
            if (u32(e.obj) == chosen && u32(w32(s, 0x15c)) != u32(e.mode)) {
                follow_set_mode2(s, p8(e.mode));
                std::memcpy(s + 0x144, s + 0x12c, 0x18);
                char name[0x18];
                std::strncpy(name, reinterpret_cast<const char*>(p8(w32(p8(chosen), 0x1c)) + 0x74), 0x18);
                name[0x17] = 0;
                std::memcpy(s + 0x12c, name, 0x18);
                if (static const bool el = std::getenv("GOWC_EYELOG") != nullptr; el) {   // (n1 test aid: the camera definition in use)
                    engine::Vec4 hp{};
                    if (g_00577968) hero_point2(&hp);
                    std::fprintf(stderr, "[camdef] %s (was %.24s) at hero %.1f %.1f %.1f, %d volumes asked\n", name,
                                 reinterpret_cast<const char*>(s + 0x144), f32(hp.x), f32(hp.y), f32(hp.z), s32(g.count));
                    u8* dd = p8(w32(p8(chosen), 0x1c)) + 0x10;
                    std::fprintf(stderr, "[camdef]   flags %08x pitch mode %d yaw mode %d follow %g far %g near %g range %g %g curve %08x\n",
                                 u32(w32(dd, 8)), s32(h16(dd, 0xc)), s32(h16(dd, 0xe)), f32(f32at(dd, 0x10)), f32(f32at(dd, 0x14)),
                                 f32(f32at(dd, 0x18)), f32(f32at(dd, 0x24)), f32(f32at(dd, 0x28)), u32(w32(p8(e.mode), 0x50)));
                }
            }
        }
    }
    // the runs of blends pushed together
    if (u32 x = w32(s, 0xa0)) {
        const s32 asked = g.count;
        for (;;) {
            w32(s, 0xa4) = 0u;
            // live: no group, or one of the run's modes asked for
            bool live = !(def_flags(mode_obj(p8(x))) & 0x200000);
            u32 end = x;
            for (u32 y = x;;) {
                if (!live && asked > 0 && vol_find(g.vols, asked, mode_obj(p8(y)))) live = true;
                end = w32(p8(y), 0);
                if (!end || u32(w32(p8(end), 8)) != u32(w32(p8(x), 8))) break;
                y = end;
            }
            for (u32 y = x; y != end; y = w32(p8(y), 0)) {
                u8* yb = p8(y);
                if (!yb[0x10]) continue;
                const CamVol2* v = asked > 0 ? vol_find(g.vols, asked, mode_obj(yb)) : nullptr;
                if (v) {
                    f32at(yb, 0xc) = f32(v->weight);
                    if (live) w32(s, 0xa4) = x;
                } else if (live) {
                    w32(yb, 0xc) = 0u;
                    w32(s, 0xa4) = x;
                } else if (def_flags(mode_obj(yb)) & 0x200000) {
                    yb[0x10] = 0;
                }
            }
            if (!end) break;
            x = end;
        }
    }
    if (changed && !u32(g.hold) && !u32(g_00576758)) {
        player_controls_turn2(follow_pad_channels2(), a, s[0xe4] ? s + 0xe8 : nullptr);
        s[0xe4] = 0;
    }
    if (const s32 h = g.hold) g.hold = h - 1;
    g.count = s32(g.next_count);
    blend_walk2(s);
}

// @gow2 000565f8  the frame's step in seconds
f32 follow_frame_time2() { return g_0056baec; }

// @gow2 0005dcf0  a look between a and b at t (out may be a): every word mixed straight, then the yaw (+0x10) the short
// way round
void cam_look_lerp2(f32 t, const u8* a, const u8* b, u8* out) {
    const f32 ya = *reinterpret_cast<const be<f32>*>(a + 0x10), yb = *reinterpret_cast<const be<f32>*>(b + 0x10);
    for (u32 i = 0; i < 0x40; i += 4) {
        const f32 x = *reinterpret_cast<const be<f32>*>(a + i);
        const f32 y = *reinterpret_cast<const be<f32>*>(b + i);
        f32at(out, i) = t * (y - x) + x;
    }
    f32at(out, 0x10) = angle_lerp_deg(ya, yb, t);
}

// @gow2 0039e610  the looks of the blends from the first one mixed by their weights (+0x18) into out; true when two
// or more were mixed. (The PS3 code then tests the total weight against a constant and does the same either way.)
bool cam_looks_blend2(u8* out, u32 first) {
    const u8* cur = nullptr;
    bool mixed = false;
    u8 tmp[0x40];
    f32 total = 0.0f;
    for (u32 b = first; b; b = w32(p8(b), 0)) {
        const f32 w = f32at(p8(b), 0x18);
        total = total + w;
        const u8* look = p8(w32(p8(b), 0x14)) + 0x90;
        if (!cur) {
            cur = look;
            continue;
        }
        cam_look_lerp2(w / total, cur, look, tmp);
        mixed = true;
        cur = tmp;
    }
    std::memcpy(out, cur, 0x40);   // (no blend: the PS3 code reads address 0)
    return mixed;
}

// @gow2 00058644  the modes' frame: the blends from the last one back, a group at a time (the run pushed in one change,
// +8): the group's time (+0x20) runs on and its share of what is left of the weight (1, then less) follows its ease
// (the oldest blend's +0x1c length, +0x24 / +0x28 slopes); each blend in it gets its weight's part of the share
// (+0x18) and the group's time; blends without weight are dropped, and once nothing is left so are all the older
// ones. Then every mode's frame runs, each blend's definition effect (+0x114) gets its weight as key 2, the looks are
// mixed into the follow look (+0x10, its yaw the weighted mean direction of the modes' yaws); a single look with no
// stick turn (+0xb0) only copies the last blend's mode matrix to +0x50, otherwise the turn is mixed in (with +2 set and
// the volume flags' 0x2000) and the look made the matrix
void follow_modes_frame2(u8* s) {
    blend_walk2(s);
    f32 left = 1.0f;
    for (u32 bb = w32(s, 0xa8); bb;) {
        u8* last = p8(bb);
        u8* first = last;
        f32 sum = f32at(last, 0xc);
        for (u32 p = w32(last, 4); p && u32(w32(first, 8)) == u32(w32(p8(p), 8)); p = w32(first, 4)) {
            first = p8(p);
            sum = sum + f32(f32at(first, 0xc));
        }
        if (sum <= 0.0f) {
            sum = 1.0f;
            f32at(first, 0xc) = 1.0f;
        }
        f32 time = f32at(first, 0x20);
        if (time < 0.0f) {
            time = 0.0f;
            f32at(first, 0x20) = 0.0f;
        }
        const f32 now = follow_frame_time2() + time;
        f32at(first, 0x20) = now;
        f32 k = 1.0f;
        if (now < f32(f32at(first, 0x1c)))
            k = ease_hermite2(now / f32(f32at(first, 0x1c)), f32at(first, 0x24), f32at(first, 0x28));
        k = k * left;
        const u32 stop = w32(first, 4);
        left = left - k;
        const f32 per = k / sum;
        // (the PS3 code also lists the blends' effect ids here, without a use)
        u32 cur = bb;
        u32 nx = w32(last, 4);
        for (;;) {
            u8* b = p8(cur);
            const f32 w = f32at(b, 0xc);
            if (w > 0.0f) {
                f32at(b, 0x20) = f32(f32at(first, 0x20));
                f32at(b, 0x1c) = f32(f32at(first, 0x1c));
                f32at(b, 0x18) = per * w;
            } else {
                blend_remove2(s, b);
            }
            if (stop == nx) break;
            cur = nx;
            nx = w32(p8(cur), 4);
        }
        if (left <= 0.0f) {
            for (u32 x = stop; x;) {
                const u32 p = w32(p8(x), 4);
                blend_remove2(s, p8(x));
                x = p;
            }
            break;
        }
        bb = stop;
    }
    blend_walk2(s);
    for (u32 n = w32(s, 0x98); n != addr_of(s + 0x98); n = w32(p8(n), 0)) cam_mode_frame2(p8(n));
    for (u32 b = w32(s, 0xa0); b; b = w32(p8(b), 0)) {
        const u32 fx = w32(p8(w32(p8(w32(p8(b), 0x14)), 0x4c)), 0x114);
        if (fx) render::render_effect_key_add(ptr<render::RenderEffect>(u32(w32(p8(fx), 8))), 2, fx, f32at(p8(b), 0x18));
    }
    u8* look = s + 0x10;
    const bool mixed = cam_looks_blend2(look, w32(s, 0xa0));
    if (!mixed && f32(f32at(s, 0xb0)) <= 0.0f) {
        *mat_at(s, 0x50) = *mat_at(p8(w32(p8(w32(s, 0xa8)), 0x14)), 8);
        return;
    }
    // the yaw: the direction of the weighted mean of the modes' yaw vectors. (The PS3 code also notes a stick-free yaw
    // mode and a short mean, but takes the same path after either.)
    f32 c = 0.0f, sn = 0.0f;
    for (u32 b = w32(s, 0xa0); b; b = w32(p8(b), 0)) {
        const f32 w = f32at(p8(b), 0x18);
        const f32 a = f32(f32at(p8(w32(p8(b), 0x14)), 0xa0)) / 180.0f * kPi2;
        c = w * math::sin_cos(a, 1) + c;
        sn = w * math::sin_cos(a, 0) + sn;
    }
    f32at(s, 0x20) = math::atan2_xy(sn, c) / kPi2 * 180.0f;
    if (static const bool el = std::getenv("GOWC_EYELOG") != nullptr; el && g_eyelog_frames2 > 0) {   // (n1 test aid)
        --g_eyelog_frames2;
        auto fl = [](const u8* p, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p + off)); };
        const u8* cut = p8(w32(s, 0xac));
        std::fprintf(stderr, "[cutlook] amount %g mixed %d h2 %u fl2000 %u own %.1f %.1f %.1f %.1f %.1f | cut %08x %.1f %.1f %.1f %.1f %.1f\n",
                     f32(f32at(s, 0xb0)), int(mixed), u32(u16(h16(s, 2))), (u32(g_follow_vols2.flags) & 0x2000) ? 1u : 0u,
                     fl(look, 0), fl(look, 4), fl(look, 8), fl(look, 0x10), fl(look, 0x14), addr_of(cut),
                     cut ? fl(cut, 0) : 0.0f, cut ? fl(cut, 4) : 0.0f, cut ? fl(cut, 8) : 0.0f, cut ? fl(cut, 0x10) : 0.0f, cut ? fl(cut, 0x14) : 0.0f);
    }
    if (f32(f32at(s, 0xb0)) > 0.0f && u16(h16(s, 2)) != 0 && (u32(g_follow_vols2.flags) & 0x2000))
        cam_look_lerp2(f32at(s, 0xb0), look, p8(w32(s, 0xac)), look);
    cam_look_to_mat(mat_at(s, 0x50), reinterpret_cast<const CamLook*>(look));
}

// @gow2 00056840  the under-water sound: the level (+0x128) rises by the frame's step while the volume flags have
// 0x8000 and falls otherwise, kept within 0 and the sound globals' +0x1c; as a fraction k of it the buses 0x39 get the
// level k * (+0x10 - 1) + 1, bus 1 k * (+0x18 - 1) + 1 and bus 10 level 1, buses 0x39 and 10 the value k * (+0x14)
void follow_water_sound2(u8* s) {
    f32 lvl = f32at(s, 0x128);
    if (u32(g_follow_vols2.flags) & 0x8000)
        lvl = lvl + follow_frame_time2();
    else
        lvl = lvl - follow_frame_time2();
    f32at(s, 0x128) = lvl;
    const f32 top = f32at(p8(g_00821e50), 0x1c);
    if (!(lvl > 0.0f)) lvl = 0.0f;
    if (!(lvl < top)) lvl = top;
    f32at(s, 0x128) = lvl;
    const f32 k = lvl / top;
    u8* g = p8(g_00821e50);
    const s32 v = s32(k * f32(s16(h16(g, 0x14))));
    snd::sound_buses_set(0x39, k * (f32(f32at(g, 0x10)) - 1.0f) + 1.0f, v);
    g = p8(g_00821e50);
    snd::sound_buses_set(2, k * (f32(f32at(g, 0x18)) - 1.0f) + 1.0f, 0);
    snd::sound_buses_set(0x400, 1.0f, v);
}

// @gow2 00058f80  the follow camera's frame: the volumes weighed (on a reset, a push at once, or when the faders end;
// otherwise after the frame when there is a player), the modes run; the right stick turns the camera (the current
// definition's pitch / yaw modes other than 0 and 4, not when +2 is 1 or +4 is 3), eased into +0xb4 by 0.1; the game
// camera is that turn on the modes' matrix (+0x50) with their fov (+0x40); the viewport's fov scale (+0x44, against a
// 4:3 frame); the told object gets the matrix and a point +0x48 x16 out from the focus; the under-water effect follows
// the definition's flag 0x20000; the sway effect runs last
namespace {
// PC feature (no PS3 counterpart): solid-wall segment raycast for pc_camera::gameplay (issue #100: prevents
// CameraDistance > 100% and right-stick orbit nudge from pushing the camera behind level walls/ceilings/floors).
// Saves and restores coll_query2() / coll_hit2() so game physics are completely untouched.
bool gow2_cam_wall_ray(const float from[3], const float to[3], float* hit_dist) {
    const u32 world = u32(g_006b9ce8);
    if (!world) return false;
    const CollQuery2 saved_q = coll_query2();
    const CollHit2 saved_h = coll_hit2();
    CollQuery2& q = coll_query2();
    q = CollQuery2{};
    q._00 = 0x80000000u;     // static level sheets only (ignores creatures, Kratos, triggers)
    q.mask = 0x4d330042u;    // skip water / camera / non-solid sheets (matches blood_spots2.cpp)
    q.flags = 2u;            // nearest contact
    const u32 hit = level_hit_segment2(
        world, engine::Vec4{from[0], from[1], from[2], 1.0f}, engine::Vec4{to[0], to[1], to[2], 1.0f});
    bool blocked = false;
    if (hit != 0) {
        const CollHit2& h = coll_hit2();
        const float dx = f32(h.point.x) - from[0];
        const float dy = f32(h.point.y) - from[1];
        const float dz = f32(h.point.z) - from[2];
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (std::isfinite(d)) {
            *hit_dist = d;
            blocked = true;
        }
    }
    coll_query2() = saved_q;
    coll_hit2() = saved_h;
    return blocked;
}
}  // namespace

void follow_cam_update2(u8* s) {
    FollowVols2& g = g_follow_vols2;
    bool weighed;
    if (s[0xe4] || s[0]) {
        weighed = true;
        follow_volumes_weigh2(s);
    } else {
        weighed = fader_count_due2();
        if (weighed) follow_volumes_weigh2(s);
    }
    follow_modes_frame2(s);
    u8* def10 = p8(w32(p8(w32(p8(w32(s, 0x15c)), 0x4c)), 0x1c)) + 0x10;
    g.flags_last = u32(g.flags);
    engine::Mat4 turn;
    set_identity(&turn);
    g.flags = u32(w32(def10, 8));
    if (h16(s, 2) != 1 && h16(s, 4) != 3) {
        const s16 pitch = h16(def10, 0xc);
        if (pitch != 0 && pitch != 4) engine::mat_rotate_x(&turn, f32(*reinterpret_cast<be<f32>*>(g_00822544 + 0x74)) * -0.5235988f);
        const s16 yaw = h16(def10, 0xe);
        if (yaw != 0 && yaw != 4) engine::mat_rotate_y(&turn, f32(*reinterpret_cast<be<f32>*>(g_00822544 + 0x70)) * -0.5235988f);
    }
    // the turn as a quaternion, eased from +0xb4
    be<f32> rows[12];
    for (int i = 0; i < 12; ++i) rows[i] = turn.m[i];
    be<f32> q[4], from[4], eased[4];
    math::mat3_to_quat(q, rows);
    for (int i = 0; i < 4; ++i) from[i] = f32at(s, 0xb4 + 4 * i);
    math::quat_slerp2(engine::pc_ease2(0.1f), 0.0f, eased, from, q);
    const f32 x = eased[0], y = eased[1], z = eased[2], w = eased[3];
    f32at(s, 0xc0) = w;
    f32at(s, 0xb4) = x;
    f32at(s, 0xb8) = y;
    f32at(s, 0xbc) = z;
    {
        const f32 x2 = x + x, y2 = y + y, z2 = z + z;
        const f32 xx = x * x2, yy = y * y2, zz = z * z2;
        const f32 xw = x2 * w, zw = z2 * w, xz = x * z2, yw = y2 * w, xy = x * y2, yz = y * z2;
        turn.m[11] = 0.0f;
        turn.m[3] = 0.0f;
        turn.m[7] = 0.0f;
        turn.m[8] = xz + yw;
        turn.m[4] = xy - zw;
        turn.m[9] = yz - xw;
        turn.m[1] = zw + xy;
        turn.m[2] = xz - yw;
        turn.m[6] = yz + xw;
        turn.m[0] = 1.0f - (zz + yy);
        turn.m[10] = 1.0f - (yy + xx);
        turn.m[5] = 1.0f - (zz + xx);
    }
    engine::Mat4 cm;
    render::mat4_mul(&cm, &turn, mat_at(s, 0x50));
    engine::Camera* cam = game_cam(s);
    {
        // PC feature (no PS3 counterpart): the camera options - field of view, distance (clamped against level walls),
        // nudge, the debug free camera (platform/pc_camera.h; all off: nothing changes) about the follow look's point
        // (+0x10), yielding to exact PS3 framing (weight = 0) during cutscene blends (+0xb0), locked controls
        // (cutscenes/QTEs) or active scripted camera objects. The told object below keeps the PS3's matrix.
        float m[16], f = f32(f32at(s, 0x40));
        for (int i = 0; i < 16; ++i) m[i] = f32(cm.m[i]);
        const float focus[3] = {f32(f32at(s, 0x10)), f32(f32at(s, 0x14)), f32(f32at(s, 0x18))};
        const float cut = w32(s, 0xac) ? f32(f32at(s, 0xb0)) : 0.0f;
        const bool controls_locked = u32(g_00576758) != 0;
        const bool hero_ctl_locked = (u32(*reinterpret_cast<const be<u32>*>(g_005775b8 + 0xa0)) & 8u) != 0;
        const bool script_cam = u32(g_0058cd94) != 0 && u32(*ptr<be<u32>>(u32(g_0058cd94) + 0xa8)) != 0;
        const float weight = (controls_locked || hero_ctl_locked || script_cam) ? 0.0f : (1.0f - cut);
        if (platform::pc_camera::gameplay(m, &f, focus, weight, gow2_cam_wall_ray)) {
            engine::Mat4 pc;
            for (int i = 0; i < 16; ++i) pc.m[i] = m[i];
            cam_local_set2(cam, pc);
            cam = game_cam(s);
            cam->fov = f;
        } else {
            cam_local_set2(cam, cm);
            cam = game_cam(s);
            cam->fov = f32(f32at(s, 0x40));
        }
    }
    cam->dirty = u32(cam->dirty) | 1;
    // the viewport: a fixed 4:3 frame (0x724 / 0x728), else the device's aspect against 4:3
    const f32 fs = f32at(s, 0x44);
    f32 base, slope;
    if (u32(g._724) | u32(g._728)) {
        base = 1.3333333f;     // 0x3faaaaaa
        slope = -0.33333325f;  // 0xbeaaaaa8
    } else {
        base = render::gfx_aspect_now() / 1.3333334f;   // 0x3faaaaab
        slope = 1.0f - base;
    }
    render::view_set_viewport(0.0f, 0.0f, 1.0f, 1.0f, std::fmaf(fs, slope, base), 1.0f, ptr<render::View>(u32(w32(s, 0xc))));
    // the told object: the camera's matrix, its point +0x48 x16 out from the focus (+0x10) toward the camera
    const f32 px = cm.m[12], py = cm.m[13], pz = cm.m[14];
    f32 dy = py - f32(f32at(s, 0x14));
    f32 dx = px - f32(f32at(s, 0x10));
    f32 dz = pz - f32(f32at(s, 0x18));
    const f32 dist = f32(f32at(s, 0x48)) * 16.0f;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    u8* told = p8(w32(s, 0x160));
    const f32 ox = std::fmaf(dist, dx, f32(f32at(s, 0x10)));
    const f32 oy = std::fmaf(dist, dy, f32(f32at(s, 0x14)));
    const f32 oz = std::fmaf(dist, dz, f32(f32at(s, 0x18)));
    std::memcpy(told + 0x10, &cm, 0x30);
    f32at(told, 0x40) = ox;
    f32at(told, 0x44) = oy;
    f32at(told, 0x48) = oz;
    f32at(told, 0x4c) = 1.0f;
    w32(p8(w32(s, 0x160)), 0xc) = 0u;
    follow_water_sound2(s);
    // under water (flag 0x20000): its effect found on entering, dropped on leaving; its key set while in
    const u32 now = g.flags, changed = now ^ u32(g.flags_last);
    if (now & changed & 0x20000)
        g.water_fx = render::effect_find2("FSE_UnderwaterEffect", cam_mode_level2(p8(w32(s, 0x15c))));
    else if (changed & ~now & 0x20000)
        g.water_fx = 0u;
    if ((u32(g.flags) & 0x20000) && u32(g.water_fx)) {
        const u32 fx = g.water_fx;
        render::render_effect_key_add(ptr<render::RenderEffect>(u32(w32(p8(fx), 8))), 0, fx, 1.0f);
    }
    if (g_00577968 && !weighed) follow_volumes_weigh2(s);
    {   // TEMP b130 GOWC_CAMLOG=n: the camera every n frames
        static const int every = [] { const char* e = std::getenv("GOWC_CAMLOG"); return e ? std::atoi(e) : 0; }();
        static int cnt = 0;
        if (every && ++cnt % every == 0) {
            u8* md = p8(w32(s, 0x15c));
            u8* dd = p8(w32(p8(w32(md, 0x4c)), 0x1c));
            f32 fc[5];
            b130_fade_dump(fc);
            std::printf("[cam] %d pos %.1f %.1f %.1f fwd %.2f %.2f %.2f fov %.3f focus %.1f %.1f %.1f def %08x fl %08x blends %08x fade %g (%.2f %.2f %.2f %.2f)\n",
                        cnt, f32(cm.m[12]), f32(cm.m[13]), f32(cm.m[14]), f32(cm.m[8]), f32(cm.m[9]), f32(cm.m[10]), f32(f32at(s, 0x40)), f32(f32at(s, 0x10)),
                        f32(f32at(s, 0x14)), f32(f32at(s, 0x18)), addr_of(dd), u32(g.flags), u32(w32(s, 0xa0)), fc[4], fc[0], fc[1], fc[2], fc[3]);
            if (u32 e = g_0057795c) std::printf("[cam]  ent %08x %.1f %.1f %.1f\n", e, f32(f32at(p8(e), 0x64)), f32(f32at(p8(e), 0x68)), f32(f32at(p8(e), 0x6c)));
            std::fflush(stdout);
        }
    }
    s[0] = 0;
    s[0xe4] = 0;
    camera_sway_frame2(ptr<render::CameraSwayFx>(u32(g_0058cd98)));
}

// PC feature (no PS3 counterpart): photo mode's camera (platform/pc_camera.h), from the playing frame while the
// world is held: the follow camera's (the one GOW2 shows; cutscene cameras blend into it) is flown, and given back
// as it was when photo mode ends.
void pc_photo_camera_frame2() {
    u8* s = ptr<u8>(u32(g_follow_vols2.state));
    engine::Camera* c = s ? game_cam(s) : nullptr;
    if (!c || s16(c->joint) != -1) {
        platform::pc_camera::photo_abort();
        return;
    }
    float m[16], f = f32(c->fov);
    for (int i = 0; i < 16; ++i) m[i] = f32(c->local.m[i]);
    if (!platform::pc_camera::photo_frame(m, &f)) return;
    engine::Mat4 pc;
    for (int i = 0; i < 16; ++i) pc.m[i] = m[i];
    cam_local_set2(c, pc);
    c->fov = f;
    c->dirty = u32(c->dirty) | 1;
}

// @gow2 000596b0  the follow camera's frame: the kept matrix put back, the pad's description set, the frame, the
// matrix kept, the shakes
void follow_cam_frame2(u8* s) {
    follow_cam_restore_local2(s);
    engine::channel_set_set_desc(follow_pad_channels2(), &g_pad_desc2);
    follow_cam_update2(s);
    follow_cam_keep_local2(s);
    follow_cam_shake2(s);
}

// ---------------------------------------------------------------------------------------------------------
// the follow handle (GOW1 hero_handle_run 0x352454's shape; GOW2's handles keep run at +0x3c, release at +0x48 and
// their state at +0x50)

namespace {
// @gow2 0039f61c  the handle's run after its first: the camera's frame
void follow_handle_tick2(u8* o) { follow_cam_frame2(p8(w32(o, 0x50))); }

// @gow2 0039da08  the handle let go: the follow camera taken down and freed
void follow_handle_release2(u8* o) {
    if (const u32 st = w32(o, 0x50)) {
        follow_cam_destruct2(p8(st));
        mem::free(p8(st));
    }
    w32(o, 0x50) = 0u;
}
}  // namespace

// @gow2 0039f628  the follow handle's first run: the follow camera made (0x1f4 bytes); once the handle is active and
// its instance not asleep (+4 bit 0), the run becomes 0x39f61c and the camera's first frame runs
void follow_cam_handle_run2(u8* o) {
    if (!w32(o, 0x50)) {
        auto* st = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x1f4, 0x10));
        follow_cam_construct2(st);
        w32(o, 0x50) = addr_of(st);
    }
    w32(o, 0x48) = fn_addr(follow_handle_release2);
    if (!(u16(*reinterpret_cast<be<u16>*>(o + 4)) & 4)) return;
    if (const u32 in = w32(o, 0x18); in && (u16(*ptr<be<u16>>(in + 4)) & 1)) return;
    w32(o, 0x3c) = fn_addr(follow_handle_tick2);
    if (h16(o, 0x2a) < 0) return;
    follow_cam_frame2(p8(w32(o, 0x50)));
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00097218  the pad channels' hold reset: +0x118 cleared, +0x11c takes the source's +0x40, +0x120..+0x12c the
// channels' current values (+0xb8..+0xc4)
void pad_channels_hold_reset2(u8* p) {
    const f32 a = f32(*reinterpret_cast<be<f32>*>(p + 0xb8));
    const f32 d = f32(*reinterpret_cast<be<f32>*>(p + 0xc4));
    const f32 c = f32(*reinterpret_cast<be<f32>*>(p + 0xc0));
    *reinterpret_cast<be<u32>*>(p + 0x118) = 0u;
    const f32 src = f32(*ptr<be<f32>>(u32(*reinterpret_cast<be<u32>*>(p + 4)) + 0x40));
    const f32 b = f32(*reinterpret_cast<be<f32>*>(p + 0xbc));
    *reinterpret_cast<be<f32>*>(p + 0x11c) = src;
    *reinterpret_cast<be<f32>*>(p + 0x120) = a;
    *reinterpret_cast<be<f32>*>(p + 0x12c) = d;
    *reinterpret_cast<be<f32>*>(p + 0x124) = b;
    *reinterpret_cast<be<f32>*>(p + 0x128) = c;
}

// @gow2 000573c4  (GOW1 cam_controls_hold 0x519d0, hero_camera.cpp) with a player: the camera's pad channels' hold
// reset, and the camera holds the controls `frames` frames
void cam_controls_hold2(s32 frames) {
    if (!u32(g_00577968)) return;
    pad_channels_hold_reset2(reinterpret_cast<u8*>(follow_pad_channels2()));
    g_follow_vols2.hold = frames;
}

// @gow2 0004475c  (GOW1 controls_lock_set 0x39a5c, the same code; the hold is GOW2's) one of the two control locks
// (words 1 and 2 at 0x576758) set; word 0 tells if either is on; with both off the camera holds the controls two
// more frames
void controls_lock_set2(s32 which, s32 on) {
    auto* v = reinterpret_cast<be<s32>*>(&g_00576758);
    v[0] = 0;
    v[1 + which] = on;
    if (s32(v[2]) != 0 || s32(v[1]) != 0) {
        v[0] = 1;
        return;
    }
    cam_controls_hold2(2);
}

// @gow2 0008a670  (GOW1 sphere_in_view 0x73308) a sphere (radius .w) inside the follow camera's view (its state +0xc):
// in front of the near plane and past the far one (camera space looks down -z), inside the left/right and top/bottom
// planes; 0 with no camera or no view
s32 sphere_in_view2(engine::Vec4 s) {
    const u32 st = g_follow_vols2.state;
    if (!st) return 0;
    auto* v = ptr<render::View>(u32(*ptr<be<u32>>(st + 0xc)));
    if (!v) return 0;
    const f32 r = s.w;
    engine::Vec4 c;
    render::view_to_camera2(&c, v, engine::Vec4{f32(s.x), f32(s.y), f32(s.z), 1.0f});
    const f32 x = c.x, y = c.y, z = c.z;
    if (z - r >= f32(v->near_plane)) return 0;
    if (r + z <= f32(v->far_plane)) return 0;
    if (z * f32(v->planes[0].z) <= std::fabs(x * f32(v->planes[0].x)) - r) return 0;
    return z * f32(v->planes[1].z) <= std::fabs(y * f32(v->planes[1].y)) - r ? 0 : 1;
}

}  // namespace gowc::game

// ---------------------------------------------------------------------------------------------------------
// a level going (level_queue_frame2's kLvl2ActivateStep)
namespace gowc::game {
u32 object_level2(u32 obj);                         // (records_save2.cpp) an object's level (+0x88 of its slot 20)
void follow_list_level_gone2(u8* list, u32 level);   // 0x60e00 (follow_list2.cpp)

// @gow2 00059cf4  the follow camera forgets a level: its game camera's object (+8 +0x18) there: no camera (+8 0);
// the follow list's entries of that level dropped; then each blend whose mode's definition object (+0x14 +0x4c +0x18)
// lives there: the current mode's (+0x15c) resets the camera (and ends the walk), any other is taken off the list
void follow_cam_level_gone2(u8* s, u32 level) {
    if (const u32 cam = w32(s, 8)) {
        if (const u32 o = w32(p8(cam), 0x18); o && object_level2(o) == level) w32(s, 8) = 0u;
    }
    follow_list_level_gone2(g_005774f0, level);
    for (u32 b = w32(s, 0xa0); b;) {
        u8* bl = p8(b);
        const u32 next = w32(bl, 0);
        const u32 mode = w32(bl, 0x14);
        if (object_level2(w32(p8(w32(p8(mode), 0x4c)), 0x18)) == level) {
            if (mode == u32(w32(s, 0x15c))) {
                follow_cam_reset2(s, nullptr);
                return;
            }
            blend_walk2(s);
            blend_remove2(s, bl);
            blend_walk2(s);
        }
        b = next;
    }
}

// @gow2 00059e98  (the follow camera's state, when there is one)
void follow_cam_level_gone_any2(engine::ObjClass* level) {
    if (const u32 s = g_follow_vols2.state) follow_cam_level_gone2(p8(s), addr_of(level));
}

}  // namespace gowc::game
