// SuperMedo God of War Collection PC - decompiled GOW2: the camera object (0xac bytes) and the script handle that
// owns it (spawned by game_camera_object_init2, game_systems2.cpp). GOW1's nearest is the hero handle's camera
// (src/gow1/game/hero_camera.cpp hero_handle_run 0x352454, a 0x8e4-byte camera); GOW2's object only binds the
// "goCamera" instance and runs a small blend state machine.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/hero_camera.h"
#include "gow2/game/follow_cam2.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_0058cd90;   // a word cleared with the camera object
extern gowc::be<gowc::u32> g_0058cd94;   // the camera object in use
extern gowc::be<gowc::u32> g_0058dc34;   // an object whose +0x68c bit 1 the reset clears
extern gowc::be<gowc::u32> g_0058dc30;   // the screen object's held target (a handle)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds (GOW1 0x52b750)
extern gowc::be<gowc::u32> g_0057795c;   // the followed entity (script_frame2.cpp)
extern gowc::be<gowc::u32> g_00821e50;   // the SND_Globals object: +0x20 the camera distance cap
}

int g_eyelog_frames2 = 0;   // (n1 test aid: follow_cam2.cpp logs the cut look this many frames)

namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
Instance* instance_from_name2(const char* name);   // 0x24ee58 (instance2.cpp)
void model_alloc_world_joints2(Model* m);          // 0x257a44 (model2.cpp)
void instance_def_release2(Instance* in);          // 0x24ea98 (instance_put2.cpp)
void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);  // 0x24caa0 (instance2.cpp)
s32 anim_record_find_anim2(u8* record, u32 hash, s32 any_kind);  // 0x224c10 (hit_volume2.cpp)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384 (model2.cpp)
void anim_player_seek2(void* anim, f32 time);                    // 0x20e36c (class3_track2.cpp)
void anim_player_update2(Obj* anim);                             // 0x20e67c (class3_track2.cpp)
}  // namespace gowc::engine

