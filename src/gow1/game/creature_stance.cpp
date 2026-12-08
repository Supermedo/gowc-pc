// SuperMedo God of War Collection PC - decompiled GOW1: a creature's stance (0xbb3e8-0xbcf80; "ANIStand"):
// the 0xe8-byte object that drives the creature's animation player (it listens to it through its second
// table at +4), with the creature's "<name>_AI" state table, its zero / synch joints and the root length.
#include "sdk/cxxrt.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/game/combat_ctl.h"

#include <cmath>

namespace gowc::game {
struct CreatureStance;
struct CreatureAi;
CreatureAi* creature_ai_get(const char* name, u32 anims, s32 n, s32 kinds, const char* stand);   // 0x12ed8 creature_ai.cpp
}

namespace gowc::engine {
void c26_obj_stop_sound(struct C26Obj* o, const ObjDef* sound);   // 0x1aea30 level_sets.cpp
}

namespace gowc::game {

struct CreatureStance {
    bep<const void> vt;           // 0x00 0x4d28a8
    bep<const void> listener_vt;  // 0x04 0x4d28c0 (over 0x4d28d0): the animation player's listener
    u8 _08[0x40];
    engine::Mat4 m;               // 0x48 identity (reset)
    bep<u8> creature;             // 0x88 the owner creature
    bep<u8> held;                 // 0x8c an object held (reset: its +4 |= 3, dropped)
    bep<engine::ObjDef> sound;    // 0x90 a sound playing on the creature's body (reset: stopped)
    be<u32> sound_on_body2;       // 0x94 1: on its second body
    bep<const char> stand;        // 0x98 "ANIStand"
    bep<void> ai;                 // 0x9c the "<data>_AI" table (n given)
    be<u16> _a0;                  // 0xa0 0
    be<u16> n;                    // 0xa2
    bep<engine::Obj> anim;        // 0xa4 the creature model's animation player
    be<u32> _a8;                  // 0xa8 0
    be<u32> _ac, _b0;             // 0xac 0
    be<s32> _b4;                  // 0xb4 -1
    be<f32> _b8, _bc;             // 0xb8 0
    be<u32> _c0;                  // 0xc0 0
    bep<u8> _c4;                  // 0xc4 (reset: +0x44 cleared when _d4 is set)
    be<u32> _c8, _cc, _d0;        // 0xc8 0
    be<u16> _d4;                  // 0xd4 0
    be<s16> _d6, _d8, _da;        // 0xd6 -1
    be<u32> _dc;                  // 0xdc 0
    be<s16> zero_joint;           // 0xe0 "zeroJoint"
    be<s16> synch_joint;          // 0xe2 "synchJoint"
    be<f32> root_len;             // 0xe4 the root joint's distance from the origin
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(CreatureStance, creature, 0x88);
GOWC_OFFSET(CreatureStance, anim, 0xa4);
GOWC_OFFSET(CreatureStance, zero_joint, 0xe0);
#pragma clang diagnostic pop
GOWC_SIZE(CreatureStance, 0xe8);

// @gow1 000bbfc0 @gow1 000bc470  the root motion, run as the animation player's listener: the heaviest
// pose channel (weight = its +0x1c * +0x20 * +0x28; a later one wins a tie) gives the zero joint's matrix A.
// From the second call on, the motion since the last one (A times the last inverse, +8) goes to m (+0x48),
// its move scaled by the root length; +8 keeps A's inverse. The model's zero joint is set to identity and
// the synch joint to its matrix times that inverse, and the model's world joints marked stale.
void stance_root_motion(CreatureStance* s) {
    s->_c0 = u32(s->_c0) + 1;
    const s32 zj = s->zero_joint;
    if (zj == -1 || s16(s->synch_joint) == -1) return;
    const s32 n = s16(u16(s->_d4));
    if (n <= 0) return;
    auto weight = [](u8* ch) {
        return f32(*reinterpret_cast<be<f32>*>(ch + 0x1c)) * f32(*reinterpret_cast<be<f32>*>(ch + 0x20)) *
               f32(*reinterpret_cast<be<f32>*>(ch + 0x28));
    };
    u8* ch = s->_c4;
    if (n > 1) {
        f32 best = weight(ch);
        const be<u32>* more = &s->_c8;
        for (s32 i = 0; i < n - 1; ++i) {
            u8* c = ptr<u8>(u32(more[i]));
            const f32 w = weight(c);
            if (w >= best) {
                best = w;
                ch = c;
            }
        }
    }
    u8* model = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(
        ptr<u8>(u32(*reinterpret_cast<be<u32>*>(s->creature.get() + 4))) + 0xfc)));
    auto* last = reinterpret_cast<engine::Mat4*>(s->_08);
    engine::Mat4 a, inv;
    engine::class3_pose_joint_matrix(&a, ch, zj);
    render::mat4_inverse_affine(&inv, &a);
    if (u32(s->_c0) > 1) {
        engine::Mat4 d;
        render::mat4_mul(&d, &a, last);
        s->m = d;
    }
    const f32 k = s->root_len;
    for (int c = 0; c < 3; ++c) s->m.m[12 + c] = k * f32(s->m.m[12 + c]);
    s->m.m[15] = 1.0f;
    *last = inv;
    engine::Mat4* joints = reinterpret_cast<engine::Model*>(model)->local_joints.get();
    engine::Mat4& z = joints[zj];
    for (int i = 0; i < 16; ++i) z.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const s32 sj = s->synch_joint;
    engine::Mat4 b, out;
    engine::class3_pose_joint_matrix(&b, ch, sj);
    render::mat4_mul(&out, &b, last);
    joints[sj] = out;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    reinterpret_cast<engine::Model*>(model)->stamp = 0;
}

