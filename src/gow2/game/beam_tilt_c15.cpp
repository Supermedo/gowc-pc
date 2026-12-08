// SuperMedo God of War Collection PC - decompiled GOW2: the beam totter's tilt state handle (table in behaviour_creators_b179.cpp). Checked against the asm. Message 0x408 goes to 0x3a77d4 (the beam's
// balance step, beam_balance_c16.cpp).
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
}

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);    // 0xf79d8 (listener_base.cpp)
extern be<u64> g_xform_stamp;             // 0x56b8b0
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out);   // 0x2b8f94 (object.cpp)
s32 c26_obj_has_sound2(void* emitter, u32 sound);       // 0x2a350c (c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);           // 0x2a3f68
void c26_obj_stop2(u8* o);                              // 0x2a4280
}

namespace gowc::game {

void beam_balance_step_c16(engine::HfsmState* self, engine::Hfsm* h, u8* beh, engine::HfsmMsg* msg);   // 0x3a77d4

using engine::Hfsm;
using engine::HfsmMsg;
using engine::HfsmState;

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 003a7f24  0x408 the balance step (0x3a77d4 with the behaviour's +4); 0x64 the beam's frame, unless the skip
// byte (+0xc) is set (then only cleared): the node's local matrix turned about x by the data's rate (+4) x its
// local m[9] x the time group 0's rate x the frame step x 0.06; the creak (state +4 the emitter, +8 the sound)
// started above 0.01 radians a frame and stopped below; the node's stamp a new g_xform_stamp when it follows no
// joint (else 0). Any other message goes to the parent (+0x10).
HfsmState* beam_tilt_handle_c15(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* s = reinterpret_cast<u8*>(self);
    const u16 id = *reinterpret_cast<const be<u16>*>(msg);
    if (id == 0x408) {
        beam_balance_step_c16(self, h, ptr<u8>(word(h, 0x2c) + 4), msg);
        return nullptr;
    }
    if (id != 0x64) {
        HfsmState* p = ptr<HfsmState>(word(self, 0x10));
        return p->vt->handle(p, h, msg);
    }
    if (s[0xc] == 0) {
        const u8* d = reinterpret_cast<const u8*>(engine::push_pull_data(h));
        auto* node = ptr<engine::Node>(word(h, 0x1c));
        const f32 rate = *reinterpret_cast<const be<f32>*>(d + 4);
        f32 k = f32(g_0056bafc[0]) * f32(g_0056baf0);
        const engine::Mat4 local = node->local;
        k = k * 0.06f;
        const f32 angle = (rate * f32(local.m[9])) * k;
        const f32 a = angle < 0.0f ? -angle : angle;
        if (word(s, 4)) {
            if (!engine::c26_obj_has_sound2(ptr<void>(word(s, 4)), word(s, 8)) && a > 0.01f) {
                engine::c26_obj_play2(ptr<void>(word(s, 4)), word(s, 8));
            } else if (word(s, 4) && engine::c26_obj_has_sound2(ptr<void>(word(s, 4)), word(s, 8)) && a < 0.01f) {
                engine::c26_obj_stop2(ptr<u8>(word(s, 4)));
            }
        }
        engine::Mat4 r, m;
        engine::mat_from_angles(angle, 0.0f, 0.0f, &r);
        render::mat4_mul(&m, &r, &local);
        node->local = m;
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        node->stamp = s16(node->joint) == -1 ? u64(engine::g_xform_stamp) : 0ull;
    }
    s[0xc] = 0;
    return nullptr;
}

}  // namespace gowc::game