namespace gowc::game {

void actor_effects_stop2(f32 a, f32 b, f32 c, u8* actor, s32 which, u8 flag);   // 0x62934 (creature2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);    // 0x256c6c (creature2.cpp)
void cam_entity_point2(engine::Vec4* out, u32 ent, u8* mode);   // 0x60974 (follow_cam2.cpp)
void camera_object_reset2();
f32 camera_width2(u8* cam);
void camera_blend_update2(u8* cam);
void follow_cam_set_look2(u8* look, f32 amount);
u32 vec4_lerp2(const u8* a, const u8* b, u8* out, f32 t);

// @gow2 0025b6d0  an ease of t (0..1) with the start and end slopes 1 - a and 1 - b (a cubic Hermite from 0 to 1)
f32 ease_hermite2(f32 t, f32 a, f32 b) {
    const f32 t2 = t * t, t3 = t * t2;
    const f32 ends = t3 * -2.0f + t2 * 3.0f;
    return (1.0f - b) * (t3 - t2) + ((1.0f - a) * (t + (t2 * -2.0f + t3)) + ends);
}

// @gow2 0025b710  the cube root with its sign
f32 cube_root_signed2(f32 x) {
    if (x < 0.0f) return -render::cube_root(-x);
    return render::cube_root(x);
}

// @gow2 0025b760  the inverse of ease_hermite2: the t in 0..1 whose ease is y. The ease as a cubic
// c3 t^3 + c2 t^2 + c1 t (c1 = 1 - a, c3 = c1 + (1 - b) - 2): near-linear and near-quadratic cases first (|c| under
// 1e-5); else the depressed cubic around its turning point: one real root (Cardano), a double root (the second one
// when the first is out of -0.0001..1.0001) or three (the cosine form, the first of the three in range). Clamped
// to 0..1
f32 ease_hermite_inverse2(f32 y, f32 a, f32 b) {
    const f32 c1 = 1.0f - a;   // TOC 0x53ef30
    const f32 b1 = 1.0f - b;
    const f32 c2 = std::fmaf(c1, -2.0f, 3.0f) - b1;   // TOC 0x53ef28, 0x53ef2c
    const f32 c3 = (c1 + b1) - 2.0f;                   // TOC 0x53ef38
    const f32 eps = 1e-5f, lo = -0.0001f, hi = 1.0001f;   // TOC 0x53ef3c, 0x53ef44, 0x53ef48
    if (!(std::fabs(c3) >= eps)) {
        if (std::fabs(c2) < eps) return c1 == 0.0f ? y : y / c1;
        const f32 off = c1 / (c2 * -2.0f);
        const f32 root = std::sqrt(std::fmaf(c1, c1, -y * (c2 * -4.0f))) / (c2 + c2);   // TOC 0x53ef40
        const f32 t = root + off;
        if (t >= lo && t <= hi) return t;
        return root - off;
    }
    const f32 m3 = c3 * -3.0f;   // TOC 0x53ef4c
    const f32 two3 = c3 + c3;
    const f32 s = c2 / m3;                                   // the turning point
    const f32 p = std::fmaf(c2, c2, c1 * m3);
    f32 r = p / (c3 * (c3 * 9.0f));                          // TOC 0x53ef50
    r = r * r;
    const f32 q4 = (p * std::bit_cast<f32>(0x3ee38e39u)) * r;   // TOC 0x53ef54 (4/9)
    const f32 at = std::fmaf(s, std::fmaf(s, std::fmaf(c3, s, c2), c1), -y);   // the cubic at s, less y
    const f32 disc = std::fmaf(at, at, -q4);
    f32 t;
    if (disc > eps) {
        const f32 sq = std::sqrt(disc);
        t = s - cube_root_signed2((at - sq) / two3);
        t = t - cube_root_signed2((at + sq) / two3);
    } else if (disc >= -eps) {   // TOC 0x53ef58
        const f32 g = cube_root_signed2(at / two3);
        t = s + g;
        if (t < lo || !(t <= hi)) {
            t = std::fmaf(g, -2.0f, s);
            if (!(t > 0.0f)) return 0.0f;
            return t >= 1.0f ? 1.0f : t;
        }
    } else {
        const f32 ang = math::acos_poly(-at / std::sqrt(q4)) / 3.0f;
        const f32 amp = std::sqrt(p) / (c3 * 3.0f);
        const f32 k = amp + amp;
        const f32 third = std::bit_cast<f32>(0x40060a92u);   // TOC 0x53ef5c (2 pi / 3)
        t = std::fmaf(k, math::sin_cos(ang, 1), s);
        if (t < lo || !(t <= hi)) {
            t = std::fmaf(k, math::sin_cos(third - ang, 1), s);
            if (t < lo || !(t <= hi)) t = std::fmaf(k, math::sin_cos(ang + third, 1), s);
        }
    }
    if (t <= 0.0f) return 0.0f;   // TOC 0x53ef34
    return t >= 1.0f ? 1.0f : t;
}

namespace {
be<u32>& w32(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
be<f32>& f32at(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }
be<u16>& h16(u8* p, u32 off) { return *reinterpret_cast<be<u16>*>(p + off); }

// the blend's states (+0xa8)
enum : u32 { kCamIdle = 0, kCamFadeIn = 1, kCamFollow = 2, kCamHeld = 3, kCamFadeOut = 4 };

// a half float (the parameters' +6) as a float: its bits moved into place and scaled by 2^112 (0x07800000 is 2^-112)
f32 half_to_float(u16 h) {
    const u32 bits = ((u32(h) << 16) & 0x80000000u) | ((u32(h) << 13) & 0x0fffe000u);
    f32 v, scale;
    const u32 sb = 0x07800000u;
    std::memcpy(&v, &bits, 4);
    std::memcpy(&scale, &sb, 4);
    return v / scale;
}
}  // namespace

// @gow2 000ff0f4 @gow2 000ff190  the camera object made: it becomes the one in use, its fields cleared, and the "goCamera"
// instance is looked up (its model's world joints made) and handed straight back to its level's cache
void camera_object_construct2(u8* cam, void* /*handle*/) {
    g_0058cd94 = addr_of(cam);
    h16(cam, 0x1c) = 0xffff;
    h16(cam, 0x1a) = 0xffff;
    h16(cam, 0x18) = 0xffff;
    w32(cam, 0x14) = 0u;
    w32(cam, 0x10) = 0u;
    w32(cam, 0x20) = 0u;
    w32(cam, 0x28) = 0u;
    w32(cam, 0x2c) = 0u;
    w32(cam, 0x24) = 0u;
    h16(cam, 0x1e) = 0;
    w32(cam, 0xa8) = kCamIdle;
    engine::Instance* in = engine::instance_from_name2("goCamera");
    w32(cam, 0x20) = addr_of(in);
    engine::model_alloc_world_joints2(in->model.get());
    engine::instance_def_release2(ptr<engine::Instance>(u32(w32(cam, 0x20))));
    w32(cam, 0x20) = 0u;
}

// @gow2 001007ec  the camera object's frame: its clock (+0x34) runs on; the blend (+0x10) fades in over the
// parameters' (+0x24) time +0x24 (its ease +0x28 / +0x2c), follows, holds, and fades out over +0x30 (its ease +0x34 /
// +0x38: each fade a block {time, ease a, ease b}, read through r9 = params + 0x24 / + 0x30); then the view (+0x38)
// gets the blend times the target's weight (+0x78)
void camera_object_frame2(u8* cam, void* /*handle*/) {
    const f32 t = f32(f32at(cam, 0x34)) + f32(g_0056baec);
    f32at(cam, 0x34) = t;
    const u32 state = w32(cam, 0xa8);
    u8* params = ptr<u8>(u32(w32(cam, 0x24)));
    // the hold check of states 2 and 3: with flag 8 (+0x1e), when the target's distance (its value at the
    // parameters' +6, a half float, scaled by the target model's +0x14 when it has one, less its +0xc) is no more
    // than the parameters' +0x30 plus 0.16, the fade out starts; else a held blend takes the target's value
    auto hold_check = [&]() {
        if (u16(h16(cam, 0x1e)) & 8) {
            u8* target = ptr<u8>(u32(w32(ptr<u8>(u32(w32(cam, 0x2c))), 4)));
            f32 scale = 0.0f;
            if (const u32 model = w32(target, 0x3c)) scale = f32at(ptr<u8>(model), 0x14);
            const f32 d = std::fmaf(scale, half_to_float(h16(params, 6)), -f32(f32at(target, 0xc)));   // (fmsubs)
            if (d <= f32(f32at(params, 0x30)) + 0.16f) {
                w32(cam, 0xa8) = kCamFadeOut;
                camera_blend_update2(cam);
                return;
            }
        }
        if (u32(w32(cam, 0xa8)) == kCamHeld) f32at(cam, 0x7c) = camera_width2(cam);
        camera_blend_update2(cam);
    };
    switch (state) {
    case kCamIdle:
        return;
    case kCamFadeIn:
    case kCamFollow: {
        if (state == kCamFadeIn) {
            const f32 len = f32at(params, 0x24);
            if (t > len) {
                f32at(cam, 0x10) = 1.0f;
                w32(cam, 0xa8) = kCamHeld;
            } else {
                f32at(cam, 0x10) = ease_hermite2(t / len, f32at(params, 0x28), f32at(params, 0x2c));
            }
        }
        const f32 v = camera_width2(cam);
        f32at(cam, 0x9c) = v;
        const u32 s = w32(cam, 0xa8);
        params = ptr<u8>(u32(w32(cam, 0x24)));
        const f32 now = f32at(cam, 0x34);
        if (s != kCamFadeIn && now <= f32(f32at(params, 0x24))) {
            const f32 k = ease_hermite2(now / f32(f32at(params, 0x24)), f32at(params, 0x28), f32at(params, 0x2c));
            f32at(cam, 0x14) = k;
            vec4_lerp2(cam + 0x88, cam + 0x98, cam + 0x78, k);
        } else {
            f32at(cam, 0x78) = f32(f32at(cam, 0x98));
            f32at(cam, 0x7c) = v;
            f32at(cam, 0x80) = f32(f32at(cam, 0xa0));
            f32at(cam, 0x84) = f32(f32at(cam, 0xa4));
            if (s == kCamFollow) w32(cam, 0xa8) = kCamHeld;
        }
        hold_check();
        break;
    }
    case kCamHeld:
        hold_check();
        break;
    case kCamFadeOut: {
        f32 now = t;
        if (u16(h16(cam, 0x1e)) & 8) {
            camera_blend_update2(cam);
            now = f32at(cam, 0x34);
        }
        const f32 len = f32at(params, 0x30);
        if (now > len) {
            w32(cam, 0x10) = 0u;
            w32(cam, 0xa8) = kCamIdle;
        } else {
            f32at(cam, 0x10) = 1.0f - ease_hermite2(now / len, f32at(params, 0x34), f32at(params, 0x38));
        }
        break;
    }
    default:
        break;
    }
    follow_cam_set_look2(cam + 0x38, f32(f32at(cam, 0x10)) * f32(f32at(cam, 0x78)));
}

namespace {
// @gow2 003b443c  the handle's release (+0x48): its camera object freed
void camera_handle_release2(u8* o) {
    if (const u32 cam = w32(o, 0x50)) mem::free(ptr<void>(cam));
    w32(o, 0x50) = 0u;
}
// @gow2 003b4484  the handle's run once started: the camera object's frame
void camera_handle_tick2(u8* o) { camera_object_frame2(ptr<u8>(u32(w32(o, 0x50))), o); }
}  // namespace

// @gow2 003b4490  the camera handle's first run: the camera object made (0xac bytes); once the handle is awake
// (+4 bit 2) and its instance is not asleep (+4 bit 0), the run becomes 0x3b4484 and the object's first frame
// runs (unless the handle's delay is negative)
void camera_handle_run2(u8* o) {
    if (!w32(o, 0x50)) {
        void* cam = mem::heap_alloc(mem::heap_current(), 0xac, 0x10);
        camera_object_construct2(static_cast<u8*>(cam), o);
        w32(o, 0x50) = addr_of(cam);
    }
    w32(o, 0x48) = u32(reinterpret_cast<uintptr_t>(&camera_handle_release2));
    if (!(u16(h16(o, 4)) & 4)) return;
    if (const u32 in = w32(o, 0x18))
        if (u16(h16(ptr<u8>(in), 4)) & 1) return;
    w32(o, 0x3c) = u32(reinterpret_cast<uintptr_t>(&camera_handle_tick2));
    if (s16(u16(h16(o, 0x2a))) < 0) return;
    camera_object_frame2(ptr<u8>(u32(w32(o, 0x50))), o);
}

// @gow2 0011f528
u8* screen_obj2() { return ptr<u8>(u32(g_0058dc34)); }

// @gow2 0011f430  the held target (handle 0x58dc30) as an object: its handle table entry's pointer less 0x38; 0 for a
// stale or flagged handle
u32 held_target2() {
    const u32 h = g_0058dc30;
    if (h & 0xe0000000u) return 0;
    u8* e = ptr<u8>(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w32(e, 0)) != h) return 0;
    const u32 o = w32(e, 8);
    return o ? o - 0x38 : 0;
}

// @gow2 0011fb3c  the held target set: t (an object less 0x38, as held_target2 gives) holds its instance's (+0x3c)
// first plain handle (none: 0). t null: the held object (when live) has all its effects stopped (1, 1, 0, flag 1),
// and nothing is held. Checked against the asm.
void held_target_set2(u32 t) {
    if (t) {
        u8* in = ptr<u8>(u32(w32(ptr<u8>(t), 0x3c)));
        u32 h = 0;
        if (const u32 ring = w32(in, 0xf4)) {
            for (u32 l = w32(ptr<u8>(ring), 0); l != ring; l = w32(ptr<u8>(l), 0))
                if (!(u32(w32(ptr<u8>(l), 8)) & 0xe0000000u)) {
                    h = w32(ptr<u8>(l), 8);
                    break;
                }
        }
        g_0058dc30 = h;
        return;
    }
    const u32 h = g_0058dc30;
    if (!(h & 0xe0000000u)) {
        u8* e = ptr<u8>(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w32(e, 0)) == h)
            if (const u32 o = w32(e, 8)) actor_effects_stop2(1.0f, 1.0f, 0.0f, ptr<u8>(o), -1, 1);
    }
    g_0058dc30 = 0;
}

