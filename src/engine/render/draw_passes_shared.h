// SuperMedo God of War Collection PC - the draw system's pass-list views, texture layers and VU upload helpers that
// GOW1 and GOW2 share (split from src/gow1/render/draw_passes_b.cpp, which keeps the GOW1-only parts).
#pragma once
#include "gowc/types.h"
#include "gow1/render/gs_texture.h"
#include "gow1/render/material.h"

namespace gowc::engine {
void part_shader_hook(u32 shader);   // 0x19fac8 (empty; GOW2 0x2973e8)
}

namespace gowc::render {

// a pass list (draw_system.cpp's PassList): the slot words of each group, then 2 x 2 tables
struct PassTable {
    be<u32> capacity;   // 0x400
    be<u32> words;      // the chains, one word each
};
struct PassListView;
struct PassListViewVt {
    void (*nop)(PassListView* self);                                              // 0x00
    void (*note)(PassListView* self, u32 group, u32 kind, u32 row, u32 unused);   // 0x04 (empty)
    void (*clear)(PassListView* self, u32 group, u32 half);                       // 0x08
    void (*reset)(PassListView* self);                                            // 0x0c
    void (*flush)(PassListView* self, u32 group, u32 kind, u32 slot, u32 variant);   // 0x10
};
struct PassListView {
    bep<const PassListViewVt> vt;   // 0x00
    be<u32> used[2][8];             // 0x04 the parts linked per group and material slot
    PassTable tables[2][2];         // 0x44 [group][half]
};
GOWC_OFFSET(PassListView, tables, 0x44);
GOWC_SIZE(PassListView, 0x64);

// ==== texture layers: a part's texture chain ({+0x10 texture, +0x14 CLUT, +0x18 the next mip level})
struct TexLayer {
    u8 _00[0x10];
    bep<GsTexture> texture;   // 0x10
    bep<GsTexture> clut;      // 0x14
    bep<TexLayer> next;       // 0x18 the next mip level
    u8 _1c[4];
    be<u64> mode;             // 0x20 bits the caller keeps (with its mask)
    be<u64> mode_default;     // 0x28
    be<u64> regs[5];          // 0x30 the layer's own register values
    be<u32> lod_k;            // 0x58 TEX1's K
    u8 _5c[4];
    be<s32> stamp;            // 0x60
    be<s32> upload_stamp;     // 0x64 the texture's upload count last seen
    be<s32> clut_stamp;       // 0x68 the CLUT's
    be<s32> used_stamp;       // 0x6c follows stamp when the layer is used
};
GOWC_OFFSET(TexLayer, regs, 0x30);
GOWC_OFFSET(TexLayer, used_stamp, 0x6c);

void vu_upload_ref(u32 from, u32 to);                                   // 0x19ada8
void vu_upload_ref_base(u32 from, u32 to, u32 base, u32 offset);        // 0x19ae0c
void pass_obj_begin(void*);                                             // 0x1d843c
void pass_obj_end(void*, s32);                                          // 0x1d8440
void pass_list_hook_parts(PassListView* p, u32 group, u32 kind);        // 0x1a12d8
u32 pass_list_chain_empty(PassListView* p, u32 group, u32 slot);        // 0x1a13ec
void pass_run(void* system, u32 group, s32* kind, s32 pass, s32* from, s32* to);   // 0x1a142c
void draw_empty_slot();                                                 // 0x19fac0 ...
void tex_layer_gs(TexLayer* l, MaterialLayer* ml, u64 mode, u8* regs);  // 0x19fad8
u64 tex_layer_state(TexLayer* l, u32* regs, u64 bits, u64 mask);        // 0x19fe14
void tex_layer_touch(TexLayer* l);                                      // 0x19fe7c
void part_uv_animate(u32 rec, u32 index, u32 part);                     // 0x18e1a4

// the two pass lists (0x6a249c, 0x6a24a0); the frame buffer's GS FRAME register (mask in the top word); a DMA CNT
// packet of `n` A+D register writes (draw_passes_shared.cpp)
PassListView* list_a();
PassListView* list_b();
u64 gs_frame(u64 mask);
void gs_regs(u32 n, const u64* pairs);
void pass_lists_group1(void* draw_system, u32, u32 masked, u32 hooks);   // 0x19bcdc

}  // namespace gowc::render
