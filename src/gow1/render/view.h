// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's view (0x3b8 bytes, heap-allocated).
//
// A view holds every matrix the renderer needs for one camera: the view matrix (the inverse of the camera's
// world matrix), the perspective projection and its inverse, a second projection scaled to the PS2 GS
// drawing area (4096x4096, centre 2048), the screen (viewport) matrices, their products, and four side
// planes of the frustum. The camera is the first member of a ring of links; with no camera the view and
// camera matrices are identity.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/camera.h"
#include "gowc/game.h"

namespace gowc::render {

struct Gfx;

// a member of the view's camera ring (the 12-byte list nodes)
struct ViewLink {
    bep<ViewLink> next;                // 0x00
    bep<ViewLink> prev;                // 0x04
    bep<engine::Camera> camera;        // 0x08
};
GOWC_SIZE(ViewLink, 0xc);

struct ViewRing {
    bep<ViewLink> next;                // 0x00 (a ViewLink, or this head when empty)
    bep<ViewLink> prev;                // 0x04
};
GOWC_SIZE(ViewRing, 0x8);

struct View {
    engine::Mat4 view;                 // 0x000 world -> camera (the camera's inverse world matrix)
    engine::Mat4 view_proj;            // 0x040 view * proj
    engine::Mat4 view_gs_proj;         // 0x080 view * gs_proj
    engine::Mat4 view_proj_screen;     // 0x0c0 view_proj * screen
    engine::Mat4 proj;                 // 0x100 perspective from tan_x/tan_y, near, far
    engine::Mat4 gs_proj;              // 0x140 the same with the GS tangents (gs_tan_x/gs_tan_y)
    engine::Mat4 proj_screen;          // 0x180 proj * screen
    engine::Mat4 screen;               // 0x1c0 scale = screen_scale, offset = screen_offset
    engine::Mat4 gs_screen;            // 0x200 scale = gs_scale, offset = screen_offset
    engine::Mat4 camera_world;         // 0x240 the camera's world matrix (camera -> world)
    engine::Mat4 inv_proj;             // 0x280 inverse of proj
    engine::Vec4 planes[4];            // 0x2c0 left/right (tan_x), top/bottom (tan_y), then the GS pair
    engine::Vec4 screen_scale;         // 0x300 (half width, half height, -zscale/2, 0)
    engine::Vec4 gs_scale;             // 0x310 (2047.5, 2047.5, -zscale/2, 0)
    engine::Vec4 screen_offset;        // 0x320 (2048, 2048, zscale/2 + 524288, 0)
    engine::Vec4 _330;                 // 0x330 (half width, half height, zscale * -2^-121, 2^-25)
    engine::Vec4 _340;                 // 0x340 (2047.5, 2047.5, zscale * -2^-121, 2^-25)
    engine::Vec4 _350;                 // 0x350 (526336, 526336, 2^-101 - zscale * 2^-121, 0)
    ViewRing cameras;                  // 0x360 ring head (empty = points to itself)
    be<f32> vp_y0;                     // 0x368 viewport, fractions of the screen
    be<f32> vp_y1;                     // 0x36c
    be<f32> vp_x0;                     // 0x370
    be<f32> vp_x1;                     // 0x374
    be<f32> fov_scale;                 // 0x378 GOW2: tan_x is scaled by it (1.0; GOW1 has it unused)
    be<f32> aspect_scale;              // 0x37c
    be<f32> tan_x;                     // 0x380 tan(fov / 2)
    be<f32> tan_y;                     // 0x384
    be<f32> near_plane;                // 0x388 -10
    be<f32> far_plane;                 // 0x38c -10000
    be<f32> gs_tan_x;                  // 0x390 tan_x scaled to the 2047.5 GS half range
    be<f32> gs_tan_y;                  // 0x394
    be<f32> gs_near;                   // 0x398 copies of near/far
    be<f32> gs_far;                    // 0x39c
    be<u32> dirty;                     // 0x3a0 set by view_set_viewport, cleared by view_update
    be<u32> _3a4;                      // 0x3a4 0
    be<u32> _3a8;                      // 0x3a8 1
    be<f32> zscale;                    // 0x3ac 524287 (the 20-bit depth range)
#if GOWC_GAME == 2
    be<f32> aspect;                    // 0x3b0 GOW2: the aspect tan_y uses (<= 0: the device's; 4/3 on the shell view)
#endif
    be<u32> _3b0;                      // 0x3b0 (GOW2 0x3b4) 0x41: the view's level bits
    be<u32> _3b4;                      // 0x3b4 (GOW2 0x3b8) 0
#if GOWC_GAME == 2
    be<u32> _3bc;                      // 0x3bc GOW2: 0
#endif
};
GOWC_OFFSET(View, planes, 0x2c0);
GOWC_OFFSET(View, cameras, 0x360);
GOWC_OFFSET(View, tan_x, 0x380);
GOWC_OFFSET(View, zscale, 0x3ac);
GOWC_SIZE(View, GOWC_PICK(0x3b8, 0x3c0));

void view_construct(void* view);                                              // 0x1a336c
void view_update(View* v);                                                    // 0x1a2980
engine::Vec4* view_to_camera(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x1a3120 world -> camera space
engine::Vec4* view_project(engine::Vec4* out, View* v, engine::Vec4 p);     // 0x1a46bc camera space -> screen (x16)
engine::Vec4* view_camera_to_world(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x1a40dc
engine::Vec4* view_unproject(engine::Vec4* out, View* v, engine::Vec4 p);         // 0x1a423c clip -> camera
engine::Vec4* view_clip_to_gs_screen(engine::Vec4* out, View* v, engine::Vec4 p); // 0x1a439c (x16)
engine::Vec4* view_clip_to_screen(engine::Vec4* out, View* v, engine::Vec4 p);    // 0x1a452c (x16)
engine::Vec4* view_gs_clip(engine::Vec4* out, View* v, engine::Vec4 p);           // 0x1a484c camera -> GS clip
engine::Vec4* view_clip(engine::Vec4* out, View* v, engine::Vec4 p);              // 0x1a49ac camera -> clip
engine::Vec4* view_world_to_screen(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x1a4b0c (x16)
engine::Vec4* view_world_to_gs_clip(engine::Vec4* out, View* v, engine::Vec4 p);  // 0x1a4c9c
engine::Vec4* view_world_to_clip(engine::Vec4* out, View* v, engine::Vec4 p);     // 0x1a4dfc
#if GOWC_GAME == 2
void view_set_viewport(f32 x0, f32 y0, f32 x1, f32 y1, f32 fov_scale, f32 aspect_scale, View* v);   // (GOW2)
#else
void view_set_viewport(f32 x0, f32 y0, f32 x1, f32 y1, f32 aspect_scale, View* v);   // 0x1a1eac
#endif
void view_set_projection(View* v);                                            // 0x1a2774
void view_set_screen(View* v);                                                // 0x1a2590
void view_set_gs_projection(View* v);                                         // 0x1a24cc
void view_set_planes(View* v);                                                // 0x1a1dec

f32 gfx_aspect(const Gfx* g);                                                 // 0x1f000c
// a 4x4 GS projection from the camera blob at node+0x14 (reads +0x30/+0x38/+0x3c); use_4_3 when kind==4
void gs_draw_projection(const u8* cam, u32 use_4_3, engine::Mat4* out);        // 0x1a20d0
// one slot of the per-frame tables (tables+0x118+8*(kind*7+group*0x23+slot)): a GS/VU packet per object
void gs_packet_build(u8* tables, u32 group, u32 kind, u32 slot);               // 0x1e6024

// matrices (row vectors: out = a * b applies a first)
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x1cbe10
void mat4_inverse_affine(engine::Mat4* out, const engine::Mat4* in);             // 0x1cc278
void mat4_inverse_rigid(engine::Mat4* out, const engine::Mat4* in);              // 0x1cc3d8 transpose + translation
void mat4_axis_rotation(f32 angle, engine::Mat4* out, engine::Vec4 axis);       // 0x1cc638 the 3x3 only
f32 cube_root(f32 x);                                                            // 0x1cb504

// a draw's object matrix plus the view's left/right planes and near/far (the GS/VU packet at 0x1e6024)
struct DrawXformPacket {
    engine::Mat4 matrix;       // 0x00 camera inverse, or the object's world (flag bit 52)
    engine::Vec4 plane1;       // 0x40 view->planes[1]
    engine::Vec4 plane0;       // 0x50 view->planes[0]
    be<f32> near_plane;        // 0x60
    be<f32> far_plane;         // 0x64
};
GOWC_SIZE(DrawXformPacket, 0x68);
void view_object_packet(DrawXformPacket* out, View* view, engine::WorldNode* node);   // 0x1e56ac / 0x1e5b68

}  // namespace gowc::render