// @gow2 0011fc64  the lock-on cleared on the screen object s: its +0x6a4 raised to at least v; a held target gets
// message 0x401 (no arguments, through class 19 to its instance) and is let go (held_target_set2(0)). Checked
// against the asm.
void lock_on_clear2(u8* s, f32 v) {
    auto& at = *reinterpret_cast<be<f32>*>(s + 0x6a4);
    if (!(f32(at) >= v)) at = v;
    const u32 t = held_target2();
    if (!t) return;
    engine::InstanceEvent m{};
    m.type = 0x401;
    m.a = 0u;
    m.b = 0u;
    m.c = 0u;
    m.d = 0u;
    engine::message_post2(engine::obj_class_by_index(19), ptr<void>(u32(w32(ptr<u8>(t), 0x3c))), &m);
    held_target_set2(0);
}

// @gow2 00120a7c  `p` inside the screen object's sphere (its +0x30c block: centre +0x17c, radius +0x1d4)
u32 in_screen_sphere2(engine::Vec4 p) {
    u8* s = screen_obj2() + 0x30c;
    const f32 dy = f32(*reinterpret_cast<be<f32>*>(s + 0x180)) - p.y;
    const f32 dx = f32(*reinterpret_cast<be<f32>*>(s + 0x17c)) - p.x;
    const f32 dz = f32(*reinterpret_cast<be<f32>*>(s + 0x184)) - p.z;
    const f32 r = *reinterpret_cast<be<f32>*>(s + 0x1d4);
    return r * r >= std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) ? 1 : 0;
}

