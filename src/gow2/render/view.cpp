// SuperMedo God of War Collection PC - decompiled GOW2: the view's viewport, projection, rebuild and constructor
// (GOW1 render/view.cpp; the screen / GS projection / planes and the matrix helpers are shared, view_math.cpp).
// GOW2's view is 0x3c0 bytes: the viewport takes a tan_x scale (+0x378), tan_y may use the view's own aspect
// (+0x3b0, the shell view's 4/3), the camera's +0x100 is a flags word (bit 0 dirty, bit 1 attached), and with
// the 0x7f0790 switch the camera matrix is first turned into the shifted camera of shadow_volume.cpp.
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/object.h"
#include "gow1/render/view.h"
#include "platform/pc_wide.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f0790;   // the shifted-camera switch (shadow_volume.cpp)
}

namespace gowc::render {

using engine::Camera;
using engine::Mat4;

f32 gfx_aspect_now();                // shadow_volume.cpp (0x2b70d4)
void shadow_camera(engine::Mat4* M);   // shadow_volume.cpp

namespace {

const f32 kDefaultTan = 0.56723f;   // (0x3f1135fc) when there is no usable camera fov

Camera* first_camera(View* v) {
    ViewLink* head = reinterpret_cast<ViewLink*>(&v->cameras);
    if (v->cameras.next.get() == head) return nullptr;
    return v->cameras.next->camera;
}
// the camera's world matrix, brought up to date: its local one when it follows no joint
const Mat4* camera_world(Camera* cam) {
    if (s16(cam->joint) == -1) return &cam->local;
    if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
    return &cam->world;
}
be<u32>& camera_flags(Camera* cam) { return cam->dirty; }   // +0x100: bit 0 dirty, bit 1 attached
void set_identity(Mat4* m) {
    for (int i = 0; i < 16; i++) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

}  // namespace

// @gow2 00298c1c  GOW1 0x1a1eac with the tan_x scale
void view_set_viewport(f32 x0, f32 y0, f32 x1, f32 y1, f32 fov_scale, f32 aspect_scale, View* v) {
    v->vp_x0 = x0;
    v->vp_y0 = y0;
    v->dirty = 1;
    v->vp_x1 = x1;
    v->vp_y1 = y1;
    v->fov_scale = fov_scale;
    v->aspect_scale = aspect_scale;
}

// @gow2 002993f8  GOW1 0x1a2774: tan_x scaled by fov_scale (<= 0: the default; NaN is kept), tan_y from the
// view's aspect when it is above 0; PC uses the fixed 16:9 display aspect below
void view_set_projection(View* v) {
    Camera* cam = first_camera(v);
    if (cam) {
        const f32 half = f32(cam->fov) * 0.5f;
        const f32 c = math::sin_cos(half, 1);
        const f32 s = math::sin_cos(half, 0);
        const f32 t = (s / c) * f32(v->fov_scale);
        v->tan_x = t;
        if (t <= 0.0f) v->tan_x = kDefaultTan;
    } else {
        v->tan_x = kDefaultTan;
    }
    const f32 ratio = (f32(v->vp_y1) - f32(v->vp_y0)) / (f32(v->vp_x1) - f32(v->vp_x0));
    const f32 a = gfx_aspect_now();   // PC feature: keep the display aspect fixed at 16:9
    v->tan_y = (ratio * (f32(v->tan_x) * f32(v->aspect_scale))) / a;
    const f32 wide = platform::wide::factor();
    if (cam) {
        if (wide < 1.0f)
            v->tan_y = f32(v->tan_y) / wide;   // PC feature: preserve horizontal framing on taller windows
        else
            v->tan_x = f32(v->tan_x) * wide;   // PC feature: expand horizontal framing on wider windows
    }

    f32 n = v->near_plane, f = v->far_plane;
    const f32 tx = v->tan_x, ty = v->tan_y;
    Mat4& p = v->proj;
    p.m[0] = 1.0f / tx;  p.m[1] = 0.0f;       p.m[2] = 0.0f;                    p.m[3] = 0.0f;
    p.m[4] = 0.0f;       p.m[5] = -1.0f / ty; p.m[6] = 0.0f;                    p.m[7] = 0.0f;
    p.m[8] = 0.0f;       p.m[9] = 0.0f;       p.m[10] = (n + f) / (n - f);      p.m[11] = -1.0f;
    p.m[12] = 0.0f;      p.m[13] = 0.0f;      p.m[14] = f * (n + n) / (f - n);  p.m[15] = 0.0f;

    n = v->near_plane;
    f = v->far_plane;
    Mat4& q = v->inv_proj;
    q.m[0] = f32(v->tan_x); q.m[1] = 0.0f;              q.m[2] = 0.0f;   q.m[3] = 0.0f;
    q.m[4] = 0.0f;          q.m[5] = -f32(v->tan_y);    q.m[6] = 0.0f;   q.m[7] = 0.0f;
    q.m[8] = 0.0f;          q.m[9] = 0.0f;              q.m[10] = 0.0f;  q.m[11] = (f - n) / (f * (n + n));
    q.m[12] = 0.0f;         q.m[13] = 0.0f;             q.m[14] = -1.0f; q.m[15] = (f + n) / (f * (n * -2.0f));
}

// @gow2 00299678  GOW1 0x1a2980: the camera's inverse comes from a copy of its world matrix, shifted first when
// the 0x7f0790 switch is on; the camera's dirty bit is set and cleared in its flags word
void view_update(View* v) {
    Camera* cam = first_camera(v);
    view_set_projection(v);
    view_set_screen(v);
    view_set_gs_projection(v);
    if (cam) {
        Mat4 m = *camera_world(cam);
        if (u64(cam->_f0) < u64(cam->stamp)) {
            if (u32(g_007f0790) != 0) shadow_camera(&m);
            cam->_f0 = u64(cam->stamp);
            Mat4 inv;
            mat4_inverse_rigid(&inv, &m);
            cam->projection = inv;
            camera_flags(cam) = u32(camera_flags(cam)) | 1u;
        }
        v->view = cam->projection;
        v->camera_world = *camera_world(cam);
    } else {
        set_identity(&v->view);
        set_identity(&v->camera_world);
    }
    Mat4 t;
    mat4_mul(&t, &v->view, &v->proj);
    v->view_proj = t;
    mat4_mul(&t, &v->view, &v->gs_proj);
    v->view_gs_proj = t;
    mat4_mul(&t, &v->view_proj, &v->screen);
    v->view_proj_screen = t;
    mat4_mul(&t, &v->proj, &v->screen);
    v->proj_screen = t;
    view_set_planes(v);
    v->dirty = 0;
    if (cam) camera_flags(cam) = u32(camera_flags(cam)) & ~1u;
}

// @gow2 00299ff4 @gow2 0029a348  GOW1 0x1a336c: viewport (0, 0, 1, 1) with scales 1, the device's aspect, the 0x3b4 bits 0x41
void view_construct(void* p) {
    View* v = static_cast<View*>(p);
    ViewLink* head = reinterpret_cast<ViewLink*>(&v->cameras);
    v->cameras.next = head;
    v->cameras.prev = head;
    view_set_viewport(0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, v);
    v->near_plane = -10.0f;
    v->far_plane = -10000.0f;
    v->aspect = 0.0f;
    v->zscale = 524287.0f;
    Camera* cam = first_camera(v);
    if (u32(v->dirty) != 0 || (cam && (u32(camera_flags(cam)) & 3u) != 0)) view_update(v);
    v->_3a4 = 0;
    v->_3b4 = 0;
    v->_3b0 = 0x41;
    v->_3a8 = 1;
    v->_3bc = 0;
}

void view_add_camera(View* v, Camera* cam, u32 priority);   // 0x298d80 (src/engine/render/view_cameras.cpp)

// @gow2 00299ef4 @gow2 0029a248  GOW1 view_construct_camera 0x1a3450: view_construct with `cam` on the ring first
void view_construct_camera2(View* v, Camera* cam, u32 priority) {
    ViewLink* head = reinterpret_cast<ViewLink*>(&v->cameras);
    v->cameras.next = head;
    v->cameras.prev = head;
    view_add_camera(v, cam, priority);
    view_set_viewport(0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, v);
    v->near_plane = -10.0f;
    v->far_plane = -10000.0f;
    v->aspect = 0.0f;
    v->zscale = 524287.0f;
    Camera* first = first_camera(v);
    if (u32(v->dirty) != 0 || (first && (u32(camera_flags(first)) & 3u) != 0)) view_update(v);
    v->_3a4 = 0;
    v->_3b4 = 0;
    v->_3b0 = 0x41;
    v->_3a8 = 1;
    v->_3bc = 0;
}

}  // namespace gowc::render

namespace gowc::render {
// @gow2 0029af0c  (GOW1 view_to_camera 0x1a3120; GOW2 tests the camera's flags word & 3) a world point in the
// camera's space: the view rebuilt first when dirty (+0x3a0) or its first camera is dirty / attached, then the point
// (a row vector) times the view matrix
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p) {
    Camera* cam = first_camera(v);
    if (u32(v->dirty) != 0 || (cam && (u32(camera_flags(cam)) & 3) != 0)) view_update(v);
    const Mat4* m = &v->view;
    const f32 x = p.x, y = p.y, z = p.z, w = p.w;
    f32 r[4];
    for (int i = 0; i < 4; i++)
        r[i] = std::fmaf(w, f32(m->m[12 + i]), std::fmaf(z, f32(m->m[8 + i]), std::fmaf(x, f32(m->m[i]), y * f32(m->m[4 + i]))));
    out->x = r[0];
    out->y = r[1];
    out->z = r[2];
    out->w = r[3];
    return out;
}

// The rest of GOW1's point family (view.cpp 0x1a40dc..0x1a4dfc; the same code but for the camera's flags test, as
// view_to_camera2; no callers in GOW1's PS3 code)
namespace {
void refresh2(View* v) {
    Camera* cam = first_camera(v);
    if (u32(v->dirty) != 0 || (cam && (u32(camera_flags(cam)) & 3) != 0)) view_update(v);
}
// p (a row vector) times m, after the dirty check
engine::Vec4* transform2(engine::Vec4* out, View* v, const engine::Vec4& p, const Mat4* m) {
    refresh2(v);
    const f32 x = p.x, y = p.y, z = p.z, w = p.w;
    f32 r[4];
    for (int i = 0; i < 4; i++)
        r[i] = std::fmaf(w, f32(m->m[12 + i]), std::fmaf(z, f32(m->m[8 + i]), std::fmaf(x, f32(m->m[i]), y * f32(m->m[4 + i]))));
    out->x = r[0];
    out->y = r[1];
    out->z = r[2];
    out->w = r[3];
    return out;
}
// the same, then divided by w and all four scaled by 16 (the fixed-point screen units; w becomes 16)
engine::Vec4* project2(engine::Vec4* out, View* v, const engine::Vec4& p, const Mat4* m) {
    engine::Vec4 t;
    transform2(&t, v, p, m);
    const f32 w = t.w;
    const f32 x = f32(t.x) / w, ww = w / w, y = f32(t.y) / w, z = f32(t.z) / w;
    out->x = x * 16.0f;
    out->y = y * 16.0f;
    out->z = z * 16.0f;
    out->w = ww * 16.0f;
    return out;
}
}  // namespace

// @gow2 0029ac24  (GOW1 view_project 0x1a46bc) a camera-space point on the screen (proj_screen, /w, x16)
engine::Vec4* view_project2(engine::Vec4* out, View* v, engine::Vec4 p) { return project2(out, v, p, &v->proj_screen); }
// @gow2 0029a59c  (GOW1 0x1a40dc) a camera-space point in the world (camera_world)
engine::Vec4* view_camera_to_world2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->camera_world); }
// @gow2 0029adb0  (GOW1 0x1a423c) a clip-space point back in camera space (inv_proj)
engine::Vec4* view_unproject2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->inv_proj); }
// @gow2 0029a90c  (GOW1 0x1a439c) a clip-space point on the GS screen (gs_screen, /w, x16)
engine::Vec4* view_clip_to_gs_screen2(engine::Vec4* out, View* v, engine::Vec4 p) { return project2(out, v, p, &v->gs_screen); }
// @gow2 0029aa98  (GOW1 0x1a452c) a clip-space point on the screen (screen, /w, x16)
engine::Vec4* view_clip_to_screen2(engine::Vec4* out, View* v, engine::Vec4 p) { return project2(out, v, p, &v->screen); }
// @gow2 0029b070  (GOW1 0x1a484c) a camera-space point in GS clip space (gs_proj)
engine::Vec4* view_gs_clip2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->gs_proj); }
// @gow2 0029b1cc  (GOW1 0x1a49ac) a camera-space point in clip space (proj)
engine::Vec4* view_clip2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->proj); }
// @gow2 0029b328  (GOW1 0x1a4b0c) a world point on the screen (view_proj_screen, /w, x16)
engine::Vec4* view_world_to_screen2(engine::Vec4* out, View* v, engine::Vec4 p) { return project2(out, v, p, &v->view_proj_screen); }
// @gow2 0029a0ec  (GOW1 0x1a4c9c) a world point in GS clip space (view_gs_proj)
engine::Vec4* view_world_to_gs_clip2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->view_gs_proj); }
// @gow2 0029a440  (GOW1 0x1a4dfc) a world point in clip space (view_proj)
engine::Vec4* view_world_to_clip2(engine::Vec4* out, View* v, engine::Vec4 p) { return transform2(out, v, p, &v->view_proj); }
// @gow2 0029a6f8  the world point `depth` along the eye ray through the screen point p (x, y -1..1):
// the near-plane point (tan_x near x, -tan_y near y, -near, 0) taken to the world (its xyz normalised, w kept),
// then the camera's place minus depth times it. Dirty check, tan_x / near read, a second check, near read again
// (as the PS3 does).
engine::Vec4* view_screen_point2(f32 depth, engine::Vec4* out, View* v, engine::Vec4 p) {
    refresh2(v);
    const f32 tx = v->tan_x, n0 = v->near_plane;
    refresh2(v);
    const f32 n = v->near_plane;
    engine::Vec4 d, c;
    view_camera_to_world2(&d, v, engine::Vec4{(tx * n0) * f32(p.x), (n * f32(v->tan_y)) * -f32(p.y), -n, 0.0f});
    view_camera_to_world2(&c, v, engine::Vec4{0.0f, 0.0f, 0.0f, 1.0f});
    f32 dx = d.x, dy = d.y, dz = d.z;
    const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (l != 0.0f) {
        const f32 k = 1.0f / l;
        dz = dz * k;
        dx = dx * k;
        dy = dy * k;
    }
    const f32 nd = -depth;
    out->x = std::fmaf(nd, dx, f32(c.x));
    out->y = std::fmaf(dy, nd, f32(c.y));
    out->z = std::fmaf(dz, nd, f32(c.z));
    out->w = std::fmaf(nd, f32(d.w), f32(c.w));
    return out;
}
}  // namespace gowc::render

