// SuperMedo God of War Collection PC - GOW2's flash player state (GOW1 src/gow1/engine/flash_player.h FlashPlayer).
// GOW2's player is 0xcbc bytes: one identity matrix instead of three, no view packet word, and 0x10 bytes (not 8)
// before its last two words. Field names follow GOW1's where the constructor (0x27095c) sets the same values in the
// same order; the flash instance itself (FlashInst, 0xf0 bytes) has GOW1's layout.
#pragma once

#include "gow1/engine/flash_player.h"

namespace gowc::engine {

struct FlashPlayer2 {
    Mat4 m0;                       // 0x000 identity
    be<u16> cx[4];                 // 0x040 colour transform multipliers (8.8, 0x100 = 1)
    u8 stack[0xc08];               // 0x048 the action interpreter's values (GOW1 FlashStack +0xc8, the same size)
    bep<u8> movie;                 // 0xc50 the movie (the instance's definition, flp_load2.cpp FlpMovie2)
    bep<void> root;                // 0xc54 the movie's root sprite
    bep<void> actions;             // 0xc58 the frame actions queued this update
    bep<void> actions_tail;        // 0xc5c
    bep<void> sources;             // 0xc60 the variable sources (flash_player_set_source2)
    bep<Obj> model;                // 0xc64 the class 15 model the movie is drawn on (null: none)
    bep<void> view;                // 0xc68 the view it is drawn in
    be<u32> start_ms;              // 0xc6c the clock (586 * 512 PS2 cycles) at construction
    be<u32> _c70;                  // 0xc70 (GOW1 _cf4)
    be<u32> _c74;                  // 0xc74 (GOW1 _cf8)
    be<u32> same_frame;            // 0xc78
    be<u32> redraw;                // 0xc7c
    be<s32> frame;                 // 0xc80 -1
    be<u32> ticks;                 // 0xc84
    be<s32> start;                 // 0xc88 -1
    be<u32> pad[2];                // 0xc8c
    be<u32> pressed0, released0;   // 0xc94
    be<u32> pressed1, released1;   // 0xc9c
    u8 _ca4[0x10];                 // 0xca4 (not set by the constructor)
    be<u32> _cb4;                  // 0xcb4 (GOW1 _d30)
    be<u32> _cb8;                  // 0xcb8 2 (GOW1 _d34)
};
GOWC_OFFSET(FlashPlayer2, movie, 0xc50);
GOWC_OFFSET(FlashPlayer2, model, 0xc64);
GOWC_OFFSET(FlashPlayer2, start_ms, 0xc6c);
GOWC_OFFSET(FlashPlayer2, _cb8, 0xcb8);
GOWC_SIZE(FlashPlayer2, 0xcbc);

void* flash_alloc2(u32 size);                // 0x270f3c (flash_display2.cpp)
void flash_free2(void* p);                  // 0x270ce8
u32 sprite_of2(u32 o);                      // 0x26c4cc
void flash_run_action2(u32 code, u32 obj);  // 0x26af18 (flash_actions2.cpp)
f32 value_float2(u32 type, const void* v);  // 0x268fa4
s32 value_bool2(u32 type, const void* v);   // 0x26ac14
s32 get_variable2(u32 s, const char* name, u32* type, const void** val);   // 0x26a9a8 (flash_actions2.cpp)
s32 set_variable2(u32 s, const char* name, u32 type, const void* v);       // 0x26a808
u32 sprite_new2(u32 parent, u32 name, u32 def, u32 p);   // a sprite instance (flash_display2.cpp)
s32 flash_inst_remove_sprite2(u32 inst, u32 s);            // 0x270e70 (flash_display2.cpp)
u32 flash_inst_add_sprite2(u32 inst, u32 def);             // 0x2776a4 (flash_display2.cpp)
void edit_release2(u32 o);                               // 0x26c83c an edit text's glyph objects released
void place_matrix2(Mat4* out, u32 rec, const Mat4* m);   // 0x26c160
void flash_shape_draw2(u32 shape, u32 parent, u32 depth, const Mat4* m, const be<u16>* cx, s32 list, u32 extra);
void flash_sprite_update2(u32 def, u32 s, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag);   // 0x27024c
u32 flash_sprite_find2(u32 player, const char* name, u32 sprite);   // 0x276290 (flash_player2.cpp)
void text_update2(u32 def, u32 o, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag);   // 0x26df3c (flash_text2.cpp)
void edit_update2(u32 def, u32 o, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag);   // 0x26e720

inline FlashPlayer2* player2(FlashInst* f) { return reinterpret_cast<FlashPlayer2*>(f->player.get()); }

}  // namespace gowc::engine