// @gow2 000fee4c  the camera object reset (by the follow camera's reset): its instance (+0x20) handed back, 0x58dc34's
// +0x68c bit 1 cleared, its blend (+0x10) and state (+0xa8) back to 0
void camera_object_reset2() {
    g_0058cd90 = 0u;
    if (const u32 in = w32(ptr<u8>(u32(g_0058cd94)), 0x20)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        w32(ptr<u8>(u32(g_0058cd94)), 0x20) = 0u;
    }
    if (screen_obj2()) {
        u8* o = screen_obj2();
        w32(o, 0x68c) = u32(w32(o, 0x68c)) & ~2u;
    }
    w32(ptr<u8>(u32(g_0058cd94)), 0x10) = 0u;
    w32(ptr<u8>(u32(g_0058cd94)), 0xa8) = 0u;
}

// ---------------------------------------------------------------------------------------------------------
// the SCR_CameraObject script (the level's cut cameras, e.g. SecondDoor-CutcamOn2): the camera object in use takes a
// "goCamera" model hung on a script object, plays the clip of that model's "<prefix><n>" set whose camera faces the
// object most nearly from where the eye is, and blends the follow camera to it. The script object's words: +0x64 the
// object's handle, +0x68 the target (its +4: an entity with a time +0xc and a rate +0x10), +0x6c the parameters: +4 / +8
// the ease slopes, +0x14 the clip prefix's hash (0: no model), +0x18 flags (1 turn the object to the follow camera,
// 4 level aim, 8 end by the target's time, 0x10 the model follows the object's joint), +0x1a / +0x1e / +0x20 / +0x1c
// half floats, +0x24 the fade-in time, +0x30 the fade-out time
namespace {
f32 hf(u8* p, u32 off) { return half_to_float(h16(p, off)); }

// the object of handle `h` (12-byte handle table entries: +8 the handle, +0x10 the object); 0 for a stale or
// flagged handle
u8* handle_obj2(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
    if (u32(w32(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(w32(e, 8)));
}

engine::Model* inst_model(u32 in) { return ptr<engine::Model>(u32(w32(ptr<u8>(in), 0xfc))); }
// a model's world joint matrix (+0x54), brought up to date first
u8* joint_world2(engine::Model* m, s16 joint) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return ptr<u8>(u32(w32(reinterpret_cast<u8*>(m), 0x54)) + s32(joint) * 0x40);
}
// a node's world matrix (its local one when it hangs on nothing)
u8* node_matrix2(u8* n) {
    if (s16(u16(h16(n, 0x60))) == -1) return n + 0x20;
    auto* wn = reinterpret_cast<engine::WorldNode*>(n);
    if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
    return n + 0x70;
}
u8* follow_node2() {
    const u32 s = g_follow_vols2.state;
    return s ? ptr<u8>(u32(w32(ptr<u8>(s), 8))) : nullptr;
}
void play_clip_at_start(engine::Obj* anim, u32 clip) {
    engine::anim_play_clip2(-1.0f, anim, clip, nullptr, 0, 1, 0);   // TOC 0x53bef0
    engine::anim_player_seek2(anim, 0.0f);
    engine::anim_player_update2(anim);
}
}  // namespace

// @gow2 00056708  the follow camera takes a look to blend to (+0xac) and how much (+0xb0); no follow camera: nothing
void follow_cam_set_look2(u8* look, f32 amount) {
    const u32 s = g_follow_vols2.state;
    if (!s) return;
    w32(ptr<u8>(s), 0xac) = addr_of(look);
    f32at(ptr<u8>(u32(g_follow_vols2.state)), 0xb0) = amount;
}

// @gow2 000fed88  out = a + (b - a) t, four floats; 1
u32 vec4_lerp2(const u8* a, const u8* b, u8* out, f32 t) {
    for (u32 i = 0; i < 16; i += 4) {
        const f32 x = *reinterpret_cast<const be<f32>*>(a + i);
        const f32 y = *reinterpret_cast<const be<f32>*>(b + i);
        f32at(out, i) = std::fmaf(t, y - x, x);
    }
    return 1;
}

// @gow2 000fedd8  the camera's width: the model's "Width" joint's x (in its +0x50 joint matrices, not brought up to
// date); no model: the parameters' +0x1c times 16
f32 camera_width2(u8* cam) {
    if (const u32 in = w32(cam, 0x20)) {
        u8* m = reinterpret_cast<u8*>(inst_model(in));
        return f32at(ptr<u8>(u32(w32(m, 0x50)) + s32(s16(u16(h16(cam, 0x1c)))) * 0x40), 0x30);
    }
    return hf(ptr<u8>(u32(w32(cam, 0x24))), 0x1c) * 16.0f;   // TOC 0x53beb8
}

// @gow2 000ff22c  the point the camera aims at: the model's "AimJoint" (in state 2, coming from the last cut, mixed
// from the followed entity's point by +0x14); no model: the followed entity's point
engine::Vec4* camera_aim2(engine::Vec4* out, u8* cam) {
    if (const u32 in = w32(cam, 0x20)) {
        u8* j = joint_world2(inst_model(in), s16(u16(h16(cam, 0x18))));
        const f32 x = f32at(j, 0x30), y = f32at(j, 0x34), z = f32at(j, 0x38), wv = f32at(j, 0x3c);
        if (u32(w32(cam, 0xa8)) != kCamFollow) {
            *out = {x, y, z, wv};
            return out;
        }
        engine::Vec4 e;
        cam_entity_point2(&e, g_0057795c, nullptr);
        const f32 t = f32at(cam, 0x14);
        *out = {std::fmaf(t, x - e.x, e.x), std::fmaf(t, y - e.y, e.y), std::fmaf(t, z - e.z, e.z),
                std::fmaf(t, wv - e.w, e.w)};
        return out;
    }
    cam_entity_point2(out, g_0057795c, nullptr);
    return out;
}

// @gow2 000ff3b8  the camera's up: the "CamPos" joint's y row (state 2: mixed from (0, 1, 0, 0) by +0x14); no model:
// (0, 1, 0, 0)
engine::Vec4* camera_up2(engine::Vec4* out, u8* cam) {
    if (const u32 in = w32(cam, 0x20)) {
        u8* j = joint_world2(inst_model(in), s16(u16(h16(cam, 0x1a))));
        const f32 x = f32at(j, 0x10), y = f32at(j, 0x14), z = f32at(j, 0x18), wv = f32at(j, 0x1c);
        if (u32(w32(cam, 0xa8)) != kCamFollow) {
            *out = {x, y, z, wv};
            return out;
        }
        const f32 t = f32at(cam, 0x14);
        *out = {std::fmaf(t, x, 0.0f), std::fmaf(t, y - 1.0f, 1.0f), std::fmaf(t, z, 0.0f), std::fmaf(t, wv, 0.0f)};
        return out;
    }
    *out = {0.0f, 1.0f, 0.0f, 0.0f};
    return out;
}

// @gow2 000ff508  the camera's eye: the "CamPos" joint's place; no model: the kept eye (+0)
engine::Vec4* camera_eye2(engine::Vec4* out, u8* cam) {
    if (const u32 in = w32(cam, 0x20)) {
        u8* j = joint_world2(inst_model(in), s16(u16(h16(cam, 0x1a))));
        *out = {f32at(j, 0x30), f32at(j, 0x34), f32at(j, 0x38), f32at(j, 0x3c)};
        return out;
    }
    *out = {f32at(cam, 0), f32at(cam, 4), f32at(cam, 8), f32at(cam, 0xc)};
    return out;
}

// @gow2 00100514  the camera's look built: the eye (+0; from the model unless flag 2), the aim point, the up; the
// distance (+0x70: eye to aim x (1 - +0x84) / 16, capped by SND_Globals +0x20), +0x6c from +0x80, the field of view
// (+0x68: 2 atan(width / distance), at most 2.79253) and the look's angles from the matrix (rows: x = up x z, y = z x x,
// z = the way from the aim to the eye, the eye)
void camera_blend_update2(u8* cam) {
    engine::Vec4 aim;
    camera_aim2(&aim, cam);
    if (!(u16(h16(cam, 0x1e)) & 2)) {
        engine::Vec4 e;
        camera_eye2(&e, cam);
        f32at(cam, 4) = e.y;
        f32at(cam, 0) = e.x;
        f32at(cam, 8) = e.z;
        f32at(cam, 0xc) = e.w;
    }
    {
        const f32 dy = f32(f32at(cam, 4)) - aim.y, dx = f32(f32at(cam, 0)) - aim.x, dz = f32(f32at(cam, 8)) - aim.z;
        const f32 keep = 1.0f - f32(f32at(cam, 0x84));
        const f32 cap = f32at(ptr<u8>(u32(g_00821e50)), 0x20);
        f32 d = (std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) * keep) * 0.0625f;   // TOC 0x53bf18
        if (!(d < cap)) d = cap;
        f32at(cam, 0x70) = d;
        f32at(cam, 0x6c) = f32(f32at(cam, 0x80));
    }
    engine::Mat4 m;   // the look's matrix
    m.m[12] = f32(f32at(cam, 0));
    m.m[13] = f32(f32at(cam, 4));
    m.m[14] = f32(f32at(cam, 8));
    m.m[15] = f32(f32at(cam, 0xc));
    const f32 vy = f32(f32at(cam, 4)) - aim.y, vx = f32(f32at(cam, 0)) - aim.x;
    const f32 vz = f32(f32at(cam, 8)) - aim.z, vw = f32(f32at(cam, 0xc)) - aim.w;
    const f32 len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    const f32 zz = vz / len, zx = vx / len, zw = vw / len, zy = vy / len;
    m.m[8] = zx;
    m.m[9] = zy;
    m.m[10] = zz;
    m.m[11] = zw;
    engine::Vec4 up;
    camera_up2(&up, cam);
    // x = up x z
    f32 xy = std::fmaf(up.z, zx, -(up.x * zz));
    f32 xx = std::fmaf(up.y, zz, -(up.z * zy));
    f32 xz = std::fmaf(up.x, zy, -(up.y * zx));
    if (const f32 l = std::sqrt(std::fmaf(xz, xz, std::fmaf(xx, xx, xy * xy))); l != 0.0f) {
        const f32 k = 1.0f / l;
        xz = xz * k;
        xx = xx * k;
        xy = xy * k;
    }
    m.m[0] = xx;
    m.m[1] = xy;
    m.m[2] = xz;
    m.m[3] = 0.0f;
    // y = z x x
    f32 yy = std::fmaf(xx, zz, -(xz * zx));
    f32 yz = std::fmaf(xy, zx, -(xx * zy));
    f32 yx = std::fmaf(xz, zy, -(xy * zz));
    if (const f32 l = std::sqrt(std::fmaf(yz, yz, std::fmaf(yx, yx, yy * yy))); l != 0.0f) {
        const f32 k = 1.0f / l;
        yz = yz * k;
        yx = yx * k;
        yy = yy * k;
    }
    m.m[4] = yx;
    m.m[5] = yy;
    m.m[6] = yz;
    m.m[7] = 0.0f;   // (stored as the word 0)
    f32 fov = math::atan_poly(f32(f32at(cam, 0x7c)) / len);
    fov = fov + fov;
    const f32 widest = std::bit_cast<f32>(0x4032b8c3u);   // TOC 0x53bf20 (160 degrees)
    if (!(fov < widest)) fov = widest;
    f32at(cam, 0x68) = fov;
    f32at(cam, 0x38) = aim.x;
    f32at(cam, 0x3c) = aim.y;
    f32at(cam, 0x40) = aim.z;
    f32at(cam, 0x44) = aim.w;
    cam_look_from_mat(&m, reinterpret_cast<CamLook*>(cam + 0x38));
}

