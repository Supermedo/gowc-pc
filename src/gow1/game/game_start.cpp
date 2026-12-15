// SuperMedo God of War Collection PC - decompiled GOW1: the tail of game_init (0xa42ec) after the level
// system: the time-scale handle (0xca63c), the camera handle (0xb5568), the page stack (0xa2fb8), the button
// prompts (0xa2f64) and the small helpers they share.
#include <cstdio>
#include <cstdlib>
#include "gow1/engine/flash_player.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/game/sub_track.h"
#include "gow1/game/c4_handle.h"
#include "gow1/game/game_object.h"
#include "gow1/mem/heap.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/level_system.h"
#include "gow1/harness/harness_gow1.h"
#include "sdk/libc.h"
#include <cstring>

// the creatures' script commands (foe/combat_scripts.cpp)
namespace gowc::engine { struct C4Obj; }
namespace gowc::foe {
void scr_left_right_aim(engine::C4Obj* o);   // 0xd47f0
void scr_left_aim(engine::C4Obj* o);         // 0xd4788
void scr_right_aim(engine::C4Obj* o);        // 0xd4720
void scr_sound(engine::C4Obj* o);            // 0xd4160
void scr_no_shadow(engine::C4Obj* o);        // 0xd400c
void scr_no_player_bars(engine::C4Obj* o);   // 0xd4294
}

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;  // the player object (player.cpp): +4 its creature
// not decompiled yet
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time
extern gowc::be<gowc::f32> g_0052b758;   // the game's time scale
extern gowc::be<gowc::u32> g_00563984;   // the current level
extern gowc::u8 g_00505050[0x10];         // the difficulty (globgame_vars.cpp)
extern gowc::be<gowc::u32> g_0053b124;    // nonzero: the restore is a loaded save's (game_flow.cpp)
extern gowc::be<gowc::u32> g_0053b128;    // game_flow.cpp
}
namespace gowc::flash {   // flash/flash_inst_ops.cpp
u32 inst_remove_sprite(engine::FlashInst* f, engine::FlashSprite* s);   // 0x17b90c
engine::FlashSprite* inst_add_sprite(engine::FlashInst* f, const char* name);   // 0x18116c
engine::FlashInst* record_start(u8* rec);   // 0x181e44
}


namespace gowc::game {

// ---------------------------------------------------------------------------------------------------------

// @gow1-inline 0015be1c  (each caller inlines the create/free/activate sequence)
engine::ObjHdr* c4_handle_spawn(u16 a, void* cb) {
    C4HandleDef def;
    c4_handle_def_init(&def, a, 0, 0, 0, cb, nullptr, nullptr, 0, 0);
    engine::ObjClass* c4 = g_006cffd0[4];
    engine::ObjHdr* o = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    if (def.buf) mem::free_checked(def.buf.get());
    engine::ObjClass* m = engine::obj_class_of(o);
    m->vt->activate(m, o);
    return o;
}

// frame_register_current (0x1bd904): src/engine/engine/frame_registry.cpp

// ---------------------------------------------------------------------------------------------------------
// the time scale: a timed slow-down (scale, for `timer` seconds), applied by a class-4 handle every frame

struct TimeScale {
    be<f32> scale;                  // 0x560a1c
    be<f32> timer;                  // 0x560a20
    be<u32> _08;                    // 0x560a24
    bep<engine::ObjHdr> handle;     // 0x560a28
};
GOWC_SIZE(TimeScale, 0x10);
TimeScale g_time_scale = {1.0f, 0.0f, 0u, nullptr};   // @gow1 00560a1c

// @gow1 000cac78  the handle's callback: counts the timer down and sets the game's time scale
void time_scale_update() {
    if (f32(g_time_scale.timer) > 0.0f) {
        g_time_scale.timer = f32(g_time_scale.timer) - f32(g_0052b74c);
        if (f32(g_time_scale.scale) < 0.001f) g_time_scale.scale = 0.001f;
        g_0052b758 = f32(g_time_scale.scale);
    } else {
        g_0052b758 = 1.0f;
    }
    sub_track_update();
    engine::level_collide_pairs(ptr<engine::ObjClass>(u32(g_00563984)));
}

// @gow1 000d3c8c  the aim / sound / shadow script types
void aim_script_types_init() {
    void* frame = engine::current_frame();
    engine::frame_register(frame, "SCR_LeftRightAim", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_left_right_aim));
    engine::frame_register(frame, "SCR_LeftAim", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_left_aim));
    engine::frame_register(frame, "SCR_RightAim", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_right_aim));
    engine::frame_register(frame, "SCR_Sound", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_sound));
    engine::frame_register(frame, "SCR_NoShadow", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_no_shadow));
    engine::frame_register(frame, "SCR_NoPlayerBars", bfn<void(engine::C4Obj*)>::to_addr(foe::scr_no_player_bars));
}

