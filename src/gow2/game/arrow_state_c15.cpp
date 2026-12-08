// SuperMedo God of War Collection PC - decompiled GOW2: the ArrowEmitter behaviour's state handle
// (table in behaviour_creators_b179.cpp). Checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"

extern "C" {
extern gowc::be<gowc::u32> g_00821fc8[2];   // the frame registry; +4 the level list (slot 20: a level by its id)
}

namespace gowc::engine {
void* find_named_hash2(u32 hash, u8* level);   // 0x232f44 (named_find.cpp)
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);         // 0xf76c0 (listener_base.cpp)
bool node_update_world(WorldNode* n, u64 stamp);   // 0x24b408
extern be<u64> g_xform_stamp;                  // 0x56b8b0
}

namespace gowc::game {
void arrow_emitter_fire2(u8* em, u8* level, u8* from, u8* target, engine::Vec4 aim, engine::Vec4 lead, s32 joint);   // 0xbeb7c (arrow_fire_b179.cpp)

using engine::Hfsm;
using engine::HfsmMsg;
using engine::HfsmState;

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 003a7400  message 0x3fc fires the emitter: the object named by the behaviour's data (+0) shoots from its
// node's place (the world matrix brought up to date when the node follows a joint, else its local one; row 2, +0x20), no
// target, no lead, any joint, in the WAD level of the HFSM's level id (+0x1c's level, +0x88); every other message
// goes to the parent state
HfsmState* arrow_state_handle_c15(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(*reinterpret_cast<const be<u16>*>(msg)) != 0x3fc) {
        HfsmState* p = ptr<HfsmState>(word(self, 4));
        return p->vt->handle(p, h, msg);
    }
    const u32 name = word(engine::push_pull_data(h), 0);
    u8* em = static_cast<u8*>(engine::find_named_hash2(name, nullptr));
    u8* lv = engine::vcall<u8*>(ptr<u8>(u32(g_00821fc8[1])), 20, word(h, 0x1c));
    u8* level = ptr<u8>(word(lv, 0x88));
    auto* node = ptr<engine::WorldNode>(word(h, 0x1c));
    const engine::Mat4* m = &node->local;
    if (s16(node->joint) != -1) {
        if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
        m = &node->world;
    }
    const engine::Vec4 from{m->m[8], m->m[9], m->m[10], m->m[11]};
    arrow_emitter_fire2(em, level, reinterpret_cast<u8*>(node), nullptr, from, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f},
                        -1);
    return nullptr;
}

}  // namespace gowc::game