// @gow2 000feee4  the cut camera ended by its script object `o` (only the one in charge, 0x58cd90): the model handed
// back, the screen object's flag 2 off; without flag 8 the blend fades out from now (state 4), with it the camera stops
// at once and the follow camera's look is dropped
void camera_object_end2(u8* cam, u8* o) {
    if (u32(g_0058cd90) != addr_of(o)) return;
    if (std::getenv("GOWC_EYELOG")) {   // (n1 test aid)
        std::fprintf(stderr, "[cutlook] cut camera ended: flags %04x state %u blend %g weight %g object %08x params %08x (fade out %g ease %g %g)\n",
                     u32(u16(h16(cam, 0x1e))), u32(w32(cam, 0xa8)), f32(f32at(cam, 0x10)), f32(f32at(cam, 0x78)), addr_of(o), u32(w32(cam, 0x24)),
                     f32(f32at(ptr<u8>(u32(w32(cam, 0x24))), 0x30)), f32(f32at(ptr<u8>(u32(w32(cam, 0x24))), 0x34)), f32(f32at(ptr<u8>(u32(w32(cam, 0x24))), 0x38)));
        g_eyelog_frames2 = 6;
    }
    g_0058cd90 = 0u;
    if (const u32 in = w32(cam, 0x20)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        w32(cam, 0x20) = 0u;
    }
    if (screen_obj2()) {
        u8* s = screen_obj2();
        w32(s, 0x68c) = u32(w32(s, 0x68c)) & ~2u;
    }
    if (!(u16(h16(cam, 0x1e)) & 8)) {
        w32(cam, 0x34) = 0u;
        w32(cam, 0xa8) = kCamFadeOut;
        return;
    }
    w32(cam, 0xa8) = kCamIdle;
    f32at(cam, 0x10) = 0.0f;
    follow_cam_set_look2(nullptr, 0.0f);
}