// @gow1 000ca63c
void time_scale_init() {
    g_time_scale.scale = 1.0f;
    g_time_scale._08 = 0;
    g_time_scale.timer = 0.0f;
    g_time_scale.handle = c4_handle_spawn(0x1000, reinterpret_cast<void*>(time_scale_update));
    aim_script_types_init();
}

void feedback_handle_setup(engine::ObjHdr* o);   // 0x35e38c force_feedback.cpp

// @gow1 000b5568  the force feedback / camera shake class-4 handle (order 1000, before the 0x1000 ones)
void camera_handle_init() { c4_handle_spawn(1000, reinterpret_cast<void*>(feedback_handle_setup)); }


// ---------------------------------------------------------------------------------------------------------
// the save stream (0xb6060-0xb6c7c): bytes go through a 0x800-byte buffer to/from a save image, or (while a
// store slot is current) into/out of that slot of a 64 KB store that keeps the visited levels' state. The
// slots are packed: rewriting one moves the later ones down.

struct StreamSlot {
    bep<u8> start;           // 0x00 in the store
    bep<u8> cursor;          // 0x04
    be<u32> size;            // 0x08
};
GOWC_SIZE(StreamSlot, 0x0c);

struct SaveStream {
    bep<u8> end;             // 0x000 (0x53b660) writing: the buffer's end; reading: the bytes in it
    bep<u8> cursor;          // 0x004 in the buffer
    bep<u8> image;           // 0x008 the save image's next byte
    bep<u8> image_end;       // 0x00c
    bep<u8> image_on;        // 0x010 nonzero: a save image is attached
    be<u32> _14;             // 0x014
    be<u32> error;           // 0x018 1: the image was too small (write), 2: it ended early (read)
    u8 _1c[4];
    u8 buffer[0x800];        // 0x020 (0x53b680)
    be<u32> total;           // 0x820 (0x53be80) bytes through the buffer since the start
    be<u32> store_used;      // 0x824 (0x53be84)
    be<u32> slot_count;      // 0x828 (0x53be88)
    StreamSlot slots[0x78];  // 0x82c (0x53be8c) one per visited level's entry
    bep<be<s32>> current;    // 0xdcc (0x53c42c) the slot id being written / read (null: the buffer)
    u8 store[0x10000];       // 0xdd0 (0x53c430)
};
GOWC_OFFSET(SaveStream, buffer, 0x20);
GOWC_OFFSET(SaveStream, total, 0x820);
GOWC_OFFSET(SaveStream, slots, 0x82c);
GOWC_OFFSET(SaveStream, current, 0xdcc);
GOWC_OFFSET(SaveStream, store, 0xdd0);
GOWC_SIZE(SaveStream, 0x10dd0);
SaveStream g_save_stream;   // @gow1 0053b660 @gow2-twin 00578810

namespace {
StreamSlot& slot_of(const be<s32>* id) { return g_save_stream.slots[s32(*id)]; }
}  // namespace

// @gow1 000b6060  (GOW2 0xca448: save_stream_reset2, src/gow2/game/game_systems2.cpp)
void tu_000b6060_reset() {
    SaveStream& s = g_save_stream;
    s.error = 0;
    s.end = nullptr;
    s.cursor = nullptr;
    s.image = nullptr;
    s.image_end = nullptr;
    s.image_on = nullptr;
    s._14 = 0;
}

// @gow1 000b6088 @gow2-twin 000ca470  writing starts: an empty buffer
void stream_write_begin() {
    SaveStream& s = g_save_stream;
    s.total = 0;
    s.cursor = s.buffer;
    s.end = s.buffer;
}

