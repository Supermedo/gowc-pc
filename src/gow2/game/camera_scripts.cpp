// SuperMedo God of War Collection PC - decompiled GOW2: the camera and pendulum script types game_init2 registers
// (new in GOW2): SCR_Pendulum / SCR_PendulumImpulse (run only), SCR_CameraShake, and SCR_CameraSway with its
// screen effect (a 0x88-byte render effect, effect kind 4, kept at 0x58cd98).
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow2/game/follow_cam2.h"
#include "gow2/engine/script_types.h"
#include "gow2/render/effects.h"

namespace gowc::engine { struct C4Obj; }
namespace gowc::game {
void scr_pendulum_first_run2(engine::C4Obj* o);   // 0x3b6358 (scr_first_runs2.cpp)
void scr_camera_shake_first_run2(engine::C4Obj* o);   // 0x3b4794 (scr_first_runs2.cpp)
void scr_camera_sway_first_run2(engine::C4Obj* o);   // 0x3b46dc (scr_first_runs2.cpp)
void scr_pendulum_run2(engine::C4Obj* o);   // 0x3b6450 (scr_first_runs2.cpp)
}

extern "C" {
using gowc::engine::C4Obj;
// not decompiled yet (GOW2): the script types' callbacks
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_007eec74[];  // the child-list slot of each class
void scr_camera_shake_run2(C4Obj*);   // SCR_CameraShake run (vslots_hi2.cpp)
void scr_camera_sway_run2(C4Obj*);   // SCR_CameraSway run (vslots_hi2.cpp)
extern gowc::be<gowc::u32> g_0058cd98;   // the CameraSway effect
}
namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
}
namespace gowc::game {
s32 cam_sway_mix_c13(u8* out, u32 keys);   // 0x3b4948 (cam_sway_mix_c13.cpp) the keys' sways mixed into out

void creature_play_hashed2(u8* c, u32 hash);   // 0x624c0 (rage_titans2.cpp)
}

namespace gowc::game {
void scr_state_free2(u8* o);      // 0x3a6b60 = 0x3b45b0 (script_objects2.cpp)
void scr_cloth_release2(u8* o);   // 0x2e23cc = 0x3b45f8 (cloth2.cpp)
}  // namespace gowc::game

namespace gowc::render {
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x2b7cc0
}

namespace gowc::game {
void frame_register_current(const char* name, void* value);   // 0x2500cc
}

namespace gowc::render {

// the camera sway's screen effect (0x88 bytes; its fields past the base are set by the script)
struct CameraSwayFx : RenderEffect {
    u8 _34[0x54];
};
GOWC_SIZE(CameraSwayFx, 0x88);

namespace {
void sway_base_dtor(RenderCmd* c);
void sway_base_destroy(RenderCmd* c);
void sway_dtor(RenderCmd* c);
void sway_destroy(RenderCmd* c);
}  // namespace

const RenderCmdVt g_camera_sway_base_vt = {sway_base_dtor, sway_base_destroy, render_cmd_apply_nop,
                                           render_cmd_pending};   // @gow2 00512a58
const RenderCmdVt g_camera_sway_vt = {sway_dtor, sway_destroy, render_cmd_apply_nop,
                                      render_cmd_pending};        // @gow2 00512a40

namespace {
// @gow2 003b48ec
void sway_base_dtor(RenderCmd* c) {
    c->vt = &g_camera_sway_base_vt;
    c->vt = &g_render_cmd_vt;
}
// @gow2 003b48b0
void sway_base_destroy(RenderCmd* c) {
    sway_base_dtor(c);
    mem::free(c);
}
// @gow2 003b4890
void sway_dtor(RenderCmd* c) {
    c->vt = &g_camera_sway_vt;
    sway_base_dtor(c);
}
// @gow2 003b4900
void sway_destroy(RenderCmd* c) {
    sway_dtor(c);
    mem::free(c);
}
}  // namespace

}  // namespace gowc::render