namespace gowc::engine {
struct C13Part;
bool part_update_world2(C13Part* p, u64 stamp);   // 0x28d048 (c13_frame2.cpp)
u64 c13_space_stamp2();                           // 0x28bf70 (c13_frame2.cpp)
}  // namespace gowc::engine

namespace gowc::render {
// @gow2 002de97c @gow2 002de2e8  GOW1 view_object_packet 0x1e56ac: a draw's object matrix plus the view's left / right planes and
// near / far. GOW2 differences: the camera's inverse comes from a copy of its matrix, shifted first under the
// 0x7f0790 switch (as view_update), and its flags word gets bit 0; flag bit 62 clears the translation *before* the
// object's world is applied, and the world is applied also while the C13 space stamp (0x28bf70) is non-zero. The
// camera is not tested for null (taken as none here)
void view_object_packet2(DrawXformPacket* out, View* view, engine::WorldNode* node) {
    u8* nb = reinterpret_cast<u8*>(node);
    const u64 flags = u64(*reinterpret_cast<be<u64>*>(nb + 0xc0));
    const u32 def54 = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(node->def.get()) + 0x54));
    auto update = [&]() {
        if (u64(node->stamp) != u64(engine::g_xform_stamp))
            engine::part_update_world2(reinterpret_cast<engine::C13Part*>(node), engine::g_xform_stamp);
    };
    if (flags & 0x0010000000000000ull) {
        update();
        out->matrix = node->world;
    } else {
        Camera* cam = first_camera(view);
        if (cam) {
            Mat4 m = *camera_world(cam);
            if (u64(cam->_f0) < u64(cam->stamp)) {
                if (u32(g_007f0790) != 0) shadow_camera(&m);
                cam->_f0 = u64(cam->stamp);
                Mat4 inv;
                mat4_inverse_rigid(&inv, &m);
                cam->projection = inv;
                camera_flags(cam) = u32(camera_flags(cam)) | 1u;
            }
            out->matrix = cam->projection;
        } else {
            set_identity(&out->matrix);
        }
        if (flags & 0x4000000000000000ull) {
            out->matrix.m[12] = 0.0f;
            out->matrix.m[13] = 0.0f;
            out->matrix.m[14] = 0.0f;
            out->matrix.m[15] = 1.0f;
        }
        if ((def54 & 0x30) || engine::c13_space_stamp2() != 0) {
            update();
            Mat4 t;
            mat4_mul(&t, &node->world, &out->matrix);
            out->matrix = t;
        }
    }
    out->plane1 = view->planes[1];
    out->plane0 = view->planes[0];
    out->near_plane = view->near_plane;
    out->far_plane = view->far_plane;
}
}  // namespace gowc::render
