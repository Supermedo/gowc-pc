// SuperMedo God of War Collection PC - decompiled GOW2: the PS2-style VU pass-list draws
// and fillers of GOW1 src/gow1/render/draw_passes_b.cpp, as GOW2 has them. None has a caller in the PS3 build.
// Differences from GOW1: the draw system's block moved (0x7f436c: +0x18 the 0x30-byte pass object, +0x1c which VU
// buffer is next, +0x20 the two buffer addresses, +0x28 the microcode table); the register cache's current index is
// a byte (0x7f0794 +0x10); a model's chunk table has a u16 count at +4 and its offsets from +8; a material keeps
// its part count as a byte at +0x40 and its parts from +0x54; a part has its flags at +0x3c and its shader at
// +0x44; the object record's UV animation record is at +0x8c; the pass's joint scale is g_model_pass +0x10.
// Each checked against the asm.
#include <cmath>

#include "gowc/game.h"
#include "gow1/engine/level_set.h"
#include "gow1/render/microcode.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "engine/render/draw_passes_shared.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f436c;      // the VU double-buffer upload's start (0x1010 once written)
extern gowc::be<gowc::u32> g_007f4384;      // a 0x30-byte object with empty methods (GOW1 0x6a24c0)
extern gowc::be<gowc::u32> g_007f4388;      // which of the two VU buffer addresses is next (GOW1 0x6a24b0)
extern gowc::be<gowc::u32> g_007f438c[2];   // the two VU buffer addresses (GOW1 0x6a24b4)
extern gowc::be<gowc::u32> g_007f4394;      // the microcode table (GOW1 0x6a24bc)
extern gowc::be<gowc::u32> g_007f07a8;      // cleared before the VU buffer upload (GOW1 0x69e1c8)
extern gowc::u8 g_007f0794[0x14];           // four register caches and the current one's index (s8 at +0x10)
extern gowc::be<gowc::u32> g_007f2e4c;      // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f2e50;      // the draw set of the view being drawn (GOW1 0x6a0ffc)
extern gowc::be<gowc::u32> g_007f2e60;      // the render server's frame scratch (GOW1 0x6a0fd8) ...
extern gowc::be<gowc::u32> g_007f2e64;      // ... and the bytes of it used this frame (GOW1 0x6a0fdc)
}

namespace gowc::engine {
void material_anim_late2(u8* mat);   // 0x2858dc (model_draw2.cpp)
}