namespace {
// @gow1 0035f264  (GOW2 0x3a6790: src/gow2/game/creature2.cpp anim_ctl_listener_root_motion2)  the listener's slot 0 (the listener is at the stance's +4)
void stance_listener_root_motion(void* l) { stance_root_motion(reinterpret_cast<CreatureStance*>(static_cast<u8*>(l) - 4)); }
}  // namespace

// The soldiers' animation states (0x24 bytes each, 100 of them, "ANIStand" first): its name (the creature
// AI's "<name>_ACT%d" directories), flags (4: the state starts with speed 1; 8: the clip takes the creature's
// +0x150; 0x40: the clip seeked to 0 on entry), a map from a wanted state to the one entered (null: as is), and
// the state that follows once the clip has played (-1: none)
struct StanceState {
    char name[0x18];          // 0x00
    be<u32> flags;            // 0x18
    bep<const u8> map;        // 0x1c
    be<s32> next;             // 0x20
};
GOWC_SIZE(StanceState, 0x24);

const u8 g_stance_state_map_a[0x64] = {   // @gow1 00505570
    0x4c, 0x4c, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63};
const u8 g_stance_state_map_b[0x64] = {   // @gow1 005055d8
    0x55, 0x55, 0x55, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63};
const u8 g_stance_state_map_c[0x64] = {   // @gow1 00505640
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x12, 0x12, 0x12, 0x13, 0x14, 0x16, 0x16, 0x17, 0x19, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63};

