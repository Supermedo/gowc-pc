// SuperMedo God of War Collection PC - decompiled GOW2: the Fog effect's draw (render command apply, g_fog_vt slot 2).
// GOW2's fog is a full-screen layer: a material's texture ("MAT_" and the name at +0xa0) drawn over the scene with
// the fog shader (fog_layer_draw2, GOW1's fog_layer_draw). The layer drifts by its own rates and follows the camera:
// the camera's turn since the last frame (its world matrix times the last frame's view matrix, kept at +0xd0) moves
// the four corners' texture coordinates (+0x170 u, +0x180 v) and turns them about their centre.
#include <cmath>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/render/view.h"
#include "gow2/render/effects.h"

extern "C" {
extern gowc::be<gowc::u32> g_008223e4;     // the "everything paused" flag (GOW1 0x6d03ec)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::be<gowc::u32> g_007f0790;     // the shadow camera switch (shadow_volume.cpp)
}

namespace gowc::render {

void shadow_camera(engine::Mat4* M);   // src/gow2/render/shadow_volume.cpp
void fog_layer_draw2(void* texture, u32 layered, s32 mode, const be<f32>* u, const be<f32>* v, const be<f32>* layers,
                     const void* light_set);   // 0x244a50 (draw_system.cpp)

namespace {

using engine::Camera;
using engine::Mat4;

inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }    // PPU fmadds: one rounding
inline f32 fmsub(f32 a, f32 b, f32 c) { return std::fma(a, b, -c); }   // fmsubs

constexpr f32 kTwoPi = 6.28319f;   // 0x40c90fdb

// the view's first camera (null with none: the PS3 reads through it)
Camera* first_camera(View* v) {
    auto* head = reinterpret_cast<ViewLink*>(&v->cameras);
    ViewLink* first = v->cameras.next.get();
    return first != head ? first->camera.get() : nullptr;
}

const Mat4* node_world(Camera* n) {
    if (s16(n->joint) == engine::kJointNone) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}

// (inlined) the camera's view matrix made again when it moved since: the inverse of its world matrix, through the
// shadow camera when the switch is on
void camera_view_update(Camera* cam) {
    Mat4 m = *node_world(cam);
    if (u64(cam->_f0) >= u64(cam->stamp)) return;
    if (u32(g_007f0790) != 0) shadow_camera(&m);
    cam->_f0 = u64(cam->stamp);
    Mat4 inv;
    mat4_inverse_rigid(&inv, &m);
    cam->projection = inv;
    cam->dirty = u32(cam->dirty) | 1;
}

// the four corners moved by whole units back into [0, 8] (by their first one)
void wrap_corners(be<f32>* c) {
    const f32 first = c[0];
    if (first < 0.0f) {
        const f32 up = f32(u32(s64(-first)) + 1);
        for (int i = 0; i < 4; ++i) c[i] = up + f32(c[i]);
    }
}
void wrap_corners_high(be<f32>* c) {
    const f32 first = c[0];
    if (first > 8.0f) {
        const f32 down = (f32(u32(s64(first))) - 8.0f) + 1.0f;
        for (int i = 0; i < 4; ++i) c[i] = f32(c[i]) - down;
    }
}
f32 corners_mid(const be<f32>* c) { return (((f32(c[0]) + f32(c[1])) + f32(c[2])) + f32(c[3])) * 0.25f; }

}  // namespace

// @gow2 002c26b4  the material looked up again when its name (+0xa0) changed or the effect moved to another level
// (+0x4c): "MAT_" and the name in that level; its first layer's texture (+0x54 -> +0x44) is the layer's, and the
// command is marked pending (+0x10 bit 1). An empty name clears both.
void fog_material_find2(Fog* f) {
    bool changed = false;
    if (std::strncmp(f->material, f->material_seen, 0x18) != 0) {   // @lib gow2 00372d28 strncmp
        char name[0x18];
        std::strncpy(name, f->material, 0x18);   // @lib gow2 00372eec strncpy
        name[0x17] = 0;
        std::memcpy(f->material_seen, name, 0x18);
        changed = true;
    }
    if (u32(f->level_seen) == u32(f->level)) {
        if (!changed) return;
    }
    if (f->material_seen[0] == 0) {
        f->texture = 0;
        f->level_seen = 0;
        return;
    }
    char buf[0x20] = "MAT_";
    std::strcat(buf, f->material_seen);   // @lib gow2 0037264c strcat
    f->level_seen = u32(f->level);
    const u32 mat = engine::level_find(ptr<u8>(u32(f->level)), buf);
    if (mat == 0) f->texture = 0;
    else f->texture = u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(mat + 0x54)) + 0x44));
    f->flags = u32(f->flags) | 2;
}

