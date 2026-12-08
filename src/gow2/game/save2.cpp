// SuperMedo God of War Collection PC - decompiled GOW2: the game flow's boot state (state 0, 0xb6158; GOW1
// game_flow_boot_frame) and the save start it waits on: the save manager (0x577ea8) and its status block
// (0x543718: +0 the slot (-2 none), +4 the auto load's step, +8, +0xc the start check's step).
#include <initializer_list>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <ctime>

#include "gow1/core/log.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/savedata/save_data.h"
#include "gow2/game/level_system2.h"
#include "gowc/types.h"
#include "sdk/ps3_api.h"
#include "sdk/savedata.h"

extern "C" {
extern gowc::u8 g_00577ea8[0x7c8];      // the save manager (GOW1 g_save_manager 0x53b188)
extern gowc::u8 g_00543718[0x18];       // the save status
extern gowc::u8 g_005436a0[0x78];       // +0x48 set until the boot state's first frame ran
extern gowc::be<gowc::f32> g_00577e0c[3];   // the game flow's colour (flow block 0x577c30 +0x1dc)
extern gowc::be<gowc::u32> g_00577e20;   // (flow block +0x1f0) cleared by the boot state
extern gowc::be<gowc::u32> g_005761f4;  // the game object
extern gowc::be<gowc::s32> g_00577de8;  // the game flow's state
extern gowc::u8 g_006b9f0c[0x10];       // the fade colour and alpha (GOW1 0x563a08)
extern gowc::u8 g_00577c30[0x278];      // the game flow's block: +0xb4 the 7 x 6 level words (0xa8 bytes)
extern gowc::be<gowc::u32> g_00576790;  // the "GBL_Global" block (+0x3e0 the level cost tables, self-relative)
extern gowc::be<gowc::u32> g_00577e48;  // (flow +0x218) set while the menu is left
extern gowc::be<gowc::f32> g_0056baec;  // the frame's step in seconds
extern gowc::u8 g_0058b934[];           // the statistics (words)
extern gowc::be<gowc::u32> g_00576768;  // whole seconds played
extern gowc::be<gowc::u32> g_00577968;  // the player
}

extern "C" gowc::u8 g_005775b8[0x3b4];   // the hero state (hero_stats2.cpp)
extern "C" gowc::u8 g_00576758[0xd8];    // the game strings (messages2.cpp): +0xc0 "Empty", +0xc4.. the difficulties
extern "C" gowc::be<gowc::u32> g_00576764;   // the language (0..8)

namespace gowc::ps3std { std::tm* localtime_tz(std::time_t* timer); }   // 0x36ac10