const StanceState g_stance_states[100] = {   // @gow1 0052bfa4
    {"ANIStand", 0x0, nullptr, -1},   // 0
    {"ANITurnOnSpot", 0x0, nullptr, -1},   // 1
    {"ANIWalk", 0x8, nullptr, -1},   // 2
    {"ANIStrafeF", 0x0, nullptr, -1},   // 3
    {"ANIStrafeR", 0x0, nullptr, -1},   // 4
    {"ANIStrafeB", 0x0, nullptr, -1},   // 5
    {"ANIStrafeL", 0x0, nullptr, -1},   // 6
    {"ANIFlyH", 0x0, nullptr, -1},   // 7
    {"ANIFlyF", 0x0, nullptr, -1},   // 8
    {"ANIFlyR", 0x0, nullptr, -1},   // 9
    {"ANIFlyB", 0x0, nullptr, -1},   // 10
    {"ANIFlyL", 0x0, nullptr, -1},   // 11
    {"ANIWallHang", 0x0, g_stance_state_map_c, -1},   // 12
    {"ANIWallHangCatch", 0x24, g_stance_state_map_c, -1},   // 13
    {"ANIWallHangR", 0x0, g_stance_state_map_c, -1},   // 14
    {"ANIWallHangL", 0x0, g_stance_state_map_c, -1},   // 15
    {"ANIJump", 0x0, nullptr, -1},   // 16
    {"ANIVJump", 0x0, nullptr, -1},   // 17
    {"ANIWJump", 0x0, nullptr, -1},   // 18
    {"ANIDblJump", 0x0, g_stance_state_map_c, -1},   // 19
    {"ANIVDblJump", 0x0, g_stance_state_map_c, -1},   // 20
    {"ANIFall", 0x0, nullptr, -1},   // 21
    {"ANIDblFall", 0x0, nullptr, -1},   // 22
    {"ANIHighFall", 0x0, nullptr, -1},   // 23
    {"ANIVFall", 0x0, nullptr, -1},   // 24
    {"ANIVDblFall", 0x0, nullptr, -1},   // 25
    {"ANILand", 0x4, nullptr, -1},   // 26
    {"ANIVLand", 0x24, nullptr, -1},   // 27
    {"ANIHighLand", 0x4, nullptr, -1},   // 28
    {"ANIClimb", 0x0, g_stance_state_map_c, -1},   // 29
    {"ANIClimbIdle", 0x0, g_stance_state_map_c, -1},   // 30
    {"ANIClimbAL", 0x40, g_stance_state_map_c, 33},   // 31
    {"ANIClimbAR", 0x40, g_stance_state_map_c, 34},   // 32
    {"ANIClimbALIdle", 0x0, g_stance_state_map_c, -1},   // 33
    {"ANIClimbARIdle", 0x0, g_stance_state_map_c, -1},   // 34
    {"ANIClimbCL", 0x4, g_stance_state_map_c, -1},   // 35
    {"ANIClimbCR", 0x4, g_stance_state_map_c, -1},   // 36
    {"ANISlide", 0x0, nullptr, -1},   // 37
    {"ANISwim", 0x0, nullptr, -1},   // 38
    {"ANISwimIdle", 0x0, nullptr, -1},   // 39
    {"ANITread", 0x0, nullptr, -1},   // 40
    {"ANITreadSwim", 0x0, nullptr, -1},   // 41
    {"ANIDiveDashC", 0x0, nullptr, 43},   // 42
    {"ANIDiveDashCI", 0x0, nullptr, -1},   // 43
    {"ANIDiveDash", 0x0, nullptr, -1},   // 44
    {"ANIDive1", 0x0, nullptr, -1},   // 45
    {"ANIDive2", 0x0, nullptr, -1},   // 46
    {"ANIBalanceWalk", 0x0, nullptr, -1},   // 47
    {"ANIBalanceCatch", 0x0, nullptr, -1},   // 48
    {"ANIBalancePullupL", 0x14, nullptr, -1},   // 49
    {"ANIBalancePullupR", 0x14, nullptr, -1},   // 50
    {"ANIWallCatch", 0x0, nullptr, -1},   // 51
    {"ANIWallPullup", 0x14, nullptr, -1},   // 52
    {"ANIWallFront", 0x0, nullptr, -1},   // 53
    {"ANIWallFrontR", 0x0, nullptr, -1},   // 54
    {"ANIWallFrontL", 0x0, nullptr, -1},   // 55
    {"ANIWallBack", 0x0, nullptr, -1},   // 56
    {"ANIWallBackR", 0x0, nullptr, -1},   // 57
    {"ANIWallBackL", 0x0, nullptr, -1},   // 58
    {"ANIRope", 0x0, nullptr, -1},   // 59
    {"ANIRopeU", 0x0, nullptr, -1},   // 60
    {"ANIRopeD", 0x0, nullptr, -1},   // 61
    {"ANIRopeSWStart", 0x0, nullptr, -1},   // 62
    {"ANIRopeSW1", 0x0, nullptr, -1},   // 63
    {"ANIRopeSW2", 0x0, nullptr, -1},   // 64
    {"ANIRopeSW3", 0x0, nullptr, -1},   // 65
    {"ANIRopeSW4", 0x0, nullptr, -1},   // 66
    {"ANIRopeIdle", 0x0, nullptr, -1},   // 67
    {"ANIRSlide", 0x0, nullptr, -1},   // 68
    {"ANIBRope", 0x0, nullptr, -1},   // 69
    {"ANIBRopeF", 0x0, nullptr, -1},   // 70
    {"ANIZipLine", 0x0, nullptr, -1},   // 71
    {"ANILadder", 0x0, nullptr, -1},   // 72
    {"ANILadderU", 0x0, nullptr, -1},   // 73
    {"ANILadderD", 0x0, nullptr, -1},   // 74
    {"ANILDis1", 0x14, g_stance_state_map_a, -1},   // 75
    {"ANILDis2", 0x24, nullptr, -1},   // 76
    {"ANILSlide", 0x0, nullptr, -1},   // 77
    {"ANIPushI", 0x0, nullptr, -1},   // 78
    {"ANIPushL", 0x0, nullptr, -1},   // 79
    {"ANIPushR", 0x0, nullptr, -1},   // 80
    {"ANIPushF", 0x0, nullptr, -1},   // 81
    {"ANIPushB", 0x0, nullptr, -1},   // 82
    {"ANIStartKickBox", 0x0, g_stance_state_map_b, 84},   // 83
    {"ANIKickBoxIdle", 0x0, g_stance_state_map_b, -1},   // 84
    {"ANIKickBox", 0x4, nullptr, -1},   // 85
    {"ANICrankIdle", 0x0, nullptr, -1},   // 86
    {"ANICrankPush", 0x0, nullptr, -1},   // 87
    {"ANICrankPull", 0x0, nullptr, -1},   // 88
    {"ANICrankPushL", 0x0, nullptr, -1},   // 89
    {"ANICrankPullL", 0x0, nullptr, -1},   // 90
    {"ANICrankPushR", 0x0, nullptr, -1},   // 91
    {"ANICrankPullR", 0x0, nullptr, -1},   // 92
    {"ANILever", 0x4, nullptr, -1},   // 93
    {"ANIUWLever", 0x4, nullptr, -1},   // 94
    {"ANITandF1", 0x0, nullptr, 96},   // 95
    {"ANITandF2", 0x0, nullptr, -1},   // 96
    {"ANITandF3", 0x4, nullptr, -1},   // 97
    {"ANICSM1", 0x40, nullptr, 99},   // 98
    {"ANICSM2", 0x4, nullptr, -1},   // 99
};

