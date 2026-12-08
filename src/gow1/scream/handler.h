// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, handlers (0x3db4d8..0x3dd788).
//
// The handler pools and the active-handler list, handler types, effects, the debug print hooks, pausing /
// continuing / stopping handlers and the per-tick handler update. The hubs every part of the core calls
// (vprint, print, debug_print, get_handler, get_handler_type, next_voice, get_tick) are declared in scream.h.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

// what a handler type's play callback (HandlerType::play) looks like
using PlayFunc = u32(SFXBlock* b, s32 index, s32 vol, s32 pan, s16 pm, s16 pb);

void set_print_func(void (*func)(const char*));   // 0x3db4d8 null: back to print_default
void set_grain_debug(s32 on);                       // 0x3db500
s32 get_grain_debug();                              // 0x3db510
void print_default(const char* text);               // 0x3db648 initial g_print_func
void init_handler_pool(Handler* pool, s32 count, u32 kind, s32 stride);   // 0x3db670
s32 run_effects(Effect* e, Handler* h);             // 0x3db760 1: an effect asked to stop the handler
void free_effects(Effect* e);                       // 0x3db848 e and every effect after it
Effect* find_effect(Handler* h, u32 mask);          // 0x3db890
Effect* alloc_effect();                             // 0x3db8c8
void add_effect(Handler* h, Effect* e);             // 0x3db938
void init_handler_types();                          // 0x3db968
void init_handler_system();                         // 0x3db9e8
PlayFunc* find_play_func(u32 type_id);              // 0x3dba50
HandlerType* find_handler_type(u32 type_id);        // 0x3dbaa0
f32 stream_group_gain(s32 group);                          // 0x3dbb08 volume group's gain (1.0 above group 30)
void update_streams();                              // 0x3dbbc0
void dump_handle_info(Handler* h);                  // 0x3dbd48 (the sound fields are read for any kind)
void print_handler(Handler* h, u32 what);           // 0x3dbed0 what: 1 = sounds, 2 = streams
void print_active_handlers(u32 what);               // 0x3dc1d0
void unregister_handler_type(HandlerType* t);       // 0x3dc268
void register_handler_type(HandlerType* t);         // 0x3dc2f8
void remove_effect(Handler* h, Effect* e);          // 0x3dc3c0
void remove_effect_by_mask(Handler* h, u32 mask);   // 0x3dc470
void activate_handler(Handler* h);                  // 0x3dc4c8 sets the active bit, appends to the active list
Handler* alloc_handler_in(void* pool, s32 first, s32 end, u32 kind, s32 stride, u32 data);   // 0x3dc580
Handler* alloc_handler(void* pool, s32 count, u32 kind, s32 stride, u32 data);              // 0x3dc6e0
void stop_groups(u32 group_mask);                   // 0x3dc820
void continue_handler(Handler* h, s32 children);    // 0x3dc8c0
void continue_groups(u32 group_mask);               // 0x3dc9b0
void pause_handler(Handler* h, s32 children);       // 0x3dca68
void pause_groups(u32 group_mask);                  // 0x3dcb50
void attach_child(Handler* parent, u32 child_handle);   // 0x3dcd28
void free_handler(Handler* h, s32 children);        // 0x3dce00
void stop_handler(Handler* h, s32 children, s32 immediate, s32 c);   // 0x3dd0a0
void update_handlers();                             // 0x3dd328 once per tick
s32 stop_child_with_data(Handler* parent, u32 data);   // 0x3dd480
void stop_all_handlers();                           // 0x3dd548 waits until the active list is empty
void stop_handle(u32 handle, s32 children, s32 immediate, s32 c);   // 0x3dd658
void stop_sounds_of(u32 data, s32 immediate, s32 c);   // 0x3dd6d8 every active handler whose data is `data`
void set_tick(s32 tick);                            // 0x3dd778

}  // namespace gowc::snd