namespace gowc::platform { void trophy_unlock(s32 id); }   // 0x148340
namespace gowc::game {

void game_messages_init2(u8* game);     // 0x34968 (messages2.cpp)
void game_strings_init2();              // 0x44574 (messages2.cpp)
s32 game_msg_line2(u32 game, s32 id, s32 i, bep<const char>* out);   // 0x31a70 (messages2.cpp)
const char* month_name2(s32 m);        // 0x444ec (messages2.cpp)
void save_slot_describe2(s32 slot);    // 0xbaea8 below
void save_unlocks_set2(u32 v);          // 0xbaa98 below
void save_options_set2(u32 v);          // 0xbabf8 below
s32 save_highest_flag2();               // 0xbaa48 below
void save_levels_apply2(u8* p);         // 0xb4724 below
void game_prompts_redraw2(u32 g);       // 0x31bc0 (game_object2.cpp)
void game_button_targets_set2(u8* g, u32 button, u32 target);   // 0x2f620 (game_object2.cpp)
s64 save_file_mtime2(s32 i);            // 0xba9f8 (twins_b173.cpp)
u32 save_data_checksum_ok2();           // 0xbac5c (twins_b173.cpp)
void player_state_snapshot2(u8* dst);   // 0x94f34 (save_snapshot2.cpp)
void hero_item_give2(u8* p, u32 item, u32 count, u32 note);   // 0x8e0a0 (hero_stats2.cpp)
u8* save_slot_record2(s32 i);           // 0xbaa28 below
const char* level_list_name2(s32 i);    // 0xb4b50 below

namespace {

template <class T> be<T>& at(u8* base, u32 off) { return *reinterpret_cast<be<T>*>(base + off); }
u8* mgr() { return g_00577ea8; }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* status() { return g_00543718; }

}  // namespace

// @gow2 0014704c  GOW1 save_auto_load_thread 0xfca6c: the same, for BCUS98229_GOW2
void save_auto_load_thread2(u64 arg) {
    auto* m = reinterpret_cast<SaveManager*>(static_cast<std::uintptr_t>(arg));
    core::log_printf("thr_auto_load() start\n");
    static CellSaveDataSetBuf buf;               // PS3: on the thread's stack, the file list after it
    static CellSaveDataFileStat list[32];
    std::memset(&buf, 0, sizeof(buf));
    buf.fileListMax = u32(m->file_count);
    const u32 bytes = u32(m->file_count) * u32(sizeof(CellSaveDataFileStat));
    std::memset(list, 0, sizeof(list));
    buf.bufSize = bytes;
    buf.buf = list;
    const s32 ret = cellSaveDataAutoLoad2(0, "BCUS98229_GOW2", 0, &buf, save_auto_load_stat, save_auto_load_file,
                                          0xffffffffu, m);
    core::log_printf("cellSaveDataAutoLoad2() : 0x%x\n", ret);
    save_set_result(m, ret);
    core::log_printf("thr_auto_load() end\n");
    m->thread_state = 2;
    sys_ppu_thread_exit(0);
}

// @gow2 00146ccc  GOW1 save_auto_load_start 0xfc6ec (0: started, -1: not)
s32 save_auto_load_start2(SaveManager* m) {
    m->thread_state = 1;
    be<u64> id;
    const s32 r = sys_ppu_thread_create(&id, save_auto_load_thread2, u64(addr_of(m)), 0x3e9, 0x4000, 0, "AUTO_LOAD");
    if (r == 0) return 0;
    core::log_printf("sys_ppu_thread_create() failed: 0x%x\n", r);
    return -1;
}

// @gow2 000baea8  (GOW1 save_slot_describe 0xa8720) slot record `slot` (+0x3c4, 0x10 bytes: +0 0xcafebad4 when used,
// +4 the play time in whole seconds, +8 the save point, +0xa the difficulty, +0xb set: a bonus play) described into
// the one set of texts (+0x2d0 the name, +0x300 the date, +0x330 the time, +0x360 the detail; "Empty" and blanks
// for an unused one), which the game object's +0xec..+0xf8 then name. The date is laid out by the language
// (0x576764): 0 US 12-hour, 1/3/6/7/8 day first, 2 "day." first; 4, 5 and anything past 8 keep the last text of the
// date buffer (+0x7a0)
void save_slot_describe2(s32 slot) {
    u8* m = mgr();
    char* name = reinterpret_cast<char*>(m + 0x2d0);
    char* date = reinterpret_cast<char*>(m + 0x300);
    char* time = reinterpret_cast<char*>(m + 0x330);
    char* detail = reinterpret_cast<char*>(m + 0x360);
    std::strcpy(name, ptr<const char>(u32(*reinterpret_cast<be<u32>*>(g_00576758 + 0xc0))));
    date[0] = 0;
    time[0] = 0;
    detail[0] = 0;
    u8* r = m + 0x3c4 + 0x10 * u32(slot);
    if (at<u32>(r, 0) == 0xcafebad4u) {
        const s32 point = s16(u16(at<u16>(r, 8)));
        if (point <= 0) {
            std::memcpy(name, "* Not A Save Point *", 21);
        } else {
            bep<const char> text;
            if (game_msg_line2(u32(g_005761f4), point + 600, 0, &text) == 0) {
                std::sprintf(name, "Save Point %d", point);
            } else {
                std::strncpy(name, text.get(), 0x30);
                name[0x2f] = 0;
            }
        }
        std::time_t when = std::time_t(s64(at<u64>(p8(at<u32>(m, 0)) , 0x10 + 0x18 * u32(slot))));
        const std::tm* t = ps3std::localtime_tz(&when);
        char* buf = reinterpret_cast<char*>(m + 0x7a0);
        const char* shown = buf;
        if (!t) {
            shown = "Invalid Date";
        } else {
            const u32 lang = g_00576764;
            const s32 mon = t->tm_mon + 1, year = t->tm_year + 1900;
            if (lang <= 8) {
                const u64 bit = u64(1) << lang;
                if (bit & 0x1ca) {
                    std::sprintf(buf, "%2d %s %d %02d:%02d:%02d", t->tm_mday, month_name2(mon), year, t->tm_hour,
                                 t->tm_min, t->tm_sec);
                } else if (bit & 1) {
                    s32 hour = t->tm_hour;
                    const char* half;
                    if (hour > 11) {
                        half = " PM";
                        if (hour > 12) hour -= 12;
                    } else {
                        half = " AM";
                        if (hour <= 0) hour = 12;
                    }
                    std::sprintf(buf, "%s %2d, %d %2d:%02d:%02d%s", month_name2(mon), t->tm_mday, year, hour, t->tm_min,
                                 t->tm_sec, half);
                } else if (bit & 4) {
                    std::sprintf(buf, "%2d. %s %d %02d:%02d:%02d", t->tm_mday, month_name2(mon), year, t->tm_hour,
                                 t->tm_min, t->tm_sec);
                }
            }
        }
        std::strcpy(date, shown);
        const s32 secs = s32(at<u32>(r, 4));
        std::sprintf(time, "%d:%02d:%02d", secs / 3600, (secs - secs / 3600 * 3600) / 60, secs % 60);
        std::strcpy(detail, ptr<const char>(u32(*reinterpret_cast<be<u32>*>(g_00576758 + 0xc4 + 4 * u32(r[0xa])))));
        if (r[0xb] != 0) std::memcpy(detail + std::strlen(detail), " [IconBonusPlay]", 17);
        const size_t n = std::strlen(detail);
        detail[n] = ' ';
        detail[n + 1] = ' ';
        detail[n + 2] = 0;
        std::strcat(detail, time);
    }
    u8* g = p8(u32(g_005761f4));
    at<u32>(g, 0xec) = addr_of(name);
    at<u32>(g, 0xf0) = addr_of(date);
    at<u32>(g, 0xf4) = addr_of(time);
    at<u32>(g, 0xf8) = addr_of(detail);
}

// @gow2 000bb418  each of the ten slot records (+0x3c4, 0x10 bytes) marked used (0xcafebad4) described (always 0)
s32 save_check_slots2() {
    for (s32 i = 0; i < 10; ++i)
        if (at<u32>(mgr(), 0x3c4 + 0x10 * u32(i)) == 0xcafebad4u) save_slot_describe2(i);
    return 0;
}

// @gow2 000bb64c  GOW1 save_auto_load_step 0xa8de8 (its 0x53b5f0 flag is the manager's +0x7c0 here; the step is the
// status's +4): the start's auto load, one step a frame (1: done)
s32 save_auto_load_step2() {
    SaveManager& m = *reinterpret_cast<SaveManager*>(mgr());
    be<s32>& step = at<s32>(status(), 4);
    be<u32>& loaded = at<u32>(mgr(), 0x7c0);
    switch (s32(step)) {
    case 0:
        if (u32(loaded) != 0) {
            step = 0;
            return 1;
        }
        m.slot = -1;
        m.thread_state = 0;
        m.bound_elsewhere = 0;
        m.result = 1;
        m.files_ok = 0;
        m.files_bad = 0;
        m.file_cursor = 0;
        m.sdk_result = 0;
        m.need_kb = 0;
        save_auto_load_start2(&m);
        step = s32(step) + 1;
        return 0;
    case 1:
        if (u32(m.thread_state) == 2) step = 2;
        return 0;
    case 2:
        if (u32(m.result) == 0 && save_check_slots2() == 0) {
            step = s32(step) + 1;
            return 0;
        }
        loaded = 0;   // (the slot check's nonzero answer stores the result, 0 there; it never answers so)
        step = 0;
        return 1;
    case 3:
        loaded = 1;
        step = 0;
        return 1;
    default:
        return 0;
    }
}

// @gow2 000bacd4  the status block cleared (no slot); the manager's 0x280-byte save data cleared once
s32 save_status_reset2() {
    at<u32>(status(), 8) = 0;
    at<s32>(status(), 0) = -2;
    at<u32>(status(), 4) = 0;
    if (mgr()[0x2bc] == 0) {
        mgr()[0x2bc] = 1;
        std::memset(mgr() + 0x30, 0, 0x280);
    }
    return 0;
}

// @gow2 000bad38  the status cleared for a save of kind `mode` (the manager's +0x2c0): the slot asked for (+0x10)
// -1, +0xc 0; the manager's +0x2b8 1 and +0x2c4 whether the kind is 1 or 8
u32 save_status_reset_for2(s32 mode) {
    save_status_reset2();
    at<s32>(mgr(), 0x2c0) = mode;
    at<u32>(status(), 0xc) = 0;
    at<u32>(mgr(), 0x2b8) = 1;
    at<s32>(status(), 0x10) = -1;
    at<u32>(mgr(), 0x2c4) = (mode == 1 || mode == 8) ? 1u : 0u;
    return 0;
}

// @gow2 000badb4  GOW1 save_status_reset_for_load 0xa8678: the status cleared, the slot asked for (+0x10) -1 and +0xc 0
u32 save_status_reset_for_load2() {
    save_status_reset2();
    at<s32>(status(), 0x10) = -1;
    at<u32>(status(), 0xc) = 0;
    return 0;
}

// @gow2 000badec  GOW1 save_check_restart 0xa8560: the status cleared, its +0xc too
u32 save_check_restart2() {
    save_status_reset2();
    at<u32>(status(), 0xc) = 0;
    return 0;
}

// @gow2 000bae1c  GOW1 save_reset 0xa8524
s32 save_reset2() {
    save_status_reset2();
    at<u32>(mgr(), 0x2cc) = 0;
    at<s32>(status(), 0xc) = 0;
    at<u32>(mgr(), 0x2c8) = 0;
    return 0;
}

// @gow2 000bb7c0  the save start check, a step a frame: 0 nothing yet; -1 no save loaded (+0x2c8 set when the card
// said so); 1 a save was loaded (its data taken into the manager)
s32 save_start_check2() {
    be<s32>& st = at<s32>(status(), 0xc);
    switch (s32(st)) {
    case 0:
        st = 1;
        return 0;
    case 1:
        if (save_auto_load_step2() != 0) st = s32(st) + 1;
        return 0;
    case 2:
        if (at<u32>(mgr(), 0x7c0) == 0) {
            if (at<s32>(mgr(), 0xc) == 2) at<u32>(mgr(), 0x2c8) = 1;
            st = -1;
            return -1;
        }
        at<u32>(mgr(), 0x2cc) = mgr()[0x28];
        save_unlocks_set2(at<u32>(mgr(), 0x460));
        save_options_set2(at<u32>(mgr(), 0x464));
        std::memcpy(mgr() + 0x30, mgr() + 0x470, 0x280);
        save_levels_apply2(mgr() + 0x6f0);
        st = -1;
        return 1;
    default:
        return 0;
    }
}

// @gow2 000b3df8  the fade's colour, its alpha held to 0..1
void fade_colour_set2(f32 r, f32 g, f32 b, f32 a) {
    if (!(a > 0.0f) || !(a < 1.0f)) a = a > 0.0f ? 1.0f : 0.0f;
    auto* c = reinterpret_cast<be<f32>*>(g_006b9f0c);
    c[3] = a;
    c[0] = r;
    c[1] = g;
    c[2] = b;
}

// @gow2 000b5f74  the flow started: hero `v` loaded, the fade set from the flow's colour (+0x1dc), state 8
void game_flow_start2(s32 v) {
    hero_load2(v);
    fade_colour_set2(g_00577e0c[0], g_00577e0c[1], g_00577e0c[2], 1.0f);
    g_00577de8 = 8;
}

// @gow2 000b6158  GOW1 game_flow_boot_frame: the first frame makes the messages and resets the save state; then,
// once the save start check is done, the game is told a load is wanted (+0x1d8 = 3) when there was a card problem or
// a save, and the flow starts
void game_flow_boot_frame2() {
    g_00577e20 = 0;
    if (at<u32>(g_005436a0, 0x48) != 0) {
        game_messages_init2(ptr<u8>(u32(g_005761f4)));
        game_strings_init2();
        save_reset2();
        at<u32>(g_005436a0, 0x48) = 0;
    }
    if (save_start_check2() == 0) return;
    if (at<u32>(mgr(), 0x2c8) != 0 || at<u32>(mgr(), 0x2cc) != 0) at<u32>(ptr<u8>(u32(g_005761f4)), 0x1d8) = 3;
    game_flow_start2(1);
}

// @gow2 000baa28  the save manager's record of slot i (0xa0 bytes each from +0x30)
u8* save_slot_record2(s32 i) { return mgr() + 0x30 + u32(i) * 0xa0; }

// @gow2 000baa48  the highest of the save manager's four flag bits (+0x2b0: 8 -> 3, 4 -> 2, 2 -> 1, 1 -> 0), -1 for none
s32 save_highest_flag2() {
    const u32 f = at<u32>(mgr(), 0x2b0);
    if (f & 8) return 3;
    if (f & 4) return 2;
    if (f & 2) return 1;
    return (f & 1) ? 0 : -1;
}

// @gow2 000baa98  the unlocks (bonus bits) stored in the save manager (+0x2b0), the highest difficulty bit's index to the
// game's +0x200, and the game's bonus switches from them: +0x1e4 / +0x1e8 any of the four difficulty bits, +0x1ec bit
// 4 or 8, +0x1f0 / +0x1f4 bit 8, +0x1f8 bit 0x100, +0x1fc bit 0x40 or 0x80
void save_unlocks_set2(u32 v) {
    at<u32>(mgr(), 0x2b0) = v;
    const s32 top = s16(save_highest_flag2());
    auto g = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + off); };
    g(0x200) = u32(top);
    const u32 any = (v & 0xf) != 0 ? 1u : 0u;
    g(0x1e4) = any;
    g(0x1e8) = any;
    g(0x1ec) = (v & 0xc) != 0 ? 1u : 0u;
    const u32 b8 = (v & 8) != 0 ? 1u : 0u;
    g(0x1f0) = b8;
    g(0x1f4) = b8;
    g(0x1f8) = (v >> 8) & 1u;
    g(0x1fc) = (v & 0xc0) != 0 ? 1u : 0u;
}