// @gow2 002c3c38  the Fog command's apply: while on (+0x190), with its material found, when it is layered or its
// colour's alpha (+0x5c) is above 0: the layer drifts (unless the game is paused) and follows the view's camera, then the layer
// is drawn with the corners' coordinates pulled toward their centre by the strength
void fog_apply2(RenderCmd* cmd, View* view) {
    auto* f = static_cast<Fog*>(cmd);
    if (u32(f->on) == 0) return;
    fog_material_find2(f);
    const bool layered = u32(f->layered) != 0;
    if (!layered && f32(f->tint.color[0][3]) <= 0.0f) return;
    // (with no texture the PS3 passes these uninitialized)
    be<f32> u[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    be<f32> v[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (u32(f->texture) != 0) {
        const f32 dt = u32(g_008223e4) == 0 ? f32(g_0056bafc[0]) * f32(g_0056baf0) : 0.0f;
        f->step[0] = dt * f32(f->scroll_rate[0]);
        f->step[1] = dt * f32(f->scroll_rate[1]);
        f->step[3] = 0.0f;
        f->step[2] = ((dt * f32(f->scroll_rate[2])) / 360.0f) * kTwoPi;

        // the camera's turn since the last frame
        Mat4 turn;
        mat4_mul(&turn, node_world(first_camera(view)), reinterpret_cast<const Mat4*>(f->mtx));
        const f32 r4 = turn.m[4], r8 = turn.m[8], r9 = turn.m[9], r10 = turn.m[10];
        Camera* cam = first_camera(view);
        camera_view_update(cam);
        for (int i = 0; i < 16; ++i) f->mtx[i] = f32(cam->projection.m[i]);

        const f32 scale = (kTwoPi / f32(first_camera(view)->fov)) * f32(f->strength);
        const f32 yaw = scale * math::atan2_xy(r10, r8);
        const f32 bias = scale * -0.25f;
        const f32 pitch = scale * math::atan2_xy(r10, r9);
        const f32 tilt = math::asin_poly(r4);
        const f32 turn_now = tilt + f32(f->step[2]);
        f->step[2] = turn_now;
        f->step[3] = f32(f->step[3]) + 0.0f;
        f->step[1] = f32(f->step[1]) - (bias + pitch / kTwoPi);
        f->step[0] = (yaw / kTwoPi + bias) + f32(f->step[0]);

        // the corners turned about their centre by this frame's turn, and moved by the rolled step
        const f32 cu = corners_mid(f->u), cv = corners_mid(f->v);
        f->roll = f32(f->roll) + turn_now;
        const f32 cos_a = math::sin_cos(turn_now, 1), sin_a = math::sin_cos(turn_now, 0);
        const f32 roll = f->roll;
        const f32 cos_b = math::sin_cos(roll, 1), sin_b = math::sin_cos(roll, 0);
        for (int i = 0; i < 4; ++i) {
            const f32 du = f32(f->u[i]) - cu, dv = f32(f->v[i]) - cv;
            const f32 su = fmsub(cos_b, f->step[0], sin_b * f32(f->step[1]));
            f->u[i] = (cu + fmsub(cos_a, du, sin_a * dv)) + su;
            const f32 sv = fmadd(sin_b, f->step[0], cos_b * f32(f->step[1]));
            f->v[i] = (cv + fmadd(sin_a, du, cos_a * dv)) + sv;
        }
        wrap_corners(f->u);
        wrap_corners(f->v);
        wrap_corners_high(f->u);
        wrap_corners_high(f->v);

        const f32 mu = corners_mid(f->u), mv = corners_mid(f->v);
        const f32 k = f->strength;
        for (int i = 0; i < 4; ++i) {
            u[i] = fmadd(k, f32(f->u[i]) - mu, mu);
            v[i] = fmadd(k, f32(f->v[i]) - mv, mv);
        }
        f32 r = f->roll;
        if (r > kTwoPi) {
            r = r - kTwoPi;
            f->roll = r;
        }
        if (r < 0.0f) f->roll = r + kTwoPi;
        f->step[3] = f32(f->step[3]);
        f->step[2] = 0.0f;
        f->step[0] = 0.0f;
        f->step[1] = 0.0f;
    }
    fog_layer_draw2(ptr<void>(u32(f->texture)), s32(f->layered) > 0 ? 1 : 0, s32(f->mode), u, v,
                    layered ? &f->tint._80 : nullptr, &f->tint);
}

}  // namespace gowc::render