// @gow1 000b60a4 @gow1 000b6164
void tu_000b6060_clear_pair() {
    g_save_stream.slot_count = 0;
    g_save_stream.store_used = 0;
}

// @gow1 000b60b8  a slot's size (0: no slot yet)
u32 stream_slot_size(const be<s32>* id) {
    if (s32(*id) < 0) return 0;
    return slot_of(id).size;
}

// @gow1 000b6124
void stream_set_current(be<s32>* id) { g_save_stream.current = id; }

// @gow1 000b6130  reading a slot ends: its cursor back at its start
void stream_slot_end_read(be<s32>* id) {
    StreamSlot& sl = slot_of(id);
    sl.cursor = sl.start.get();
    g_save_stream.current = nullptr;
}

// @gow1 000b60f0  writing a slot ends: the same
void stream_slot_end(be<s32>* id) {
    StreamSlot& sl = slot_of(id);
    sl.cursor = sl.start.get();
    g_save_stream.current = nullptr;
}

// @gow1 000b6168  a slot is (re)written from now on: a new one at the store's end (id -1), else the old
// bytes are dropped (the later slots moved down) and it starts again at the end
void stream_slot_begin(be<s32>* id) {
    SaveStream& s = g_save_stream;
    s.current = id;
    if (s32(*id) < 0) {
        const u32 n = s.slot_count;
        *id = s32(n);
        s.slot_count = n + 1;
        StreamSlot& sl = slot_of(id);
        sl.size = 0;
        sl.cursor = s.store + u32(s.store_used);
        sl.start = s.store + u32(s.store_used);
        return;
    }
    StreamSlot& sl = slot_of(id);
    u8* start = sl.start.get();
    u8* tail = start + u32(sl.size);
    const s32 rest = s32(u32(s.store_used) - addr_of(tail) + addr_of(s.store));
    if (rest != 0) {
        std::memmove(start, tail, u32(rest));   // @lib gow1 0031c5ec memmove
        for (u32 i = 0; i < u32(s.slot_count); ++i) {
            StreamSlot& o = s.slots[i];
            if (addr_of(sl.start.get()) < addr_of(o.start.get())) {
                u8* moved = o.start.get() - u32(sl.size);
                o.cursor = moved;
                o.start = moved;
            }
        }
    }
    s.store_used = u32(s.store_used) - u32(sl.size);
    sl.size = 0;
    sl.cursor = s.store + u32(s.store_used);
    sl.start = s.store + u32(s.store_used);
}

// @gow1 000b62e0  (GOW2 0xca5c4: stream_flush2, src/gow2/game/save_stream2.cpp) the buffer goes to the save image (as much as fits; error 1 when it did not), and empties
s32 stream_flush() {
    SaveStream& s = g_save_stream;
    s32 n = 0;
    if (addr_of(s.cursor.get()) <= addr_of(s.buffer)) return n;
    const s32 have = s32(addr_of(s.cursor.get()) - addr_of(s.buffer));
    if (s.image_on) {
        n = s32(addr_of(s.image_end.get()) - addr_of(s.image.get()));
        if (n > have) n = have;
        std::memcpy(s.image.get(), s.buffer, u32(n));   // @lib gow1 0031c028 memcpy
        s.image = s.image.get() + n;
    }
    if (s32(addr_of(s.cursor.get()) - addr_of(s.buffer)) != n) s.error = 1;
    s.cursor = s.buffer;
    return n;
}

// @gow1 000b639c  (GOW2 0xca680: stream_refill2, src/gow2/game/save_stream2.cpp) the buffer refilled from the save image (up to 0x800 bytes); the bytes it got
s32 stream_refill() {
    SaveStream& s = g_save_stream;
    s32 n = 0;
    s.cursor = s.buffer;
    if (s.image_on) {
        n = s32(addr_of(s.image_end.get()) - addr_of(s.image.get()));
        if (n > 0x7ff) n = 0x800;
        std::memcpy(s.buffer, s.image.get(), u32(n));
        s.image = s.image.get() + n;
    }
    s.end = s.cursor.get() + n;
    return n;
}

