// SuperMedo God of War Collection PC - decompiled GOW1: the draw state of a game model instance (see
// model_instance.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/render/model_file.h"
#include "sdk/ps3std/vector.h"

namespace gowc::render {

// one of a draw slot's three layers (0x60 bytes; engine/model_draw.cpp's model_obj_materials fills them)
struct ModelDrawLayer {
    be<u32> _00;          // 0x00 the layer's mask bits 0x500000 (never set by the constructor)
    be<u32> _04;          // 0x04 the layer's texture object's +0x70 (0: none)
    be<u32> _08[12];      // 0x08 LayerParams: colour[4], _10[4] / 128, _20, _24, _28, alpha (floats)
    be<u32> _38;          // 0x38 the blend mode from the mask's top byte (0..3)
    be<f32> axis_x[3];    // 0x3c (1, 0, 0) the texture transform's rows
    be<f32> axis_y[3];    // 0x48 (0, 1, 0)
    be<s32> _54;          // 0x54 -1; the log2 of the mask's bits 32..36 (0: none)
    be<u32> _58;          // 0x58 the object's +0x11c (a float) with a texture
    u8 _5c, _5d;          // 0x5c state bits; 1: opaque
    u8 _pad[2];
};
GOWC_SIZE(ModelDrawLayer, 0x60);

// a draw slot (0x130 bytes; copies take 0x12e)
struct ModelDrawSlot {
    be<u32> kind;                 // 0x00 2
    be<u32> _04, _08;             // 0x04
    ModelDrawLayer layers[3];     // 0x0c
    u8 _12c, _12d;                // 0x12c
    u8 _pad[2];
};
GOWC_SIZE(ModelDrawSlot, 0x130);

struct ModelDrawState {
    ps3std::vector<ModelDrawSlot> slots;   // 0x00 (allocator word, first, last, end)
    be<u32> cells;                         // 0x10 the grid's mesh count
    be<u32> handles[1];                    // 0x14 [cells] render-node handles, -1 for none
};

// a slot set from up to three layers made by the material pass: kind = the first layer's _54
void model_draw_slot_set(ModelDrawSlot* s, const ModelDrawLayer* layers, s32 n, u32 _04, u8 _12c);   // 0x21f778
void model_draw_slot_set_one(ModelDrawSlot* s, const ModelDrawLayer* layer, u32 _04);   // 0x21f704 _12c = 1

// instance: its model; first/end: the grid's x range that gets nodes; slots: draw slots to make
ModelDrawState* model_draw_state_new(GameModelInstance* inst, s32 first, s32 end, u32 slots);   // 0x220a68
void model_draw_state_free(ModelDrawState* st);   // 0x21f9e4

}  // namespace gowc::render
