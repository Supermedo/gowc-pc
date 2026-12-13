// SuperMedo God of War Collection PC - decompiled GOW2: SCR_LensFlare's flare command (GOW1 lens_flare_b.cpp). GOW2's class-4 object is laid out differently (the owner joint at +0x2e, GOW1 +0x46) and its view keeps
// the GS packet at +0x3b8 (GOW1 +0x3b4); the rest is GOW1's code. The state (0x115550), the
// command's vtable 0x512b28 and the object's enter / leave callbacks.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"

namespace gowc::render {
void flare_draw(const u8* flare, const be<f32>* lo, const be<f32>* hi, f32 alpha, const be<f32>* centre, f32 hw,
                f32 hh);   // 0x246bc4 (gow1 render_passes.cpp)
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p);         // 0x29af0c (gow2 view.cpp)
engine::Vec4* view_world_to_screen2(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x29b328 (gow2 view.cpp)
}

namespace gowc::engine {
void* find_named(const char* name);   // 0x2b27b4 (gow1/engine/class_loader.cpp)
}

namespace gowc::game {

using engine::Vec4;

namespace {

// the command (GOW1's LensFlare, 0x30 bytes): +0x18 the words, +0x1c the class-4 object, +0x20 the texture, +0x24
// the tested half size, +0x28 the drawn half size, +0x2c linked
u8* rp(const u8* p, u32 off) { return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(p + off))); }
f32 rf(const u8* p, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p + off)); }

// fctiwz: truncation, saturating (NaN gives the most negative value)
s32 ftoi(f32 v) {
    if (!(v == v)) return std::numeric_limits<s32>::min();
    if (v >= 2147483647.0f) return std::numeric_limits<s32>::max();
    if (v <= -2147483648.0f) return std::numeric_limits<s32>::min();
    return s32(v);
}

}  // namespace

// @gow2 001154a4  (GOW1 lens_flare_point 0x70a84; the joint at the object's +0x2e) the flare's point: the owner's
// joint when it has a model (its world row 3), else the owner's position (its local row 3)
Vec4* lens_flare_point2(Vec4* out, u8* f) {
    u8* o = rp(f, 0x1c);
    u8* owner = rp(o, 0x18);
    if (auto* m = reinterpret_cast<engine::Model*>(rp(owner, 0xfc))) {
        engine::Mat4 w;
        engine::model_joint_world(&w, m, s32(u32(*reinterpret_cast<const be<u16>*>(o + 0x2e))));
        out->x = w.m[12];
        out->y = w.m[13];
        out->z = w.m[14];
        out->w = w.m[15];
    } else {
        out->x = rf(owner, 0x50);
        out->y = rf(owner, 0x54);
        out->z = rf(owner, 0x58);
        out->w = rf(owner, 0x5c);
    }
    return out;
}

