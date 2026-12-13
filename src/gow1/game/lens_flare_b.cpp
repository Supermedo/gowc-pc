// SuperMedo God of War Collection PC - decompiled GOW1: SCR_LensFlare. The script
// object's state is a render command (table 0x4d1f08) linked into the draw system's group 2 slot 5 while
// its level is entered: each view it runs for projects the flare's point (the owner's joint, or the
// owner's position) and, when it is between the view's planes and its square reaches the screen, draws the
// flare (render_passes.cpp flare_draw) over the square's on-screen part, as bright as that part is large.
// The words: +0 the square's half size (a), +4 the drawn half size (b), +8 the material's name.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"

namespace gowc::render {
void flare_draw(const u8* flare, const be<f32>* lo, const be<f32>* hi, f32 alpha, const be<f32>* centre, f32 hw,
                f32 hh);   // 0x152de0 render_passes.cpp
}

namespace gowc::game {

using engine::C4Obj;
using engine::Vec4;

namespace {

struct LensFlare : render::RenderCmd {
    bep<const u8> words;    // 0x18 the definition's words
    bep<C4Obj> obj;         // 0x1c
    bep<const u8> texture;  // 0x20 the material's texture (flare_draw reads +0x70)
    be<f32> size;           // 0x24 words +0: the square tested against the screen (half size)
    be<f32> draw_size;      // 0x28 words +4: the drawn quad's half size
    be<u32> linked;         // 0x2c in the draw system
};
GOWC_SIZE(LensFlare, 0x30);

// fctiwz: truncation, saturating (NaN gives the most negative value)
s32 ftoi(f32 v) {
    if (!(v == v)) return std::numeric_limits<s32>::min();
    if (v >= 2147483647.0f) return std::numeric_limits<s32>::max();
    if (v <= -2147483648.0f) return std::numeric_limits<s32>::min();
    return s32(v);
}

render::DrawSystem* draw_system() { return reinterpret_cast<render::DrawSystem*>(g_006cffd0[2].get()); }

void lens_flare_cmd_apply(render::RenderCmd* c, render::View* v);
void lens_flare_cmd_dtor(render::RenderCmd* c);
void lens_flare_cmd_destroy(render::RenderCmd* c);

const render::RenderCmdVt k_lens_flare_vt = {lens_flare_cmd_dtor, lens_flare_cmd_destroy, lens_flare_cmd_apply,
                                             render::render_cmd_pending};   // @gow1 004d1f08 @gow2-twin 00512b28

// @gow1 00070a84  the flare's point: the owner's joint (+0x46) when it has a model, else its position
Vec4* lens_flare_point(Vec4* out, LensFlare* f) {
    C4Obj* o = f->obj.get();
    engine::Instance* owner = o->owner.get();
    if (engine::Model* m = owner->model.get()) {
        engine::Mat4 w;
        engine::model_joint_world(&w, m, s32(u32(u16(o->_46))));
        out->x = w.m[12];
        out->y = w.m[13];
        out->z = w.m[14];
        out->w = w.m[15];
    } else {
        out->x = owner->local.m[12];
        out->y = owner->local.m[13];
        out->z = owner->local.m[14];
        out->w = owner->local.m[15];
    }
    return out;
}

// @gow1 00070e74  slot 2
void lens_flare_cmd_apply(render::RenderCmd* c, render::View* v) {
    auto* f = static_cast<LensFlare*>(c);
    Vec4 p;
    lens_flare_point(&p, f);
    Vec4 cam;
    render::view_to_camera(&cam, v, p);
    const f32 z = cam.z;
    if (f32(v->near_plane) < z) return;   // (in front of the near plane: the camera looks down -z)
    if (!(f32(v->far_plane) <= z)) return;
    Vec4 s;
    render::view_world_to_screen(&s, v, p);   // x16 screen units, around the viewport's GS offset

    const f32 aspect = render::gfx_aspect(render::g_gfx.get());
    const f32 uw_x = rsx::is_ultrawide(aspect) ? (rsx::kAspect16x9 / aspect) : 1.0f;
    const s32 r = ftoi(f32(f->size) * 0.5f) << 4;
    const s32 rx = uw_x < 1.0f ? ftoi(f32(r) * uw_x) : r;
    const s32 sx = ftoi(f32(s.x));
    const s32 w16 = s32(u32(render::g_video.render_w)) << 4;
    const s32 h16 = s32(u32(render::g_video.render_h)) << 4;
    // the view packet's GS XYOFFSET (+0x58): OFX low, OFY high
    const u64 xyoffset = u64(*reinterpret_cast<const be<u64>*>(ptr<u8>(u32(v->_3b4)) + 0x58));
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
    const s32 b = ftoi(f32(f->draw_size) * 0.5f);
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
    render::flare_draw(f->texture.get(), lo, hi, alpha, centre, (r2 / fw) * uw_x, r2 / fh);
}

void lens_flare_unlink(LensFlare* f) {
    render::draw_unlink(draw_system(), 2, 5, f);
    f->linked = 0;
}

// @gow1 00071378 @gow2-twin 001156f4 @gow2-twin 00115d70 @gow1 000713fc  slot 0: out of the draw system
void lens_flare_cmd_dtor(render::RenderCmd* c) {
    auto* f = static_cast<LensFlare*>(c);
    f->vt = &k_lens_flare_vt;
    if (u32(f->linked)) lens_flare_unlink(f);
    f->vt = &render::g_render_cmd_vt;
}

// @gow1 000712cc @gow2-twin 00115df4  slot 1
void lens_flare_cmd_destroy(render::RenderCmd* c) {
    lens_flare_cmd_dtor(c);
    mem::free(c);
}

// @gow1 00070c58  (C4Obj::enter) the level entered: linked again
void lens_flare_enter(C4Obj* o) {
    auto* f = static_cast<LensFlare*>(o->type_state.get());
    if (!f || u32(f->linked)) return;
    render::draw_link(draw_system(), 2, 5, 0, f);
    f->linked = 1;
}

// @gow1 00070cd4  (C4Obj::_38) the level left: unlinked
void lens_flare_leave(C4Obj* o) {
    auto* f = static_cast<LensFlare*>(o->type_state.get());
    if (!f || !u32(f->linked)) return;
    lens_flare_unlink(f);
}

// @gow1 00070b30 @gow1 00070d4c  the texture of MAT_<name>; with one the command is linked and the object's
// enter / leave callbacks set
void lens_flare_construct(LensFlare* f, C4Obj* o, const u8* words) {
    f->vt = &render::g_render_cmd_vt;
    f->next = nullptr;
    f->prev = nullptr;
    f->flags = 3;
    f->mask = 1;
    f->vt = &k_lens_flare_vt;
    f->linked = 0;
    f->words = words;
    f->obj = o;
    char name[0x40];
    std::snprintf(name, sizeof name, "MAT_%s", reinterpret_cast<const char*>(words + 8));   // @lib gow1 00324880 sprintf
    u8* mat = static_cast<u8*>(engine::find_named(name));
    if (!mat) return;
    const u8* tex = ptr<const u8>(*reinterpret_cast<be<u32>*>(ptr<u8>(*reinterpret_cast<be<u32>*>(mat + 0x64)) + 0x38));
    f->texture = tex;
    if (!tex) return;
    f->size = *reinterpret_cast<const be<f32>*>(words + 0);
    f->draw_size = *reinterpret_cast<const be<f32>*>(words + 4);
    render::draw_link(draw_system(), 2, 5, 0, f);
    f->linked = 1;
    o->_38 = bfn<void(C4Obj*)>::to_addr(lens_flare_leave);
    o->type_state = f;
    o->enter = reinterpret_cast<void*>(lens_flare_enter);
}

// the release (the same code as SCR_Fog's 0x354738 family): the state destroyed
void lens_flare_release(C4Obj* o) {
    if (auto* f = static_cast<render::RenderCmd*>(o->type_state.get())) f->vt->destroy(f);
    o->type_state = nullptr;
}

}  // namespace

// @gow1 00356c64  SCR_LensFlare's run: nothing (the command draws itself)
void scr_lens_flare_run(C4Obj*) {}

// @gow1 00070a1c @gow2-twin 000816a8 @gow2-twin 0011543c @gow2-twin 0012c9d0 @gow2-twin 0012c9d4  (an empty function of the unit; nothing refers to it)
void lens_flare_nothing() {}

// @gow1 00356d08  SCR_LensFlare's first run
void scr_lens_flare_first_run(C4Obj* o) {
    if (!o->type_state) {
        const u8* words = o->data.get() + u32(o->data_offset);
        auto* f = static_cast<LensFlare*>(mem::heap_alloc(mem::heap_current(), sizeof(LensFlare), 0x10));
        lens_flare_construct(f, o, words);
        o->type_state = f;
    }
    o->release = lens_flare_release;
    if (!(u16(o->state) & 4)) return;
    engine::Instance* owner = o->owner.get();
    if (owner && (u16(owner->state) & 1)) return;
    o->run = scr_lens_flare_run;
}

}  // namespace gowc::game
