// SuperMedo God of War Collection PC - decompiled GOW1: render targets - binding colour/depth surfaces
// with their viewport and scissor, and clearing them.
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"

#include "sdk/gcm_inline.h"
#include "gow1/game/std_string.h"
#include "gow1/render/shared_count.h"

namespace gowc::render {

namespace {

// CELL_GCM_SURFACE_* formats of each texture format index
const u32 kSurfaceColorFormats[9] = {8, 0xb, 0xd, 2, 0, 0, 0, 0xc, 9};   // @gow1 00478fd0 @gow2 004b9c48
const u32 kSurfaceDepthFormats[9] = {2, 0, 0, 2, 0, 0, 0, 0, 0};         // @gow1 00478ff4

ps3::CellGcmContextData* ctx() { return gCellGcmCurrentContext.get(); }

bool same_targets(const RenderTargets& a, const RenderTargets& b) {
    for (int i = 0; i < 4; ++i)
        if (a.color[i].get() != b.color[i].get()) return false;
    return a.depth.get() == b.depth.get() && f32(a.zmin) == f32(b.zmin) && f32(a.zmax) == f32(b.zmax) &&
           u32(a.viewport_mode) == u32(b.viewport_mode) && u32(a.scissor_inset) == u32(b.scissor_inset);
}

}  // namespace

// @gow1 001fbe6c @gow2 001554a4
u32 texture_aa(const Texture* t) { return (u32(t->target_flags) >> 29) & 3; }

// @gow1 001fbe10 @gow2 00155448
s32 texture_surface_width(const Texture* t) {
    const u32 aa = texture_aa(t);
    return (aa - 1 <= 1) ? s32(t->tex.width >> 1) : s32(t->tex.width);
}

// @gow1 001fbe40 @gow2 00155478
s32 texture_surface_height(const Texture* t) {
    return texture_aa(t) == 2 ? s32(t->tex.height >> 1) : s32(t->tex.height);
}

// @gow1 001fbdc4 @gow2 001553fc
u32 texture_color_format(const Texture* t) { return kSurfaceColorFormats[u32(t->format_index)]; }
// @gow1 001fbddc @gow2 00155414
u32 texture_depth_format(const Texture* t) { return kSurfaceDepthFormats[u32(t->format_index)]; }

// @gow1 001f00f0 @gow2 00149730
Texture* gfx_render_target(Gfx*, s32 width, s32 height, u32 aa, u32 format_index, u32 location) {
    return texture_create(width, height, 1, format_index, 1, aa, location, nullptr);
}

// @gow1 001f4f90 @gow2 0014e5c8
void gfx_set_targets(Gfx* g, const RenderTargets* t) {
    if (!g->force_targets && same_targets(g->targets, *t)) return;
    g->targets = *t;

    ps3::CellGcmSurface s;
    s.type = 1;           // CELL_GCM_SURFACE_PITCH
    s.colorFormat = 8;    // A8R8G8B8
    u32 mask = 0;         // the colour surfaces bound
    u32 aa = 0;

    Texture* first = nullptr;   // the first colour target; it fills the unused slots
    for (auto& c : g->targets.color) {
        if (c) {
            first = c.get();
            break;
        }
    }
    if (first) aa = texture_aa(first);

    for (u32 i = 0; i < 4; ++i) {
        Texture* c = g->targets.color[i].get();
        if (c) {
            mask |= 1u << i;
            g->surface_width = texture_surface_width(c);
            g->surface_height = texture_surface_height(c);
        } else {
            c = first;
        }
        if (c) {
            s.colorFormat = u8(texture_color_format(c));
            s.colorLocation[i] = c->tex.location;
            s.colorOffset[i] = u32(c->tex.offset);
            s.colorPitch[i] = u32(c->tex.pitch);
        } else {
            s.colorLocation[i] = 0;
            s.colorOffset[i] = 0;
            s.colorPitch[i] = 0x40;
        }
    }

    if (Texture* d = g->targets.depth.get()) {
        g->surface_width = texture_surface_width(d);
        g->surface_height = texture_surface_height(d);
        s.depthFormat = u8(texture_depth_format(d));
        s.depthLocation = d->tex.location;
        s.depthOffset = u32(d->tex.offset);
        s.depthPitch = u32(d->tex.pitch);
        if (!first) aa = texture_aa(d);
    } else {
        s.depthFormat = 2;   // Z24S8
        s.depthLocation = 0;
        s.depthOffset = 0;
        s.depthPitch = 0x40;
    }

    // depth only with a screen viewport: draw into the display buffer when the depth buffer matches it
    Texture* display = g->display[u32(g->display_index)].get();
    const s32 dw = texture_width(display);
    const s32 dh = texture_height(display);
    bool to_display = false;
    bool target_set = true;
    if (u32(t->viewport_mode) != 0 && mask == 0) {
        Texture* d = g->targets.depth.get();
        if (!d || (texture_width(d) == dw && texture_height(d) == dh)) {
            s.colorLocation[0] = 0;
            g->surface_width = dw;
            g->surface_height = dh;
            to_display = true;
            g->targets.color[0] = display;
            s.colorOffset[0] = u32(display->tex.offset);
            s.colorPitch[0] = u32(display->tex.pitch);
            s.colorTarget = 1;
        } else {
            s.colorTarget = 0;   // CELL_GCM_SURFACE_TARGET_NONE
        }
    } else {
        switch (mask) {
        case 0: s.colorTarget = 0; break;
        case 1: s.colorTarget = 1; break;
        case 2: s.colorTarget = 2; break;
        case 3: s.colorTarget = 0x13; break;
        case 7: s.colorTarget = 0x17; break;
        case 15: s.colorTarget = 0x1f; break;
        default: target_set = false; break;   // left as it was on the stack
        }
    }
    (void)target_set;

    g->surface_aa = aa;
    if (aa == 1) s.antialias = 3;        // CENTERED_1 -> DIAGONAL_CENTERED_2
    else if (aa == 2) s.antialias = 5;   // SQUARE_CENTERED_4
    else if (aa == 0) s.antialias = 0;

    s.width = u16(s32(g->surface_width));
    s.height = u16(s32(g->surface_height));
    s.x = 0;
    s.y = 0;
    ::cellGcmSetSurfaceWindow(ctx(), &s, 0, 0);

    if (const u32 inset = t->scissor_inset) {
        const u16 sx = u16(inset);
        const u16 sy = u16(inset);
        const u16 sw = u16(s32(g->surface_width) - s32(inset * 2));
        const u16 sh = u16(s32(g->surface_height) - s32(inset * 2));
        ::cellGcmSetScissor(ctx(), sx, sy, sw, sh);
        uw_crop_set_pass_scissor(sx, sy, sw, sh);
    } else {
        ::cellGcmSetScissor(ctx(), 0, 0, 0xfff, 0xfff);
        uw_crop_set_pass_scissor(0, 0, 0xfff, 0xfff);
    }

    const s32 w = g->surface_width;
    const s32 h = g->surface_height;
    const f32 zmin = t->zmin, zmax = t->zmax;
    f32 scale[4] = {f32(w) * 0.5f, f32(-h) * 0.5f, zmax - zmin, 0.0f};
    f32 offset[4] = {f32(w) * 0.5f, f32(h) * 0.5f, zmin, 0.0f};
    if (to_display) {
        offset[1] = f32(s32(g->layout.height)) * 0.5f;
        offset[0] = f32(s32(g->layout.width)) * 0.5f;
        if (u32(t->viewport_mode) == 1) {
            scale[0] = offset[0];
            scale[1] = f32(-s32(g->layout.height)) * 0.5f;
        } else if (u32(t->viewport_mode) == 2) {
            const be<u32>* widths = &g->layout.width;
            const be<u32>* heights = &g->layout.height;
            const u32 k = g->_034;
            scale[1] = f32(s32(heights[k])) * -0.5f;
            scale[0] = f32(s32(widths[k])) * 0.5f;
        }
    }
    offset[0] += 0.5f;
    offset[1] += 0.5f;
    ::cellGcmSetViewport(ctx(), 0, 0, u16(w), u16(h), zmin, zmax, scale, offset);
}

// @gow1 001f585c @gow2 0014ee94
void gfx_clear(Gfx* g, u32 flags, u32 color, f32 depth, u32, u8 stencil) {
    u32 mask = 0;
    if (flags & 1) {
        ::cellGcmSetClearColor(ctx(), color);
        mask = 0xf0;
    }
    if (g->targets.depth) {
        u32 value = 0;
        if (flags & 2) {
            f32 d = depth < 1.0f ? depth : 1.0f;
            if (!(d > 0.0f)) d = 0.0f;
            mask |= 1;
            value = u32(s64(d * 16777215.0f)) << 8;
        }
        if (flags & 4) {
            mask |= 2;
            value |= stencil;
        }
        if (value) ::cellGcmSetClearDepthStencil(ctx(), value);
    }
    if (mask) ::cellGcmSetClearSurface(ctx(), mask);
}

// ---- unreferenced code (no callers; the descriptors are in no table)

// a colour + texture parameter (0x24): RGBA, a mode (2 when reset), two words, the texture's shared_ptr
struct TintedTexture {
    be<f32> color[4];          // 0x00 1, 1, 1, 1 when reset
    be<u32> mode;              // 0x10 2
    be<u32> _14, _18;          // 0x14
    SharedPtr<void> texture;   // 0x1c
};
static_assert(sizeof(TintedTexture) == 0x24);

namespace {
void tinted_texture_clear(TintedTexture* t) {
    SharedCount* old = t->texture.pn.get();
    t->texture.pn = nullptr;
    t->mode = 2u;
    t->texture.px = nullptr;
    t->_14 = 0u;
    t->_18 = 0u;
    if (old) shared_release(old);
    t->color[0] = 1.0f;
    t->color[3] = 1.0f;
    t->color[2] = 1.0f;
    t->color[1] = 1.0f;
}
}  // namespace

// @gow1 001f05f4 @gow2 00149c34  @gow1 001f13bc @gow2 0014a9fc  the constructor: members zeroed (alpha 1), then reset
void tinted_texture_construct(TintedTexture* t) {
    t->texture.pn = nullptr;
    t->texture.px = nullptr;
    t->color[3] = 1.0f;
    t->color[0] = 0.0f;
    t->color[1] = 0.0f;
    t->color[2] = 0.0f;
    tinted_texture_clear(t);
}

// @gow1 001f075c @gow2 00149d9c
void tinted_texture_reset(TintedTexture* t) { tinted_texture_clear(t); }

// @gow1 001f0000 @gow2 00149640
SharedPtr<void>* tinted_texture_texture(TintedTexture* t) { return &t->texture; }

// @gow1 001f02a8 @gow2 001498e8  the texture assigned (the pointer first, then the count swap)
void tinted_texture_set_texture(TintedTexture* t, const SharedPtr<void>* src) {
    SharedCount* n = src->pn.get();
    SharedCount* old = t->texture.pn.get();
    t->texture.px = src->px.get();
    if (n == old) return;
    if (n) shared_add_ref(n);
    if (old) shared_release(old);
    t->texture.pn = n;
}

// @gow1 001f013c @gow2 0014977c  @gow1 001f0168 @gow2 001497a8  the destructor body of an object whose std::string sits at +8
void object_destruct_string_8(u8* o) { game::destruct(reinterpret_cast<game::StdString*>(o + 8)); }

}  // namespace gowc::render