// @gow1 000b6448  bytes read: from the current slot, else through the buffer (refilled as needed; error 2
// and a short read when the image ends)
void stream_read(void* dst, u32 n) {
    SaveStream& s = g_save_stream;
    auto* d = static_cast<u8*>(dst);
    if (be<s32>* id = s.current.get()) {
        StreamSlot& sl = slot_of(id);
        std::memcpy(d, sl.cursor.get(), n);
        sl.cursor = sl.cursor.get() + n;
        return;
    }
    s.total = u32(s.total) + n;
    if (n == 0) return;
    s32 left = s32(n);
    s32 room = s32(addr_of(s.end.get()) - addr_of(s.cursor.get()));
    while (room < left) {
        std::memcpy(d, s.cursor.get(), u32(room));
        s.cursor = s.cursor.get() + room;
        left -= room;
        const s32 got = stream_refill();
        d += room;
        if (left > got && addr_of(s.end.get()) < addr_of(s.cursor.get()) + 0x800) {
            left = got;
            s.error = 2;
        }
        if (left == 0) return;
        room = s32(addr_of(s.end.get()) - addr_of(s.cursor.get()));
    }
    std::memcpy(d, s.cursor.get(), u32(left));
    s.cursor = s.cursor.get() + left;
}

// @gow1 000b6634  a new slot filled with the next n bytes read
void stream_slot_read_new(be<s32>* id, u32 n) {
    SaveStream& s = g_save_stream;
    *id = s32(u32(s.slot_count));
    s.slot_count = u32(s.slot_count) + 1;
    StreamSlot& sl = slot_of(id);
    sl.start = s.store + u32(s.store_used);
    s.store_used = u32(s.store_used) + n;
    u8* start = sl.start.get();
    sl.size = n;
    sl.cursor = start;
    stream_read(start, n);
}

// @gow1 000b669c  bytes written: into the current slot (it grows, the store too), else through the buffer
// (flushed to the save image when full)
void stream_write(const void* src, u32 n) {
    SaveStream& s = g_save_stream;
    auto* p = static_cast<const u8*>(src);
    if (be<s32>* id = s.current.get()) {
        StreamSlot& sl = slot_of(id);
        std::memcpy(sl.cursor.get(), p, n);
        sl.cursor = sl.cursor.get() + n;
        sl.size = n + u32(sl.size);
        s.store_used = n + u32(s.store_used);
        return;
    }
    s.end = reinterpret_cast<u8*>(&s.total);   // the buffer's end
    s.total = u32(s.total) + n;
    if (n == 0) return;
    s32 left = s32(n);
    s32 room = s32(addr_of(s.end.get()) - addr_of(s.cursor.get()));
    while (room < left) {
        std::memcpy(s.cursor.get(), p, u32(room));
        s.cursor = s.cursor.get() + room;
        left -= room;
        stream_flush();
        p += room;
        if (left == 0) return;
        room = s32(addr_of(s.end.get()) - addr_of(s.cursor.get()));
    }
    std::memcpy(s.cursor.get(), p, u32(left));
    s.cursor = s.cursor.get() + left;
}

// @gow1 000b680c  a whole slot written to the stream
void stream_write_slot(const be<s32>* id) {
    const StreamSlot& sl = slot_of(id);
    stream_write(sl.start.get(), sl.size);
}

// ---- the game saved (0xb69b0-0xb6c7c): a magic word, the game's +0x1c4, the two level slots, the
// snapshot below, then the visited levels (records_save)

// @gow1 0054c430  what the save takes of the player, camera, music and script state, and eleven bytes of
// game settings
struct SaveSnapshot {
    u8 player[0x90];        // 0x000 player_state_snapshot
    u8 camera[0xc0];        // 0x090 hero_cam_snapshot
    u8 music[0xec];         // 0x150 music_snapshot
    u8 _23c[4];
    u8 script[0x1c4];       // 0x240 the script variables +0x08..+0x1cc
    u8 settings[0xb];       // 0x404 game var 0, the game's +0x290 +0x294 +0x298 +0x29c +0x2a4 +0x2a8 +0x1c8
                            //       +0x1c4, the difficulty, +0x1b8 (a byte each)
    u8 _40f;
};
GOWC_SIZE(SaveSnapshot, 0x410);
SaveSnapshot g_save_snapshot;

