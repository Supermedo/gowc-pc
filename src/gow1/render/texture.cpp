// SuperMedo God of War Collection PC - decompiled GOW1: textures and render targets in video memory (see
// gfx.h). Wide or antialiased colour and depth targets go in tiled memory (with a zcull region for depth),
// small ones in linear memory with a pitch rounded up to 64.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1//assets/embedded_asset.h"
#include "gow1/core/log.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "sdk/ps3_api.h"

// not decompiled yet
extern "C" {
}

namespace gowc::render {

namespace {

template <class F>
F* pure() { return reinterpret_cast<F*>(gowc::sdk::pure_virtual_called); }
void texture_base_destruct(Texture* t);
void texture_base_destroy(Texture* t);
const TextureVt g_texture_base_vt = {texture_base_destruct, texture_base_destroy, pure<void(Texture*, u8)>(),
                                     pure<void(Texture*, bep<u8>*, be<u32>*)>(), pure<void(Texture*)>()};   // @gow1 004d7d70 @gow2 00512dd8

// @gow1 003ae17c @gow2 003b8e94
void texture_base_destruct(Texture* t) { t->vt = &g_texture_base_vt; }

// @gow1 003ae14c @gow2 003b8e64
void texture_base_destroy(Texture* t) {
    t->vt = &g_texture_base_vt;
    mem::free_checked(t);
}

void texture_bind(Texture* t, u8 unit);
void texture_lock(Texture* t, bep<u8>* data, be<u32>* pitch);
void texture_unlock(Texture* t);
const TextureVt g_texture_vt = {texture_destruct, texture_destroy, texture_bind, texture_lock, texture_unlock};      // @gow1 004d7d90 @gow2 00512df8

// CELL_GCM_TEXTURE_* of each format index (A8R8G8B8, ...); linear (| 0x20) when used
const u32 kTextureFormats[9] = {0x85, 0x9a, 0x9c, 0x85, 0x86, 0x87, 0x88, 0x9b, 0x81};   // @gow1 00479018
constexpr u32 kRemap = 0xaae4;   // CELL_GCM_TEXTURE_REMAP: ARGB from ARGB

// @gow1 001f4660 @gow2 0014dc98  @gow1 001f4684 @gow2 0014dcbc
void texture_base_construct(Texture* t, u32 format_index, u32 zero, u32 kind) {
    t->vt = &g_texture_base_vt;
    t->format_index = format_index;
    t->flags = u32(t->flags) & 0x7fffffff;
    t->_08 = zero;
    t->kind = kind;
}

void set_aa(Texture* t, u32 aa) {
    t->target_flags = (u32(t->target_flags) & 0x9fffffff) | ((aa << 29) & 0x60000000);
}

void fill(Texture* t, u32 width, u32 height, u32 pitch, u8 location) {
    t->tex.mipmap = 1;
    t->tex.dimension = 2;
    t->tex.remap = kRemap;
    t->tex.width = u16(width);
    t->tex.height = u16(height);
    t->tex.depth = 1;
    t->tex.pitch = pitch;
    cellGcmAddressToOffset(t->block->address.get(), &t->tex.offset);
    t->tex.location = location;
}

}  // namespace

// @gow1 001f47f8 @gow2 0014de30  min(in[0] ^ (1 + 127 * in[1]^2), 1) into all four of out (a specular falloff; no callers)
void specular_falloff(be<f32>* out, const be<f32>* in) {
    const f32 y = in[1];
    const f32 v = std::min(std::pow(f32(in[0]), std::fma(y * y, 127.0f, 1.0f)), 1.0f);
    out[3] = v;
    out[0] = v;
    out[1] = v;
    out[2] = v;
}

// @gow1 001fbebc @gow2 001554f4  @gow1 001fbf30 @gow2 00155568  (out-of-line copies of the constructor texture_create inlines; no callers)
void texture_construct(Texture* t, u32 format_index, u32 zero, u32 kind) {
    texture_base_construct(t, format_index, zero, kind);
    t->vt = &g_texture_vt;
    t->target_flags = u32(t->target_flags) & 0x03ffffff;
    t->block = nullptr;
    std::memset(&t->tex, 0, sizeof(t->tex));
}

// @gow1 001fc38c @gow2 001559c4
Texture* texture_create(s32 width, s32 height, u32 /*unused*/, u32 format_index, u32 kind, u32 aa, u32 location,
                        const ZcullOptions* zcull) {
    ZcullOptions defaults;
    defaults.enable = 1;
    defaults.cull_start = 0;
    if (!zcull) zcull = &defaults;

    auto* t = static_cast<Texture*>(mem::alloc(sizeof(Texture)));
    texture_base_construct(t, format_index, 0, kind);
    t->vt = &g_texture_vt;
    t->target_flags = u32(t->target_flags) & 0x03ffffff;
    t->block = nullptr;
    t->tex.format = t->tex.mipmap = t->tex.dimension = t->tex.cubemap = 0;
    t->tex.remap = 0;
    t->tex.width = t->tex.height = t->tex.depth = 0;
    t->tex.location = t->tex.pad = 0;
    t->tex.pitch = 0;
    t->tex.offset = 0;

    s32 wm = 1, hm = 1;
    if (aa == 1) wm = 2;
    else if (aa == 2) wm = hm = 2;
    const s32 w = width * wm, h = height * hm;
    Gfx* g = g_gfx.get();
    be<u32> rows, pitch;

    if (kind == 0) {
        const u32 p = u32(w) * 4;
        t->tex.pitch = p;
        t->tex.format = u8(kTextureFormats[format_index] | 0x20);
        t->block = gfx_vram_alloc(g, p * u32(h), 0x80, location, -1);
        fill(t, u32(w), u32(h), p, u8(location));
    } else if (kind == 1) {
        rows = u32(h);
        pitch = u32(w) * 4;
        GcmHeapBlock* b = nullptr;
        if (w > 0x13f || aa != 0) b = gfx_tile_alloc(g, false, aa, location, w, &rows, &pitch, false, 0);
        if (b) {
            t->block = b;
            t->target_flags = u32(t->target_flags) | 0x80000000;
        } else {
            pitch = (u32(pitch) + 0x3f) & ~0x3fu;
            t->block = gfx_vram_alloc(g, u32(pitch) * u32(rows), 0x80, location, -1);
        }
        set_aa(t, aa);
        t->tex.format = u8(kTextureFormats[format_index] | 0x20);
        fill(t, u32(w), u32(h), pitch, u8(location));
    } else if (kind == 2) {
        rows = u32(h);
        pitch = u32(w) * 4;
        GcmHeapBlock* b = nullptr;
        if (w > 0x13f || aa != 0)
            b = gfx_tile_alloc(g, true, aa, 0, w, &rows, &pitch, zcull->enable != 0, zcull->cull_start);
        if (b) {
            t->block = b;
            t->target_flags = u32(t->target_flags) | 0x80000000;
        } else {
            pitch = (u32(pitch) + 0x3f) & ~0x3fu;
            t->block = gfx_vram_alloc(g, u32(pitch) * u32(rows), 0x80, 0, -1);
        }
        set_aa(t, aa);
        if (format_index == 0) t->tex.format = 0xa5;        // A8R8G8B8, linear (0x85 | 0x20)
        else if (format_index == 3) t->tex.format = 0xb0;   // DEPTH24_D8, linear (0x90 | 0x20)
        fill(t, u32(w), u32(h), pitch, 0);
    }
    return t;
}

// @gow1 001f4754 @gow2 0014dd8c
Texture* texture_create_linear(s32 width, s32 height, u32 unused, u32 format_index, const ZcullOptions* zcull) {
    return texture_create(width, height, unused, format_index, 0, 0, 0, zcull);
}

namespace {

// @gow1 001fbe78 @gow2 001554b0
void texture_bind(Texture* t, u8 unit) {
    if (t->block) cellGcmSetTexture(gCellGcmCurrentContext.get(), unit, &t->tex);
}

// @gow1 001fbda8 @gow2 001553e0
void texture_lock(Texture* t, bep<u8>* data, be<u32>* pitch) {
    *pitch = u32(t->tex.pitch);
    *data = t->block->address.get();
}

// @gow1 001fbdc0 @gow2 001553f8
void texture_unlock(Texture*) {}

}  // namespace

// RGBA to the texture's ARGB
// @gow1 002670fc @gow2 00188114
u32 rgba_to_argb(const be<u32>* rgba) {
    const u32 c = *rgba;
    return (c << 8) | (c >> 24);
}

// @gow1 001fbdf8 @gow2 00155430
u16 texture_width(const Texture* t) { return t->tex.width; }
// @gow1 001fbe00 @gow2 00155438
u16 texture_height(const Texture* t) { return t->tex.height; }
// @gow1 001fbe08 @gow2 00155440
u16 texture_depth(const Texture* t) { return t->tex.depth; }

// @gow1 001fc038 @gow2 00155670
Texture* texture_create_default(u32 which) {
    Texture* t = nullptr;
    be<u32> rgba;
    if (which == 0) rgba = 0xffffffffu;
    else if (which == 1) rgba = 0xff000000u;
    else if (which == 2) rgba = 0xff8080ffu;
    else return nullptr;
    t = texture_create_linear(4, 4, 1, 0, nullptr);
    const u32 color = rgba_to_argb(&rgba);
    if (!t) return t;
    bep<u8> data;
    be<u32> pitch;
    data = nullptr;
    pitch = 0;
    t->vt->lock(t, &data, &pitch);
    if (data && s32(u16(t->tex.height)) > 0) {
        s32 row = 0;
        for (s32 y = 0; y < s32(u16(t->tex.height)); ++y, row += s32(u32(pitch))) {
            auto* p = reinterpret_cast<be<u32>*>(data.get() + (row / 4) * 4);
            for (s32 x = 0; x < s32(u16(t->tex.width)); ++x) p[x] = color;
        }
    }
    t->vt->unlock(t);
    return t;
}

// @gow1 001f6e6c @gow2 001504a4
GcmHeapBlock* gfx_tile_alloc(Gfx* g, bool depth, u32 aa, u32 location, s32 width, be<u32>* height,
                             be<u32>* pitch, bool zcull, s32 cull_start) {
    u32 slot = 0;
    while (slot < 15 && g->tiles[slot]) ++slot;
    if (slot == 15) return nullptr;

    const u32 tiled_pitch = cellGcmGetTiledPitchSize(*pitch);
    const u32 rows = (u32(*height) + 0x3f) & ~0x3fu;
    const u32 size = (tiled_pitch * rows + 0xffff) & ~0xffffu;
    GcmHeapBlock* b = gfx_vram_alloc(g, size, 0x10000, location, -1);
    if (!b) return nullptr;
    *pitch = tiled_pitch;
    *height = rows;
    g->tiles[slot] = b;
    be<u32> offset;
    offset = 0;
    cellGcmAddressToOffset(b->address.get(), &offset);

    if (!depth) {
        u8 comp = aa == 1 ? 7 : aa == 2 ? 8 : 0;   // COMPMODE_C32_2X1 / C32_2X2
        if (location == 1) comp = 0;
        cellGcmSetTileInfo(u8(slot), u8(location), offset, size, tiled_pitch, comp, 0, 0);
        cellGcmBindTile(u8(slot));
        return b;
    }

    if (zcull) {
        u32 z = 0;
        while (z < 15 && g->zculls[z]) ++z;
        if (z < 15) {
            u32 w = u32(width), h = *height, aa_format = 0;
            if (aa == 1) {
                w = u32(s32(w) >> 1);
                aa_format = 3;   // CELL_GCM_SURFACE_DIAGONAL_CENTERED_2
            } else if (aa == 2) {
                w = u32(s32(w) >> 1);
                h = u32(s32(h) >> 1);
                aa_format = 5;   // CELL_GCM_SURFACE_SQUARE_ROTATED_4
            }
            g->zculls[z] = b;
            const s32 r = cellGcmBindZcull(u8(z), offset, (w + 0x3f) & ~0x3fu, (h + 0x3f) & ~0x3fu, u32(cull_start), 2,
                                           aa_format, 0, 1, 5, 0, 0xff);
            if (r != 0) core::game_log("WARNING: zCull failed, result code %d\n", r);
        }
    }

    // depth: z compression, and the tile's compression tag base
    u8 comp = 9;   // COMPMODE_Z32_SEPSTENCIL
    u32 base = 0;
    if (aa == 1) {
        base = u32(s32(size) / 0x10000);
        comp = 0xb;   // Z32_SEPSTENCIL_DIAGONAL
    } else if (aa == 2) {
        base = u32(s32(size) / 0x10000);
        comp = 0xc;   // Z32_SEPSTENCIL_ROTATED
    }
    if (location == 1) comp = 0;
    cellGcmSetTileInfo(u8(slot), u8(location), offset, size, tiled_pitch, comp, u16(base), 3);
    cellGcmBindTile(u8(slot));
    return b;
}

// @gow1 001f76e0 @gow2 00150d18  wait until the RSX is idle, unbind every zcull and the tile that hold this block, free it
void gfx_tile_free(Gfx* g, GcmHeapBlock* b) {
    gfx_wait_idle(g);
    for (u32 z = 0; z < 15; ++z) {
        if (g->zculls[z].get() == b) {
            cellGcmUnbindZcull(u8(z));
            g->zculls[z] = nullptr;
        }
    }
    for (u32 slot = 0; slot < 15; ++slot) {
        if (g->tiles[slot].get() == b) {
            cellGcmUnbindTile(u8(slot));
            gfx_vram_free(g, b);
            g->tiles[slot] = nullptr;
            return;
        }
    }
}

// @gow1 001fbfa4 @gow2 001555dc  tiled: unbind; else the heap frees the block in 3 frames
// @gow1 001fc23c @gow2 00155874  unused clone
void texture_destruct(Texture* t) {
    t->vt = &g_texture_vt;
    if (GcmHeapBlock* b = t->block.get()) {
        if (s32(u32(t->target_flags)) < 0) gfx_tile_free(g_gfx.get(), b);
        else gfx_vram_free(g_gfx.get(), b);
    }
    t->vt = &g_texture_base_vt;
}

// @gow1 001fc2d0 @gow2 00155908
void texture_destroy(Texture* t) {
    texture_destruct(t);
    mem::free_checked(t);
}

// a texture from a .ctxr file: {+8 version 1, +0x10 pixel offset, +0x14 pixel size, +0x18 CellGcmTexture};
// the pixels are copied to local memory
// @gow1 001fc894 @gow2 00155ecc
Texture* texture_load_ctxr(const u8* data, u32 /*size*/) {
    if (*reinterpret_cast<const be<u32>*>(data + 8) != 1) return nullptr;
    const u8* hdr = data + 0xc;
    auto* t = static_cast<Texture*>(mem::alloc(sizeof(Texture)));
    texture_base_construct(t, 0xffffffffu, 0, 0);
    t->vt = &g_texture_vt;
    t->target_flags = u32(t->target_flags) & 0x03ffffff;
    t->block = nullptr;
    std::memset(&t->tex, 0, sizeof(t->tex));
    t->target_flags = (u32(t->target_flags) & ~0x1c000000u) | 0x08000000u;
    std::memcpy(&t->tex, hdr + 0xc, sizeof(t->tex));
    const u32 mode = (u32(t->tex.remap) >> 8) & 3;
    if (mode <= 1) t->flags = u32(t->flags) & 0x7fffffff;
    else if (mode == 2) t->flags = u32(t->flags) | 0x80000000;
    const u32 bytes = *reinterpret_cast<const be<u32>*>(hdr + 8);
    t->block = gfx_vram_alloc(g_gfx.get(), bytes, 0x80, 0, -1);
    cellGcmAddressToOffset(t->block->address.get(), &t->tex.offset);
    t->tex.location = 0;
    std::memcpy(t->block->address.get(), data + u32(*reinterpret_cast<const be<u32>*>(hdr + 4)), bytes);
    return t;
}

// the asset manager's ctxr factory
// @gow1 001f478c @gow2 0014ddc4
void texture_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result) {
    if (!p->data || !u32(p->size)) return;
    *result = reinterpret_cast<assets::AssetObject*>(texture_load_ctxr(p->data.get(), p->size));
}

// Display name of a texture format index (-1 = invalid), for debug output.
// @gow1 001f46a8 @gow2 0014dce0
const char* texture_format_name(s32 format_index) {
    static const char* const names[] = {"Invalid", "ARGB8", "ABGR16",  "R32F", "F24X8",
                                        "DXT1",    "DXT3",  "DXT5",    "ABGR32F", "Lum8"};
    u32 i = u32(format_index + 1);
    return i <= 9 ? names[i] : "?????";
}

}  // namespace gowc::render
