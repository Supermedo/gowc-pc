// SuperMedo God of War Collection PC - decompiled GOW1/GOW2: a raw camera slot from the Camera Server's pool
// and its focal scale (moved from src/gow1/engine/camera.cpp; both games share the code).
#include "gow1/engine/camera.h"
#include "gow1/core/trig.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 0016e89c @gow2 002647b4
Camera* camera_alloc() {
    ObjClass* m = g_006cffd0[9 /* kClassCamera */];
    auto* server = ptr<CameraServer>(m->vt->slot_48(m));
    return static_cast<Camera*>(mem::pool_alloc(server->pool));
}


// math::sin_cos(half fov, 0) / math::sin_cos(half fov, 1) relative to the default fov
// @gow1 0016e8f8 @gow2 00264260
f32 camera_focal_scale(const Camera* cam) {
    const f32 half = cam->fov * 0.5f;
    const f32 a = math::sin_cos(half, 1);
    const f32 b = math::sin_cos(half, 0);
    return b / a / cam->fov_ref;
}

}  // namespace gowc::engine
