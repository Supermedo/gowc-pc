// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's view (see view.h).
#include "gow1/render/view.h"
#include "gow1/render/video.h"

#include <bit>
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/gfx.h"
#include "platform/pc_wide.h"

extern "C" {
}

namespace gowc::render {

using engine::Camera;
using engine::Mat4;
using engine::Vec4;

namespace {

inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding

void set_vec(Vec4& v, f32 x, f32 y, f32 z, f32 w) {
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
}
void set_identity(Mat4* m) {
    for (int i = 0; i < 16; i++) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

// the first camera of the ring, or null
Camera* first_camera(View* v) {
    ViewLink* head = reinterpret_cast<ViewLink*>(&v->cameras);   // the head is a link without the camera
    if (v->cameras.next.get() == head) return nullptr;
    return v->cameras.next->camera;
}

// the camera's world matrix, brought up to date: its local one when it follows no joint
const Mat4* camera_world(Camera* cam) {
    if (s16(cam->joint) == -1) return &cam->local;
    if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
    return &cam->world;
}

const f32 kDefaultTan = std::bit_cast<f32>(0x3f1135fcu);   // 0.56723 when there is no usable camera fov

}  // namespace

// @gow1 001a20d0  GS perspective from the camera blob (after +0x30: x, unused, near, far)
void gs_draw_projection(const u8* cam, u32, Mat4* out) {
    cam += 0x30;
    const f32 x = f32(*reinterpret_cast<const be<f32>*>(cam));
    const f32 near_n = -f32(*reinterpret_cast<const be<f32>*>(cam + 8));
    const f32 far_v = f32(*reinterpret_cast<const be<f32>*>(cam + 0xc));
    const f32 hyp = std::sqrt(x * x - 1.0f);
    const f32 aspect = gfx_aspect(g_gfx.get());   // PC feature: the display remains 16:9; factor adjusts gameplay FOV
    const f32 wide = platform::wide::factor();
    for (int i = 0; i < 16; i++) out->m[i] = 0.0f;
    out->m[11] = -1.0f;
    f32 s = (1.0f / hyp) * near_n;
    const f32 z = -far_v * std::bit_cast<f32>(0x3fa00000u);   // 1.25
    const f32 n2 = near_n + near_n;
    const f32 denom = near_n - z;
    out->m[14] = (near_n * z) / denom;
    out->m[10] = z / denom;
    out->m[0] = n2 / (s + s);
    s = s / aspect;
    out->m[5] = n2 / (s + s);
    if (wide < 1.0f)
        out->m[5] = f32(out->m[5]) * wide;   // PC feature: preserve horizontal framing on taller windows
    else
        out->m[0] = f32(out->m[0]) / wide;   // PC feature: expand horizontal framing on wider windows
}

// ---------------------------------------------------------------------------------------------------------
// the view

// @gow1 001a1eac
void view_set_viewport(f32 x0, f32 y0, f32 x1, f32 y1, f32 aspect_scale, View* v) {
    v->vp_x0 = x0;
    v->vp_y0 = y0;
    v->dirty = 1;
    v->vp_x1 = x1;
    v->vp_y1 = y1;
    v->aspect_scale = aspect_scale;
}

// The perspective projection and its inverse. tan_x comes from the camera's fov (sin/cos of half of it);
// tan_y follows from the viewport's shape and the screen aspect.
// @gow1 001a2774
void view_set_projection(View* v) {
    Camera* cam = first_camera(v);
    bool have = false;
    if (cam) {
        f32 half = f32(cam->fov) * 0.5f;
        f32 c = math::sin_cos(half, 1);
        f32 s = math::sin_cos(half, 0);
        f32 t = s / c;
        v->tan_x = t;
        have = t > 0.0f;   // NaN or <= 0: the default
    }
    if (!have) v->tan_x = kDefaultTan;

    f32 ty = f32(v->tan_x) * f32(v->aspect_scale);
    ty = ty * (f32(v->vp_y1) - f32(v->vp_y0));
    f32 d = gfx_aspect(g_gfx) * (f32(v->vp_x1) - f32(v->vp_x0));
    ty = ty / d;
    v->tan_y = ty;
    const f32 wide = platform::wide::factor();
    if (cam) {
        if (wide < 1.0f)
            v->tan_y = f32(v->tan_y) / wide;   // PC feature: preserve horizontal framing on taller windows
        else
            v->tan_x = f32(v->tan_x) * wide;   // PC feature: expand horizontal framing on wider windows
    }

    f32 n = v->near_plane, f = v->far_plane;
    f32 tx = v->tan_x;
    Mat4& p = v->proj;
    p.m[0] = 1.0f / tx;  p.m[1] = 0.0f;       p.m[2] = 0.0f;                    p.m[3] = 0.0f;
    p.m[4] = 0.0f;       p.m[5] = -1.0f / ty; p.m[6] = 0.0f;                    p.m[7] = 0.0f;
    p.m[8] = 0.0f;       p.m[9] = 0.0f;       p.m[10] = (n + f) / (n - f);      p.m[11] = -1.0f;
    p.m[12] = 0.0f;      p.m[13] = 0.0f;      p.m[14] = f * (n + n) / (f - n);  p.m[15] = 0.0f;

    // the inverse (values reread from the view)
    n = v->near_plane;
    f = v->far_plane;
    Mat4& q = v->inv_proj;
    q.m[0] = f32(v->tan_x); q.m[1] = 0.0f;              q.m[2] = 0.0f;   q.m[3] = 0.0f;
    q.m[4] = 0.0f;          q.m[5] = -f32(v->tan_y);    q.m[6] = 0.0f;   q.m[7] = 0.0f;
    q.m[8] = 0.0f;          q.m[9] = 0.0f;              q.m[10] = 0.0f;  q.m[11] = (f - n) / (f * (n + n));
    q.m[12] = 0.0f;         q.m[13] = 0.0f;             q.m[14] = -1.0f; q.m[15] = (f + n) / (f * (n * -2.0f));
}


// Rebuilds every matrix. The camera's view matrix (Camera::projection, its inverse world matrix) is
// refreshed first when its world matrix is newer.
// @gow1 001a2980
void view_update(View* v) {
    Camera* cam = first_camera(v);
    view_set_projection(v);
    view_set_screen(v);
    view_set_gs_projection(v);
    if (cam) {
        const Mat4* world = camera_world(cam);
        if (u64(cam->_f0) < u64(cam->stamp)) {
            cam->_f0 = u64(cam->stamp);
            Mat4 inv;
            mat4_inverse_rigid(&inv, world);
            cam->projection = inv;
            cam->dirty = 1;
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
    if (cam) cam->dirty = 0;
}

// @gow1 001e56ac  @gow1 001e5b68
void view_object_packet(DrawXformPacket* out, View* view, engine::WorldNode* node) {
    const u64 flags = u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(node) + 0xc0));
    const u32 def54 = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(node->def.get()) + 0x54));
    if (flags & 0x0010000000000000ull) {
        if (u64(node->stamp) != u64(engine::g_xform_stamp))
            particle::part_update_world(static_cast<engine::C13Part*>(node), engine::g_xform_stamp);
        out->matrix = node->world;
    } else {
        Camera* cam = first_camera(view);
        if (cam) {
            const Mat4* src = &cam->local;
            if (s16(cam->joint) != engine::kJointNone) {
                if (u64(cam->stamp) != u64(engine::g_xform_stamp))
                    engine::node_update_world(cam, engine::g_xform_stamp);
                src = &cam->world;
            }
            if (u64(cam->_f0) < u64(cam->stamp)) {
                cam->_f0 = u64(cam->stamp);
                Mat4 inv;
                mat4_inverse_rigid(&inv, src);
                cam->projection = inv;
                cam->dirty = 1;
            }
            out->matrix = cam->projection;
        } else {
            set_identity(&out->matrix);
        }
        if (def54 & 0x30) {
            if (u64(node->stamp) != u64(engine::g_xform_stamp))
                particle::part_update_world(static_cast<engine::C13Part*>(node), engine::g_xform_stamp);
            Mat4 t;
            mat4_mul(&t, &node->world, &out->matrix);
            out->matrix = t;
        }
        if (flags & 0x4000000000000000ull) {
            out->matrix.m[12] = 0.0f;
            out->matrix.m[13] = 0.0f;
            out->matrix.m[14] = 0.0f;
            out->matrix.m[15] = 1.0f;
        }
    }
    out->plane1 = view->planes[1];
    out->plane0 = view->planes[0];
    out->near_plane = view->near_plane;
    out->far_plane = view->far_plane;
}