// @gow2 000babf8  the options word stored in the save manager (+0x2b4); its bits 0 and 1 to the game's +0x1dc / +0x1e0
void save_options_set2(u32 v) {
    at<u32>(mgr(), 0x2b4) = v;
    auto g = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + off); };
    g(0x1dc) = v & 1u;
    g(0x1e0) = (v >> 1) & 1u;
}

// @gow2 000baa1c  (GOW1 save_status_select 0x5103c's job) the memory card slot picked in the menus: the status's +0
void save_status_select2(s32 slot) { *reinterpret_cast<be<s32>*>(status()) = slot; }


// @gow2 0008c814  the hero state (0x5775b8) copied into the save record of the highest flagged slot (none: slot 0),
// moved on to the next slots (up to 3) while the record's +0x5c is 0: +0x5c, +0x70, the halves +0x74..+0x84 (not
// +0x7a), the bytes +0x89..+0x94 (not +0x8d) and +0x9c, and +0x54 or-ed in. Checked against the asm.
void save_hero_to_record2(u8* /*player*/) {
    s32 k = s16(save_highest_flag2());
    if (k < 0) k = 0;
    u8* rec = save_slot_record2(k);
    while (f32(*reinterpret_cast<be<f32>*>(rec + 0x5c)) == 0.0f && k <= 2) rec = save_slot_record2(++k);   // TOC 0x53a758
    const u8* h = g_005775b8;
    auto cp32 = [&](u32 o) { *reinterpret_cast<be<u32>*>(rec + o) = u32(*reinterpret_cast<const be<u32>*>(h + o)); };
    auto cp16 = [&](u32 o) { *reinterpret_cast<be<u16>*>(rec + o) = u16(*reinterpret_cast<const be<u16>*>(h + o)); };
    cp32(0x70);
    for (u32 o : {0x74u, 0x76u, 0x78u, 0x7cu, 0x7eu, 0x80u, 0x82u, 0x84u}) cp16(o);
    for (u32 o : {0x89u, 0x8au, 0x8bu, 0x8cu, 0x8eu, 0x8fu, 0x90u, 0x91u, 0x92u, 0x93u, 0x94u, 0x9cu}) rec[o] = h[o];
    cp32(0x5c);
    *reinterpret_cast<be<u32>*>(rec + 0x54) =
        u32(*reinterpret_cast<be<u32>*>(rec + 0x54)) | u32(*reinterpret_cast<const be<u32>*>(h + 0x54));
}

