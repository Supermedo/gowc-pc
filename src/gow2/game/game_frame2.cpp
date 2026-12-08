// SuperMedo God of War Collection PC - decompiled GOW2: the game's class-4 handle frame (0xb7730): the group list
// (its members each frame, every 15th frame the first pair closer than 160 merged) and the handle sets by level.
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/orb/effect_handle.h"

extern "C" {
extern gowc::be<gowc::u32> g_005753e0;                 // the group list (src/gow2/game/script_vars.cpp)
extern gowc::bep<gowc::engine::SkipMap> g_00578694;   // the handle sets by level (GOW1 0x53b61c)
extern gowc::be<gowc::f32> g_00539590;                 // 25600 (160 squared)
}

namespace gowc::engine {
void group_frame2(u8* g);           // 0x2e698 (enemy1_2.cpp)
void group_join2(u8* a, u8* b);    // 0x2e0f0 (enemy1_2.cpp)
}  // namespace gowc::engine

namespace gowc::game {

namespace {
u32 word(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }
f32 flt(u32 a, u32 off) { return *ptr<be<f32>>(a + off); }
}  // namespace

// @gow2 0002eb74  the group list: {frame count, ring {next, prev}}; a node is {next, prev, x +8, y +0xc, z +0x10}.
// Each group runs its frame; every 15th frame the first group closer than 160 to one before it in the ring is
// joined to that one, which then runs its frame again.
void groups_update2() {
    const u32 list = g_005753e0;
    if (!list) return;
    const u32 head = list + 4;
    const u32 count = word(list, 0);
    *ptr<be<u32>>(list) = count + 1;
    for (u32 n = word(head, 0); n != head;) {
        const u32 next = word(n, 0);
        engine::group_frame2(ptr<u8>(n));
        n = next;
    }
    if (count % 15 != 0) return;
    const f32 limit = g_00539590;
    for (u32 a = word(head, 0); a != head; a = word(a, 0)) {
        for (u32 b = word(head, 0); b != head && b != a; b = word(b, 0)) {
            const f32 dy = flt(a, 0xc) - flt(b, 0xc);
            const f32 dx = flt(a, 8) - flt(b, 8);
            const f32 dz = flt(a, 0x10) - flt(b, 0x10);
            if (dz * dz + (dx * dx + dy * dy) < limit) {
                engine::group_join2(ptr<u8>(a), ptr<u8>(b));
                engine::group_frame2(ptr<u8>(b));
                return;
            }
        }
    }
}

// @gow2 000c3590  GOW1 handles_update 0xaf3cc: each level's handle set updated, between its level's class slot
// 0x40 (with the level's object) and the world's slot 0x44
void handles_update2() {
    engine::SkipNode* head = g_00578694->head.get();
    if (!head) return;
    for (engine::SkipNode* n = head->next[0].get(); n;) {
        auto* s = static_cast<orb::HandleSet*>(n->value.get());
        n = n->next[0].get();
        auto* h = reinterpret_cast<engine::ObjHdr*>(static_cast<u8*>(s->level.get()) + 4);
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->slot_40(c, h);
        orb::handle_set_update(s);
        engine::ObjClass* w = engine::world_class();
        w->vt->slot_44(w);
    }
}

// @gow2 000b7730  the game's class-4 handle callback (GOW1 does this elsewhere)
void game_handles_frame2() {
    groups_update2();
    handles_update2();
}

}  // namespace gowc::game
