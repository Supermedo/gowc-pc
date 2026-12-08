// SuperMedo God of War Collection PC - decompiled GOW1: the memory card screens (0xa84f4-0xaa060): the start's
// save data check, the save screen and the load screen, each one step a frame driven by the game flow; the
// slot texts the Flash menus show (MemoryCard_Name / Date / PlayTime), the DATA buffer's checksum and the
// master check that runs the AUTO_RC_SAVE thread.
//
// The screens talk to the menu through MemoryCard_Event (the page shown; game_prompts_redraw) and read the
// menu's answer from g_save_status._8 (-1 until the player chose: 0 back / no, 1 yes, n > 0 the slot n).
#include <cstdio>
#include <cstring>
#include <ctime>

#include "gow1/game/game_object.h"
#include "gow1/savedata/save_data.h"

namespace gowc::ps3std {
std::tm* localtime_tz(std::time_t* timer);   // 0x31be58
}
namespace gowc::game {
extern be<s32> g_checkpoint_id;   // 0x560840 the save altar reached last (game_start.cpp)
}

// not decompiled yet
extern "C" {
extern gowc::be<gowc::u32> g_0053b1bc;   // the options the master holds (save_apply_options)
extern gowc::be<gowc::u32> g_0053b5f0;   // 1: the master (MASTER.BIN) is in
extern gowc::be<gowc::s32> g_0053b080;   // the game flow state
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time (seconds)
extern gowc::be<gowc::u16> g_00505050;   // the difficulty (globgame_vars.cpp)
extern gowc::u8 g_0053aaa4[];            // the player's state (+0x4c: the play time, seconds)
}
namespace gowc::game {
s32 game_msg_line(Game* g, u32 id, s32 line, be<u32>* out);              // 0x2dbe4 game_object_b.cpp
void game_memory_card_images_set(Game* g, const be<s32>* save_points);  // 0x2dccc game_object_b.cpp
}

// the difficulty names (the debug menu's "Difficulty" choice list too; null-terminated)
extern const gowc::bep<const char> g_difficulty_names[5] = {   // @gow1 0052beec
    "Mortal (Easy)", "Hero (Normal)", "Spartan (Hard)", "God (Very Hard)", nullptr,
};

