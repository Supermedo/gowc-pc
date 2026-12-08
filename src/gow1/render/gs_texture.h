// SuperMedo God of War Collection PC - decompiled GOW1: the PS2-style texture the texture server pools (0x58
// bytes). Its pixels stay in the PS2 upload form: per frame a GIF IMAGE tag and the frame's bytes, ready to
// send to GS memory; the GS layout (PSM, TBW, block table) is worked out at construction.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

// the level-data definition (fields 1..5 byte-swapped by the server's load, 0x1843b4)
struct GsTextureDef {
    be<u32> id;        // 0x00
    be<u32> w;         // 0x04
    be<u32> h;         // 0x08 all frames, stacked
    be<u32> flags;     // 0x0c 2: alpha only (PSMT8 into PSMT8H)
    be<u32> bpp;       // 0x10 4, 8, 16, 24 or 32 (low byte)
    be<u32> frames;    // 0x14
    // 0x18 pixels, frame after frame
};

enum : u8 {
    kGsTexAlpha = 0x01,     // the def's flag 2
    kGsTexInVram = 0x02,
    kGsTexOwnsData = 0x04,
    kGsTexHeapTop = 0x08,   // data from the top of the heap (PSMT8H), kept when released softly
};

struct GsTexture {
    be<u32> id;                // 0x00 as ObjHdr
    be<u16> state;             // 0x04 0x20
    be<u16> slot;              // 0x06
    be<u32> next, prev;        // 0x08
    be<u16> upload_w;          // 0x10 the size it is sent as (8-bit: half width and height as 32-bit)
    be<u16> upload_h;          // 0x12
    be<u16> w;                 // 0x14
    be<u16> h;                 // 0x16
    be<u16> upload_frame_h;    // 0x18
    be<u16> frame_h;           // 0x1a
    be<u16> frames;            // 0x1c
    be<u16> upload_psm;        // 0x1e
    be<u16> psm;               // 0x20
    be<u16> frame;             // 0x22 the frame to show
    be<u16> sent_frame;        // 0x24 the frame in VRAM
    be<u16> block_table;       // 0x26 its GsBlockTable (0x6a0958 grid)
    u8 log2_w;                 // 0x28 bits of w - 1 (1 for w = 1)
    u8 log2_h;                 // 0x29 of the frame height
    u8 bpp;                    // 0x2a
    u8 upload_tbw;             // 0x2b
    u8 tbw;                    // 0x2c buffer width, 64-pixel units
    u8 _2d;
    be<u16> row_bytes;         // 0x2e
    u8 flags;                  // 0x30 kGsTex*
    u8 _31;                    // 0x31 0xff
    u8 _32[2];
    be<u32> _34;               // 0x34
    bep<u8> data;              // 0x38 frames: GIF tag + pixels
    be<u32> _3c;               // 0x3c
    be<u16> _40, _42;          // 0x40
    bep<u8> vram;              // 0x44 its VRAM slot (slot +4: the owner)
    be<u32> _48, _4c;
    be<u32> uploads;           // 0x50 frames sent
    be<u32> _54;
};
GOWC_SIZE(GsTexture, 0x58);

void gif_tag(be<u32>* p, u32 regs_hi, u32 regs_lo, u32 nreg, u32 flg, u32 prim, u32 pre, u32 eop,
             u32 nloop);                                       // 0x1df830
void gs_texture_construct(GsTexture* t, const GsTextureDef* def);   // 0x1e0938 / 0x1e00cc
void gs_texture_release(GsTexture* t, s32 force, s32 all);     // 0x1df9a4 gives up its VRAM slot
void gs_texture_dtor(GsTexture* t);                            // 0x1dfcc4
void gs_begin_image_transfer(u32 dbp, u32 dbw, u32 dpsm, u32 w, u32 h);   // 0x1dfa60
void gs_texture_send_frame(GsTexture* t);                      // 0x1dfdbc
s32 gs_texture_upload(GsTexture* t);                           // 0x1dffd4
void gs_texture_upload_immediate(GsTexture* t);                // 0x1e05b4
void gs_finish_packet();                                       // 0x1dd348 (vif_packet.cpp)

// the VRAM slot pool (0x94+ bytes): four 256-bit maps at +0x00 / +0x20 / +0x40 / +0x60, slot count +0x80,
// capacity +0x84, the 12-byte slots +0x88 {s16 block, u16 index, owner, pool}, slot w / h / psm +0x8c
void vram_pool_construct(u8* pool, u32 count, s16 w, s16 h, u16 psm, u32 capacity);   // 0x1e0fdc
void vram_pool_reset(u8* pool);                                // 0x1e1398
u8* vram_pool_take(u8* pool, GsTexture* t);                    // 0x1e1508
void vram_pool_destruct(u8* pool);                             // 0x1e1248
void gs_texture_unmake_psmt8h(GsTexture* t);                   // 0x1e0838 back from PSMT8H to PSMT8

// the texture server's VRAM rebuild (texture_server.cpp)
u8* vram_slot_place(GsTexture* t, be<s32>* end);               // 0x185d64
void vram_pool_release(u8* pool, u8* slot);                    // 0x1e0f64

// the texture VRAM ring (gs_vram_ring.cpp)
void vram_ring_remove(GsTexture* t, void* slot);               // 0x184100
u32 vram_ring_insert(GsTexture* t);                            // 0x184178 the first block
u8* vram_slot_take(GsTexture* t);                              // 0x184900 a slot (pool or ring)
void vram_slot_touch(GsTexture* t);                            // 0x185e9c used this frame
void vram_slot_free(u8* slot);                                 // 0x185ed0

}  // namespace gowc::render