// @gow2 000b42f8  the flow block's level word (i, j) (+0xb4, 6 words a row). Checked against the asm.
s32 flow_level_word2(s32 i, s32 j) { return at<s32>(g_00577c30, 0xb4 + u32(i * 6 + j) * 4); }

// @gow2 000b42d0  the flow block's level word (i, j) set. Checked against the asm.
void flow_level_word_set2(s32 i, s32 j, s32 v) { at<s32>(g_00577c30, 0xb4 + u32(i * 6 + j) * 4) = v; }

// @gow2 000b4324  level row i's word j (columns 0..5: was inverted, `j > 5`) or, past column 5, its
// cost: over columns 0..5, the cost
// table i of the GBL_Global block (+0x3e0, self-relative words; 12-byte entries: +0 the price, +4 the limit) prices
// each column's count: columns 0 and 2 what is left under the limit (limit - word, at least 0), the others the word
// held to the limit; each price x count + 0.5 taken whole (toward 0) and summed. Checked against the asm.
s32 flow_level_cost2(s32 i, s32 j) {
    if (j <= 5) return flow_level_word2(i, j);   // (cmpwi r4, 5; ble: the word, 0xb42f8)
    u8* gbl = p8(u32(g_00576790));
    const s32 tw = s32(at<u32>(gbl, 0x3e0));
    // (PS3: a zero word gives address 0 and the reads below go to low memory; the tables are always there, so the
    // port reads zeros instead)
    u8* tabs = tw ? gbl + 0x3e0 + (tw >> 12) : nullptr;
    u8* entry = tabs ? tabs + u32(i) * 4 : nullptr;
    const s32 ew = entry ? s32(at<u32>(entry, 0)) : 0;
    u8* tab = ew ? entry + (ew >> 12) : nullptr;
    s32 sum = 0;
    for (s32 c = 0; c < 6; ++c) {
        s32 n = flow_level_word2(i, c);
        const f32 price = tab ? f32(at<f32>(tab, u32(c) * 12)) : 0.0f;
        const s32 lim = tab ? s32(at<u32>(tab, u32(c) * 12 + 4)) : 0;
        if (c == 0 || c == 2) {
            n = lim - n;
            if (n < 0) n = 0;
        } else if (n > lim) {
            n = lim;
        }
        sum += s32(std::fmaf(price, f32(n), 0.5f));
    }
    return sum;
}

