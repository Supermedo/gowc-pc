// SuperMedo God of War Collection PC - decompiled GOW1: SCR_ArcherShoot (0xe0ac8 / its run 0xe0bf4).
// An archer creature (the command's object) raises its bow to the creature its animation controller looks
// at (aim +0x2b4 in -1..1: the elevation over 25 degrees), then draws (+0x2b0 grows by 0.05 a frame) and
// fires the command's ArrowEmitter when the draw reaches the command's time; afterwards the aim relaxes.
// The command's +0x68: aimed, +0x6c: fired.
#include <bit>
#include <cmath>
#include "gow1/foe/actor_util.h"
#include "gow1/foe/foe.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/core/trig.h"
#include "gow1/game/actor.h"
#include "gow1/orb/arrow.h"
#include "gow1/orb/health_orb.h"
#include "gow1/vfs/tweak_template.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                           // the object handle table (level_loader.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b638;       // the Translate template (game_templates.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b614;       // the ArrowEmitter template
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);          // 0x1af2f0 level_sets.cpp
}

namespace gowc::foe {

using engine::Actor;
using engine::C4Obj;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

be<f32>& draw(Actor* a) { return fld<be<f32>>(a, 0x2b0); }
be<f32>& aim(Actor* a) { return fld<be<f32>>(a, 0x2b4); }
be<u32>& aimed(C4Obj* o) { return fld<be<u32>>(o, 0x68); }
be<u32>& fired(C4Obj* o) { return fld<be<u32>>(o, 0x6c); }
}  // namespace

// the object of a handle (null: stale)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000) return nullptr;
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    if (u32(*ptr<be<u32>>(e)) != h) return nullptr;
    return ptr<u8>(u32(*ptr<be<u32>>(e + 8)));
}

// a script command's object (its handle at +0x60)
u8* cmd_obj(C4Obj* o) { return handle_obj(fld<be<u32>>(o, 0x60)); }

// the command's own data (+0x64)
u8* cmd_data(C4Obj* o) { return ptr<u8>(u32(fld<be<u32>>(o, 0x64))); }

// the half-float at data +off as a float (the scripts' number arguments)
f32 cmd_half(C4Obj* o, u32 off) {
    const u16 hb = fld<be<u16>>(cmd_data(o), off);
    const u32 bits = (u32(hb) << 16 & 0x80000000u) | (u32(hb) << 13 & 0x0fffe000u);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// @gow1 000e0ac8  SCR_ArcherShoot: the archer stops (0x5fa1c), its draw and aim at 0, the run 0xe0bf4; its
// animation's class-3 evaluator starts at 0 (NB the handle is not checked)
void scr_archer_shoot(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));
    foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(a));
    draw(a) = 0.0f;
    aim(a) = 0.0f;
    o->run = archer_shoot_run;
    fired(o) = 0;
    aimed(o) = 0;
    u8* e = fld<bep<u8>>(vcall<u8*>(a, 12), 0x5c).get();
    f32 t = 0.0f;
    if (u8* src = fld<bep<u8>>(e, 0x3c).get()) t = fld<be<f32>>(src, 0x1c);
    f32 v = t + engine::class3_eval_dt(e);
    if (v > 0.0f) v = 0.0f;
    fld<be<f32>>(e, 0xc) = v;
}

