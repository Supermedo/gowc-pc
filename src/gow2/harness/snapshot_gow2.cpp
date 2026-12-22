// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): GOW2 saved game snapshot commands.
//
// Saves and restores the game's full PS3 save-data image (0xa000 bytes, magic 0xcafebad4, trailing additive
// checksum at +0x9ffc - the exact byte layout written to DATA0.BIN..DATA9.BIN by the save screen) directly
// via game_save_to2() and the game's loaded-save restore path (g_00577e1c = 1 + checkpoint_restart2()).
#include "gow2/harness/snapshot_gow2.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "engine/platform/movie.h"
#include "gow1/engine/object.h"
#include "gow2/game/follow_cam2.h"
#include "gow2/game/level_system2.h"
#include "gow2/harness/harness_gow2.h"
#include "gowc/types.h"
#include "platform/harness/harness.h"
#include "platform/harness/internal.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;      // PlayerCtl2* (+4 creature, cr+4 WorldNode)
extern gowc::be<gowc::u32> g_00576790;      // GBL_Global
extern gowc::be<gowc::u32> g_005761f4;      // game object
extern gowc::be<gowc::s32> g_00577de8;      // flow state (3=menu, 11=playing, 12=paused, 14=death)
extern gowc::be<gowc::u32> g_00576830;      // alt-mode start flag
extern gowc::be<gowc::u32> g_00576834;      // bonus-mode start flag
extern gowc::be<gowc::u32> g_00577e28;      // menu requested level name pointer
extern gowc::be<gowc::u32> g_00577e1c;      // flow +0x1ec: loaded save / continuing from checkpoint
extern gowc::be<gowc::u32> g_00577e54;      // flow +0x224: alt mode
extern gowc::be<gowc::u32> g_00577e5c;      // flow +0x22c: bonus mode
extern gowc::be<gowc::u32> g_00577e04;      // flow +0x1d4: game +0x21c saved on pause entry
extern gowc::be<gowc::u32> g_00577d8c;      // flow +0x15c: prompts closed count
extern gowc::be<gowc::f32> g_00577e18;      // flow +0x1e8: fade alpha
extern gowc::be<gowc::u32> g_0058b930;      // music player pointer
extern gowc::u8 g_00581920[0xa000];         // save data buffer (+0 magic 0xcafebad4, +0x9ffc checksum)
extern gowc::be<gowc::s32> g_0054ed04;      // checkpoint read step (-1: none)
}

namespace gowc::game {
void hero_warp_clear2();                                       // player2.cpp (PC harness)
s32 game_save_to2(u8* image, u32 size);                        // 0xcb260 (save_stream2.cpp)
void game_flow_quit_to_fade2();                                // 0xb5fc0 (game_flow2.cpp)
void game_flow_continue2();                                    // 0xb87f0 (game_flow2.cpp)
void display_hold2(u32 v);                                     // 0x267bc4 (game_flow2.cpp)
void death_timer_clear2();                                     // 0xb65e4 (game_flow2.cpp)
void music_player_set_mix2(f32 fade, void* player, u32 mix);   // 0xcb810 (music2.cpp)
}  // namespace gowc::game