// @gow2 000b4724  the level words loaded (0xa8 bytes from `p` to the flow block's +0xb4); the game's +0x158 = 1 + the
// count of leading rows (at most 6) whose cost is nonzero. Checked against the asm.
void save_levels_apply2(u8* p) {
    std::memmove(g_00577c30 + 0xb4, p, 0xa8);
    s32 i = 0;
    for (;;) {
        if (flow_level_cost2(i, 0) == 0) break;
        const bool last = i == 5;
        ++i;
        if (last) break;
    }
    at<s32>(p8(u32(g_005761f4)), 0x158) = i + 1;
}

// @gow2 000b4858  level row i (6 words) kept in the flow block's +0x164 (copied front to back, or back to front when
// the row lies below it, as a memmove). Checked against the asm.
void flow_level_row_keep2(s32 i) { std::memmove(g_00577c30 + 0x164, g_00577c30 + 0xb4 + u32(i) * 24, 24); }

// @gow2 000b48ec  the current level row (the game's +0x29c - 1) kept (0xb4858) and its cost to the end (column 6: the
// next row's first word, while the row costs anything at all) at the flow's +0x17c; then the row filled from now: the
// play time (the flow's +0xa4, else the seconds played), the statistics' +0x10, +0xc, +0x40, +0x2c and the flow's
// +0x180; its new cost at +0x184. Checked against the asm.
void flow_level_row_fill2() {
    const s32 i = at<s32>(p8(u32(g_005761f4)), 0x29c) - 1;
    flow_level_row_keep2(i);
    const s32 before = flow_level_cost2(i, 0) != 0 ? flow_level_cost2(i, 6) : 0;
    u32 played = at<u32>(g_00577c30, 0xa4);
    at<s32>(g_00577c30, 0x17c) = before;
    if (played == 0) played = u32(g_00576768);
    flow_level_word_set2(i, 0, s32(played));
    flow_level_word_set2(i, 1, at<s32>(g_0058b934, 0x10));
    flow_level_word_set2(i, 2, at<s32>(g_0058b934, 0xc));
    flow_level_word_set2(i, 3, at<s32>(g_0058b934, 0x40));
    flow_level_word_set2(i, 4, at<s32>(g_0058b934, 0x2c));
    flow_level_word_set2(i, 5, at<s32>(g_00577c30, 0x180));
    at<s32>(g_00577c30, 0x184) = flow_level_cost2(i, 6);
}

// @gow2 000bae58  the player's state taken for the save (0x94f34) into the slot record of difficulty `d` (+0x30, 0xa0
// bytes each), when there is a player. Checked against the asm.
void save_player_to_record2(s32 d) {
    if (u32(g_00577968) == 0) return;
    player_state_snapshot2(mgr() + 0x30 + u32(d) * 0xa0);
}

// @gow2 000b4b50  the i-th name of the level list: the first time (0x5436a0 +4 set) message 8's line is copied into
// 0x5436a8 (63 characters; its default "?,?,?,?") and split at its commas, the parts' starts kept in the flow
// block's +0x1a8 words; then word i. Checked against the asm.
const char* level_list_name2(s32 i) {
    auto names = [](s32 k) -> be<u32>& { return at<u32>(g_00577c30, 0x1a8 + u32(k) * 4); };
    if (at<u32>(g_005436a0, 4) != 0) {
        at<u32>(g_005436a0, 4) = 0;
        char* list = reinterpret_cast<char*>(g_005436a0 + 8);
        bep<const char> out;
        if (game_msg_line2(u32(g_005761f4), 8, 0, &out) != 0) {
            std::strncpy(list, out.get(), 0x3f);
            g_005436a0[0x47] = 0;
        }
        names(0) = addr_of(list);
        s32 k = 1;
        for (char* p = list; (p = std::strchr(p, ',')) != nullptr; ++k) {
            *p++ = 0;
            names(k) = addr_of(p);
        }
    }
    return ptr<const char>(u32(names(i)));
}

// @gow2 000b47c4  level row i (6 words) put back from the flow block's +0x164 (where 0xb4858 kept it; a memmove).
// Checked against the asm.
void flow_level_row_restore2(s32 i) { std::memmove(g_00577c30 + 0xb4 + u32(i) * 24, g_00577c30 + 0x164, 24); }

// @gow2 000b4a9c  seconds as "h:mm:ss" in the flow block's +0x188; that text. Checked against the asm.
const char* flow_time_text2(s32 t) {
    char* out = reinterpret_cast<char*>(g_00577c30 + 0x188);
    const s32 h = t / 3600, m = (t - h * 3600) / 60, sec = t - (t / 60) * 60;
    std::snprintf(out, 0x20, "%d:%02d:%02d", h, m, sec);
    return out;
}