// @gow2 00115918  (GOW1 lens_flare_cmd_apply 0x70e74, the command's slot 2; checked against the asm: only the view's
// packet at +0x3b8, the GOW2 callees, TOC slots and branch targets differ) the flare projected for view v: when its
// point is between the view's planes and its square reaches the screen, drawn over the square's on-screen part, as
// bright as that part is large
void lens_flare_cmd_apply2(u8* f, render::View* v) {
    Vec4 p;
    lens_flare_point2(&p, f);
    Vec4 cam;
    render::view_to_camera2(&cam, v, p);
    const f32 z = cam.z;
    if (f32(v->near_plane) < z) return;   // (in front of the near plane: the camera looks down -z)
    if (!(f32(v->far_plane) <= z)) return;
    Vec4 s;
    render::view_world_to_screen2(&s, v, p);   // x16 screen units, around the viewport's GS offset

    const f32 aspect = render::gfx_aspect(render::g_gfx.get());
    const f32 uw_x = rsx::is_ultrawide(aspect) ? (rsx::kAspect16x9 / aspect) : 1.0f;
    const s32 r = ftoi(rf(f, 0x24) * 0.5f) << 4;
    const s32 rx = uw_x < 1.0f ? ftoi(f32(r) * uw_x) : r;
    const s32 sx = ftoi(f32(s.x));
    const s32 w16 = s32(u32(render::g_video.render_w)) << 4;
    const s32 h16 = s32(u32(render::g_video.render_h)) << 4;
    // the view packet's GS XYOFFSET (+0x58): OFX low, OFY high
    const u64 xyoffset = u64(*reinterpret_cast<const be<u64>*>(rp(reinterpret_cast<const u8*>(v), 0x3b8) + 0x58));
    const s32 x0 = s32(u32(xyoffset));
    const s32 y0 = s32(u32(xyoffset >> 32));
    const s32 xmin = x0 + 0x10, xmax = x0 + w16 - 0x10;
    if (sx + rx < xmin) return;
    if (sx - rx > xmax) return;
    const s32 sy = ftoi(f32(s.y));
    const s32 ymin = y0 + 0x10, ymax = y0 + h16 - 0x10;
    if (sy + r < ymin) return;
    if (sy - r > ymax) return;

    // the drawn square's on-screen part
    const s32 b = ftoi(rf(f, 0x28) * 0.5f);
    const s32 b16 = b << 4;
    const s32 bx16 = (uw_x < 1.0f && b16 > 0) ? std::max(1, ftoi(f32(b16) * uw_x)) : b16;
    const s32 left = std::max(xmin, std::min(xmax, sx - bx16));
    const s32 right = std::max(xmin, std::min(xmax, sx + bx16));
    const s32 top = std::max(ymin, std::min(ymax, sy - b16));
    const s32 bottom = std::max(ymin, std::min(ymax, sy + b16));
    s32 n = (uw_x < 1.0f && bx16 > 0) ? s32((s64(right - left) * b16) / bx16) : (right - left);
    if (n > bottom - top) n = bottom - top;
    if (n <= 0) return;

    // to -1..1 (y up); depth from the 20-bit screen z
    const f32 fw = f32(w16), fh = f32(h16);
    const f32 zz = 1.0f - (f32(ftoi(f32(s.z))) * 0.0625f - 524288.0f) * 1.9073486328125e-06f;
    const be<f32> lo[4] = {f32(left - x0) * 2.0f / fw - 1.0f, f32(top - y0) * -2.0f / fh + 1.0f, zz, 1.0f};
    const be<f32> hi[4] = {f32(right - x0) * 2.0f / fw - 1.0f, f32(bottom - y0) * -2.0f / fh + 1.0f, zz, 1.0f};
    const be<f32> centre[4] = {f32(sx - x0) * 2.0f / fw - 1.0f, f32(sy - y0) * -2.0f / fh + 1.0f, zz, 1.0f};
    const f32 alpha = f32(s32((n * 0xc0) / (b << 5))) * 0.0078125f;
    const f32 r2 = f32(r) + f32(r);
    render::flare_draw(rp(f, 0x20), lo, hi, alpha, centre, (r2 / fw) * uw_x, r2 / fh);
}