namespace gowc::savedata {

using game::g_save_manager;
using game::g_save_status;
using game::g_save_slot_wanted;
using game::Game;

SaveScreens g_save_screens;        // @gow1 0053b1c0
char g_save_date_text[0x20];       // @gow1 0053b5d0 the date being formatted
SaveScreenTimer g_save_timer;      // @gow1 0053b5f4

namespace {

const bep<const char> kMonths[12] = {   // @gow1 0052ced8
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
};

// the game object's interface words the memory card screens use
constexpr u32 kVarCardSlot = 50;       // 0x0dc MemoryCard_CardSlot
constexpr u32 kVarCardName1 = 51;      // 0x0e0 MemoryCard_Name1..4
constexpr u32 kVarCardDate1 = 55;      // 0x0f0 MemoryCard_Date1..4
constexpr u32 kVarCardTime1 = 59;      // 0x100 MemoryCard_PlayTime1..4
constexpr u32 kVarCardEvent = 152;     // 0x274 MemoryCard_Event: the page the menu shows

// the pages (MemoryCard_Event)
enum : u32 {
    kPageNone = 0,
    kPageNoSpace = 4,
    kPageLoading = 0xb,
    kPageLoadFailed = 0xc,
    kPageLoaded = 0xd,
    kPageNoSaveToLoad = 0xe,
    kPageOverwrite = 0xf,
    kPageSaveMaster = 0x10,
    kPageSaving = 0x11,
    kPageSaved = 0x12,
    kPageSaveFailed = 0x13,
    kPagePickSaveSlot = 0x16,
    kPagePickLoadSlot = 0x17,
    kPageClosed = 0x19,
    kPageNoSlotsToLoad = 0x1a,
};

Game* game_obj() { return game::g_game_statics.game.get(); }

void show_page(u32 page) {
    Game* g = game_obj();
    g->vars[kVarCardEvent] = page;
    game::game_prompts_redraw(g);
}

f32 frame_time() { return f32(g_0052b74c); }

// the manager reset for a new run of one of its threads (slot: the DATA file it works on)
void manager_rearm(s32 slot) {
    game::SaveManager& m = g_save_manager;
    m.thread_state = 0;
    m.bound_elsewhere = 0;
    m.result = 1;
    m.files_ok = 0;
    m.files_bad = 0;
    m.file_cursor = 0;
    m.sdk_result = 0;
    m.need_kb = 0;
    m.slot = slot;
}

// the slots' save points for the menu's slot buttons (-1: unused); returns how many are used
s32 slot_save_points(be<s32> out[4]) {
    s32 used = 0;
    for (s32 i = 0; i < 4; ++i) {
        const SaveSlotRecord& r = master()->slots[i];
        if (u32(r.magic) == kSlotMagic) {
            ++used;
            out[i] = s16(r.save_point);
        } else {
            out[i] = -1;
        }
    }
    return used;
}

}  // namespace

// @gow1 000a84f4 @gow2-twin 000ba9f8  a save file's time in the save data directory
s64 save_file_mtime(s32 i) { return s64(game::g_save_files[i].mtime); }

// the DATA buffer's checksum: the sum of its words but the last, which holds it
static u32 data_sum() {
    const auto* w = reinterpret_cast<const be<u32>*>(game::g_save_data_buffer);
    u32 sum = 0;
    for (u32 i = 0; i < 0x4fff; ++i) sum += u32(w[i]);
    return sum;
}

static be<u32>& data_checksum() {
    return *reinterpret_cast<be<u32>*>(game::g_save_data_buffer + 0x13ffc);
}

// @gow1 000a85e4
void save_data_checksum_set() { data_checksum() = data_sum(); }

// @gow1 000a861c  1: the checksum matches, or none was written (0)
u32 save_data_checksum_ok() {
    const u32 sum = data_sum();
    const s32 stored = s32(u32(data_checksum()));
    if (stored == s32(sum)) return 1;
    // (|stored| - 1) < 0 only for 0 (and, as on the PS3, not for INT_MIN)
    const s32 mag = (stored ^ (stored >> 31)) - (stored >> 31);
    return u32(mag - 1) >> 31;
}

// @gow1 000a86b0
void save_screens_done() {
    if (u32(g_save_screens.busy) == 0) return;
    g_save_screens.busy = 0;
}

// @gow1 000a86cc  a save screen starts (pick_slot 0: only the options are saved)
u32 save_screens_begin(u32 pick_slot) {
    game::save_status_reset();
    g_save_screens.busy = 1;
    g_save_slot_wanted = -1;
    g_save_status._c = 0;
    g_save_screens.pick_slot = pick_slot;
    return 0;
}

// @gow1 000a8720  a slot's texts from the master's record and the DATA file's time
void save_slot_describe(s32 slot) {
    SaveScreens& s = g_save_screens;
    char* name = s.name[slot];
    char* date = s.date[slot];
    char* time = s.time[slot];
    char* detail = s.detail[slot];
    std::memcpy(name, "Empty", 6);
    date[0] = 0;
    time[0] = 0;
    detail[0] = 0;
    const SaveSlotRecord& r = master()->slots[slot];
    if (u32(r.magic) == kSlotMagic) {
        const s32 point = s16(r.save_point);
        if (point <= 0) {
            std::memcpy(name, "* Not A Save Point *", 21);
        } else {
            be<u32> text;
            if (gowc::game::game_msg_line(game_obj(), gowc::u32(point + 600), 0, &text) == 0) {
                std::sprintf(name, "Save Point %d", point);
            } else {
                std::strncpy(name, ptr<char>(u32(text)), 0x30);
                name[0x2f] = 0;
            }
        }
        std::time_t when = std::time_t(save_file_mtime(slot));
        const std::tm* t = ps3std::localtime_tz(&when);
        const char* shown;
        if (!t) {
            shown = "Invalid Date";
        } else {
            s32 hour = t->tm_hour;
            const char* half;
            if (hour > 11) {
                half = " PM";
                if (hour > 12) hour -= 12;
            } else {
                half = " AM";
                if (hour <= 0) hour = 12;
            }
            const char* month = u32(t->tm_mon) <= 11 ? kMonths[t->tm_mon].get() : "???";
            std::sprintf(g_save_date_text, "%s %2d, %d %2d:%02d:%02d%s", month, t->tm_mday, t->tm_year + 1900,
                         hour, t->tm_min, t->tm_sec, half);
            shown = g_save_date_text;
        }
        std::strcpy(date, shown);
        const s32 secs = s32(f32(r.play_time));
        std::sprintf(time, "%d:%02d:%02d", secs / 3600, secs % 3600 / 60, secs % 60);
        std::strcpy(detail, g_difficulty_names[r.difficulty].get());
        const u32 n = u32(std::strlen(detail));
        detail[n] = ' ';
        detail[n + 1] = ' ';
        detail[n + 2] = 0;
        std::strcat(detail, time);
    }
    if (slot < 0 || slot > 3) return;
    Game* g = game_obj();
    g->vars[kVarCardName1 + slot] = addr_of(name);
    g->vars[kVarCardDate1 + slot] = addr_of(date);
    g->vars[kVarCardTime1 + slot] = addr_of(time);
}

// @gow1 000a8c88  the master saved again (AUTO_RC_SAVE, after the slots were cleared), then checked; 1: done
s32 save_master_check() {
    game::SaveManager& m = g_save_manager;
    switch (s32(g_save_status._4)) {
    case 0:
        for (s32 i = 0; i < 4; ++i) {
            SaveSlotRecord& r = master()->slots[i];
            r.index = i;
            r.difficulty = 0;
            r.magic = 0;
            r.play_time = 0.0f;
            r.save_point = 0;
        }
        manager_rearm(-1);
        save_auto_recreate_start(&m);
        g_save_status._4 = s32(g_save_status._4) + 1;
        return 0;
    case 1:
        if (u32(m.thread_state) != 2) return 0;
        if (u32(m.result) != 0) {
            g_save_status._4 = 0;
            return 1;
        }
        g_save_status._4 = 2;
        return 0;
    case 2:
        g_0053b5f0 = game::save_check_slots() == 0 ? 1u : 0u;
        g_save_status._4 = 0;
        return 1;
    default:
        return 0;
    }
}


// @gow1 000a9104  the start's save data check (1: the master loaded, -1: none / given up, 0: running)
s32 save_start_check() {
    Game* g = game_obj();
    game::SaveManager& m = g_save_manager;
    switch (s32(g_save_status._c)) {
    case 0:
        g->vars[kVarCardEvent] = kPageClosed;
        game::game_prompts_redraw(g);
        g_save_status._c = 1;
        return 0;
    case 1:
        g_save_status._c = 2;
        return 0;
    case 2:
        if (game::save_auto_load_step() == 0) return 0;
        if (u32(g_0053b5f0) == 0) {
            g_save_status._c = s32(g_save_status._c) + 1;
            return 0;
        }
        if (m.bound_elsewhere != 0) {
            g_save_status._c = 7;
            return 0;
        }
        game::save_apply_options(u32(master()->options));
        show_page(kPageClosed);
        g_save_status._c = -1;
        return 1;
    case 3:
        m.no_space_notice = 0;
        if (u32(m.result) == 2) {
            m.no_space_notice = 1;
            g_save_status._c = 4;
            return 0;
        }
        break;
    case 4:
        g_save_status._8 = -1;
        g->vars[kVarCardSlot] = 1;
        save_dialog_no_space(s32(m.need_kb));
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    case 5:
        if (s32(g_save_status._8) == 1) break;
        if (s32(g_save_status._8) != 0) return 0;
        g_save_status._c = 1;
        return 0;
    case 6:
        g_save_status._c = 1;
        return 0;
    case 7:
        g_save_status._8 = -1;
        g->vars[kVarCardSlot] = 1;
        save_dialog_notice_other_user(&g_save_status._8);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    case 8:
        if (s32(g_save_status._8) != 1) return 0;
        break;
    default:
        return 0;
    }
    show_page(kPageClosed);
    g_save_status._c = -1;
    return -1;
}

// @gow1 000a9324  the save screen (-1: left without saving, 1: saved, 0: running)
s32 save_screen_step() {
    Game* g = game_obj();
    game::SaveManager& m = g_save_manager;
    SaveScreenTimer& w = g_save_timer;
    const s32 answer = s32(g_save_status._8);
    switch (s32(g_save_status._c)) {
    case 0:
        g_save_status._c = 1;
        return 0;
    case 1:
        g->vars[kVarCardSlot] = 1;
        if (game::save_auto_load_step() == 0) return 0;
        if (u32(g_0053b5f0) != 0) {
            if (m.bound_elsewhere != 0) {
                g_save_status._c = 0x15;
                return 0;
            }
            g_save_slot_wanted = -1;
            g_save_status._c = u32(g_save_screens.pick_slot) == 0 ? 10 : 5;
            return 0;
        }
        if (u32(m.result) == 1) break;   // no save data: make the master first
        g_save_status._c = u32(m.result) == 2 ? 0x11 : 0x13;
        return 0;
    case 2:   // "a save file is needed": yes makes it
        save_screens_done();
        g_save_status._8 = -1;
        show_page(kPageSaveMaster);
        break;
    case 3:
        if (answer == 1) {
            show_page(kPageSaving);
            g_save_status._c = s32(g_save_status._c) + 1;
            save_data_checksum_set();
            return 0;
        }
        if (answer == 0) {
            g_save_status._c = -1;
            return -1;
        }
        return 0;
    case 4:
        if (save_master_check() == 0) return 0;
        if (u32(g_0053b5f0) == 0) {
            g_save_status._c = 0xf;
            return 0;
        }
        if (u32(g_save_screens.pick_slot) != 0) break;
        g_save_status._c = 10;
        g_save_slot_wanted = -1;
        return 0;
    case 5: {   // the slot screen
        save_screens_done();
        be<s32> points[4];
        slot_save_points(points);
        gowc::game::game_memory_card_images_set(g, points);
        g_save_status._8 = -1;
        show_page(kPagePickSaveSlot);
        break;
    }
    case 6:
        if (answer == 0) {
            g_save_status._c = -1;
            return -1;
        }
        if (answer <= 0) return 0;
        g_save_slot_wanted = answer - 1;
        g_save_status._c = u32(master()->slots[s32(g_save_slot_wanted)].magic) == kSlotMagic ? 7 : 9;
        return 0;
    case 7:   // overwrite the slot?
        g_save_status._8 = -1;
        show_page(kPageOverwrite);
        break;
    case 8:
        if (answer == 1) {
            g_save_status._c = 9;
            return 0;
        }
        if (answer == 0) {
            g_save_status._c = 5;
            return 0;
        }
        return 0;
    case 9:
        show_page(kPageSaving);
        save_data_checksum_set();
        g_save_status._c = s32(g_save_status._c) + 1;
        w.wait = 2.0f;
        return 0;
    case 10: {   // the slot record written into the master, the old one kept
        if (u32(g_save_screens.pick_slot) == 0) {
            show_page(kPageSaving);
            w.wait = 2.0f;
        }
        const s32 slot = g_save_slot_wanted;
        manager_rearm(slot);
        if (slot >= 0) {
            SaveSlotRecord& r = master()->slots[slot];
            w.backup = r;
            r.index = slot;
            r.magic = kSlotMagic;
            r.play_time = f32(*reinterpret_cast<const be<f32>*>(g_0053aaa4 + 0x4c));
            r.save_point = s16(s32(game::g_checkpoint_id));
            r.difficulty = u8(u16(g_00505050));
        }
        master()->options = u32(master()->options) | u32(g_0053b1bc);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    }
    case 0xb:
        save_auto_save_start(&m);
        g_save_status._c = s32(g_save_status._c) + 1;
        w.wait = f32(w.wait) - frame_time();
        return 0;
    case 0xc:
        if (u32(m.thread_state) == 2) g_save_status._c = u32(m.result) == 0 ? 0xd : 0xf;
        w.wait = f32(w.wait) - frame_time();
        return 0;
    case 0xd:   // saved: the message stays up until the wait ran out
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        if (s32(g_save_slot_wanted) >= 0) save_slot_describe(g_save_slot_wanted);
        save_screens_done();
        g_save_status._8 = -1;
        show_page(kPageSaved);
        break;
    case 0xe:
        if (answer != 1) return 0;
        show_page(kPageClosed);
        g_save_status._c = -1;
        return 1;
    case 0xf: {   // failed: the old slot record back
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        save_screens_done();
        g_save_status._8 = -1;
        show_page(kPageSaveFailed);
        const s32 slot = g_save_slot_wanted;
        if (slot >= 0) master()->slots[slot] = w.backup;
        break;
    }
    case 0x10:
    case 0x12:
    case 0x16:
        if (answer == 1) {
            g_save_status._c = -1;
            return -1;
        }
        return 0;
    case 0x11:   // no space
        save_screens_done();
        g_save_status._8 = -1;
        show_page(kPageNoSpace);
        break;
    case 0x13:   // the save data could not be read: load it again?
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        save_screens_done();
        g_save_status._8 = -1;
        save_dialog_retry_load(&g_save_status._8);
        break;
    case 0x14:
        if (answer == 0) {   // no: the save data is made again
            show_page(kPageSaving);
            g_save_status._c = 4;
            return 0;
        }
        if (answer == 1) {
            g_save_status._c = -1;
            return -1;
        }
        return 0;
    case 0x15:   // made by another user
        save_screens_done();
        g_save_status._8 = -1;
        g->vars[kVarCardSlot] = 1;
        save_dialog_notice_other_user(&g_save_status._8);
        break;
    default:
        return 0;
    }
    g_save_status._c = s32(g_save_status._c) + 1;
    return 0;
}

// @gow1 000a9b40  the load screen (1: loaded, -1: left, 0: running)
s32 load_screen_step() {
    Game* g = game_obj();
    game::SaveManager& m = g_save_manager;
    SaveScreenTimer& w = g_save_timer;
    const s32 answer = s32(g_save_status._8);
    s32 ret = -1;
    switch (s32(g_save_status._c)) {
    case 0:
        g_save_status._c = 1;
        return 0;
    case 1:
        g->vars[kVarCardSlot] = 1;
        if (game::save_auto_load_step() == 0) return 0;
        if (u32(g_0053b5f0) != 0) g_save_status._c = 2;
        else g_save_status._c = u32(m.result) == 1 ? 9 : 0xb;
        return 0;
    case 2: {
        be<s32> points[4];
        const s32 used = slot_save_points(points);
        gowc::game::game_memory_card_images_set(g, points);
        if (used == 0) {
            g_save_status._c = 7;
            return 0;
        }
        g_save_status._8 = -1;
        show_page(kPagePickLoadSlot);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    }
    case 3:
        if (answer == 0) break;   // back
        if (answer <= 0) return 0;
        g_save_slot_wanted = answer - 1;
        if (u32(master()->slots[s32(g_save_slot_wanted)].magic) != kSlotMagic) return 0;
        show_page(kPageLoading);
        manager_rearm(g_save_slot_wanted);
        game::save_auto_load_start(&m);
        g_save_status._c = s32(g_save_status._c) + 1;
        w.wait = 2.0f;
        return 0;
    case 4:
        if (u32(m.thread_state) == 2) {
            if (u32(m.result) == 0 && save_data_checksum_ok() != 0) {
                game::save_apply_options(u32(master()->options) | u32(g_0053b1bc));
                g_save_status._c = s32(g_save_status._c) + 1;
            } else {
                g_save_status._c = 0xb;
            }
        }
        w.wait = f32(w.wait) - frame_time();
        return 0;
    case 5:
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        show_page(kPageLoaded);
        g_save_status._c = s32(g_save_status._c) + 1;
        w.wait = 2.0f;
        return 0;
    case 6:
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        ret = s32(g_save_slot_wanted) < 0 ? -1 : 1;
        break;
    case 7:   // no slot to load
        g_save_status._8 = -1;
        g->vars[kVarCardSlot] = 1;
        show_page(kPageNoSlotsToLoad);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    case 8:
        if (answer == 1) {   // go on with the master options only
            game::save_apply_options(u32(master()->options) | u32(g_0053b1bc));
            g_save_status._c = 5;
            g_save_slot_wanted = -1;
            w.wait = 0.0f;
            return 0;
        }
        if (answer != 0) return 0;
        break;
    case 9:   // no save data
        g_save_status._8 = -1;
        g->vars[kVarCardSlot] = 1;
        show_page(kPageNoSaveToLoad);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    case 10:
    case 0xc:
        if (answer != 1) return 0;
        break;
    case 0xb:   // failed
        w.wait = f32(w.wait) - frame_time();
        if (!(f32(w.wait) <= 0.0f)) return 0;
        g_save_status._8 = -1;
        show_page(kPageLoadFailed);
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    default:
        return 0;
    }
    // left: the closed page while the game flow is in states 3..5, else none
    show_page(u32(s32(g_0053b080) - 3) <= 2 ? kPageClosed : kPageNone);
    g_save_status._c = -1;
    return ret;
}

}  // namespace gowc::savedata