// @gow1 001a336c @gow1 001a3288
void view_construct(void* p) {
    View* v = static_cast<View*>(p);
    ViewLink* head = reinterpret_cast<ViewLink*>(&v->cameras);
    v->cameras.next = head;
    v->cameras.prev = head;
    view_set_viewport(0.0f, 0.0f, 1.0f, 1.0f, 1.0f, v);
    v->near_plane = -10.0f;
    v->far_plane = -10000.0f;
    v->zscale = 524287.0f;
    Camera* cam = first_camera(v);
    if (u32(v->dirty) != 0 || (cam && (u32(cam->dirty) | u32(cam->attached)) != 0)) view_update(v);
    v->_3a4 = 0;
    v->_3b4 = 0;
    v->_3b0 = 0x41;
    v->_3a8 = 1;
}

namespace {
// the view's matrices rebuilt first when the viewport changed or the first camera has its +0x100 pair set
void refresh_if_dirty(View* v) {
    Camera* cam = first_camera(v);
    if (u32(v->dirty) != 0 || (cam && (u32(cam->dirty) | u32(cam->attached)) != 0)) view_update(v);
}
// p (a row vector) times m
void row_times(Vec4* out, const Vec4& p, const Mat4* m) {
    const f32 x = p.x, y = p.y, z = p.z, w = p.w;
    f32 r[4];
    for (int i = 0; i < 4; i++)
        r[i] = fmadd(w, f32(m->m[12 + i]), fmadd(z, f32(m->m[8 + i]), fmadd(x, f32(m->m[i]), y * f32(m->m[4 + i]))));
    set_vec(*out, r[0], r[1], r[2], r[3]);
}
}  // namespace

