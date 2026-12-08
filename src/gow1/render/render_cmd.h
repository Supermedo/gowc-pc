// SuperMedo God of War Collection PC - decompiled GOW1: render commands, the small objects the draw system
// keeps in its rings ([group][slot], by priority) and applies for each view whose bits they share.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct View;
struct DrawSystem;

struct RenderCmd;
struct RenderCmdVt {
    void (*dtor)(RenderCmd* self);              // 0x00
    void (*destroy)(RenderCmd* self);           // 0x04
    void (*apply)(RenderCmd* self, View* view); // 0x08 (the base does nothing)
    u32 (*pending)(RenderCmd* self);            // 0x0c
};

struct RenderCmd {
    bep<const RenderCmdVt> vt;   // 0x00
    bep<RenderCmd> next;         // 0x04 (the ring link)
    bep<RenderCmd> prev;         // 0x08
    be<u32> mask;                // 0x0c the view bits it runs for
    be<u32> flags;               // 0x10 bit 0: active, bit 1: pending (1 or 3 when made)
    be<s32> priority;            // 0x14 set when linked
};
GOWC_SIZE(RenderCmd, 0x18);

struct RenderStateCmd : RenderCmd {
    be<u64> _18;          // 0x18
    be<u32> _20;          // 0x20
    be<u32> _24;          // 0x24
    be<u32> keep_color;   // 0x28 0: the clear takes the colour
    be<u32> keep_depth;   // 0x2c 0: the clear takes depth
};
GOWC_SIZE(RenderStateCmd, 0x30);

extern const RenderCmdVt g_render_cmd_vt;   // 0x4d1f20 the base table
u32 render_cmd_pending(RenderCmd* c);       // 0x356bf4
void render_cmd_dtor(RenderCmd* c);         // 0x356cfc (the table is the base again)
void render_cmd_destroy(RenderCmd* c);      // 0x356ccc (and freed)
void render_cmd_apply_nop(RenderCmd* c, View* view);   // 0x356bf0

void render_state_cmd_construct(RenderStateCmd* c, u32 mask, u32 a, u32 b, u32 keep_color, u64 e, u32 keep_depth);   // 0x1425e0
void render_value_cmd_construct(RenderCmd* c, u32 mask);                                                     // 0x142580
void draw_link(DrawSystem* s, u32 group, u32 slot, s32 priority, RenderCmd* c);                             // 0x19abec
// the light target's fog layer (draw_system.cpp)
void fog_layer_draw(void* texture, u32 layered, s32 mode, const be<f32>* u, const be<f32>* v,
                    const be<f32>* layers, const void* light_set);                                            // 0x151c84
void draw_unlink(DrawSystem* s, u32 group, u32 slot, RenderCmd* c);                                         // 0x19ac7c
void frame_tables_construct(u8* t);   // 0x1e5554 (draw_cmds.cpp)
void empty_construct(void*);          // 0x1d8438

}  // namespace gowc::render