// @gow1 000191e0  the script variables' +0x08..+0x1cc copied out
void script_state_snapshot(u8* dst) {
    std::memcpy(dst, reinterpret_cast<const u8*>(&g_script_variables) + 8, 0x1c4);   // @lib gow1 0031c5ec
}

// @gow1 000b69b0  the snapshot taken and written
void save_snapshot_write() {
    SaveSnapshot& s = g_save_snapshot;
    player_state_snapshot(s.player);
    hero_cam_snapshot(s.camera);
    music_snapshot(s.music);
    script_state_snapshot(s.script);
    s.settings[0] = u8(game_var0());
    const u8* g = reinterpret_cast<const u8*>(g_game_statics.game.get());
    auto gb = [&](u32 off) { return u8(u32(*reinterpret_cast<const be<u32>*>(g + off))); };
    s.settings[1] = gb(0x290);
    s.settings[2] = gb(0x294);
    s.settings[3] = gb(0x298);
    s.settings[4] = gb(0x29c);
    s.settings[5] = gb(0x2a4);
    s.settings[6] = gb(0x2a8);
    s.settings[7] = gb(0x1c8);
    s.settings[9] = u8(u16(*reinterpret_cast<const be<u16>*>(g_00505050)));
    s.settings[8] = gb(0x1c4);
    s.settings[10] = gb(0x1b8);
    stream_write(s.player, 0x90);
    stream_write(s.camera, 0xc0);
    stream_write(s.music, 0xec);
    stream_write(s.script, 0x1c4);
    stream_write(s.settings, 0xb);
}

// game_object_b.cpp / player.cpp / behaviours_b2.cpp / script_misc_b.cpp
void game_music_volume_set(Game* g, s32 v);    // 0x2f2fc
void game_sound_volume_set(Game* g, s32 v);    // 0x2f2ac
void game_vibration_set(Game* g, u32 on);      // 0x2f230
void game_widescreen_set(Game* g, s32 on);     // 0x2f1c8
void game_deflicker_set(Game* g, u32 on);      // 0x2c618
void game_sound_mode_set(Game* g, s32 mode);   // 0x2f18c
void controls_lock_set(s32 which, s32 on);     // 0x39a5c
void hero_cam_reset_named(const char* name);   // 0x53d18
void music_restore(const u8* snap);            // 0xba014
void script_variables_restore(const void* saved);   // 0x1c480

// @gow1 000b683c  the snapshot (save_snapshot_write's) put back on a restart: the player, the hero camera,
// the music, the script variables and the controls lock (settings[0]). With a loaded save (g_0053b124) also
// the options: music / sound volume, vibration, widescreen, deflicker, sound mode and the game's +0x1c8
// (g_0053b128 cleared). Then the game's +0x1c4 and +0x1b8; +0x1c0 and the difficulty from settings[9], or
// both 0 while g_0053b128 is set.
void save_snapshot_restore() {
    SaveSnapshot& s = g_save_snapshot;
    player_state_restore(s.player);
    hero_cam_reset_named(reinterpret_cast<const char*>(s.camera));
    music_restore(s.music);
    script_variables_restore(s.script);
    controls_lock_set(0, s32(s.settings[0]));
    Game* g = g_game_statics.game.get();
    auto gw = [](u32 off) -> be<u32>& {
        return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_game_statics.game.get()) + off);
    };
    if (u32(g_0053b124) != 0) {
        game_music_volume_set(g, s32(s.settings[1]));
        game_sound_volume_set(g_game_statics.game.get(), s32(s.settings[2]));
        game_vibration_set(g_game_statics.game.get(), u32(s.settings[3]));
        game_widescreen_set(g_game_statics.game.get(), s32(s.settings[4]));
        game_deflicker_set(g_game_statics.game.get(), u32(s.settings[5]));
        game_sound_mode_set(g_game_statics.game.get(), s32(s.settings[6]));
        gw(0x1c8) = u32(s.settings[7]);
        g_0053b128 = 0u;
    }
    gw(0x1c4) = u32(s.settings[8]);
    gw(0x1b8) = u32(s.settings[10]);
    if (u32(g_0053b128) != 0) {
        gw(0x1c0) = 0u;
        *reinterpret_cast<be<u16>*>(g_00505050) = 0;
    } else {
        gw(0x1c0) = u32(s.settings[9]);
        *reinterpret_cast<be<u16>*>(g_00505050) = u16(s.settings[9]);
    }
}