// @gow2 000b4c80  the rank name (0xb4b50) of level row i's column j (j <= 6: the GBL_Global block's cost table i (+0x3e0)
// entry j, its +8 word: the count of thresholds (low 12 bits) and their self-relative table (the word >> 12); the value
// 0xb4324(i, j) takes rank k for the highest threshold k - 1 it reaches: at or above it, or for columns 0 and 2 (times
// / counts where less is better) below it; none: rank 0). j = 7: `i` is the game's total, ranked by the block's +0x3e4
// word the same way (a threshold at or below it), and the bonus bits earned (the save manager +0x2b0 = 0x578158: 0x10 / 0x20 / 0x40 / 0x80 for
// ranks 0..3) decide the game's +0x15c (rank + 1 when better than the best held, else 0); the bits of ranks up to this
// one stored (0xbaa98), items 0x17 (and 0x18 from rank 1) given to the player, and every slot record's +0x54 0x400000
// (0xc00000 from rank 1). Checked against the asm.
const char* flow_level_rank2(s32 i, s32 j) {
    u8* gbl = p8(u32(g_00576790));
    u8* base = gbl + 0x3e0;
    // (PS3: a zero self-relative word gives a low address and its reads go to low memory; the tables are always
    // there, so the port reads zeros instead, as flow_level_cost2 does)
    auto rel = [](u8* at_) -> u8* {
        if (!at_) return nullptr;
        const s32 v = s32(at<u32>(at_, 0));
        return v ? at_ + (v >> 12) : nullptr;
    };
    auto thr = [](u8* tab, s32 k) -> s32 { return tab ? s32(at<u32>(tab, u32(k) * 4)) : 0; };
    if (j <= 6) {
        u8* tabs = rel(base);
        u8* tab = tabs ? rel(tabs + u32(i) * 4) : nullptr;
        u8* ent = tab ? tab + u32(j) * 12 : nullptr;
        const s32 cost = flow_level_cost2(i, j);
        const s32 n = ent ? s32(u32(at<u32>(ent, 8)) & 0xfffu) : 0;
        u8* ts = ent ? rel(ent + 8) : nullptr;
        s32 k = n;
        for (; k >= 1; --k) {
            const s32 t = thr(ts, k - 1);
            if ((j == 0 || j == 2) ? cost < t : cost >= t) break;
        }
        return level_list_name2(k < 0 ? 0 : k);
    }
    const s32 n = s32(u32(at<u32>(base, 4)) & 0xfffu);
    u8* ts = rel(base + 4);
    s32 k = n;
    while (k >= 1 && thr(ts, k - 1) > i) --k;
    if (k < 0) k = 0;
    u32 bits = at<u32>(mgr(), 0x2b0);   // (0x578158, the unlocks)
    const s32 held = (bits & 0x80) ? 3 : (bits & 0x40) ? 2 : (bits & 0x20) ? 1 : (bits & 0x10) ? 0 : -1;
    at<s32>(p8(u32(g_005761f4)), 0x15c) = held < k ? k + 1 : 0;
    if (k == 0) bits |= 0x10u;
    else if (k == 1) bits |= 0x30u;
    else if (k == 2) bits |= 0x70u;
    else if (k == 3) bits |= 0xf0u;
    save_unlocks_set2(bits);
    if (u32(g_00577968) != 0) {
        hero_item_give2(p8(u32(g_00577968)), 0x17, 1, 0);
        if (k > 0) hero_item_give2(p8(u32(g_00577968)), 0x18, 1, 0);
    }
    for (s32 r = 0; r <= 3; ++r) {
        u8* rec = save_slot_record2(r);
        const u32 v = at<u32>(rec, 0x54);
        at<u32>(rec, 0x54) = v | (k > 0 ? 0x00c00000u : 0x00400000u);
    }
    return level_list_name2(k);
}

// @gow2 000b5028  the level results page: for the current row (the game's +0x29c - 1) its play time as text (+0x160)
// and each column's word and rank name (+0x164.. pairs, columns 1..6 from +0x168); a cost (flow +0x184) below the
// one kept (+0x17c) puts the row back (0xb47c4) and clears both. Then every row's total and rank (+0x198 + 8k /
// +0x19c + 8k) summed into +0x1d0; with all 7 levels open (+0x158 7) and the last row played: trophy 0x20 and the
// game's rank (+0x1d4). Checked against the asm.
void flow_level_results2() {
    auto gw = [](u32 off) -> be<u32>& { return at<u32>(p8(u32(g_005761f4)), off); };
    const s32 i = s32(gw(0x29c)) - 1;
    gw(0x160) = addr_of(flow_time_text2(flow_level_cost2(i, 0)));
    gw(0x164) = addr_of(flow_level_rank2(i, 0));
    for (s32 j = 1; j <= 6; ++j) {
        gw(0x160 + u32(j) * 8) = u32(flow_level_cost2(i, j));
        gw(0x164 + u32(j) * 8) = addr_of(flow_level_rank2(i, j));
    }
    if (s32(at<u32>(g_00577c30, 0x184)) < s32(at<u32>(g_00577c30, 0x17c))) {
        flow_level_row_restore2(i);
        at<u32>(g_00577c30, 0x184) = 0u;
        at<u32>(g_00577c30, 0x17c) = 0u;
    }
    gw(0x1d0) = 0u;
    for (s32 k = 0; k <= 6; ++k) {
        gw(0x198 + u32(k) * 8) = u32(flow_level_cost2(k, 6));
        gw(0x19c + u32(k) * 8) = addr_of(flow_level_rank2(k, 6));
        gw(0x1d0) = u32(gw(0x1d0)) + u32(gw(0x198 + u32(k) * 8));
    }
    if (s32(gw(0x158)) != 7) return;
    if (!(flow_level_cost2(6, 0) > 0)) return;
    platform::trophy_unlock(0x20);
    gw(0x1d4) = addr_of(flow_level_rank2(s32(gw(0x1d0)), 7));
}