namespace gowc::game {

using engine::ScriptTypeDesc;

namespace {
ScriptTypeDesc* desc3(engine::C4Fn* first, engine::C4Fn* run, engine::C4Fn* release) {
    ScriptTypeDesc* d = engine::script_type_alloc();
    d->_14 = 0;
    d->_00 = nullptr;
    d->_08 = 0;
    d->_10 = 0;
    d->first = first;
    d->run = run;
    d->release = release;
    return d;
}
}  // namespace

namespace {
f32 pf(u32 base, u32 off) { return *ptr<be<f32>>(base + off); }
be<f32>& pfr(u32 base, u32 off) { return *ptr<be<f32>>(base + off); }
// an instance's world matrix (brought up to date when it hangs from a parent)
u32 pend_world(u32 in) {
    if (s16(u16(*ptr<be<u16>>(in + 0x60))) == -1) return in + 0x20;
    if (u64(*ptr<be<u64>>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(ptr<engine::WorldNode>(in), engine::g_xform_stamp);
    return in + 0x70;
}
}  // namespace

// @gow2 0012ca78  a pendulum (p: its state; +0x40 its data, +0x44 its instance) given an impulse v: the swing axis
// is the instance's x row (data kind 1 or 2) or z row (kind 0); the swing speed +0x48 = 9.81 x sin(2 pi x data
// +0xc / 360 - |the angle +0x4c|) / (data +8 squared / 4), turned round when v points against the axis; +0x50 the
// angle now, +0x54 0. (Another kind: the PS3 uses whatever axis its registers held; 0 here.) Checked against the asm.
void pendulum_impulse2(u32 p, engine::Vec4 v) {
    const u32 d = *ptr<be<u32>>(p + 0x40);
    const u32 kind = *ptr<be<u32>>(d);
    f32 ax = 0.0f, ay = 0.0f, az = 0.0f;
    if (kind == 1 || kind == 2) {
        const u32 m = pend_world(*ptr<be<u32>>(p + 0x44));
        ax = pf(m, 0), az = pf(m, 8), ay = pf(m, 4);
    } else if (kind == 0) {
        const u32 m = pend_world(*ptr<be<u32>>(p + 0x44));
        ax = pf(m, 0x20), az = pf(m, 0x28), ay = pf(m, 0x24);
    }
    const f32 two_pi = std::bit_cast<f32>(0x40c90fdbu);
    const f32 s = math::sin_cos(std::fmaf(pf(d, 0xc) / 360.0f, two_pi, -std::fabs(pf(p, 0x4c))), 0);
    const f32 len = pf(d, 8);
    const f32 dot = std::fmaf(f32(v.z), az, std::fmaf(f32(v.x), ax, f32(v.y) * ay));
    const f32 speed = (s * 9.81f) / ((len * len) * 0.25f);
    pfr(p, 0x48) = speed;
    if (!(dot >= 0.0f)) pfr(p, 0x48) = -speed;
    pfr(p, 0x50) = pf(p, 0x4c);
    *ptr<be<u32>>(p + 0x54) = 0u;
}

// @gow2 0012cdc0 @gow2 0012cfac  SCR_Pendulum's state (p) made from the object o and its data d: +0x40 d, +0x44 the owner instance;
// the start angle +0x4c = 2 pi / 360 x (d +0x10 if it is larger than d +0xc, else d +0xc with d +0x10's sign);
// past 0.001 the swing speed +0x48 = 9.81 x sin(2 pi x d +0xc / 360 - |angle|) / (d +8 squared / 4), turned
// round when d +0x10 > 0 (else 0); +0x50 the angle now, +0x54 0, +0..+0x3c the instance's local matrix. Checked
// against the asm.
void pendulum_state_init2(u32 p, engine::C4Obj* o, u32 d) {
    *ptr<be<u32>>(p + 0x40) = d;
    *ptr<be<u32>>(p + 0x44) = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x18));
    f32 amp = pf(d, 0x10);
    const f32 top = pf(d, 0xc);
    if (!(std::fabs(top) > std::fabs(amp))) {
        f32 sign;
        if (amp < 0.0f) sign = -1.0f;
        else if (amp <= 0.0f) sign = 0.0f;
        else sign = 1.0f;   // (also a NaN)
        amp = top * sign;
    }
    const f32 two_pi = std::bit_cast<f32>(0x40c90fdbu);
    const f32 angle = (amp / 360.0f) * two_pi;
    pfr(p, 0x48) = 0.0f;
    pfr(p, 0x4c) = angle;
    if (std::fabs(angle) > 0.001f) {
        const f32 s = math::sin_cos(std::fmaf(pf(d, 0xc) / 360.0f, two_pi, -std::fabs(angle)), 0);
        const f32 len = pf(d, 8);
        const f32 speed = (s * 9.81f) / ((len * len) * 0.25f);
        pfr(p, 0x48) = speed;
        if (pf(d, 0x10) > 0.0f) pfr(p, 0x48) = -speed;
    }
    pfr(p, 0x50) = pf(p, 0x4c);
    *ptr<be<u32>>(p + 0x54) = 0u;
    const u32 in = *ptr<be<u32>>(p + 0x44);
    for (u32 i = 0; i < 0x40; i += 4) *ptr<be<u32>>(p + i) = u32(*ptr<be<u32>>(in + 0x20 + i));
}

// @gow2 0012cc38  SCR_PendulumImpulse: the handle's (+0x64) object's SCR_Pendulum child (its class-4 children whose
// frame is 0x3b6450) gets the impulse of the object's +0xf0 vector (pendulum_impulse2 on its +0x50 state), then the
// object is pushed by nothing (slot 11, mode 1); the object ends (+0x2a = -1) either way. (The PS3 reads +4 of
// address 0 when the handle is gone; nothing here.) Checked against the asm.
void scr_pendulum_impulse2(C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 hd = *reinterpret_cast<be<u32>*>(o + 0x64);
    u32 ob = 0;
    if (!(hd & 0xe0000000u)) {
        const u32 e = u32(g_00577518) + 8 + (hd & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == hd) ob = *ptr<be<u32>>(e + 8);
    }
    co->delay = -1;
    if (!ob) return;
    const u32 in = *ptr<be<u32>>(ob + 4);
    const u32 frame = bfn<void(C4Obj*)>::to_addr(game::scr_pendulum_run2);
    for (u32 l = *ptr<be<u32>>(in + 0xb8 + u32(g_007eec74[4]) * 4); l; l = *ptr<be<u32>>(l)) {
        const u32 c = l - 0x14;
        if (u32(*ptr<be<u32>>(c + 0x3c)) != frame) continue;
        pendulum_impulse2(*ptr<be<u32>>(c + 0x50),
                          engine::Vec4{pf(ob, 0xf0), pf(ob, 0xf4), pf(ob, 0xf8), pf(ob, 0xfc)});
        engine::vcall<void>(ptr<void>(ob), 11, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1u);
        return;
    }
}

// @gow2 0012ca3c
void pendulum_scripts_register() {
    engine::script_type_register_run("SCR_Pendulum", game::scr_pendulum_first_run2);
    engine::script_type_register_run("SCR_PendulumImpulse", scr_pendulum_impulse2);
}

// @gow2 00100bd8  the sway's effect is made first (heap, 16-aligned) and claimed as kind 4
void camera_sway_register() {
    auto* fx = static_cast<render::CameraSwayFx*>(mem::heap_alloc(mem::heap_current(), 0x88, 0x10));
    render::render_effect_construct(fx, 0);
    fx->vt = &render::g_camera_sway_base_vt;
    fx->vt = &render::g_camera_sway_vt;
    g_0058cd98 = addr_of(fx);
    render::render_effect_claim(fx, 4);
    frame_register_current("SCR_CameraSway", desc3(game::scr_camera_sway_first_run2, scr_camera_sway_run2, reinterpret_cast<engine::C4Fn*>(game::scr_cloth_release2)));
}

bool cam_shake_frame2(u8* slot, engine::Mat4* out, f32 k);   // 0x57f44 (follow_cam2.cpp)
void cam_shake_add2(const engine::Mat4* m);                  // 0x58c60 (follow_cam2.cpp)

// @gow2 00100b24  SCR_CameraShake's frame (the run passes the object's +0x50, the shake slot): the slot runs on
// (k 1); while it lasts its matrix goes on the follow camera's shakes. Checked against the asm.
void camera_shake_frame2(u32 state, engine::C4Obj*) {
    alignas(16) engine::Mat4 m;
    if (cam_shake_frame2(ptr<u8>(state), &m, 1.0f)) cam_shake_add2(&m);
}

// @gow2 00100cb4  a sway owner's matrix: the world matrix of joint +0x2e of the instance (+0x18) of its script
// object (+0x50), the model brought up to date first
const u8* camera_sway_owner_matrix2(u32 owner) {
    const u32 o = *ptr<be<u32>>(owner + 0x50);
    const u16 joint = *ptr<be<u16>>(o + 0x2e);
    engine::Model* m = ptr<engine::Instance>(u32(*ptr<be<u32>>(o + 0x18)))->model.get();
    const u64 stamp = u64(engine::g_xform_stamp);
    if (u64(m->stamp) != stamp) engine::model_update(m, stamp);
    return reinterpret_cast<const u8*>(m->world_joints.get() + joint);
}

// @gow2 0010121c  the sway's frame: with keys set, each key's owner gets its matrix (+0x10), the owners' sways are
// mixed into the effect's matrix (+0x44, identity first), and the game camera's local matrix is turned by it (its
// own offset +0x74 added to the place); the keys are cleared after
void camera_sway_frame2(render::CameraSwayFx* e) {
    if (!e->keys.get()) return;
    for (render::EffectKey* k = e->keys.get(); k; k = k->next.get()) {
        u8* owner = ptr<u8>(u32(k->owner));
        const u8* m = camera_sway_owner_matrix2(u32(k->owner));
        std::memcpy(owner + 0x10, m, 0x40);
    }
    u8* raw = reinterpret_cast<u8*>(e);
    auto* sway = reinterpret_cast<engine::Mat4*>(raw + 0x44);
    for (int i = 0; i < 16; ++i) sway->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    cam_sway_mix_c13(raw + 0x34, addr_of(e->keys.get()));
    engine::Mat4 o;
    engine::mat4_orthonormalize(&o, sway);
    const u32 st = u32(g_follow_vols2.state);
    auto* cam = ptr<engine::Camera>(st ? u32(*ptr<be<u32>>(st + 8)) : 0u);
    const engine::Mat4 local = cam->local;
    engine::Mat4 r;
    render::mat4_mul(&r, &o, &local);
    engine::Mat4 nl = r;
    const be<f32>* off = reinterpret_cast<const be<f32>*>(raw + 0x74);
    for (int i = 0; i < 3; ++i) nl.m[12 + i] = f32(r.m[12 + i]) + f32(off[i]);
    nl.m[15] = 1.0f;
    cam->local = nl;
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    cam->dirty = u32(cam->dirty) | 1;
    cam->_f0 = 0;
    cam->stamp = s16(cam->joint) == -1 ? stamp : 0;
    render::render_effect_keys_clear(e);
}

// @gow2 00100abc
void camera_shake_register() {
    frame_register_current("SCR_CameraShake", desc3(game::scr_camera_shake_first_run2, scr_camera_shake_run2, reinterpret_cast<engine::C4Fn*>(game::scr_state_free2)));
}

namespace {
s32 sign_of(f32 v) { return v < 0.0f ? -1 : (v <= 0.0f ? 0 : 1); }   // (a NaN: 1)
}  // namespace

// @gow2 0012d198  SCR_Pendulum's swing step (p: its state, d = +0x40 its data) at the time rate `rate`: the speed
// (+0x48) gains 9.81 / (length (d +8) squared x -1/4) x the angle (+0x4c) x rate, the angle moves by speed x rate;
// when the swing turns round (the new step's sign differs from the last one's) the count +0x54 goes up and the
// sound / move d +0x18 (nonzero) plays on the first object owner of the instance (+0x44); past d +4 (>= 0) turns the
// speed is damped by d +0x14; the last angle goes to +0x50. The instance's rotation rows become the turn about the
// axis d +0 (0 x, 1 y, 2 z; else none) times the kept matrix (+0..+0x2c, no move), its place kept; matrix and model
// stamps renewed. Checked against the asm.
void pendulum_swing2(u32 p, f32 rate) {
    const u32 d = *ptr<be<u32>>(p + 0x40);
    const f32 a = pf(p, 0x4c);
    const f32 len = pf(d, 8);
    const f32 acc = (9.81f / ((len * len) * -0.25f)) * a;
    const f32 v = std::fmaf(acc, rate, pf(p, 0x48));
    pfr(p, 0x48) = v;
    const f32 na = std::fmaf(rate, v, a);
    if (sign_of(na - a) != sign_of(a - pf(p, 0x50))) {
        *ptr<be<u32>>(p + 0x54) = u32(*ptr<be<u32>>(p + 0x54)) + 1;
        if (const u32 hash = *ptr<be<u32>>(d + 0x18)) {
            const u32 in = *ptr<be<u32>>(p + 0x44);
            const u32 head = *ptr<be<u32>>(in + 0xf4);
            u32 h = 0;
            if (head)
                for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n))
                    if (!(u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u)) {
                        h = *ptr<be<u32>>(n + 8);
                        break;
                    }
            if (!(h & 0xe0000000u)) {
                const u32 e = u32(g_00577518) + 8 + (h & 0x1ff) * 12;
                if (u32(*ptr<be<u32>>(e)) == h)
                    if (const u32 obj = *ptr<be<u32>>(e + 8)) creature_play_hashed2(ptr<u8>(obj), hash);
            }
        }
    }
    const s32 turns = s32(u32(*ptr<be<u32>>(d + 4)));
    if (turns >= 0 && s32(u32(*ptr<be<u32>>(p + 0x54))) > turns) {
        const f32 sp = pf(p, 0x48);
        pfr(p, 0x48) = sp - rate * (sp * pf(d, 0x14));
    }
    pfr(p, 0x50) = a;
    pfr(p, 0x4c) = na;
    engine::Mat4 r;
    for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
    switch (s32(u32(*ptr<be<u32>>(d)))) {
    case 1: engine::mat_rotation(0.0f, na, 0.0f, &r); break;
    case 2: engine::mat_rotation(0.0f, 0.0f, na, &r); break;
    case 0: engine::mat_rotation(na, 0.0f, 0.0f, &r); break;
    default: break;
    }
    engine::Mat4 kept;
    for (u32 i = 0; i < 12; ++i) kept.m[i] = pf(p, i * 4);
    kept.m[12] = 0.0f;
    kept.m[13] = 0.0f;
    kept.m[14] = 0.0f;
    kept.m[15] = 1.0f;
    engine::Mat4 out;
    render::mat4_mul(&out, &r, &kept);
    const u32 in = *ptr<be<u32>>(p + 0x44);
    for (u32 i = 0; i < 12; ++i) pfr(in, 0x20 + i * 4) = f32(out.m[i]);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    *ptr<be<u64>>(in + 0x68) = s16(u16(*ptr<be<u16>>(in + 0x60))) == -1 ? u64(engine::g_xform_stamp) : 0u;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    if (const u32 model = *ptr<be<u32>>(in + 0xfc)) *ptr<be<u64>>(model + 0x40) = 0u;   // (the PC: a model only)
}

