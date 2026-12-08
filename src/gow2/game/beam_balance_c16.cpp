// SuperMedo God of War Collection PC - decompiled GOW2: the beam totter's balance step (message
// 0x408 of beam_tilt_handle_c15). Checked against the asm.
#include <cmath>

#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;     // the object handle table
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
}

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);    // 0xf79d8 (listener_base.cpp)
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out);   // 0x2b8f94 (object.cpp)
s32 c26_obj_has_sound2(void* emitter, u32 sound);       // 0x2a350c (c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);           // 0x2a3f68
void c26_obj_stop2(u8* o);                              // 0x2a4280
void instance_local_from_def2(Instance* in);            // 0x24d0a0 (instance2.cpp)
}

namespace gowc::game {

using engine::Hfsm;
using engine::HfsmMsg;
using engine::HfsmState;
using engine::Mat4;

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
f32 fl(const void* p, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(p) + off); }
// the node's world matrix (its local one when it follows no joint), brought up to date first
const Mat4* node_world(engine::WorldNode* n) {
    if (s16(n->joint) == -1) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}
void touch(engine::Node* n) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    n->stamp = s16(n->joint) == -1 ? u64(engine::g_xform_stamp) : 0ull;
}
}  // namespace

// @gow2 003a77d4  the beam's balance step (0x408): the load is the toucher's (message +0x10, a node) owner actor (the
// first handle of the toucher's +0xf4 list with no top-three flag bits, through the handle table): its weight (actor
// vtable slot 23) / the data's +0 x the toucher's offset from the beam along the beam's local row 2 (0 without an
// actor). The local matrix turns about x by that x the time group 0's rate x the frame step x 0.06 (the creak, state
// +4 / +8, started above 0.01 radians and stopped below, as the 0x64 frame does). The turned matrix is kept when its
// row 1 is nearer upright than before or within the data's +8 degrees of upright; otherwise the local matrix is the
// definition's turned by +8 degrees toward the near side (about x, against the sign of the turned m[9]) and the
// skip byte (+0xc) is set so the next frame does not turn it again.
void beam_balance_step_c16(HfsmState* self, Hfsm* h, u8* /*beh*/, HfsmMsg* msg) {
    u8* s = reinterpret_cast<u8*>(self);
    const f32 load_div = fl(engine::push_pull_data(h), 0);
    auto* node = ptr<engine::WorldNode>(word(h, 0x1c));
    const Mat4* wm = node_world(node);
    auto* other = ptr<engine::WorldNode>(word(msg, 0x10));
    const f32 px = f32(wm->m[12]), pz = f32(wm->m[14]), py = f32(wm->m[13]);
    const Mat4 local = node->local;

    u32 hd = 0;
    if (const u32 head = word(other, 0xf4)) {
        for (u32 l = word(ptr<u8>(head), 0); l != head; l = word(ptr<u8>(l), 0)) {
            if ((word(ptr<u8>(l), 8) & 0xe0000000u) == 0) {
                hd = word(ptr<u8>(l), 8);
                break;
            }
        }
    }
    f32 rate = 0.0f;
    if ((hd & 0xe0000000u) == 0) {
        const u8* e = ptr<u8>(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
        if (word(e, 0) == hd) {
            if (u8* actor = ptr<u8>(word(e, 8))) {
                const Mat4 ow = *node_world(other);
                f32 dz = f32(ow.m[14]) - pz;
                f32 dy = f32(ow.m[13]) - py;
                f32 dx = f32(ow.m[12]) - px;
                const f32 weight = engine::vcall<f32>(actor, 23);
                dy = dy * f32(local.m[9]);
                const f32 k = weight / load_div;
                dx = std::fmaf(dx, f32(local.m[8]), dy);
                dz = std::fmaf(dz, f32(local.m[10]), dx);
                rate = std::fmaf(dz, k, 0.0f);
            }
        }
    }

    const f32 angle = rate * (f32(g_0056bafc[0]) * f32(g_0056baf0) * 0.06f);
    if (word(s, 4)) {
        const f32 a = angle < 0.0f ? -angle : angle;
        if (!engine::c26_obj_has_sound2(ptr<void>(word(s, 4)), word(s, 8)) && a > 0.01f) {
            engine::c26_obj_play2(ptr<void>(word(s, 4)), word(s, 8));
        } else if (word(s, 4) && engine::c26_obj_has_sound2(ptr<void>(word(s, 4)), word(s, 8)) && a < 0.01f) {
            engine::c26_obj_stop2(ptr<u8>(word(s, 4)));
        }
    }
    Mat4 r, m;
    engine::mat_from_angles(angle, 0.0f, 0.0f, &r);
    render::mat4_mul(&m, &r, &local);

    // row 1 (the beam's up) before and after, normalised, against world up
    f32 lx = f32(local.m[4]), ly = f32(local.m[5]), lz = f32(local.m[6]);
    const f32 ll = std::sqrt(std::fmaf(lz, lz, std::fmaf(lx, lx, ly * ly)));
    if (ll != 0.0f) {
        const f32 inv = 1.0f / ll;
        lz = lz * inv;
        lx = inv * lx;
        ly = inv * ly;
    }
    f32 mx = f32(m.m[4]), my = f32(m.m[5]), mz = f32(m.m[6]);
    const f32 ml = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
    if (ml != 0.0f) {
        const f32 inv = 1.0f / ml;
        mz = mz * inv;
        mx = mx * inv;
        my = my * inv;
    }
    const f32 up_new = std::fmaf(mz, 0.0f, std::fmaf(mx, 0.0f, my));
    const f32 up_old = std::fmaf(lz, 0.0f, std::fmaf(lx, 0.0f, ly));
    bool keep = up_old < up_new;
    if (!keep) {
        const f32 lim = fl(engine::push_pull_data(h), 8) / 360.0f * 6.2831855f;
        keep = up_new > math::sin_cos(lim, 1);
    }
    if (keep) {
        node->local = m;
        touch(node);
        return;
    }
    const f32 side = f32(m.m[9]) <= 0.0f ? 1.0f : -1.0f;
    const f32 lim = fl(engine::push_pull_data(h), 8) / 360.0f * 6.2831855f;
    engine::mat_from_angles(side * lim, 0.0f, 0.0f, &r);
    engine::instance_local_from_def2(reinterpret_cast<engine::Instance*>(node));
    Mat4 t;
    render::mat4_mul(&t, &r, &node->local);
    node->local = t;
    touch(node);
    s[0xc] = 1;
}

}  // namespace gowc::game