// @gow2 000b53d8  the level's rating: the GBL_Global block's three self-relative tables (+0x3d4 nine float weights,
// +0x3d8 nine whole limits, +0x3dc three score thresholds) price the statistics (0x58b934): the time left under
// limit 0 (whole seconds played), the counts left under limits 1 and 2 (+0, +4), and the counts held to limits 3..8
// (+0x2c, +0x10, +0x40, +0x38 + +0x44 + +0x48, +0x4c, +0x50 + +0x54); the weighted sum taken whole (toward 0) is
// rated 0..3 by the highest threshold it reaches, and the game's +0x154 names it (0xb4b50). Checked against the asm.
void level_rating_set2() {
    u8* gbl = p8(u32(g_00576790));
    // (PS3: a zero table word reads from low memory; the tables are always there, so the port reads zeros instead)
    auto table = [&](u32 off) -> u8* {
        const s32 w = s32(at<u32>(gbl, off));
        return w ? gbl + off + (w >> 12) : nullptr;
    };
    u8* wt = table(0x3d4);
    u8* lim = table(0x3d8);
    u8* thr = table(0x3dc);
    auto W = [&](u32 k) { return wt ? f32(at<f32>(wt, k * 4)) : 0.0f; };
    auto L = [&](u32 k) { return lim ? s32(at<u32>(lim, k * 4)) : 0; };
    auto S = [](u32 off) { return s32(at<u32>(g_0058b934, off)); };
    auto left = [](s32 v) { return v >= 0 ? v : 0; };
    auto held = [](s32 v, s32 l) { return v > l ? l : v; };
    f32 sum = std::fmaf(f32(left(L(0) - s32(u32(g_00576768)))), W(0), 0.0f);   // TOC 0x53ae94
    sum = std::fmaf(f32(left(L(1) - S(0))), W(1), sum);
    sum = std::fmaf(f32(left(L(2) - S(4))), W(2), sum);
    sum = std::fmaf(f32(held(S(0x2c), L(3))), W(3), sum);
    sum = std::fmaf(f32(held(S(0x10), L(4))), W(4), sum);
    sum = std::fmaf(f32(held(S(0x40), L(5))), W(5), sum);
    sum = std::fmaf(f32(held(S(0x38) + S(0x44) + S(0x48), L(6))), W(6), sum);
    sum = std::fmaf(f32(held(S(0x4c), L(7))), W(7), sum);
    sum = std::fmaf(f32(held(S(0x50) + S(0x54), L(8))), W(8), sum);
    const s32 total = s32(sum);
    s32 rank = 3;
    for (; rank != 0; --rank)
        if (!((thr ? s32(at<u32>(thr, u32(rank - 1) * 4)) : 0) > total)) break;
    at<u32>(p8(u32(g_005761f4)), 0x154) = addr_of(level_list_name2(rank));
}

// @gow2 00038318  (GOW1 game_memory_card_images_set 0x2dccc, ten slots here) with the memory card object (+0x1e8c)
// up: its class's slot 0x40 on it, the ten image buttons (+0x1e94..) pointed at the save point pictures
// "TXR_SavePt%02d" (ids[i] > 0) or at +0x1e90, then class 22's slot 0x44. Checked against the asm.
void game_memory_card_images_set2(u8* g, const be<s32>* ids) {
    const u32 obj = at<u32>(g, 0x1e8c);
    if (obj == 0) return;
    auto* hdr = ptr<engine::ObjHdr>(obj + 4);
    engine::ObjClass* c = engine::obj_class_of(hdr);
    c->vt->slot_40(c, hdr);
    for (u32 i = 0; i < 10; ++i) {
        u32 target;
        const s32 id = ids[i];
        if (id > 0) {
            char name[24];
            std::snprintf(name, sizeof(name), "TXR_SavePt%02d", id);
            target = addr_of(engine::find_named(name));
        } else {
            target = at<u32>(g, 0x1e90);
        }
        game_button_targets_set2(g, at<u32>(g, 0x1e94 + i * 4), target);
    }
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
}

namespace {
// (0xbbc10's two copies) the loaded save taken: its unlocks (+0x460 | the earned +0x2b0) set; with any difficulty
// bit of them the four 0xa0-byte slot records at +0x470 whose +0x5c is above 0 copied over +0x30 and its level
// words (+0x6f0) applied
void load_take_save2() {
    save_unlocks_set2(at<u32>(mgr(), 0x460) | at<u32>(mgr(), 0x2b0));
    if ((at<u32>(mgr(), 0x460) & 0xf) == 0) return;
    for (u32 i = 0; i < 4; ++i)
        if (f32(at<f32>(mgr(), 0x4cc + i * 0xa0)) > 0.0f)
            std::memmove(mgr() + 0x30 + i * 0xa0, mgr() + 0x470 + i * 0xa0, 0xa0);
    save_levels_apply2(mgr() + 0x6f0);
}
}  // namespace

// @gow2 000bb9c0  the save check of the flow's state 2, a step a frame (status +0xc): 1 the save was loaded (its
// unlocks, options, slot records and level words taken), -1 none / given up, 0 running. A save made by another user
// asks first (the notice, then the check again); no space for one asks too (+0x2c8 set: "no space" was seen); the
// page 0x19 is shown on leaving. Checked against the asm.
s32 save_shell_check2() {
    be<s32>& answer = at<s32>(status(), 0);
    be<s32>& step = at<s32>(status(), 0xc);
    SaveManager& m = *reinterpret_cast<SaveManager*>(mgr());
    u8* g = p8(u32(g_005761f4));
    auto page = [&](u32 p) {
        at<u32>(g, 0x38c) = p;
        game_prompts_redraw2(addr_of(g));
    };
    s32 ret = -1;
    switch (s32(step)) {
    case 0:
        page(0x19);
        step = 1;
        return 0;
    case 1:
        step = 2;
        return 0;
    case 2:
        if (save_auto_load_step2() == 0) return 0;
        if (at<u32>(mgr(), 0x7c0) == 0) {
            step = s32(step) + 1;
            return 0;
        }
        if (m.bound_elsewhere != 0) {
            step = 7;
            return 0;
        }
        save_unlocks_set2(at<u32>(mgr(), 0x460));
        save_options_set2(at<u32>(mgr(), 0x464));
        std::memmove(mgr() + 0x30, mgr() + 0x470, 0x280);
        save_levels_apply2(mgr() + 0x6f0);
        ret = 1;
        break;
    case 3:
        at<u32>(mgr(), 0x2c8) = 0;
        if (u32(m.result) == 2) {   // no space: asked
            at<u32>(mgr(), 0x2c8) = 1;
            step = 4;
            return 0;
        }
        break;
    case 4:
        answer = -1;
        at<u32>(g, 0x2e8) = 1;
        savedata::save_dialog_no_space(s32(m.need_kb));
        step = s32(step) + 1;
        return 0;
    case 5:
        if (s32(answer) == 1) break;
        if (s32(answer) == 0) step = 1;
        return 0;
    case 6:
        step = 1;
        return 0;
    case 7:
        answer = -1;
        at<u32>(g, 0x2e8) = 1;
        savedata::save_dialog_notice_other_user(&answer);
        step = s32(step) + 1;
        return 0;
    case 8:
        if (s32(answer) == 1) break;
        return 0;
    default:
        return 0;
    }
    page(0x19);
    step = -1;
    return ret;
}

