// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Mirror's state and callbacks (GOW1: game_view.cpp
// mirror_construct / mirror_destruct / scr_mirror_*). GOW2's mirror also gives the owner's model its world joints,
// hooks its destruct into the object's +0x44 callback, and clears each source slot as it takes the source off its
// game view. The sources themselves: src/engine/game/mirror_source.cpp (shared).
// The class-4 object in GOW2: state +4, owner +0x18, delay +0x2a, run +0x3c, +0x44 a callback, release +0x48,
// type state +0x50, data +0x54 (its words at +0x5c).
#include "gowc/types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_007f2e44[];   // the game views (two slots; GOW1 0x6a0fec)
void scr_mirror_run2(gowc::engine::C4Obj* o);   // 0x418d48 (vslots_hi2.cpp)
}

namespace gowc::engine {
void model_alloc_world_joints2(Model* m);                 // 0x257a44 (model2.cpp)
void c13_part_set_layer_mode2(u8* o, s32 mode);           // 0x27c3e4 (trail2.cpp)
}

namespace gowc::game {

struct GameView;      // src/gow2/game/game_view2.cpp
struct ViewSource;    // src/engine/game/mirror_source.cpp
void game_view_remove_source(GameView* g, ViewSource* src);   // 0x236484 (src/engine/game/mirror_source.cpp)

namespace {
template <class T> T& fld(u8* p, u32 off) { return *reinterpret_cast<T*>(p + off); }

// the mirror's state (0x14 bytes, the object's +0x50)
struct Mirror2 {
    be<u32> fade;                    // 0x00 the type's first word
    be<u32> keep_bit7;               // 0x04 its second
    bep<u8> model;                   // 0x08 the owner's first class-15 object (a C13Part)
    bep<ViewSource> sources[2];      // 0x0c one per game view
};
GOWC_SIZE(Mirror2, 0x14);

bep<GameView>* game_views2() { return reinterpret_cast<bep<GameView>*>(g_007f2e44); }
}  // namespace

// @gow2 00236584 @gow2 0023661c @gow2 00236620  (GOW1 mirror_destruct 0x14425c; 0x23661c / 0x236620 are branches to
// it) its sources taken off the game views, each slot cleared
void mirror_destruct2(Mirror2* m) {
    for (u32 i = 0; i < 2; ++i) {
        GameView* g = game_views2()[i].get();
        if (g && m->sources[i]) {
            game_view_remove_source(g, m->sources[i].get());
            m->sources[i] = nullptr;
        }
    }
}

// @gow2 00236624  the object's +0x44 callback: its mirror's sources taken off
void mirror_object_unhook2(engine::C4Obj* obj) {
    mirror_destruct2(ptr<Mirror2>(u32(fld<be<u32>>(reinterpret_cast<u8*>(obj), 0x50))));
}

// @gow2 00235f90  (identical code: a second copy)
// @gow2 00235e1c  (GOW1 mirror_construct 0x143bd0) the owner's model gets its world joints; then as GOW1: the model
// with the mirror's two words, its sound level 0, bit 61 cleared in both flag words, its layers set to mode 0 and its
// mask rebuilt; the object's +0x44 callback set to mirror_object_unhook2
void mirror_construct2(Mirror2* m, engine::C4Obj* obj, const be<u32>* words) {
    u8* o = reinterpret_cast<u8*>(obj);
    u8* owner = ptr<u8>(u32(fld<be<u32>>(o, 0x18)));
    engine::model_alloc_world_joints2(ptr<engine::Model>(u32(fld<be<u32>>(owner, 0xfc))));
    u8* link = ptr<u8>(u32(fld<be<u32>>(owner, 0xb8 + engine::child_slot(15) * 4)));
    u8* model = link ? link - 0x14 : nullptr;
    m->model = model;
    m->fade = u32(words[0]);
    m->keep_bit7 = u32(words[1]);
    fld<be<u32>>(model, 0xd4) = 0u;
    u8* p = m->model.get();
    fld<be<u64>>(p, 0xc0) = u64(fld<be<u64>>(p, 0xc0)) & ~0x2000000000000000ull;
    fld<be<u64>>(p, 0xc8) = u64(fld<be<u64>>(p, 0xc8)) & ~0x2000000000000000ull;
    engine::c13_part_set_layer_mode2(m->model.get(), 0);
    engine::c13_part_mask(reinterpret_cast<engine::C13Part*>(m->model.get()), u32(fld<be<u32>>(m->model.get(), 0xd8)));
    m->sources[0] = nullptr;
    m->sources[1] = nullptr;
    fld<bfn<void(engine::C4Obj*)>>(o, 0x44) = mirror_object_unhook2;
}

// @gow2 00418c74 @gow2 00418c18  (GOW1 scr_mirror_release 0x381ce0) the state destructed and freed
void scr_mirror_release2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (auto* m = ptr<Mirror2>(u32(fld<be<u32>>(o, 0x50)))) {
        mirror_destruct2(m);
        mem::free_checked(m);
    }
    fld<be<u32>>(o, 0x50) = 0u;
}

struct MirrorState;
void mirror_update(MirrorState* m);   // 0x236c44 (src/engine/game/mirror_source.cpp)

// @gow2 00418d54  (GOW1 scr_mirror_first_run 0x381dcc) SCR_Mirror's first run: the state made from the object's
// words; with state bit 2 and the owner not hidden (bit 0), later runs go to scr_mirror_run2 and, unless the object
// waits, the update runs now
void scr_mirror_first_run2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (!u32(fld<be<u32>>(o, 0x50))) {
        const u32 words = u32(fld<be<u32>>(o, 0x54)) + u32(fld<be<u32>>(o, 0x5c));
        auto* m = static_cast<Mirror2*>(mem::alloc(sizeof(Mirror2)));
        mirror_construct2(m, obj, ptr<const be<u32>>(words));
        fld<be<u32>>(o, 0x50) = addr_of(m);
    }
    fld<bfn<void(engine::C4Obj*)>>(o, 0x48) = scr_mirror_release2;
    if (!(u32(fld<be<u16>>(o, 4)) & 4)) return;
    if (u8* owner = ptr<u8>(u32(fld<be<u32>>(o, 0x18))); owner && (u32(fld<be<u16>>(owner, 4)) & 1)) return;
    fld<bfn<void(engine::C4Obj*)>>(o, 0x3c) = scr_mirror_run2;
    if (s16(u16(fld<be<u16>>(o, 0x2a))) < 0) return;
    mirror_update(ptr<MirrorState>(u32(fld<be<u32>>(o, 0x50))));
}

}  // namespace gowc::game