namespace gowc::render {

namespace {

u32 word(u32 addr, u32 off) { return *ptr<be<u32>>(addr + off); }

// a draw node of a chain (0x18 bytes from the frame's node arena; GOW1 draw_passes_b.cpp DrawNode)
struct DrawNode2 {
    be<u32> next;     // 0x00
    be<u32> chunk;    // 0x04 the mesh chunk
    be<u32> source;   // 0x08 the pass's draw record
    be<u32> part;     // 0x0c the model part
    be<f32> fade;     // 0x10
    u8 lod;           // 0x14
    u8 strip;         // 0x15
    u8 second;        // 0x16
    u8 _17;
};
GOWC_SIZE(DrawNode2, 0x18);

DrawNode2* new_node2() {
    const u32 used = g_007f2e64;
    g_007f2e64 = used + 0x18;
    return ptr<DrawNode2>(used + u32(g_007f2e60));
}

// One chunk of a model linked into the pass list's table of this draw set, last part first (GOW1 link_chunk).
void link_chunk2(u8* obj, u8* model, u32 i, u32 chunk, PassListView* list, u32 blend, f32 fade, u32 lod_base,
                 u8 second) {
    u8* base = list ? reinterpret_cast<u8*>(list) + 4 : nullptr;
    const u32 mats = word(word(addr_of(obj), 0xd0), 8);
    u8* mat = ptr<u8>(word(mats, u32(*ptr<be<u16>>(chunk + 8)) * 4));
    engine::material_anim_late2(mat);
    const u32 flags = blend | u32(*reinterpret_cast<be<u16>*>(mat + 0x3c));
    u32 slot = 0, half = 0;
    if (flags & 0x8000) {
        slot = *reinterpret_cast<be<u16>*>(mat + 0x3e);
        half = slot != 0 ? 1 : 0;
    }
    const u32 set = g_007f2e50;
    const s32 parts = s8(mat[0x40]);
    auto* used = reinterpret_cast<be<u32>*>(base + (set * 8 + slot) * 4);
    const u32 table = *reinterpret_cast<be<u32>*>(base + ((set * 2 + half) << 3) + 0x44);
    const u32 chains = ((flags << 2) & 0x1fffc) + table;
    const u32 lod = lod_base + (word(chunk, 0xc) >> 1) * u32(engine::g_model_pass.stream);
    *used = u32(*used) + u32(parts);
    const u32 count = *ptr<be<u16>>(addr_of(model) + 4);
    for (s32 j = parts - 1; j >= 0; --j) {
        const u32 part = word(addr_of(mat), 0x54 + u32(j) * 4);
        if (word(part, 0x3c) & 0xe) {
            const u32 rec = word(word(addr_of(obj), 0x1c), 0x8c);
            if (rec != 0 && word(rec, 0) < u32(g_video.frame)) part_uv_animate(rec, u32(j), part);
        }
        auto* head = ptr<be<u32>>(chains + u32(j) * 4);
        const u32 next = *head;
        if (next == 0 && word(part, 0x44) != 0) engine::part_shader_hook(word(part, 0x44));
        DrawNode2* n = new_node2();
        *head = addr_of(n);
        const u8 strip = *(model + 8 + count * 4 + i * 4 + u32(j));
        n->next = next;
        n->source = u32(*reinterpret_cast<const be<u32>*>(&engine::g_model_pass.rec));
        n->part = part;
        n->strip = strip;
        n->second = second;
        n->chunk = chunk;
        n->fade = fade;
        n->lod = u8(lod);
    }
}

u32 obj_blend2(const u8* obj) {
    if (f32(*reinterpret_cast<const be<f32>*>(obj + 0xbc)) != 1.0f) return 0x8000;
    return (u64(*reinterpret_cast<const be<u64>*>(obj + 0xc0)) & 0x80000) != 0 ? 0x8000 : 0;
}

PassListView* chunk_list2(u32 chunk, f32 fade) {
    if (*ptr<be<u16>>(chunk + 2) == 0xe || fade != 1.0f) return list_a();
    return list_b();
}

}  // namespace

// ==== the VU buffer uploads

// @gow2 00292f04  the two VU buffers marked empty (GOW1 vu_buffers_mark 0x19bb60)
void vu_buffers_mark2() {
    vif::begin_dma(0x10000000);
    vif::put_word(0x01000101);   // STCYCL 1, 1
    for (int i = 0; i < 2; ++i) {
        const u32 t = 1 - u32(g_007f4388);
        g_007f4388 = t;
        vif::begin_unpack(g_007f438c[t], 0x60000000, 0);
        vif::put_word(0x80008000u);
        vif::end_unpack();
    }
    vif::end_dma();
}

// @gow2 00293008  before a pass-list draw (GOW1 vu_buffers_reset 0x19bc64)
void vu_buffers_reset2() {
    if (u32(g_007f436c) != 0x1010) {
        g_007f07a8 = 0;
        vu_upload_ref_base(0x1010, 0x1020, 0, 0);
        microcode_reload_all(ptr<MicrocodeTable>(u32(g_007f4394)));
    }
    g_007f438c[1] = 0xf6;
    g_007f4388 = 0;
    g_007f438c[0] = 0x24b;
    vu_buffers_mark2();
}

// ==== the pass-list draws

// @gow2 002bf1bc  one chain drawn twice, variants 0 and 1 (GOW1 pass_list_draw_chain 0x1a1bd4)
void pass_list_draw_chain2(PassListView* p, u32 group, u32 kind, u32 slot) {
    vu_buffers_reset2();
    const u64 first[2] = {0x3f8000000000ff00ull, 1};
    gs_regs(1, first);
    p->vt->flush(p, group, kind, slot, 0);
    const u64 second[2] = {0x3f80000000000100ull, 1};
    gs_regs(1, second);
    p->vt->flush(p, group, kind, slot, 1);
}

// @gow2 00292704  both lists' chains of slot base + extra between their GS state and its reset (GOW1
// pass_lists_draw_slot 0x19c21c)
void pass_lists_draw_slot2(void* /*draw system*/, u32 group, u32 kind, u32 base, s32 extra) {
    const u32 slot = base + u32(extra);
    if (pass_list_chain_empty(list_b(), group, slot) != 0 && pass_list_chain_empty(list_a(), group, slot) != 0)
        return;
    pass_obj_begin(ptr<void>(u32(g_007f4384)));
    const u64 state[10] = {
        u64(u32(g_video.color_fmt)) << 24 | (u64(u32(g_video.offsets[1])) | 1ull << 32), 0x4e,   // ZBUF_2
        0x50000, 0x47,                                                                       // TEST_2
        0x8000000068ull, 0x42,                                                               // ALPHA_2
        gs_frame(0xffff00ffull), 0x4c,                                                       // FRAME_1
        0, 0x46,                                                                             // COLCLAMP
    };
    gs_regs(5, state);
    pass_list_draw_chain2(list_b(), group, kind, slot);
    pass_list_draw_chain2(list_a(), group, kind, slot);
    const u64 reset[4] = {1, 0x46, gs_frame(0), 0x4c};
    gs_regs(2, reset);
    pass_obj_end(ptr<void>(u32(g_007f4384)), extra);
}

// ==== texture layers

// @gow2 00297650  the layer's registers into the current register cache, each marked dirty (GOW1 tex_layer_regs_set
// 0x19fe98; the cache index a byte)
void tex_layer_regs_set2(TexLayer* l, u32 base, u64 bits, u64 mask) {
    u32 regs_addr;
    tex_layer_state(l, &regs_addr, bits, mask);
    const s32 top = s8(g_007f0794[0x10]);
    u8* cache = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(g_007f0794 + top * 4)));
    auto set = [cache](u32 r, u64 v) {
        auto* dirty = reinterpret_cast<be<u64>*>(cache + 0x630 + (r >> 6) * 8);
        *reinterpret_cast<be<u64>*>(cache + 0x318 + r * 8) = v;
        *dirty = u64(*dirty) | 1ull << (r & 63);
    };
    const be<u64>* regs = ptr<be<u64>>(regs_addr);
    set(base + 6, regs[0]);
    set(base + 0x14, regs[1]);
    set(base + 8, regs[2]);
    if (l->next) {
        set(base + 0x34, regs[3]);
        set(base + 0x36, regs[4]);
    }
}