// @gow2 0012d670  SCR_Pendulum's frame (by the object; its state +0x50, none: nothing): the swing step (0x12d198)
// at the time rate (group 0) of the first object handle in its instance's (+0x44) owner ring (+0xf4). Checked
// against the asm.
void pendulum_frame2(engine::C4Obj* co) {
    const u32 p = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(co) + 0x50);
    if (!p) return;
    const u32 in = *ptr<be<u32>>(p + 0x44);
    const u32 head = *ptr<be<u32>>(in + 0xf4);
    u32 h = 0;
    if (head)
        for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n))
            if (!(u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u)) {
                h = *ptr<be<u32>>(n + 8);
                break;
            }
    u32 obj = 0;
    if (!(h & 0xe0000000u)) {
        const u32 e = u32(g_00577518) + 8 + (h & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == h) obj = *ptr<be<u32>>(e + 8);
    }
    // (the PS3 reads the owner of a null object: address 4; the PC takes no owner, rate 1 then)
    const u32 owner = obj ? u32(*ptr<be<u32>>(obj + 4)) : 0u;
    const f32 rate = owner ? engine::obj_time_rate2(ptr<engine::ObjHdr>(owner), 0) : 1.0f;
    pendulum_swing2(p, rate);
}

}  // namespace gowc::game