namespace {

render::DrawSystem* draw_system() { return reinterpret_cast<render::DrawSystem*>(engine::class_by_type(2)); }
be<u32>& wf(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }

void lens_flare_cmd_dtor2(render::RenderCmd* c);
void lens_flare_cmd_destroy2(render::RenderCmd* c);
void lens_flare_cmd_apply_slot2(render::RenderCmd* c, render::View* v) { lens_flare_cmd_apply2(reinterpret_cast<u8*>(c), v); }
const render::RenderCmdVt k_lens_flare_vt2 = {lens_flare_cmd_dtor2, lens_flare_cmd_destroy2, lens_flare_cmd_apply_slot2,
                                              render::render_cmd_pending};   // @gow2 00512b28

// the command out of the draw system (group 2, slot 5), unlinked
void lens_flare_unlink2(u8* f) {
    render::draw_unlink(draw_system(), 2, 5, reinterpret_cast<render::RenderCmd*>(f));
    wf(f, 0x2c) = 0u;
}

// @gow2 001156f4 @gow2 00115d70  (GOW1 lens_flare_cmd_dtor) the command's slot 0: unlinked when linked, the base table back.
// Checked against the asm.
void lens_flare_cmd_dtor2(render::RenderCmd* c) {
    c->vt = &k_lens_flare_vt2;
    if (u32(wf(reinterpret_cast<u8*>(c), 0x2c))) lens_flare_unlink2(reinterpret_cast<u8*>(c));
    c->vt = &render::g_render_cmd_vt;
}

// @gow2 00115df4  (GOW1 lens_flare_cmd_destroy) the command's slot 1: slot 0, then freed. Checked against the asm.
void lens_flare_cmd_destroy2(render::RenderCmd* c) {
    lens_flare_cmd_dtor2(c);
    mem::free(c);
}

// @gow2 00115678  (GOW1 lens_flare_enter) the object's enter callback (+0x38): its command (+0x50) linked when not
// yet. Checked against the asm.
void lens_flare_enter2(engine::C4Obj* o) {
    u8* f = ptr<u8>(u32(wf(reinterpret_cast<u8*>(o), 0x50)));
    if (!f || u32(wf(f, 0x2c))) return;
    render::draw_link(draw_system(), 2, 5, 0, reinterpret_cast<render::RenderCmd*>(f));
    wf(f, 0x2c) = 1u;
}

// @gow2 00115778  (GOW1 lens_flare_leave) the object's leave callback (+0x44): its command unlinked when linked.
// Checked against the asm.
void lens_flare_leave2(engine::C4Obj* o) {
    u8* f = ptr<u8>(u32(wf(reinterpret_cast<u8*>(o), 0x50)));
    if (!f || !u32(wf(f, 0x2c))) return;
    lens_flare_unlink2(f);
}

}  // namespace

// @gow2 00115550 @gow2 001157f0  (GOW1 lens_flare_construct) SCR_LensFlare's state f (0x30) from the object o and its words: a
// render command (active and pending, view bit 1) on the flare table; the texture of the material "MAT_<words +8>"
// (its +0x54 -> +0x44; GOW1 +0x64 -> +0x38); with one, the sizes (words +0 / +4), linked into the draw system
// (group 2, slot 5), and the object's enter (+0x38) / leave (+0x44) callbacks and state (+0x50) set. Checked
// against the asm.
void lens_flare_state2(u32 state, engine::C4Obj* co, u32 words) {
    u8* f = ptr<u8>(state);
    u8* o = reinterpret_cast<u8*>(co);
    auto* c = reinterpret_cast<render::RenderCmd*>(f);
    c->next = nullptr;
    c->prev = nullptr;
    c->vt = &render::g_render_cmd_vt;
    c->flags = 3;
    c->mask = 1;
    c->vt = &k_lens_flare_vt2;
    wf(f, 0x2c) = 0u;
    wf(f, 0x18) = words;
    wf(f, 0x1c) = addr_of(o);
    char name[0x40];
    std::snprintf(name, sizeof name, "MAT_%s", ptr<const char>(words + 8));   // (@lib gow2 00373638 sprintf)
    u8* mat = static_cast<u8*>(engine::find_named(name));
    if (!mat) return;
    const u32 tex = wf(ptr<u8>(u32(wf(mat, 0x54))), 0x44);
    wf(f, 0x20) = tex;
    if (!tex) return;
    wf(f, 0x24) = u32(*ptr<be<u32>>(words + 0));
    wf(f, 0x28) = u32(*ptr<be<u32>>(words + 4));
    render::draw_link(draw_system(), 2, 5, 0, c);
    wf(f, 0x2c) = 1u;
    wf(o, 0x44) = bfn<void(engine::C4Obj*)>::to_addr(lens_flare_leave2);
    wf(o, 0x50) = state;
    wf(o, 0x38) = bfn<void(engine::C4Obj*)>::to_addr(lens_flare_enter2);
}

}  // namespace gowc::game