// @gow1 000b6b14  the game into the stream: 0xcafebad1, the game's +0x1c4, each level slot's name (10 bytes)
// and flag, the snapshot, the visited levels
void game_save_write() {
    be<u32> w = 0xcafebad1u;
    stream_write(&w, 4);
    w = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(g_game_statics.game.get()) + 0x1c4));
    stream_write(&w, 4);
    char names[2][10];
    u8 flags[2];
    level_slots_snapshot(names, flags);
    for (u32 i = 0; i < 2; ++i) {
        stream_write(names[i], 10);
        stream_write(&flags[i], 1);
    }
    save_snapshot_write();
    records_save();
}

// @gow1 000b6bf8 @gow2-open 000cb260  the game saved into a save image of `size` bytes: the bytes written, or -1 when it did not fit
s32 game_save_to(u8* image, u32 size) {
    SaveStream& s = g_save_stream;
    s.image_end = image + size;
    s.image = image;
    s.image_on = image;
    stream_write_begin();
    game_save_write();
    stream_flush();
    s.image_on = nullptr;
    s.image = nullptr;
    s.image_end = nullptr;
    if (u32(s.error) != 0) return -1;
    return s32(u32(s.total));
}

// @gow1 000b6c64  the checkpoint: the game saved into the save data buffer
s32 checkpoint_save() { return game_save_to(g_save_data_buffer, 0x14000); }

// ---- the game read back (0xb65d0-0xb7148)

be<s32> g_checkpoint_load_step = -1;   // @gow1 0050e814

// @gow1 000b65d0  the snapshot read back (its owners apply it when the level comes in)
void save_snapshot_read() {
    SaveSnapshot& s = g_save_snapshot;
    stream_read(s.player, 0x90);
    stream_read(s.camera, 0xc0);
    stream_read(s.music, 0xec);
    stream_read(s.script, 0x1c4);
    stream_read(s.settings, 0xb);
}

// @gow1 000b6e0c  the game read back from the stream, in two steps (level commands 15 and 16). Each checks
// the magic word, then reads the hero number and the two level slots' names and flags. Step 0 makes room:
// with another hero the areas go and both level slots are cleared; else each slot holding one of the saved
// levels is activated again (its level kept) and the other slots cleared. Step 1 loads: the saved hero (if
// another), the snapshot, the visited levels, then the saved pair of levels; the step ends (-1).
void game_load_read(s32 step) {
    g_checkpoint_load_step = step;
    be<u32> magic = 0u;
    stream_read(&magic, 4);
    if (u32(magic) != 0xcafebad1u) return;
    be<s32> hero;
    stream_read(&hero, 4);
    const bool other_hero = s32(hero) != s32(g_level_system.hero->index);
    char names[2][10];
    u8 flags[2];
    for (s32 i = 0; i < 2; ++i) {
        stream_read(names[i], 10);
        stream_read(&flags[i], 1);
    }
    if (harness::g_var_flow_log.get() > 0)   // port debug aid (GOWC_FLOWLOG / harness var "flow_log", with game_flow.cpp)
        std::fprintf(stderr, "loadlog: step %d hero %d/%d names '%s' %u '%s' %u slots '%s' %x '%s' %x\n", step, s32(hero),
                     s32(g_level_system.hero->index), names[0], flags[0], names[1], flags[1], g_level_system.levels[0]->name,
                     u32(g_level_system.levels[0]->flags), g_level_system.levels[1]->name, u32(g_level_system.levels[1]->flags));
    if (step != 0) {
        if (other_hero) level_hero_load(hero);
        save_snapshot_read();
        records_load();
        level_pair_restore(names, flags);
        if (step == 1) g_checkpoint_load_step = -1;
        return;
    }
    if (other_hero) {
        level_unload_areas();
        for (s32 i = 0; i < 2; ++i) level_slot_post_activate(i, 0);
        return;
    }
    s32 slot_of[2] = {-1, -1};   // the level slot holding saved level j
    u32 kept[2] = {0, 0};        // level slot s holds a saved level
    for (s32 s = 0; s < 2; ++s) {
        const LevelSlot* l = g_level_system.levels[s].get();
        if (!(u32(l->flags) & kSlotLoading)) continue;
        for (s32 j = 0; j < 2; ++j) {
            if (sdk::stricmp(names[j], l->name) == 0) {
                kept[s] = 1;
                slot_of[j] = s;
                break;
            }
        }
    }
    for (s32 s = 0; s < 2; ++s)
        if (kept[s] == 0) level_slot_post_activate(s, 0);
    for (s32 j = 0; j < 2; ++j)
        if (names[j][0] != 0 && slot_of[j] >= 0) level_slot_reactivate(slot_of[j]);
}