// ==== the pass-list fillers

// @gow2 00287848  every chunk of the model linked into the pass lists (GOW1 pass_lists_add_model 0x1915d0)
void pass_lists_add_model2(f32 fade, void* /*server*/, u8* obj, u32 lod_base, u8* model, u32 /*unused*/,
                           u8 second) {
    const u32 blend = obj_blend2(obj);
    const u32 n = *ptr<be<u16>>(addr_of(model) + 4);
    if (n == 0) return;
    for (u32 i = 0; i < n; ++i) {
        const u32 chunk = addr_of(model) + word(addr_of(model), 8 + i * 4);
        link_chunk2(obj, model, i, chunk, chunk_list2(chunk, fade), blend, fade, lod_base, second);
    }
}

// @gow2 0028836c  the chunks whose bounding spheres are in the view (GOW1 pass_lists_add_model_culled 0x192a40)
void pass_lists_add_model_culled2(f32 fade, void* /*server*/, u8* obj, u32 lod_base, u8* model, u32 /*unused*/,
                                  const be<f32>* m) {
    const u32 blend = obj_blend2(obj);
    const u32 n = *ptr<be<u16>>(addr_of(model) + 4);
    if (n == 0) return;
    const u8* view = ptr<u8>(u32(g_007f2e4c));
    auto vf = [view](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(view + off)); };
    const be<f32>* spheres = ptr<be<f32>>(addr_of(model) + 8 + n * 4 + n * 4);
    for (u32 i = 0; i < n; ++i) {
        const f32 x = spheres[i * 4], y = spheres[i * 4 + 1], z = spheres[i * 4 + 2];
        const f32 r = f32(spheres[i * 4 + 3]) * f32(engine::g_model_pass.scale);
        const f32 depth = std::fmaf(m[10], z, std::fmaf(m[2], x, f32(m[6]) * y)) + f32(m[14]);
        if (depth - r >= vf(0x388)) continue;
        if (depth + r <= vf(0x38c)) continue;
        const f32 sx = std::fabs((f32(m[12]) + std::fmaf(m[8], z, std::fmaf(m[0], x, f32(m[4]) * y))) * vf(0x2c0)) - r;
        if (depth * vf(0x2c8) <= sx) continue;
        const f32 sy = std::fabs((std::fmaf(m[9], z, std::fmaf(m[1], x, f32(m[5]) * y)) + f32(m[13])) * vf(0x2d4)) - r;
        if (depth * vf(0x2d8) <= sy) continue;
        const u32 chunk = addr_of(model) + word(addr_of(model), 8 + i * 4);
        link_chunk2(obj, model, i, chunk, chunk_list2(chunk, fade), blend, fade, lod_base, 1);
    }
}

}  // namespace gowc::render
