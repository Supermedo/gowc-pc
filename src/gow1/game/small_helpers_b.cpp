// SuperMedo God of War Collection PC - decompiled GOW1: small helpers that nothing in
// GOW1 calls, from several A areas (script handlers, the level queue, the player, the loading screen, the
// class 26 sounds, the sound settings, the frame counter).
#include "gow1/game/level_system.h"

extern "C" {
extern gowc::u8 g_0053aaa4[0x294];          // the player's state (0x53a710 + 0x394, player.cpp)
extern gowc::u8 g_006cfe0c[0x194];          // the sound settings (level_sets.cpp)
extern gowc::be<gowc::s32> g_006d0a1c;      // the vertical-blank count (counted up by the PS3's handler)
extern gowc::be<gowc::u32> g_0052b75c;      // 0: a wait that is already late still waits one blank
}

namespace gowc::game {

namespace {
// the blank count read / written through a volatile word (the PS3's handler changes it)
s32 blanks_now() { return s32(__builtin_bswap32(*reinterpret_cast<volatile u32*>(&g_006d0a1c))); }
void blanks_reset() { *reinterpret_cast<volatile u32*>(&g_006d0a1c) = 0u; }
}  // namespace

struct PlayerCtl;
u32 player_item_level(PlayerCtl* p, u32 item);   // player.cpp 0x716b0

// @gow1 00015e28 @gow2-twin 00015278  a name's hash: h = h * 127 + c over its (signed) characters
s32 name_hash_127(const char* s) {
    s32 h = 0;
    for (; *s != 0; s++) h = h * 127 + s32(s8(*s));
    return h;
}

// @gow1 00015e60  a level script object's word +0xf8
s32 level_script_obj_f8(const u8* o) { return s32(*reinterpret_cast<const be<s32>*>(o + 0xf8)); }
// @gow1 00015e6c  ... and +0xfc
s32 level_script_obj_fc(const u8* o) { return s32(*reinterpret_cast<const be<s32>*>(o + 0xfc)); }

// @gow1 00034eb8 @gow2-twin 0003dc84  bit `bit` of the word at +8 cleared
void flags8_clear_bit(u8* o, u32 bit) {
    auto* w = reinterpret_cast<be<u32>*>(o + 8);
    const u32 mask = ~(1u << (bit & 31));   // (rotlw of -2)
    *w = u32(*w) & mask;
}

// @gow1 000351b4  the level queue paused (level_queue_resume 0x351c4 lets it run again)
void level_queue_pause() { g_level_system.paused = 1; }

// @gow1 00071740  the level of the magic the player has selected (the state's +0x7e, stats +0x412)
u32 player_selected_magic_level(PlayerCtl* p) { return player_item_level(p, g_0053aaa4[0x412 - 0x394]); }

// @gow1 000a227c @gow2-twin 000b34ec  waits until `blanks` more vertical blanks have passed
void wait_blanks(s32 blanks) {
    const s32 until = blanks_now() + blanks;
    while (until > blanks_now()) {
    }
}

// @gow1 000ddd64 @gow2-twin 000f76cc @gow2-twin 000f8254 @gow2-twin 000f8d0c @gow2-twin 000f9028 @gow2-twin 000f94f4 @gow2-twin 000f99c0 @gow2-twin 000f9eb4 @gow2-twin 000fa560 @gow2-twin 000fa954 @gow2-twin 000fae20 @gow2-twin 0020c0e0 @gow2-twin 00393368 @gow2-twin 003b6fa8  the empty name (0x4804d8)
const char* empty_name() { return ""; }

// @gow1 001bd500  waits for blank count `target` (-1: the next one); already past it, one more blank unless
// 0x52b75c is set. The count starts again from 0.
void wait_blank_count(s32 target) {
    if (target == -1) target = blanks_now() + 1;
    if (target > blanks_now()) {
        while (target > blanks_now()) {
        }
    } else if (u32(g_0052b75c) == 0) {
        const s32 next = blanks_now() + 1;
        while (next > blanks_now()) {
        }
    }
    blanks_reset();
}

}  // namespace gowc::game

namespace gowc::engine {

// @gow1 001aebd0  a class-26 sound's word +0xa4
void c26_obj_set_a4(u8* o, u32 v) { *reinterpret_cast<be<u32>*>(o + 0xa4) = v; }

// @gow1 001aec1c  half `half` (0 low, 1 high) of a class-26 sound's +0xa4 (like c26_obj_set_send on +0xa0)
void c26_obj_set_a4_half(u8* o, u32 value, u32 half) {
    const u32 shift = half << 4;
    auto* w = reinterpret_cast<be<u32>*>(o + 0xa4);
    *w = (u32(*w) & (0xffff0000u >> shift)) | (value << shift);
}

// @gow1 001b2748  a sound object's word +0x28
s32 sound_obj_28(const u8* o) { return s32(*reinterpret_cast<const be<s32>*>(o + 0x28)); }

// @gow1 001b29ec  the sound settings' word +0x1c + 4 * index (after the category volumes)
void sound_settings_word_set(u32 value, s32 index) {
    *reinterpret_cast<be<u32>*>(g_006cfe0c + 0x1c + 4 * index) = value;
}

}  // namespace gowc::engine

#include "gow1/engine/heap_array.h"

extern "C" gowc::bep<void> g_00539640;   // the group list (game_systems.cpp)

namespace gowc::game {

void group_list_dtor(engine::HeapArray* a);   // game_systems.cpp 0x34e99c
void level_deactivate(engine::ObjClass* level);   // level_queue.cpp 0x35384

// @gow1 0002c404 @gow1 0002c4b8  the group list's object destroyed in place (its vector at +4: storage freed)
void systems_list_destruct(void* self) { group_list_dtor(reinterpret_cast<engine::HeapArray*>(static_cast<u8*>(self) + 4)); }

// @gow1 0002c45c  the group list (0x539640) destroyed and freed
void systems_list_free() {
    if (void* o = g_00539640.get()) {
        systems_list_destruct(o);
        mem::free_checked(o);
        g_00539640 = nullptr;
    }
}

// @gow1 000370e8  slot `slot`'s level, when active: the slot left, the level made inactive, the materials
// told the records are in
void level_slot_drop(s32 slot) {
    engine::ObjClass* l = g_level_system.levels[slot]->level.get();
    if (!(u16(l->hdr.state) & 4)) return;
    level_slot_leave(slot);
    level_deactivate(l);
    level_materials_ready();
}

}  // namespace gowc::game
