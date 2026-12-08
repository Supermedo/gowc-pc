// SuperMedo God of War Collection PC - decompiled GOW2: the effect handle (GOW1 src/gow1/orb/effect_handle.h: its
// AnimEffectHandle). GOW2 has one effect handle class (0x1c bytes from the "odbEffect" dyna pool 0x5786b0, vtable
// 0x511ed0, listener table 0x511ef0): a spawned instance whose animation clips tell the handle when they end; it
// registers in the handle set of the current level (src/engine/orb/handle_sets.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/orb/effect_handle.h"

namespace gowc::orb {

// GOW2's flags (+4): not GOW1's kHandle* bits
enum : u32 {
    kFx2Looped = 0x1,          // stays when its last clip ends
    kFx2Stop = 0x2,            // asked to stop: emitters stop, dead when their particles are gone
    kFx2Attached = 0x4,        // stops once its instance has no owner any more
    kFx2Dead = 0x80000000,     // the handle set destroys it
};

struct FxHandle2 : GameHandle {
    bep<const void> listener;            // 0x0c the clip listener's table (0x511ef0)
    bep<engine::Instance> instance;      // 0x10 null: failed (dead at once)
    bep<void> on_end;                    // 0x14 called after the last clip (always 0 here)
    be<u16> clips_left;                  // 0x18
    u8 _1a[2];
};
GOWC_SIZE(FxHandle2, 0x1c);

FxHandle2* fx_handle_alloc2(u8* level);                                  // 0xc683c from the level's heap (+0x9c)
void fx_handle_free2(void* h);                                           // 0xc67dc
void fx_handle_construct2(FxHandle2* h, engine::Instance* in, u32 flags);   // 0xc9a54 identity, no parent
void fx_handle_construct_def2(FxHandle2* h, const engine::ObjDef* def, u32 flags);   // 0xc8f04 on an instance of def
void fx_handle_begin2(FxHandle2* h, engine::Instance* in, u32 flags, engine::Mat4 m, engine::Instance* parent,
                      s32 joint);                                        // 0xc74b8
void fx_handle_construct_up2(FxHandle2* h, engine::Instance* in, u32 flags, engine::Vec4 pos, engine::Vec4 up,
                             engine::Instance* parent, s32 joint);   // 0xc9174 placed at pos facing up
void fx_handle_construct_def_at2(FxHandle2* h, const engine::ObjDef* def, u32 flags, engine::Mat4 m,
                                 engine::Instance* parent, s32 joint);   // 0xc8bdc placed by m, attached to parent
void fx_handle_set_bones2(FxHandle2* h, void* bd);                      // 0xc6888 the bone data for its kind-10 parts
void fx_handle_set_rate2(FxHandle2* h, f32 rate);                        // 0xc65ec its emitters' rate scale
void fx_handle_register2(GameHandle* h);                                 // 0xc34d0 in the current level's set

}  // namespace gowc::orb
