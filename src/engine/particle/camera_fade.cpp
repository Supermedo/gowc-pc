// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the particle systems' and emitters'
// camera fade (moved from src/gow1/particle/particle_writer.cpp and emitter.cpp). GOW2's copies
// (0x28d2dc, 0x2ce300) are the same code: the emitter's fields over the GOW2 Emitter layout, and GOW2's own
// part_update_world2 (0x28d048).
#include <cmath>

#include "gow1/engine/camera.h"
#include "gow1/particle/emitter.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/view.h"

extern "C" gowc::u8 g_006a0fe4[8];   // the viewport list head {next, prev} (game_init.cpp)

#if GOWC_GAME == 2
namespace gowc::engine {
bool part_update_world2(C13Part* p, u64 stamp);   // 0x28d048 (src/gow2/engine/c13_frame2.cpp)
}
#endif

namespace gowc::particle {

using engine::C13Part;
using engine::Mat4;

namespace {

// a link of the viewport list g_006a0fe4 (12 bytes, pool 12)
struct ViewportLink {
    bep<ViewportLink> next;     // 0x00
    bep<ViewportLink> prev;     // 0x04
    bep<render::View> view;     // 0x08
};

}  // namespace

// the nearest camera's distance from (x, y, z), x its focal scale, / 16 (6250 with no viewport; inlined by both
// fades)
f32 nearest_camera_distance(f32 x, f32 y, f32 z) {
    auto* head = reinterpret_cast<ViewportLink*>(g_006a0fe4);
    ViewportLink* l = head->next.get();
    if (l == head) return 6250.0f;
    f32 best = 100000.0f;
    do {
        render::View* v = l->view.get();
        render::ViewLink* first = v->cameras.next.get();
        if (u32(v->_3a8) != 0 && first != reinterpret_cast<render::ViewLink*>(&v->cameras)) {
            if (engine::Camera* cam = first->camera.get()) {
                const engine::Mat4* m = &cam->local;
                if (s16(cam->joint) != engine::kJointNone) {
                    if (u64(cam->stamp) != u64(engine::g_xform_stamp))
                        engine::node_update_world(cam, engine::g_xform_stamp);
                    m = &cam->world;
                }
                const f32 dy = y - f32(m->m[13]);
                const f32 dx = x - f32(m->m[12]);
                const f32 dz = z - f32(m->m[14]);
                const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
                const f32 d = std::fabs(std::sqrt(d2) * engine::camera_focal_scale(cam));
                if (!(best < d)) best = d;
            }
        }
        l = l->next.get();
    } while (l != head);
    return best * 0.0625f;
}

// @gow1 00196a64 @gow2 0028d2dc
f32 part_camera_fade(C13Part* p) {
    const engine::C13Obj* def = engine::c13_def(p);
    if (u32(def->flags) & 0x8000) return 1.0f;
    const f32 near = def->fade_near, far = def->fade_far;
    if (near < 0.0f || far < 0.0f) return 1.0f;
    if (u64(p->stamp) != u64(engine::g_xform_stamp)) {
#if GOWC_GAME == 2
        engine::part_update_world2(p, engine::g_xform_stamp);
#else
        part_update_world(p, engine::g_xform_stamp);
#endif
    }
    const f32 d = nearest_camera_distance(p->_11c, p->_120, p->_124);
    if (near > d) return 1.0f;
    if (far < d) return 0.0f;
    return (far - d) / (far - near);
}

// @gow1 001ed280 @gow2 002ce300  like part_camera_fade, from the emitter's own position and its definition's distances
f32 emitter_camera_fade(Emitter* o) {
    const u8* def = emitter_def(o);
    const f32 near = *reinterpret_cast<const be<f32>*>(def + 0x9c);
    const f32 far = *reinterpret_cast<const be<f32>*>(def + 0xa0);
    if (near < 0.0f || far < 0.0f) return part_camera_fade(o->system.get());
    Mat4 w;
    engine::node_get_world(&o->node, &w);
    const f32 d = nearest_camera_distance(w.m[12], w.m[13], w.m[14]);
    if (near > d) return 1.0f;
    if (far < d) return 0.0f;
    return (far - d) / (far - near);
}

}  // namespace gowc::particle
