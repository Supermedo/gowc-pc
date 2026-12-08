// SuperMedo God of War Collection PC - decompiled GOW2: the save stream's byte moves (GOW1 game_start.cpp, not built
// for gow2) and the saved objects' save / load slots (GOW1 behaviours.cpp saved_obj_save / saved_obj_load).
// GOW2's stream (0x578810, 0x9100 bytes) keeps GOW1's first 0x828 bytes (pointers, error, the 0x800 byte buffer,
// the byte total +0x820 and the store's use +0x824); its current slot (+0x828) points at the slot itself
// ({start, cursor, size}) where GOW1 kept a slot index.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/game/script_entities.h"
#include "gow2/game/level_system2.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_00578810[];   // the save stream
extern gowc::u8 g_00581920[];   // the save data buffer (0xa000 bytes, right after the stream)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::s32> g_0054ed04;   // the checkpoint read's step (-1: none; GOW1 0x50e814)
extern gowc::be<gowc::s32> g_0058b920;   // the last checkpoint reached (right after the save data buffer)
}
namespace gowc::game { void game_flow_save_ask2(gowc::s32 kind); }   // 0xb6fd4 (game_flow2.cpp)
namespace gowc::game { void records_save2(); }   // 0xf6314 (records_save2.cpp)
namespace gowc::game { void save_snapshot_write2(); }   // 0xcab5c (save_snapshot2.cpp)
namespace gowc::game { void level_slots_snapshot2(char* names, gowc::u8* flags); }   // 0x3fa40 (level_queue2.cpp)
namespace gowc::game { gowc::s32 level_zone_snapshot2(char* name); }   // 0x3ed00 (level_queue2.cpp)
namespace gowc::game { void records_load2(); }   // 0xf6b84 (records_save2.cpp)
namespace gowc::game { void level_pair_restore2(const char* names, const gowc::u8* on); }   // 0xf42d4 (script_entities2.cpp)
namespace gowc::game { void hero_stats_reset2(gowc::u8* p); }   // 0x8c630 (hero_stats2.cpp)
namespace gowc::game { void level_slot_post_activate2(gowc::s32 slot, gowc::s32 arg); }   // 0x403d8 (script_entity_call2.cpp)