// @gow2 000ffb74  the cut camera started by script object `o`: the object (handle +0x64), the target and the
// parameters taken; from the follow camera (no cut in charge: state 1, the eye from the follow camera's node) or from
// the last cut (state 2, its blend kept in +0x88); with a clip prefix the "goCamera" model is made (with the object's
// world made current for the lookup when it is not) or let go of its parent, its joints found, and of the clips
// "<prefix>0", "<prefix>1", ... the one whose camera looks at the object most nearly along the eye's way to it is
// played from its start; the model is hung on the object's joint (ctl +0xec) unless flag 0x10. 0: no clip (the camera
// reset)
u32 camera_object_start2(u8* cam, u8* o) {
    w32(cam, 0x28) = addr_of(handle_obj2(w32(o, 0x64)));
    w32(cam, 0x2c) = u32(w32(o, 0x68));
    w32(cam, 0x24) = u32(w32(o, 0x6c));
    f32at(cam, 0xa0) = hf(ptr<u8>(u32(w32(cam, 0x24))), 0x1e);
    f32at(cam, 0xa4) = hf(ptr<u8>(u32(w32(cam, 0x24))), 0x20);
    f32at(cam, 0x98) = hf(ptr<u8>(u32(w32(cam, 0x24))), 0x1a);
    u8* params = ptr<u8>(u32(w32(cam, 0x24)));
    const u16 flags = params[0x18];
    h16(cam, 0x1e) = flags;
    if (f32(f32at(params, 0x30)) == 0.0f) h16(cam, 0x1e) = u16(flags & ~8u);   // no fade-out time: no end by time
    const u32 obj_inst = w32(ptr<u8>(u32(w32(cam, 0x28))), 4);
    u8* level = engine::vcall<u8*>(engine::obj_class_by_index(1), 20, obj_inst);
    const u32 world = w32(level, 0x88);
    f32at(cam, 0x34) = 0.0f;
    if (!u32(g_0058cd90)) {
        w32(cam, 0xa8) = kCamFadeIn;
        std::memcpy(cam, node_matrix2(follow_node2()) + 0x30, 16);
    } else {
        std::memcpy(cam + 0x88, cam + 0x78, 16);
        w32(cam, 0xa8) = kCamFollow;
        f32at(cam, 0x14) = 0.0f;
    }
    g_0058cd90 = addr_of(o);
    const u32 prefix = w32(ptr<u8>(u32(w32(cam, 0x24))), 0x14);
    if (!prefix) {
        if (const u32 in = w32(cam, 0x20)) {
            engine::instance_def_release2(ptr<engine::Instance>(in));
            w32(cam, 0x20) = 0u;
        }
    } else {
        if (const u32 in = w32(cam, 0x20)) {
            u8* parent = ptr<u8>(u32(w32(ptr<u8>(in), 0xb0)));
            if (w32(parent, 0xb0))
                engine::instance_detach2(reinterpret_cast<engine::Instance*>(parent), ptr<engine::Instance>(in), 0);
        } else {
            engine::ObjClass* worlds = engine::obj_class_by_index(22);
            if (engine::vcall<u32>(worlds, 18) == world) {
                w32(cam, 0x20) = addr_of(engine::instance_from_name2("goCamera"));
            } else {   // the object's world made current for the lookup
                engine::vcall<void>(engine::class_by_type(u16(h16(ptr<u8>(world), 6))), 16,
                                    ptr<engine::ObjHdr>(world + 4));
                w32(cam, 0x20) = addr_of(engine::instance_from_name2("goCamera"));
                engine::vcall<u32>(worlds, 17);
            }
        }
        engine::Model* model = inst_model(u32(w32(cam, 0x20)));
        auto* anim = ptr<engine::Obj>(u32(w32(reinterpret_cast<u8*>(model), 0x8c)));
        h16(cam, 0x18) = u16(model_find_joint2(model, engine::name_hash("AimJoint", 0)));
        h16(cam, 0x1a) = u16(model_find_joint2(model, engine::name_hash("CamPos", 0)));
        h16(cam, 0x1c) = u16(model_find_joint2(model, engine::name_hash("Width", 0)));
        u8* record = ptr<u8>(u32(w32(reinterpret_cast<u8*>(anim), 0x1c)));
        u8* ctl = engine::vcall<u8*>(ptr<void>(u32(w32(cam, 0x28))), 13);
        const bool aim_y = !(u16(h16(cam, 0x1e)) & 4);
        const s16 joint = s16(u16(h16(ctl, 0xec)));
        u8* obj = ptr<u8>(u32(w32(cam, 0x28)));
        const f32 px = f32at(obj, 0x80), pz = f32at(obj, 0x88), py = f32at(obj, 0x84);
        // the eye's way to the object
        const f32 ex = px - f32(f32at(cam, 0)), ez = pz - f32(f32at(cam, 8));
        f32 ey = 0.0f, sq = 0.0f;
        if (aim_y) {
            ey = py - f32(f32at(cam, 4));
            sq = ey * ey;
        }
        f32 ax = ex, ay = ey, az = ez;
        if (const f32 l = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, sq))); l != 0.0f) {
            const f32 k = 1.0f / l;
            az = ez * k;
            ax = ex * k;
            ay = ey * k;
        }
        f32 best = -2.0f;   // TOC 0x53bf04
        s32 best_clip = -1, last = -1;
        for (s32 i = 0;; i++) {
            char name[16];
            std::sprintf(name, "%d", int(i));   // @lib gow2 00373638 sprintf
            const s32 clip = engine::anim_record_find_anim2(record, engine::name_hash_cased(name, prefix), 0);
            if (clip == -1) break;
            play_clip_at_start(anim, u32(clip));
            engine::Vec4 e;
            camera_eye2(&e, cam);
            u8* ob = ptr<u8>(u32(w32(cam, 0x28)));
            auto R = [&](u32 off, u32 c) { return f32(f32at(ob, off + c * 4)); };
            // the eye through the object's matrix (+0x50)
            const f32 vy = std::fmaf(e.w, R(0x80, 1), std::fmaf(e.z, R(0x70, 1), std::fmaf(e.x, R(0x50, 1), e.y * R(0x60, 1))));
            const f32 vz = std::fmaf(e.w, R(0x80, 2), std::fmaf(e.z, R(0x70, 2), std::fmaf(e.x, R(0x50, 2), e.y * R(0x60, 2))));
            const f32 vx = std::fmaf(e.w, R(0x80, 0), std::fmaf(e.z, R(0x70, 0), std::fmaf(e.x, R(0x50, 0), e.y * R(0x60, 0))));
            u8* c = engine::vcall<u8*>(ob, 13);
            auto M = [&](u32 off) { return f32(f32at(c, off)); };
            // then through the controller's matrix (+8; its translation row times 0)
            const f32 wx = std::fmaf(M(0x38), 0.0f, std::fmaf(vz, M(0x28), std::fmaf(vx, M(8), vy * M(0x18))));
            const f32 wz = std::fmaf(M(0x40), 0.0f, std::fmaf(vz, M(0x30), std::fmaf(vx, M(0x10), vy * M(0x20))));
            const f32 dx = px - wx, dz = pz - wz;
            f32 dy = 0.0f, dsq = 0.0f;
            if (aim_y) {
                const f32 wy = std::fmaf(M(0x3c), 0.0f, std::fmaf(vz, M(0x2c), std::fmaf(vx, M(0xc), vy * M(0x1c))));
                dy = py - wy;
                dsq = dy * dy;
            }
            f32 bx = dx, by = dy, bz = dz;
            if (const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dsq))); l != 0.0f) {
                const f32 k = 1.0f / l;
                bz = dz * k;
                bx = dx * k;
                by = dy * k;
            }
            const f32 d = std::fmaf(bz, az, std::fmaf(bx, ax, by * ay));
            if (!(best >= d)) {
                best = d;
                best_clip = clip;
            }
            last = clip;
        }
        if (best_clip == -1) {
            camera_object_reset2();
            follow_cam_set_look2(nullptr, 0.0f);
            return 0;
        }
        if (best_clip != last) play_clip_at_start(anim, u32(best_clip));
        if (!(ptr<u8>(u32(w32(cam, 0x24)))[0x18] & 0x10))
            engine::instance_attach2(ptr<engine::Instance>(obj_inst), ptr<engine::Instance>(u32(w32(cam, 0x20))), joint);
    }
    if (screen_obj2()) {
        u8* s = screen_obj2();
        w32(s, 0x68c) = u32(w32(s, 0x68c)) | 2u;
    }
    w32(cam, 0x30) = 0u;
    return 1;
}