// the state records as the stance and the creature AI take them (their names first)
const char* stance_state_table() { return reinterpret_cast<const char*>(g_stance_states); }

bep<mem::Pool> g_stance_pool;   // @gow1 00560960

namespace {
// @gow1 000bb3e8  slot 0x00 (the pose evaluator update calls it first): +0xb8 cleared
void stance_eval_begin(CreatureStance* s) { s->_b8 = 0.0f; }

// @gow1 000bba80 @gow1 000bbab4  slot 0x04 (destructor): the tables put back, the animation player's listener (+0x38) and
// the first channel's (+0x44) cleared
void stance_destruct(CreatureStance* s);

// @gow1 000bb9a8  the stance's slot back to the pool
void stance_free(CreatureStance* s) { mem::pool_free(g_stance_pool.get(), s); }

// @gow1 000bba48  slot 0x08: destructed and freed
void stance_destroy(CreatureStance* s) {
    stance_destruct(s);
    stance_free(s);
}

using VFn = void (*)();
const VFn k_stance_vt[] = {reinterpret_cast<VFn>(stance_eval_begin), reinterpret_cast<VFn>(stance_destruct),
                           reinterpret_cast<VFn>(stance_destroy), reinterpret_cast<VFn>(stance_root_motion)};   // @gow1 004d28a8
const VFn k_stance_listener_vt[] = {reinterpret_cast<VFn>(stance_listener_root_motion)};                                  // @gow1 004d28c0
const VFn k_listener_base_vt[] = {gowc::sdk::pure_virtual_called};                                    // @gow1 004d28d0
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

void stance_destruct(CreatureStance* s) {
    s->vt = k_stance_vt;
    s->listener_vt = k_stance_listener_vt;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(s->anim.get()) + 0x38) = 0;
    if (u16(s->_d4) == 0) return;
    *reinterpret_cast<be<u32>*>(s->_c4.get() + 0x44) = 0;
}
}  // namespace

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