namespace gowc::game {

namespace {
template <class T> T& at(u32 off) { return *reinterpret_cast<T*>(g_00578810 + off); }
be<u32>& end_() { return at<be<u32>>(0x000); }        // writing: the buffer's end; reading: the bytes in it
be<u32>& cursor_() { return at<be<u32>>(0x004); }     // in the buffer
be<u32>& image_() { return at<be<u32>>(0x008); }      // the save image's next byte
be<u32>& image_end_() { return at<be<u32>>(0x00c); }
be<u32>& image_on_() { return at<be<u32>>(0x010); }   // nonzero: a save image is attached
be<u32>& error_() { return at<be<u32>>(0x018); }      // 1: the image was too small (write), 2: it ended early (read)
u32 buffer_() { return addr_of(g_00578810 + 0x20); }
be<u32>& total_() { return at<be<u32>>(0x820); }      // bytes through the buffer since the start
be<u32>& store_used_() { return at<be<u32>>(0x824); }
be<u32>& current_() { return at<be<u32>>(0x828); }    // the slot being written / read (0: the buffer)
}  // namespace

// @gow2 000ca5c4  (GOW1 stream_flush 0xb62e0) the buffer's bytes to the save image (as many as fit; error 1 when
// some did not); the buffer emptied. The bytes copied (0 with no image or an empty buffer).
s32 stream_flush2() {
    const u32 buf = buffer_();
    s32 done = 0;
    if (u32(cursor_()) > buf) {
        const s32 len = s32(u32(cursor_()) - buf);
        if (u32(image_on_()) != 0) {
            done = s32(u32(image_end_()) - u32(image_()));
            if (done > len) done = len;
            std::memcpy(ptr<u8>(u32(image_())), ptr<u8>(buf), u32(done));
            image_() = u32(image_()) + u32(done);
        }
        if (s32(u32(cursor_()) - buf) != done) error_() = 1u;
        cursor_() = buf;
    }
    return done;
}

// @gow2 000ca680  (GOW1 stream_refill 0xb639c) the buffer refilled from the save image (up to 0x800 bytes); the count
s32 stream_refill2() {
    const u32 buf = buffer_();
    s32 n = 0;
    cursor_() = buf;
    if (u32(image_on_()) != 0) {
        n = s32(u32(image_end_()) - u32(image_()));
        if (n > 0x7ff) n = 0x800;
        std::memcpy(ptr<u8>(buf), ptr<u8>(u32(image_())), u32(n));
        image_() = u32(image_()) + u32(n);
    }
    end_() = u32(cursor_()) + u32(n);
    return n;
}

// @gow2 000ca72c  (GOW1 stream_read 0xb6448) bytes read: from the current slot, else through the buffer (refilled
// as needed; error 2 and a short read when the image ends)
void stream_read2(void* dst, u32 n) {
    auto* d = static_cast<u8*>(dst);
    if (const u32 slot = current_()) {
        auto& cur = *ptr<be<u32>>(slot + 4);
        std::memcpy(d, ptr<u8>(u32(cur)), n);
        cur = u32(cur) + n;
        return;
    }
    total_() = u32(total_()) + n;
    if (n == 0) return;
    s32 left = s32(n);
    s32 room = s32(u32(end_()) - u32(cursor_()));
    while (room < left) {
        std::memcpy(d, ptr<u8>(u32(cursor_())), u32(room));
        cursor_() = u32(cursor_()) + u32(room);
        left -= room;
        const s32 got = stream_refill2();
        d += room;
        if (left > got && u32(cursor_()) + 0x800 > u32(end_())) {
            left = got;
            error_() = 2u;
        }
        if (left == 0) return;
        room = s32(u32(end_()) - u32(cursor_()));
    }
    std::memcpy(d, ptr<u8>(u32(cursor_())), u32(left));
    cursor_() = u32(cursor_()) + u32(left);
}

// @gow2 000ca964  (GOW1 stream_write 0xb669c) bytes written: into the current slot (it grows, the store too), else
// through the buffer (flushed to the save image when full)
void stream_write2(const void* src, u32 n) {
    auto* p = static_cast<const u8*>(src);
    if (const u32 slot = current_()) {
        auto& cur = *ptr<be<u32>>(slot + 4);
        auto& size = *ptr<be<u32>>(slot + 8);
        std::memcpy(ptr<u8>(u32(cur)), p, n);
        cur = u32(cur) + n;
        size = n + u32(size);
        store_used_() = n + u32(store_used_());
        return;
    }
    end_() = addr_of(&total_());   // the buffer's end
    total_() = u32(total_()) + n;
    if (n == 0) return;
    s32 left = s32(n);
    s32 room = s32(u32(end_()) - u32(cursor_()));
    while (room < left) {
        std::memcpy(ptr<u8>(u32(cursor_())), p, u32(room));
        cursor_() = u32(cursor_()) + u32(room);
        left -= room;
        stream_flush2();
        p += room;
        if (left == 0) return;
        room = s32(u32(end_()) - u32(cursor_()));
    }
    std::memcpy(ptr<u8>(u32(cursor_())), p, u32(left));
    cursor_() = u32(cursor_()) + u32(left);
}

// @gow2 0039bb30  (GOW1 saved_obj_save) a saved object's data (data_offset, data_size) into the save stream
void saved_obj_save2(SavedObj* o) {
    const u32 off = o->vt->data_offset(o);
    const u32 n = o->vt->data_size(o);
    stream_write2(reinterpret_cast<u8*>(o) + off, n);
}

// @gow2 0039ba8c  (GOW1 saved_obj_load) ... read back from it
void saved_obj_load2(SavedObj* o) {
    const u32 off = o->vt->data_offset(o);
    const u32 n = o->vt->data_size(o);
    stream_read2(reinterpret_cast<u8*>(o) + off, n);
}

// 0x543490, saved after the game's magic word (GOW1 the game's +0x1c4): the hero number asked for last, +0x48 of the
// level queue's block 0x543448 (hero_load2, level_queue2.cpp). (It was a copy of its own here, always -1,
// so a checkpoint loaded R_Hero-1.)
}  // namespace gowc::game
extern "C" gowc::u8 g_00543448[0x58];
namespace gowc::game {
static be<u32>& save_word2() { return *reinterpret_cast<be<u32>*>(g_00543448 + 0x48); }

// @gow2 000ca470  (GOW1 stream_write_begin 0xb6088) writing starts: an empty buffer
void stream_write_begin2() {
    total_() = 0u;
    cursor_() = buffer_();
    end_() = buffer_();
}

// @gow2 000cb168  (GOW1 game_save_write 0xb6b14) the game into the stream: 0xcafebad4, the word 0x543490, each level
// slot's name (0x14 bytes) and flag, a level name, the snapshot, the records
void game_save_write2() {
    be<u32> v = 0xcafebad4u;
    stream_write2(&v, 4);
    v = u32(save_word2());
    stream_write2(&v, 4);
    char names[2][0x14];
    u8 flags[2];
    level_slots_snapshot2(&names[0][0], flags);
    for (u32 i = 0; i < 2; ++i) {
        stream_write2(names[i], 0x14);
        const u8 b = flags[i];
        stream_write2(&b, 1);
    }
    char name[0x14];
    level_zone_snapshot2(name);
    stream_write2(name, 0x14);
    save_snapshot_write2();
    records_save2();
}

// @gow2 000cb260  (GOW1 game_save_to 0xb6bf8) the game saved into a save image of `size` bytes: the bytes written, or
// -1 when it did not fit
s32 game_save_to2(u8* image, u32 size) {
    image_end_() = addr_of(image) + size;
    image_() = addr_of(image);
    image_on_() = addr_of(image);
    stream_write_begin2();
    game_save_write2();
    stream_flush2();
    image_on_() = 0u;
    image_() = 0u;
    image_end_() = 0u;
    if (u32(error_()) != 0) return -1;
    return s32(u32(total_()));
}

// @gow2 000cb2f4  (GOW1 checkpoint_save 0xb6c64) the checkpoint: the player's creature keeps its instance's current
// matrix (+0x10..+0x4f; the world matrix when it follows a joint), then the game is saved into the save data buffer
bool g_gowc_start_save2 = false;   // (PC test aid, n1: the last checkpoint is the level-in start save, game_flow2.cpp)
s32 checkpoint_save2() {
    g_gowc_start_save2 = false;
    if (const u32 pl = u32(g_00577968)) {
        if (u8* cr = ptr<u8>(u32(*ptr<be<u32>>(pl + 4)))) {
            auto* in = ptr<engine::WorldNode>(u32(*reinterpret_cast<be<u32>*>(cr + 4)));
            const engine::Mat4* m = &in->local;
            if (s16(in->joint) != -1) {
                if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
                m = &in->world;
            }
            *reinterpret_cast<engine::Mat4*>(cr + 0x10) = *m;
        }
    }
    const s32 n = game_save_to2(g_00581920, 0xa000);
    // (PC test aid GOWC_CPLOG=1: the checkpoint's size printed)
    static const bool cplog = std::getenv("GOWC_CPLOG") && std::getenv("GOWC_CPLOG")[0] == '1';
    if (cplog) std::fprintf(stderr, "cplog: checkpoint saved, %d bytes\n", n);
    // (PC test aid GOWC_CP_DUMP=<dir>: each checkpoint's save data buffer written to <dir>/cp_<zone>_<id>_<k>.bin)
    if (const char* dir = std::getenv("GOWC_CP_DUMP"); dir && *dir && n > 0) {
        static int k = 0;
        char zone[0x14];
        level_zone_snapshot2(zone);
        zone[0x13] = 0;
        char path[512];
        std::snprintf(path, sizeof path, "%s/cp_%s_%d_%02d.bin", dir, zone[0] ? zone : "none", s32(g_0058b920), k++);
        if (std::FILE* fp = std::fopen(path, "wb")) {
            std::fwrite(g_00581920, 1, 0xa000, fp);
            std::fclose(fp);
            std::fprintf(stderr, "cpdump: %s\n", path);
        }
    }
    return n;
}

// @gow2 000cb508  (GOW1 checkpoint_reach's place) checkpoint `id` reached: noted (0x58b920), the checkpoint saved, then
// the save prompt asked: kind 8 for checkpoints 1, 2 and 0x22, else kind 1
void checkpoint_reach2(s32 id) {
    g_0058b920 = id;
    checkpoint_save2();
    game_flow_save_ask2((u32(id - 1) <= 1 || id == 0x22) ? 8 : 1);
}

// ---- the game read back

// @gow2 000ca89c  (GOW1 save_snapshot_read 0xb65d0) the snapshot read back (its owners apply it when the level comes in)
void save_snapshot_read2() {
    stream_read2(g_00578810 + 0x8830, 0xa0);
    stream_read2(g_00578810 + 0x88d0, 0x410);
    stream_read2(g_00578810 + 0x8ce0, 0xe4);
    stream_read2(g_00578810 + 0x8dc8, 0x1cc);
    stream_read2(g_00578810 + 0x8f98, 0x98);
    stream_read2(g_00578810 + 0x9030, 0x10);
    stream_read2(g_00578810 + 0x9040, 0x3c);
    stream_read2(g_00578810 + 0x9080, 0x80);
}

// @gow2 000cacdc  (GOW1 game_load_read 0xb6e0c) the game read back from the stream, in two steps (level commands 19
// and 20). Each checks the magic word, then reads the hero number, the two level slots' names (0x14 bytes) and flags
// and the zone level's name. Step 0 makes room: each level slot holding one of the saved levels is kept (none when
// the saved zone is another than the one in), the others cleared; the zone let go when it is the saved one, else
// unloaded; the kept slots activated again (their levels kept); the player's stats reset and another hero loaded.
// Step 1 loads: the snapshot, the visited levels, another zone level, the saved pair of levels, the zone entered
// again when it stayed; the step ends (-1).
void game_load_read2(s32 step) {
    g_0054ed04 = step;
    be<u32> magic = 0u;
    stream_read2(&magic, 4);
    if (u32(magic) != 0xcafebad4u) return;
    be<s32> hero;
    stream_read2(&hero, 4);
    LevelSystem2& ls = level_system2();
    const s32 cur_hero = ls.hero->index;
    char names[2][0x14];
    u8 flags[2];
    for (s32 i = 0; i < 2; ++i) {
        stream_read2(names[i], 0x14);
        stream_read2(&flags[i], 1);
    }
    char zone[0x14];
    stream_read2(zone, 0x14);
    char cur_zone[0x14];
    level_zone_snapshot2(cur_zone);
    if (step != 0) {
        save_snapshot_read2();
        records_load2();
        if (zone[0] != 0 && sdk::stricmp(zone, cur_zone) != 0) {   // @lib gow2 00373190 stricmp
            const LevelSlot2* s0 = ls.levels[0].get();
            level_zone_load2(zone, ((u32(s0->flags) & kSlot2Loading) && s0 != nullptr) ? 1 : 0);
        }
        level_pair_restore2(&names[0][0], flags);
        if (zone[0] != 0 && sdk::stricmp(zone, cur_zone) == 0) level_zone_enter2();
        if (step == 1) g_0054ed04 = -1;
        return;
    }
    s32 kept[2] = {0, 0};        // level slot s holds a saved level
    s32 slot_of[2] = {-1, -1};   // the level slot holding saved level j
    for (s32 s = 0; s < 2; ++s) {
        const LevelSlot2* l = ls.levels[s].get();
        if (!(u32(l->flags) & kSlot2Loading)) continue;
        for (s32 j = 0; j < 2; ++j) {
            if (sdk::stricmp(names[j], l->name) == 0) {
                kept[s] = 1;
                slot_of[j] = s;
                break;
            }
        }
    }
    if (zone[0] != 0 && cur_zone[0] != 0 && sdk::stricmp(zone, cur_zone) != 0) kept[0] = kept[1] = 0;
    for (s32 s = 0; s < 2; ++s)
        if (kept[s] == 0) level_slot_post_activate2(s, 0);
    if (zone[0] != 0 && sdk::stricmp(zone, cur_zone) == 0)
        level_zone_release2();
    else
        level_zone_load2(nullptr, 0);
    for (s32 j = 0; j < 2; ++j) {
        const s32 s = slot_of[j];
        if (s >= 0 && kept[s] != 0) level_slot_reactivate2(s);
    }
    if (const u32 pl = u32(g_00577968)) hero_stats_reset2(ptr<u8>(pl));
    if (cur_hero != s32(hero)) hero_load2(hero);
}

// @gow2 000cb0d4  (GOW1 game_load_from 0xb70d0) the game read back from a save image of `size` bytes (step as
// above): the bytes read, or -1 when the image ended early
s32 game_load_from2(u8* image, u32 size, s32 step) {
    image_end_() = addr_of(image) + size;
    image_() = addr_of(image);
    image_on_() = addr_of(image);
    stream_write_begin2();
    game_load_read2(step);
    const u32 err = error_();
    image_on_() = 0u;
    image_() = 0u;
    image_end_() = 0u;
    if (err != 0) return -1;
    return s32(u32(total_()));
}

// @gow2 000cb14c  (GOW1 checkpoint_load 0xb7148) the checkpoint read back from the save data buffer (`name`, the
// level command's, is not used)
s32 checkpoint_load2(const char*, s32 step) {
    // (PC test aid GOWC_CP_LOAD=<file>: the first checkpoint read (a menu load) reads that file's buffer instead)
    static bool cp_file_used = false;
    if (const char* file = std::getenv("GOWC_CP_LOAD"); file && *file && step == 0 && !cp_file_used) {
        cp_file_used = true;
        if (std::FILE* fp = std::fopen(file, "rb")) {
            const size_t got = std::fread(g_00581920, 1, 0xa000, fp);
            std::fclose(fp);
            std::fprintf(stderr, "cpload: %s, %d bytes\n", file, int(got));
        }
    }
    const s32 n = game_load_from2(g_00581920, 0xa000, step);
    // (PC test aid GOWC_CPLOG=1: the read printed)
    static const bool cplog = std::getenv("GOWC_CPLOG") && std::getenv("GOWC_CPLOG")[0] == '1';
    if (cplog) std::fprintf(stderr, "cplog: checkpoint read, step %d, %d bytes\n", step, n);
    return n;
}

// @gow2 000cb2cc  (GOW1 checkpoint_restart 0xb6aec) the game restarted from the checkpoint
void checkpoint_restart2() { level_checkpoint_restart2(nullptr); }

}  // namespace gowc::game