// @gow1 000b70d0 @gow2-open 000cb0d4  the game read back from a save image of `size` bytes (step as above): the bytes read, or -1
// when the image ended early (the stream's error is not cleared first)
s32 game_load_from(u8* image, u32 size, s32 step) {
    SaveStream& s = g_save_stream;
    s.image_end = image + size;
    s.image = image;
    s.image_on = image;
    stream_write_begin();   // the buffer emptied: the first read refills it
    game_load_read(step);
    s.image_on = nullptr;
    s.image = nullptr;
    s.image_end = nullptr;
    if (u32(s.error) != 0) return -1;
    return s32(u32(s.total));
}

// @gow1 000b7148  the checkpoint read back from the save data buffer (`name`, the level command's, is unused)
s32 checkpoint_load(const char* name, s32 step) {
    (void)name;
    return game_load_from(g_save_data_buffer, 0x14000, step);
}

// @gow1 000b6aec @gow2-open 000cb2cc  the game restarted from the checkpoint
void checkpoint_restart() { level_checkpoint_restart(nullptr); }

be<s32> g_checkpoint_id;   // @gow1 00560840 the save altar reached last

// @gow1 000b6c7c  a save altar reached: its id kept, the hero's start transform (creature +8) set to where he
// stands, the game saved and the save screen opened
void checkpoint_reach(s32 id) {
    g_checkpoint_id = id;
    if (u32 pl = g_player_obj) {
        if (u32 c = *ptr<be<u32>>(pl + 4)) {
            const auto* in = ptr<engine::Instance>(u32(*ptr<be<u32>>(c + 4)));
            const engine::Mat4 m = in->local;
            *ptr<engine::Mat4>(c + 8) = m;
        }
    }
    checkpoint_save();
    game_flow_save(1);
}

// a small stack of 0x20-byte pages
struct PageStack {
    bep<u8> pages;      // 0x00 cap * 0x20 bytes
    u8 cap;             // 0x04 4
    u8 top;             // 0x05 0xff: empty
    u8 count;           // 0x06
    u8 owns;            // 0x07 1: pages allocated here
};
GOWC_SIZE(PageStack, 8);
bep<PageStack> g_page_stack;   // @gow1 0053b064

// @gow1 000a2fb8  the page stack, made once, emptied
void page_stack_reset() {
    PageStack* s = g_page_stack.get();
    if (!s) {
        s = static_cast<PageStack*>(mem::alloc(sizeof(PageStack)));
        s->owns = 1;
        s->pages = static_cast<u8*>(mem::alloc(0x80));
        s->count = 0;
        s->top = 0xff;
        s->cap = 4;
        g_page_stack = s;
    }
    s->count = 0;
    s->top = 0xff;
}

// @gow1 000a28c4  the oldest queued prompt request (0x20 bytes) taken into `out` (a ring of `cap` entries:
// `top` the oldest, 0xff empty; `count` where the next one goes); 0 when there is none
u32 page_queue_take(void* out) {
    PageStack* s = g_page_stack.get();
    if (s->top == 0xff) return 0;
    std::memcpy(out, s->pages.get() + u32(s->top) * 0x20, 0x20);
    s->top = u8((s->top + 1) & (s->cap - 1));
    if (s->top == s->count) {
        s->top = 0xff;
        s->count = 0;
    }
    return 1;
}

