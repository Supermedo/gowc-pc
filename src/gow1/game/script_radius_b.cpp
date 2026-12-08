// SuperMedo God of War Collection PC - decompiled GOW1: next to script_frame.cpp, a call
// for every active script entity near a point (nothing in GOW1 calls it).
#include <cmath>

#include "gow1/game/script_entities.h"

namespace gowc::game {

// @gow1 0001c18c @gow2-open 0001bba8  fn(instance, arg) for every entity of the active groups in use (the owner's state bit 4)
// whose instance is active (state bit 4) and whose point is less than sphere.w from (x, y, z)
void script_entities_in_sphere(engine::Vec4 sphere, void (*fn)(engine::Instance*, u32), u32 arg) {
    const f32 x = sphere.x, y = sphere.y, z = sphere.z;
    const f32 r2 = f32(sphere.w) * f32(sphere.w);
    for (s32 i = 0;; ++i) {
        ListHead* list = script_group_list(i);
        if (!list) return;
        for (ListHead* gl = list->next.get(); gl != list; gl = gl->next.get()) {
            auto* g = reinterpret_cast<ScriptGroup*>(gl);
            ScriptGroupOwner* owner = g->owner.get();
            if (!owner || !(u16(owner->flags) & 4)) continue;
            for (ListHead* n = g->entities.next.get(); n != &g->entities; n = n->next.get()) {
                auto* e = reinterpret_cast<ScriptEntity*>(n);
                engine::Instance* in = e->instance.get();
                if (!in || !(u16(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(in) + 4)) & 4))
                    continue;
                engine::Vec4 p;
                script_entity_pos(&p, e);
                const f32 dy = f32(p.y) - y, dx = f32(p.x) - x, dz = f32(p.z) - z;
                const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
                if (!(d2 >= r2)) fn(e->instance.get(), arg);   // (bge skips: a NaN distance calls)
            }
        }
    }
}

}  // namespace gowc::game