// @gow1 000bb8fc  the stances' pool destroyed (no caller found in the binary)
void stance_pool_destroy() {
    mem::pool_destroy(g_stance_pool.get());
    g_stance_pool = nullptr;
}

// @gow1 000bb938  0xf0-byte slots, 32 then 8 more at a time, on the permanent level's heap
void stance_pool_create() {
    if (g_stance_pool) return;
    u8* level = level_perm_or_innermost();
    g_stance_pool = mem::pool_create(at<bep<mem::Heap>>(level, 0x74).get(), 0xf0, 0x20, 8, 0x10);
}

// @gow1 000bb9d8  (the size argument is not used)
CreatureStance* stance_alloc(u32) {
    if (!g_stance_pool) stance_pool_create();
    return static_cast<CreatureStance*>(mem::pool_alloc(g_stance_pool.get()));
}

// @gow1 000bb3f4  the held object let go (its +4 gets bits 0 and 1)
void stance_drop_held(CreatureStance* s) {
    if (u8* h = s->held.get()) {
        at<be<u16>>(h, 4) = u16(at<be<u16>>(h, 4) | 3);
        s->held = nullptr;
    }
}

// @gow1 000bb41c  the stance's sound stopped on whichever body plays it
void stance_stop_sound(CreatureStance* s) {
    if (!s->sound) return;
    const u32 body = u32(s->sound_on_body2) ? 0x190 : 0x18c;
    engine::c26_obj_stop_sound(ptr<engine::C26Obj>(u32(at<be<u32>>(s->creature.get(), body))), s->sound.get());
    s->sound_on_body2 = 0;
    s->sound = nullptr;
}

// @gow1 000bcc90  everything back to rest; the animation player reset
void stance_reset(CreatureStance* s) {
    s->_b4 = -1;
    s->_ac = 0;
    s->_b0 = 0;
    if (u16(s->_d4) != 0) at<be<u32>>(s->_c4.get(), 0x44) = 0;
    s->_b8 = 0.0f;
    s->_d4 = 0;
    s->_c4 = nullptr;
    s->_c8 = 0;
    s->_cc = 0;
    s->_d0 = 0;
    s->_c0 = 0;
    for (u32 i = 0; i < 16; i++) s->m.m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
    s->_da = -1;
    s->_d6 = -1;
    s->_d8 = -1;
    s->_a8 = 0;
    stance_drop_held(s);
    stance_stop_sound(s);
    s->_bc = 0.0f;
    s->_dc = 0;
    engine::anim_player_reset(s->anim.get(), 0, 1);
}