// @gow2 000ff5f0  the cut camera's frame (once per frame: +0x30 the frame done): flag 0x10 puts the model where the
// object's joint (ctl +0xec) is; flag 1 turns the object about y toward the follow camera's node, by the angle between
// the (level) ways from it to that node and to the eye, times the blend (+0x14 in state 2, else +0x10); then the
// model's animation takes the target's rate (+0x10) and time (+0xc)
void camera_object_follow2(u8* cam, u8* /*o*/) {
    if (!u32(g_0058cd90)) return;
    if (u32(w32(cam, 0x30)) == u32(::gowc::render::g_video.frame)) return;
    if (w32(cam, 0x20) && (ptr<u8>(u32(w32(cam, 0x24)))[0x18] & 0x10)) {
        u8* ctl = engine::vcall<u8*>(ptr<void>(u32(w32(cam, 0x28))), 13);
        const s16 joint = s16(u16(h16(ctl, 0xec)));
        u8* j = joint_world2(inst_model(u32(w32(ptr<u8>(u32(w32(cam, 0x28))), 4))), joint);
        engine::Mat4 m;
        engine::mat4_orthonormalize(&m, reinterpret_cast<const engine::Mat4*>(j));
        u8* in = ptr<u8>(u32(w32(cam, 0x20)));
        std::memcpy(in + 0x20, &m, sizeof m);
        engine::node_touch(reinterpret_cast<engine::Node*>(in));
    }
    if (ptr<u8>(u32(w32(cam, 0x24)))[0x18] & 1) {
        const f32 blend = u32(w32(cam, 0xa8)) == kCamFollow ? f32(f32at(cam, 0x14)) : f32(f32at(cam, 0x10));
        engine::Mat4 m;
        std::memcpy(&m, ptr<u8>(u32(w32(cam, 0x28))) + 0x50, sizeof m);
        const f32 ox = m.m[12], oz = m.m[14];
        u8* nm = node_matrix2(follow_node2());
        const f32 cx = f32(f32at(nm, 0x30)) - ox, cz = f32(f32at(nm, 0x38)) - oz;
        engine::Vec4 e;
        camera_eye2(&e, cam);
        const f32 ex = e.x - ox, ez = e.z - oz;
        f32 ax = cx, az = cz, ay = 0.0f;
        if (const f32 l = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, 0.0f))); l != 0.0f) {
            const f32 k = 1.0f / l;
            ay = k * 0.0f;
            az = cz * k;
            ax = cx * k;
        }
        f32 bx = ex, bz = ez, by = 0.0f;
        if (const f32 l = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, 0.0f))); l != 0.0f) {
            const f32 k = 1.0f / l;
            bz = ez * k;
            bx = ex * k;
            by = k * 0.0f;
        }
        const f32 side = std::fmaf(az, bx, -(ax * bz));
        const f32 sign = side <= 0.0f ? 1.0f : -1.0f;   // TOC 0x53bee4 / 0x53bef0
        const f32 cosang = std::fmaf(az, bz, std::fmaf(ax, bx, ay * by));
        engine::mat_rotate_y(&m, blend * (sign * math::acos_poly(cosang)));
        std::memcpy(ptr<u8>(u32(w32(cam, 0x28))) + 0x50, &m, sizeof m);
    }
    if (const u32 in = w32(cam, 0x20)) {
        if (const u32 t = w32(ptr<u8>(u32(w32(cam, 0x2c))), 4)) {
            if (const u32 model = w32(ptr<u8>(in), 0xfc)) {
                if (const u32 anim = w32(ptr<u8>(model), 0x8c)) {
                    const f32 time = f32at(ptr<u8>(t), 0xc);
                    w32(ptr<u8>(anim), 0x2c) = u32(w32(ptr<u8>(t), 0x10));
                    engine::anim_player_seek2(ptr<void>(anim), time);
                }
            }
        }
    }
    w32(cam, 0x30) = u32(::gowc::render::g_video.frame);
}