// @gow2 000bbc10  (GOW1 load_screen_step 0xa9b40, GOW2's pages and ten slots) the load screen, a step a frame (status
// +0xc): 1 loaded, -1 left, 0 running. The menu's answer is the status's +0 (-1: none yet), the slot picked +0x10,
// the page the game object's +0x38c (then its prompts drawn again), the wait the manager's +0x7c4. An unanswered
// screen is left at once while the flow's +0x218 is set. Leaving shows page 0x19 while the flow is in states 2..7,
// else none. Checked against the asm.
s32 load_screen_step2() {
    be<s32>& answer = at<s32>(status(), 0);
    be<s32>& step = at<s32>(status(), 0xc);
    be<s32>& want = at<s32>(status(), 0x10);
    be<f32>& wait = at<f32>(mgr(), 0x7c4);
    SaveManager& m = *reinterpret_cast<SaveManager*>(mgr());
    u8* g = p8(u32(g_005761f4));
    auto page = [&](u32 p) {
        at<u32>(g, 0x38c) = p;
        game_prompts_redraw2(addr_of(g));
    };
    auto waited = [&] {
        wait = f32(wait) - f32(g_0056baec);
        return f32(wait) <= 0.0f;
    };
    const s32 a = answer;
    s32 ret = -1;
    if (a == -1 && u32(g_00577e48) != 0) goto leave;
    switch (s32(step)) {
    case 0:
        step = 1;
        return 0;
    case 1:
        at<u32>(g, 0x2e8) = 1;
        if (save_auto_load_step2() == 0) return 0;
        if (at<u32>(mgr(), 0x7c0) != 0) step = 2;
        else step = u32(m.result) == 1 ? 9 : 0xb;
        return 0;
    case 2: {
        be<s32> points[10];
        s32 used = 0, best = -1;
        s64 best_t = -1;
        for (s32 i = 0; i < 10; ++i) {
            u8* rec = mgr() + 0x3c4 + u32(i) * 0x10;
            if (at<u32>(rec, 0) != 0xcafebad4u) {
                points[i] = -1;
                continue;
            }
            points[i] = s32(s16(at<u16>(rec, 8)));
            ++used;
            const s64 t = save_file_mtime2(i);
            if (best < 0 || !(t < best_t)) {
                best_t = t;
                best = i;
            }
        }
        game_memory_card_images_set2(g, points);
        if (used == 0) {
            step = 7;
            return 0;
        }
        if (s32(want) == -1) {   // the newest save under the cursor first
            at<s32>(g, 0x2ec) = best + 1;
            at<s32>(g, 0x2f4) = best > 3 ? 4 : best + 1;
        }
        want = at<s32>(g, 0x2ec) - 1;
        save_slot_describe2(want);
        answer = -1;
        page(0x17);
        step = s32(step) + 1;
        return 0;
    }
    case 3: {
        if (a == 0) goto leave;
        if (a == 1) {
            const s32 slot = want;
            if (slot < 0) return 0;
            if (at<u32>(mgr(), 0x3c4 + u32(slot) * 0x10) != 0xcafebad4u) return 0;
            page(0xb);
            m.thread_state = 0;
            m.slot = slot;
            m.result = u32(a);
            m.bound_elsewhere = 0;
            m.files_ok = 0;
            m.files_bad = 0;
            m.file_cursor = 0;
            m.sdk_result = 0;
            m.need_kb = 0;
            save_auto_load_start2(&m);
            step = s32(step) + 1;
            wait = 2.0f;
            return 0;
        }
        const s32 cur = at<s32>(g, 0x2ec) - 1;   // the slot under the cursor described when it moved
        if (cur == s32(want)) return 0;
        want = cur;
        save_slot_describe2(cur);
        return 0;
    }
    case 4:
        if (u32(m.thread_state) == 2) {
            if (u32(m.result) == 0 && save_data_checksum_ok2() != 0) {
                load_take_save2();
                step = s32(step) + 1;
            } else {
                step = 0xb;
            }
        }
        wait = f32(wait) - f32(g_0056baec);
        return 0;
    case 5:
        if (!waited()) return 0;
        page(0xd);
        step = s32(step) + 1;
        wait = 2.0f;
        return 0;
    case 6:
        if (!waited()) return 0;
        ret = s32(want) < 0 ? -1 : 1;
        goto leave;
    case 7:   // no slot to load
        answer = -1;
        at<u32>(g, 0x2e8) = 1;
        page(0x1a);
        step = s32(step) + 1;
        return 0;
    case 8:
        if (a == 1) {   // go on with the master's unlocks only
            load_take_save2();
            wait = 0.0f;
            step = 5;
            want = -1;
            return 0;
        }
        if (a == 0) goto leave;
        return 0;
    case 9:   // no save data
        answer = -1;
        at<u32>(g, 0x2e8) = 1;
        page(0xe);
        step = s32(step) + 1;
        return 0;
    case 10:
    case 0xc:
        if (a == 1) goto leave;
        return 0;
    case 0xb:   // failed
        if (!waited()) return 0;
        answer = -1;
        page(0xc);
        step = s32(step) + 1;
        return 0;
    default:
        return 0;
    }
leave:
    page(u32(s32(g_00577de8) - 2) <= 5 ? 0x19u : 0u);
    step = -1;
    return ret;
}

}  // namespace gowc::game
