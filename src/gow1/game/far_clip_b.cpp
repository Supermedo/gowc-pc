// SuperMedo God of War Collection PC - decompiled GOW1: the SCR_FarClip script type: while
// it runs, The_Viewport's far plane is its data's first float times 16 (set again only when it changes).
#include "gow1/engine/c4_object.h"
#include "gow1/fx/weather.h"
#include "gow1/mem/heap.h"

namespace gowc::game {

void viewports_set_far(f32 far_plane);   // 0x6376c game_flow.cpp

using engine::C4Obj;

// its state (0xc bytes, mem::alloc)
struct FarClip {
    bep<C4Obj> obj;      // 0x00
    be<f32> far_clip;    // 0x04 from the data (in 16-unit steps)
    be<f32> applied;     // 0x08 the value last applied (-1 at first)
};
GOWC_SIZE(FarClip, 0xc);

// @gow1 000636d0 @gow2-twin 0010bee0 @gow1 000636e8 @gow2-twin 0010bef8  (the two constructors)
void far_clip_construct(FarClip* f, C4Obj* o, const u8* data) {
    f->obj = o;
    const f32 v = f32(*reinterpret_cast<const be<f32>*>(data));
    f->applied = -1.0f;
    f->far_clip = v;
}

// @gow1 000637d4 @gow2-twin 0010bfe4  the far plane set when the value changed
void far_clip_apply(FarClip* f) {
    if (f32(f->applied) == f32(f->far_clip)) return;
    viewports_set_far(f32(f->far_clip) * 16.0f);
    f->applied = f32(f->far_clip);
}

// @gow1 00353f58  each frame
void scr_far_clip_run(C4Obj* o) { far_clip_apply(static_cast<FarClip*>(o->type_state.get())); }

// @gow1 00353f64  the first run: the state made once, its release set (the weather's: freed without a
// destructor); while the object runs (active, its owner not paused) the frame installed and run now unless its
// delay is negative
void scr_far_clip_first_run(C4Obj* o) {
    if (!o->type_state) {
        const u8* def = o->data.get() + u32(o->data_offset);
        auto* f = static_cast<FarClip*>(mem::alloc(sizeof(FarClip)));
        far_clip_construct(f, o, def);
        o->type_state = f;
    }
    o->release = fx::scr_weather_release;   // (the PS3 points at the copy 0x353f10)
    if (!(u16(o->state) & 4)) return;
    if (engine::Instance* owner = o->owner.get(); owner && (u16(owner->state) & 1)) return;
    o->run = scr_far_clip_run;
    if (s16(o->delay) < 0) return;
    far_clip_apply(static_cast<FarClip*>(o->type_state.get()));
}

}  // namespace gowc::game