namespace {
// @gow2 000fefc8  the script object's release: the cut camera ended
void scr_camera_object_release2(u8* o) { camera_object_end2(ptr<u8>(u32(g_0058cd94)), o); }
// @gow2 000ffb64  the script object's run once started: the cut camera's frame
void scr_camera_object_tick2(u8* o) { camera_object_follow2(ptr<u8>(u32(g_0058cd94)), o); }
}  // namespace

// @gow2 001003f0  SCR_CameraObject's run: once its object's controller (slot 13) is past state 1, or another cut
// camera is in charge, and the follow camera allows cut cameras (flag 0x2000), the cut camera starts: the release and
// run are set and its first frame runs; when it may not or does not start the object stops running (+0x2a -1)
void scr_camera_object_run2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    u8* ctl = engine::vcall<u8*>(handle_obj2(w32(o, 0x64)), 13);
    if (!(s32(u32(w32(ctl, 0xa8))) > 1) && !u32(g_0058cd90)) return;
    if (!(u32(g_follow_vols2.flags) & 0x2000) || !camera_object_start2(ptr<u8>(u32(g_0058cd94)), o)) {
        h16(o, 0x2a) = 0xffff;
        return;
    }
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = scr_camera_object_release2;
    scr_camera_object_tick2(o);
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x3c) = scr_camera_object_tick2;
}

}  // namespace gowc::game
