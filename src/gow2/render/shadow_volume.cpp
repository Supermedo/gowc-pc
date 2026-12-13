// SuperMedo God of War Collection PC - decompiled GOW2: the shadow-volume pass's constants and the GS
// projection it reads. GOW1's versions are render/render_passes.cpp
// shadow_volume_constants (0x15046c) and render/view.cpp gs_draw_projection (0x1a20d0); the GOW2 code differs:
// the projection comes from the packet the view keeps (+0x3b8) with the view's own aspect, the hashes sit at
// other renderer-state offsets, the camera's dirty flag is or-ed, and a debug switch can turn the camera
// matrix into a shadow camera first.
#include <cmath>

#include "gow1/core/crc32.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f0790;   // shadow camera switch (0 in the data: not decoded where it is set)
extern gowc::be<gowc::u32> g_008226cc;   // its direction sign: 0 -> -1, else 1
extern gowc::be<gowc::f32> g_0056b8f8;   // its distance along the camera's z row (80.0)
extern gowc::be<gowc::f32> g_0056b8f4;   // its offset along the camera's x row (0.07)
}

namespace gowc::render {

extern u8 g_renderer_state[];

namespace {
f32 fmadd(f32 a, f32 c, f32 b) { return std::fma(a, c, b); }    // fmadds a*c + b
f32 fmsub(f32 a, f32 c, f32 b) { return std::fma(a, c, -b); }   // fmsubs a*c - b

// a parameter's name hash, made on first use (flag at R+0x30000+off, hash at +8)
u32 name_hash2(u32 off, const char* name) {
    u8* flag = g_renderer_state + 0x30000 + off;
    auto* h = reinterpret_cast<be<u32>*>(flag + 8);
    if (*flag == 0) {
        *h = crc::crc32_name(name);
        *flag = 1;
    }
    return *h;
}

}  // namespace

// the 0x241488 block (view_update 0x299678 has it too): the camera matrix becomes a camera at Q (the translation moved -/+ 16 B along row 0)
// looking at P (16 A along row 2): row 2 the unit direction Q -> P, row 0 row 1 x row 2, row 3 Q
void shadow_camera(engine::Mat4* M) {
    be<f32>* m = M->m;
    const f32 a = f32(g_0056b8f8) * 16.0f;
    const f32 sign = u32(g_008226cc) ? 1.0f : -1.0f;
    const f32 px = fmadd(a, m[8], m[12]), py = fmadd(a, m[9], m[13]), pz = fmadd(a, m[10], m[14]);
    const f32 k = sign * (f32(g_0056b8f4) * 16.0f);
    const f32 qy = fmadd(k, m[1], m[13]), qx = fmadd(k, m[0], m[12]), qz = fmadd(k, m[2], m[14]);
    f32 dy = py - qy, dx = px - qx, dz = pz - qz;
    const f32 len = std::sqrt(fmadd(dz, dz, fmadd(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const f32 w = fmadd(a, m[11], m[15]);
    const f32 m4 = m[4], m5 = m[5], m6 = m[6];
    m[12] = qx;
    m[13] = qy;
    m[14] = qz;
    m[15] = 1.0f;
    *reinterpret_cast<be<u32>*>(&m[3]) = 0;
    m[8] = dx;
    m[11] = w;
    m[9] = dy;
    m[10] = dz;
    m[0] = fmsub(m5, dz, m6 * dy);
    m[2] = fmsub(m4, dy, m5 * dx);
    m[1] = fmsub(m6, dx, m4 * dz);
}

// @gow2 002b70d4  the device's aspect
f32 gfx_aspect_now() { return gfx_aspect(g_gfx.get()); }

// @gow2 00299040  GS perspective from the packet's camera blob (after +0x30: x, unused, near, far); the aspect
// is the packet's view's (+0xe8 -> +0x3b0) when above 0, else the device's (GOW1 0x1a20d0 takes a 4:3 flag).
// (PC ultrawide: fixed-aspect shell/HUD views — 3D screen objects, blood/bubbles, particles, icons — are centred
// in the 16:9 box unless use_4_3 == 2, which flash_draw2 uses to test full-stage veils before centring non-veils.)
void gs_draw_projection(const u8* cam, u32 use_4_3, engine::Mat4* out) {
    const u8* view = ptr<u8>(*reinterpret_cast<const be<u32>*>(cam + 0xe8));
    const u8* c = cam + 0x30;
    const f32 view_aspect = *reinterpret_cast<const be<f32>*>(view + 0x3b0);
    const f32 dev_aspect = gfx_aspect_now();
    const f32 near_n = -f32(*reinterpret_cast<const be<f32>*>(c + 8));
    const f32 x = *reinterpret_cast<const be<f32>*>(c);
    const f32 far_v = *reinterpret_cast<const be<f32>*>(c + 0xc);
    const f32 hyp = std::sqrt(fmsub(x, x, 1.0f));
    const f32 aspect = view_aspect > 0.0f ? view_aspect : dev_aspect;
    for (int i = 0; i < 16; i++) out->m[i] = 0.0f;
    out->m[11] = -1.0f;
    const f32 s = (1.0f / hyp) * near_n;
    const f32 z = -far_v * 1.25f;
    const f32 n2 = near_n + near_n;
    const f32 denom = near_n - z;
    out->m[0] = n2 / (s + s);
    if ((view_aspect > 0.0f || use_4_3 == 1) && use_4_3 != 2 && rsx::is_ultrawide(dev_aspect)) {
        out->m[0] = f32(out->m[0]) * (rsx::kAspect16x9 / dev_aspect);
    }
    const f32 sa = s / aspect;
    out->m[10] = z / denom;
    out->m[5] = n2 / (sa + sa);
    out->m[14] = (near_n * z) / denom;
}

// @gow2 002411c0  the shadow volume pass's constants (init_passes_7's on_constants, R+0x30748): the projection
// from the viewport's packet and its first camera's world -> camera matrix: the camera's cached inverse (+0xb0)
// is rebuilt when its matrix is newer (+0x68 against +0xf0; dirty |= 1). The matrix is the world one when the
// camera follows a joint (brought up to date first), else its local one; with the switch at 0x7f0790 set it
// is turned into the shadow camera first. An empty camera ring reads a null camera, as the PS3 code does.
void shadow_volume_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    auto* viewport = static_cast<View*>(engine::find_named("The_Viewport"));
    engine::Mat4 projection;
    gs_draw_projection(ptr<u8>(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(viewport) + 0x3b8)), 0, &projection);
    ViewLink* first = viewport->cameras.next.get();
    engine::Camera* cam = nullptr;
    if (reinterpret_cast<ViewRing*>(first) != &viewport->cameras) cam = first->camera.get();
    const engine::Mat4* src = &cam->local;
    if (s16(cam->joint) != engine::kJointNone) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        src = &cam->world;
    }
    engine::Mat4 m = *src;
    if (u64(cam->_f0) < u64(cam->stamp)) {
        if (u32(g_007f0790) != 0) shadow_camera(&m);
        cam->_f0 = u64(cam->stamp);
        engine::Mat4 inv;
        mat4_inverse_rigid(&inv, &m);
        cam->projection = inv;
        cam->dirty = u32(cam->dirty) | 1;
    }
    const u32 proj_hash = name_hash2(0xc90, "g_Projection");
    const_writer_put64(w, proj_hash, &projection);
    const u32 xform_hash = name_hash2(0xca0, "g_Transform");
    const_writer_put64(w, xform_hash, &cam->projection);
}

}  // namespace gowc::render