// @gow1 000a26b8  a prompt request (0x20 bytes) queued behind the others; dropped when the ring is full
void page_queue_push(const void* req) {
    PageStack* s = g_page_stack.get();
    if (s->top == s->count) return;
    std::memcpy(s->pages.get() + u32(s->count) * 0x20, req, 0x20);
    if (s->top == 0xff) s->top = s->count;
    s->count = u8((s->count + 1) & (s->cap - 1));
}

namespace {
// the request as 0xa286c / 0xa27c8 build it on the stack (game_flow.cpp reads it)
struct PromptQueued {
    be<s32> prompt;    // 0x00
    be<s32> choice;    // 0x04
    be<s32> held;      // 0x08
    be<f32> time;      // 0x0c
    be<u32> flag;      // 0x10
    be<u32> arg;       // 0x14
    be<s32> hint_a;    // 0x18
    be<s32> hint_b;    // 0x1c
};
GOWC_SIZE(PromptQueued, 0x20);
u32 game_word(u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_game_statics.game.get()) + off); }
}  // namespace

// @gow1 000a286c  prompt `id` queued (with its time and the two words the frame hands on), unless it is up
void prompt_queue_show(s32 id, f32 time, u32 flag, u32 arg) {
    if (s32(game_word(0x1528)) == id) return;
    PromptQueued r{};   // (the hint words are not written on the PS3; nothing reads them for a prompt)
    r.prompt = id;
    r.choice = -1;
    r.held = -1;
    r.time = time;
    r.flag = flag;
    r.arg = arg;
    page_queue_push(&r);
}

// @gow1 000a27c8  held prompt `id` queued with its argument and hints, unless it is up
void prompt_queue_held(s32 id, u32 arg, s32 hint_a, s32 hint_b) {
    if (s32(game_word(0x1530)) == id) return;
    PromptQueued r{};   // (time and flag are not written on the PS3; nothing reads them for a held prompt)
    r.prompt = -1;
    r.choice = -1;
    r.held = id;
    r.arg = arg;
    r.hint_a = hint_a;
    r.hint_b = hint_b;
    page_queue_push(&r);
}

be<s32> g_prompt_ids[8];   // @gow1 0053b098

const char* const k_prompt_anims[15] = {   // @gow1 004d0370
    "XButtonGreek", "TriangleButtonGreek", "CircleButtonGreek", "SquareButtonGreek", "Up180CW",
    "Up180CCW",     "Down180CW",           "Down180CCW",        "360CW",             "360CCW",
    "XButtonPress", "R2ButtonPress",       "WiggleStick",       "WiggleBackForth",   "R2ButtonStatic",
};

// @gow1 0002ce18  shows button prompt `which` (-1: none) on the first prompt instance that has its animation
void game_set_prompt(Game* g, s32 which) {
    if (s32(g->prompt) == which) return;
    const u32 playing = g->prompt_anim;
    g->prompt = which;
    if (playing) {
        for (auto& inst : g->prompts)
            if (inst && flash::inst_remove_sprite(static_cast<engine::FlashInst*>(inst.get()), ptr<engine::FlashSprite>(u32(g->prompt_anim)))) break;
        g->prompt_anim = 0;
    }
    if (u32(which) > 14) return;
    for (auto& inst : g->prompts) {
        if (!inst) continue;
        const u32 a = addr_of(flash::inst_add_sprite(static_cast<engine::FlashInst*>(inst.get()), k_prompt_anims[which]));
        g->prompt_anim = a;
        if (a) return;
    }
}

// @gow1 000a4240  the icon of HUD slot `slot` set to `id` (-1: none); a new button icon (10..13) beeps
void prompt_set(u32 slot, s32 id) {
    if (s32(g_prompt_ids[slot]) != id && u32(id - 10) <= 3) game_play_sound(g_game_statics.game.get(), 0, "SND_ICON");
    g_prompt_ids[slot] = id;
}

// @gow1 000a2f64
void prompts_reset() {
    for (auto& w : g_prompt_ids) w = -1;
    game_set_prompt(g_game_statics.game.get(), -1);
}

}  // namespace gowc::game