// @gow1 000e0bf4  the run: aiming (by 0.02 a frame towards the target's elevation, 25 degrees = 1), then
// drawing and firing (data +6 the draw at which it shoots, +0xc the ArrowEmitter, +0x12 bit 0: through the
// Translate template by the listener's slot 4); after the shot the aim falls back as the draw ends
void archer_shoot_run(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));   // NB not checked
    auto* tgt = reinterpret_cast<Actor*>(handle_obj(fld<be<u32>>(vcall<u8*>(a, 12), 0x80)));
    f32 d = draw(a);
    f32 m = aim(a);
    if (u32(aimed(o)) != 0) {
        d = d + 0.05f;
        if (d > 1.0f) {
            d = 1.0f;
            foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(a));
        }
        if (u32(fired(o)) == 0) {
            u8* data = cmd_data(o);
            s16 em = s16(u16(fld<be<u16>>(data, 0xc)));
            if (data[0x12] & 1) {
                auto* tr = static_cast<orb::TranslateTemplate*>(vfs::template_instance(g_0053b638.get(), u16(em), true));
                const s32 i = s16(vcall<u32>(a->listener.get(), 4));
                em = orb::translate_template(tr, i);
            }
            if (cmd_half(o, 6) <= d) {
                engine::Obj* node = a->body;
                const u32 snd = addr_of(engine::find_named("SND_BOW_FIRE"));
                auto* emt = static_cast<orb::ArrowEmitterTemplate*>(vfs::template_instance(g_0053b614.get(), u16(em), true));
                engine::Vec4 at;
                if (!tgt) {
                    engine::Instance* in = a->instance;
                    const engine::Mat4* xf = &in->local;
                    if (s16(in->joint) != -1) {
                        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
                        xf = &in->world;
                    }
                    at = engine::Vec4{-f32(xf->m[8]), -f32(xf->m[9]), -f32(xf->m[10]), -f32(xf->m[11])};
                } else {
                    const f32 h = vcall<f32>(tgt, 23);
                    at = engine::Vec4{0.0f, h * 0.5f * 16.0f, 0.0f, 0.0f};
                }
                fired(o) = 1;
                if (node && snd) engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(node), snd);
                u8* lv = vcall<u8*>(g_006cffd0[1].get(), 20, a->instance.get());
                auto* level = fld<bep<engine::ObjClass>>(lv, 0x88).get();
                engine::Instance* from = a->instance;
                engine::Instance* ti = nullptr;
                engine::Vec4 lead{0.0f, 0.0f, 0.0f, 0.0f};
                if (tgt) {
                    ti = tgt->instance;
                    lead = tgt->vel;
                }
                orb::arrow_emitter_fire(emt, level, from, ti, at, lead, -1);
            }
        } else {
            f32 k = 0.0f;
            if (d < 1.0f) k = m / ((1.0f - d) / 0.05f);
            if (std::fabs(m) < std::fabs(k)) m = 0.0f;
            else m = m - k;
        }
    } else {
        d = d + 0.01f;
        if (d > 0.0f) d = d - 1.0f;
        if (!tgt) {
            aimed(o) = 1;
        } else {
            const be<f32>* p = a->instance->local.m;
            const f32 sy = p[13];
            const f32 sx = f32(p[12]) + 0.0f, sz = f32(p[14]) + 0.0f;
            const f32 from_y = std::fmaf(vcall<f32>(a, 23), 0.9f, sy);
            const be<f32>* q = tgt->instance->local.m;
            const f32 tx = f32(q[12]) + 0.0f, tz = f32(q[14]) + 0.0f;
            const f32 ty = q[13];
            const f32 to_y = std::fmaf(vcall<f32>(tgt, 23), 0.9f, ty);
            const f32 dx = tx - sx, dz = tz - sz, dy = to_y - from_y;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            const f32 e = len == 0.0f ? math::asin_poly(std::fabs(dy)) : math::asin_poly(std::fabs(dy * (1.0f / len)));
            const f32 k = std::bit_cast<f32>(0x3edf66f1u);   // 25 degrees
            f32 goal;
            bool up;
            if (from_y > to_y) {
                const f32 r = e / k;
                goal = r > 1.0f ? -1.0f : -r;
                up = goal >= m;
            } else {
                const f32 r = e / k;
                if (r <= 1.0f) {
                    goal = r;
                    up = goal >= m;
                } else {
                    goal = 1.0f;
                    up = !(goal < m);
                }
            }
            if (up) {
                const f32 diff = goal - m;
                if (diff <= 0.02f) {
                    m = m + diff;
                    aimed(o) = 1;
                } else {
                    m = m + 0.02f;
                }
            } else {
                const f32 diff = m - goal;
                if (diff <= 0.02f) {
                    m = m - diff;
                    aimed(o) = 1;
                } else {
                    m = m - 0.02f;
                }
            }
        }
    }
    aim(a) = m;
    draw(a) = d;
}

}  // namespace gowc::foe