// @gow1 000bcdb0 @gow1 000bcf80  (C1 / C2) bound to the creature's animation player; the AI table of `n`
// states for `kind` from `data`'s "<name>_AI"
void stance_construct(CreatureStance* s, u8* creature, u32 n, u16 kind, const char* stand, u32 data) {
    s->listener_vt = k_listener_base_vt;
    s->listener_vt = k_stance_listener_vt;
    s->anim = nullptr;
    s->vt = k_stance_vt;
    s->creature = creature;
    s->_d0 = 0;
    s->held = nullptr;
    s->sound = nullptr;
    s->sound_on_body2 = 0;
    s->ai = nullptr;
    s->_d4 = 0;
    s->_c4 = nullptr;
    s->_c8 = 0;
    s->_cc = 0;
    auto* in = ptr<engine::Instance>(u32(at<be<u32>>(creature, 4)));
    engine::Model* m = in->model.get();
    s->anim = m->anim.get();
    at<bep<void>>(s->anim.get(), 0x38) = &s->listener_vt;
    at<be<u32>>(s->anim.get(), 0x34) = u32(at<be<u32>>(s->anim.get(), 0x34)) | 1;
    engine::anim_player_notify_all(s->anim.get(), 1);
    s->zero_joint = s16(engine::model_find_joint(m, engine::name_hash("zeroJoint", 0)));
    s->synch_joint = s16(engine::model_find_joint(m, engine::name_hash("synchJoint", 0)));
    const be<f32>* root = reinterpret_cast<const be<f32>*>(m);
    if (s32(at<be<s32>>(m->skel.get(), 0x18)) < 0) root = m->local_joints.get()[u16(m->root_joint)].m;
    s->stand = stand;
    s->n = u16(n);
    const f32 y = root[1];
    s->root_len = std::sqrt(std::fmaf(f32(root[2]), f32(root[2]), std::fmaf(f32(root[0]), f32(root[0]), y * y)));
    if (n) s->ai = creature_ai_get(ptr<const char>(data), u32(at<be<u32>>(s->anim.get(), 0x1c)), s32(n), s32(kind), stand);
    s->_a0 = 0;
    stance_reset(s);
}


// @gow1 000bbae8  the stance's clip `clip` played on its animation player (the layer-0 channel's first live
// eval; null when there is none) from `start` of its length at the rate `speed`; unless that eval is a
// blend (+0x30 0x108) the stance takes it: its clip, the state cleared, the held evals (+0xc4.., +0xd4
// their count; the first one's +0x44 cleared before) replaced by the clip's
u8* stance_play_clip(f32 speed, f32 start, void* stance, u32 clip) {
    auto* s = static_cast<CreatureStance*>(stance);
    engine::Obj* anim = s->anim.get();
    engine::anim_play_clip(anim, clip, nullptr, 0, 1, 1);
    bep<u8> evals[0x40];
    const s32 n = engine::anim_player_clip_evals(anim, clip, 0, evals, 0x40);
    if (n == 0 || !evals[0]) return nullptr;
    u8* e = evals[0].get();
    const u8* c = ptr<u8>(u32(at<be<u32>>(e, 0x3c)));
    const f32 len = c ? f32(*reinterpret_cast<const be<f32>*>(c + 0x1c)) : 0.0f;
    engine::anim_player_clip_start_at(len * start, anim, clip);
    foe::anim_player_clip_rate(anim, clip, speed);
    e = evals[0].get();
    if (u32(at<be<u32>>(e, 0x30)) & 0x108) return e;
    s->_b4 = s32(clip);
    s->_ac = 0;
    s->_b0 = 0;
    if (u16(s->_d4) != 0) at<be<u32>>(s->_c4.get(), 0x44) = 0;
    auto* held = reinterpret_cast<bep<u8>*>(&s->_c4);
    for (s32 i = 0; i < n; ++i) held[i] = evals[i].get();
    s->_c0 = 0;
    s->_d4 = u16(n);
    return e;
}

}  // namespace gowc::game