// @gow1 001a3120  a world point in the camera's space (the view matrix)
Vec4* view_to_camera(Vec4* out, View* v, Vec4 p) {
    refresh_if_dirty(v);
    row_times(out, p, &v->view);
    return out;
}

namespace {
// p times m, divided by w, all four scaled by 16 (the fixed-point screen units; w becomes 16)
Vec4* project_by(Vec4* out, View* v, const Vec4& p, const Mat4* m) {
    refresh_if_dirty(v);
    Vec4 t;
    row_times(&t, p, m);
    const f32 w = t.w;
    const f32 x = f32(t.x) / w, ww = w / w, y = f32(t.y) / w, z = f32(t.z) / w;
    set_vec(*out, x * 16.0f, y * 16.0f, z * 16.0f, ww * 16.0f);
    return out;
}
// p times m (after the dirty check)
Vec4* transform_by(Vec4* out, View* v, const Vec4& p, const Mat4* m) {
    refresh_if_dirty(v);
    row_times(out, p, m);
    return out;
}
}  // namespace

// @gow1 001a46bc  a camera-space point on the screen: times proj_screen, divided by w, all four scaled by 16
// (the fixed-point screen units; w becomes 16)
Vec4* view_project(Vec4* out, View* v, Vec4 p) { return project_by(out, v, p, &v->proj_screen); }

// The same family for the view's other matrices (no callers in the PS3 code; kept with their siblings)
// @gow1 001a40dc  a camera-space point in the world (camera_world)
Vec4* view_camera_to_world(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->camera_world); }
// @gow1 001a423c  a clip-space point back in camera space (inv_proj)
Vec4* view_unproject(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->inv_proj); }
// @gow1 001a439c  a clip-space point on the GS screen (gs_screen, /w, x16)
Vec4* view_clip_to_gs_screen(Vec4* out, View* v, Vec4 p) { return project_by(out, v, p, &v->gs_screen); }
// @gow1 001a452c  a clip-space point on the screen (screen, /w, x16)
Vec4* view_clip_to_screen(Vec4* out, View* v, Vec4 p) { return project_by(out, v, p, &v->screen); }
// @gow1 001a484c  a camera-space point in GS clip space (gs_proj)
Vec4* view_gs_clip(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->gs_proj); }
// @gow1 001a49ac  a camera-space point in clip space (proj)
Vec4* view_clip(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->proj); }
// @gow1 001a4b0c  a world point on the screen (view_proj_screen, /w, x16)
Vec4* view_world_to_screen(Vec4* out, View* v, Vec4 p) { return project_by(out, v, p, &v->view_proj_screen); }
// @gow1 001a4c9c  a world point in GS clip space (view_gs_proj)
Vec4* view_world_to_gs_clip(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->view_gs_proj); }
// @gow1 001a4dfc  a world point in clip space (view_proj)
Vec4* view_world_to_clip(Vec4* out, View* v, Vec4 p) { return transform_by(out, v, p, &v->view_proj); }

}  // namespace gowc::render