namespace gowc::harness {
namespace {

constexpr u32 kGow2SaveSize = 0xa000u;
constexpr u32 kGow2SaveMagic = 0xcafebad4u;
constexpr u32 kGow2ChecksumWords = 0x27ffu;   // twins_b173.cpp:121 (first 0x9ffc bytes)
constexpr u32 kGow2ChecksumOffset = 0x9ffcu;

// Static staging buffer in the exe image (< 4 GB) so SaveStream2's 32-bit addresses remain valid.
alignas(16) u8 g_snapshot_stage2[kGow2SaveSize];

template <class T>
const T& at_c(const void* base, u32 off) {
    return *reinterpret_cast<const T*>(static_cast<const u8*>(base) + off);
}
template <class T>
T& at_m(void* base, u32 off) {
    return *reinterpret_cast<T*>(static_cast<u8*>(base) + off);
}

std::string safe_fixed_str(const char* s, size_t cap) {
    if (!s) return "";
    size_t n = 0;
    while (n < cap && s[n] != '\0') ++n;
    return std::string(s, n);
}

bool movie_is_playing() { return s32(media::g_movie.stage) != 0; }

// Exact additive checksum matching game::save_data_checksum_set2 / save_data_checksum_ok2 (twins_b173.cpp:118-137).
u32 compute_save_checksum2(const u8* buf) {
    const auto* w = reinterpret_cast<const be<u32>*>(buf);
    u32 sum = 0;
    for (u32 i = 0; i < kGow2ChecksumWords; ++i) sum += u32(w[i]);
    return sum;
}

bool verify_save_checksum2(const u8* buf) {
    const u32 stored = u32(at_c<be<u32>>(buf, kGow2ChecksumOffset));
    return stored == 0u || stored == compute_save_checksum2(buf);
}

// Parse saved header from GOW2 save image (save_stream2.cpp:176-191):
// +0x00 magic (4B), +0x04 hero index (4B), +0x08 slot0 name (0x14B), +0x1c slot0 flag (1B),
// +0x1d slot1 name (0x14B), +0x31 slot1 flag (1B), +0x32 zone name (0x14B).
struct SavedHeaderInfo2 {
    s32 hero_index = 0;
    std::string slots[2];
    u8 flags[2] = {0, 0};
    std::string zone;
    std::string primary_level;
};

SavedHeaderInfo2 parse_saved_header2(const u8* buf) {
    SavedHeaderInfo2 info;
    info.hero_index = s32(at_c<be<s32>>(buf, 4));
    info.slots[0] = safe_fixed_str(reinterpret_cast<const char*>(buf + 0x08), 0x14);
    info.flags[0] = buf[0x1c];
    info.slots[1] = safe_fixed_str(reinterpret_cast<const char*>(buf + 0x1d), 0x14);
    info.flags[1] = buf[0x31];
    info.zone = safe_fixed_str(reinterpret_cast<const char*>(buf + 0x32), 0x14);
    if (!info.slots[0].empty() && info.flags[0] != 0) info.primary_level = info.slots[0];
    else if (!info.slots[1].empty() && info.flags[1] != 0) info.primary_level = info.slots[1];
    else if (!info.slots[0].empty()) info.primary_level = info.slots[0];
    else info.primary_level = info.slots[1];
    return info;
}

// snapshot_save {path}
void cmd_snapshot_save2(const Args& in, Reply& out) {
    const std::string path = in.str("path");
    if (path.empty()) {
        out.fail("snapshot_save requires path");
        return;
    }
    if (movie_is_playing()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    const s32 flow = s32(g_00577de8);
    if (flow != 0xb) {
        out.fail("snapshot_save requires playing state (flow_state 11), currently " + std::to_string(flow));
        return;
    }
    if (s32(g_0054ed04) >= 0) {
        out.fail("checkpoint reload in progress");
        return;
    }
    if (!u32(g_005761f4) || !u32(g_00576790) || !u32(g_0058b930)) {
        out.fail("game globals not initialized");
        return;
    }
    const game::LevelSystem2& ls = game::level_system2();
    if (!ls.levels[0] || !ls.levels[1] || !ls.zone) {
        out.fail("level system not initialized");
        return;
    }
    if (!u32(g_follow_vols2.state)) {
        out.fail("follow camera not ready for snapshot save");
        return;
    }
    u8* pl = ptr<u8>(u32(g_00577968));
    u8* cr = pl ? ptr<u8>(u32(at_c<be<u32>>(pl, 4))) : nullptr;
    auto* node = cr ? ptr<engine::WorldNode>(u32(at_c<be<u32>>(cr, 4))) : nullptr;
    if (!pl || !cr || !node) {
        out.fail("no hero present");
        return;
    }

    // Mirror checkpoint_save2 (save_stream2.cpp:216-226): keep hero creature's start matrix (+0x10..+0x4f)
    // from its instance's current local/world transform.
    const engine::Mat4* m = &node->local;
    if (s16(node->joint) != -1) {
        if (u64(node->stamp) != u64(engine::g_xform_stamp)) {
            engine::node_update_world(node, engine::g_xform_stamp);
        }
        m = &node->world;
    }
    *reinterpret_cast<engine::Mat4*>(cr + 0x10) = *m;

    std::memset(g_snapshot_stage2, 0, sizeof(g_snapshot_stage2));
    const s32 bytes = game::game_save_to2(g_snapshot_stage2, kGow2SaveSize - 4u);
    if (bytes <= 0) {
        out.fail("snapshot_save failed (save buffer full or stream error)");
        return;
    }
    at_m<be<u32>>(g_snapshot_stage2, kGow2ChecksumOffset) = compute_save_checksum2(g_snapshot_stage2);

    const std::string resolved = detail::full_path_utf8(path);
    std::FILE* fp = detail::open_file_utf8(resolved, "wb");
    if (!fp) {
        out.fail("snapshot_save could not open output file: " + resolved);
        return;
    }
    const size_t written = std::fwrite(g_snapshot_stage2, 1, sizeof(g_snapshot_stage2), fp);
    const int closed = std::fclose(fp);
    if (written != sizeof(g_snapshot_stage2) || closed != 0) {
        out.fail("snapshot_save failed writing output file: " + resolved);
        return;
    }

    const SavedHeaderInfo2 hdr = parse_saved_header2(g_snapshot_stage2);
    std::vector<std::string> slots = {hdr.slots[0], hdr.slots[1]};
    out.set_str("path", resolved);
    out.set_int("bytes", bytes);
    out.set_int("file_bytes", kGow2SaveSize);
    out.set_str("level", hdr.primary_level);
    out.set_str("zone", hdr.zone);
    out.set_raw("slots", json_array(slots));
    out.set_int("hero_index", hdr.hero_index);
}

// snapshot_load {path}
void cmd_snapshot_load2(const Args& in, Reply& out) {
    const std::string path = in.str("path");
    if (path.empty()) {
        out.fail("snapshot_load requires path");
        return;
    }
    if (movie_is_playing()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    if (!u32(g_005761f4) || !u32(g_00576790)) {
        out.fail("game not booted yet");
        return;
    }
    if (s32(g_0054ed04) >= 0) {
        out.fail("checkpoint reload already in progress");
        return;
    }
    const s32 flow = s32(g_00577de8);
    if (flow != 3 && flow != 0xb && flow != 0xc && flow != 0xe) {
        out.fail("snapshot_load requires menu, playing, paused, or death state (3/11/12/14), currently " +
                 std::to_string(flow));
        return;
    }
    const game::LevelSystem2& ls = game::level_system2();
    if (!ls.levels[0] || !ls.levels[1] || !ls.zone) {
        out.fail("level system not initialized");
        return;
    }
    if (s32(ls.count) < 0 || s32(ls.count) >= 32) {
        out.fail("level queue is full (" + std::to_string(s32(ls.count)) + "/32)");
        return;
    }

    const std::string resolved = detail::full_path_utf8(path);
    std::FILE* fp = detail::open_file_utf8(resolved, "rb");
    if (!fp) {
        out.fail("snapshot_load could not open file: " + resolved);
        return;
    }
    const size_t got = std::fread(g_snapshot_stage2, 1, sizeof(g_snapshot_stage2), fp);
    const int extra = std::fgetc(fp);
    std::fclose(fp);
    if (got != sizeof(g_snapshot_stage2) || extra != EOF) {
        out.fail("snapshot file must be exactly " + std::to_string(kGow2SaveSize) + " bytes (got " +
                 std::to_string(got) + ")");
        return;
    }
    const u32 magic = u32(at_c<be<u32>>(g_snapshot_stage2, 0));
    if (magic != kGow2SaveMagic) {
        out.fail("invalid GOW2 snapshot magic (expected 0xcafebad4)");
        return;
    }
    if (!verify_save_checksum2(g_snapshot_stage2)) {
        out.fail("GOW2 snapshot checksum mismatch");
        return;
    }
    const SavedHeaderInfo2 hdr = parse_saved_header2(g_snapshot_stage2);
    if (hdr.primary_level.empty()) {
        out.fail("GOW2 snapshot contains no level slot names");
        return;
    }

    // Install into GOW2's save data buffer and restore via the loaded-save flow (g_00577e1c = 1).
    std::memcpy(g_00581920, g_snapshot_stage2, sizeof(g_snapshot_stage2));
    game::hero_warp_clear2();
    gow2_clear_level_load_flags();

    const char* mode = "playing_load";
    if (flow == 3) {
        // Mirror game_flow_load_frame2 (game_flow2.cpp:920-923): raise loaded-save flag (+0x1ec = g_00577e1c)
        // and fade out -> level_shell_leave2 -> checkpoint_restart2 -> state 9 -> state 11.
        g_00577e28 = 0u;
        g_00576830 = 0u;
        g_00576834 = 0u;
        g_00577e54 = 0u;
        g_00577e5c = 0u;
        g_00577e1c = 1u;
        game::game_flow_quit_to_fade2();
        mode = "menu_load";
    } else {
        if (flow == 0xc) {
            *ptr<be<u32>>(u32(g_005761f4) + 0x21c) = u32(g_00577e04);
            if (u32(g_00576830) != 0) g_00577d8c = 0u;
            game::display_hold2(0u);
        } else if (flow == 0xe) {
            game::death_timer_clear2();
            if (u32(g_0058b930)) game::music_player_set_mix2(1.0f, ptr<void>(u32(g_0058b930)), 0);
        }
        game::game_flow_continue2();
        // Raise loaded-save flag (+0x1ec = g_00577e1c) after game_flow_continue2() clears it so
        // save_snapshot_restore2 / player_state_restore2 restore exact health, story flags (+0x40),
        // play time, options, and stats. Clear fade alpha (+0x1e8) so state 11 is immediately visible
        // and accepts input, matching menu_load.
        g_00577e1c = 1u;
        g_00577e18 = 0.0f;
    }

    std::vector<std::string> slots = {hdr.slots[0], hdr.slots[1]};
    out.set_bool("loading", true);
    out.set_str("mode", mode);
    out.set_int("from_flow_state", flow);
    out.set_str("level", hdr.primary_level);
    out.set_str("zone", hdr.zone);
    out.set_raw("slots", json_array(slots));
    out.set_int("hero_index", hdr.hero_index);
}

}  // namespace

void register_snapshot_commands() {
    add_command("snapshot_save", kGameThread, cmd_snapshot_save2,
                "save a full GOW2 save-image snapshot (0xa000 bytes, DATA*.BIN format) to {path}");
    add_command("snapshot_load", kGameThread, cmd_snapshot_load2,
                "load a GOW2 save-image snapshot from {path} via the loaded-save restore path (menu or playing)");
}

}  // namespace gowc::harness
