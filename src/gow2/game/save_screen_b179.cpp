// SuperMedo God of War Collection PC - decompiled GOW2: the save screen and its save data check (// GOW1 save_screen_step 0xa9324 / save_master_check in src/gow1/savedata/save_flow.cpp, reworked: ten slot records
// in the save manager, the game object's prompt page +0x38c). Checked against the asm.
#include "gowc/types.h"
#include <cstring>
#include "gow1/savedata/save_data.h"

extern "C" {
extern gowc::u8 g_00577ea8[0x7c8];          // the save manager (GOW1 g_save_manager 0x53b188)
extern gowc::u8 g_00543718[0x18];           // the save status (+0 the answer, +8 the check's step, +0xc the screen's, +0x10 the slot)
extern gowc::be<gowc::u32> g_005761f4;      // the game object
extern gowc::be<gowc::u32> g_00577e48;      // (flow +0x218) set while the menu is left
extern gowc::be<gowc::f32> g_0056baec;      // the frame's step in seconds
extern gowc::u8 g_00577c30[0x278];          // the game flow's block: +0xb4 the 7 x 6 level words (0xa8 bytes)
extern gowc::be<gowc::u32> g_00581910;      // the play time (whole seconds) the slot record takes
extern gowc::be<gowc::u32> g_0058b920;      // the save point the slot record takes (its low half)
extern gowc::be<gowc::u16> g_005434a0;      // the difficulty (its low byte)
extern gowc::be<gowc::u32> g_0057678c;      // set on a bonus play (its low byte)
}

namespace gowc::game {
s32 save_auto_load_step2();                                     // 0xbb64c (save2.cpp)
s32 save_check_slots2();                                        // 0xbb418 (save2.cpp)
void save_slot_describe2(s32 slot);                             // 0xbaea8 (save2.cpp)
void game_memory_card_images_set2(u8* g, const be<s32>* ids);   // 0x38318 (save2.cpp)
void save_manager_2b8_clear2();                                 // 0xbacb8 (twins_b173.cpp)
void save_data_checksum_set2();                                 // 0xbac24 (twins_b173.cpp)
void game_prompts_redraw2(u32 g);                               // 0x31bc0 (game_object2.cpp)

namespace {
constexpr u32 kSlotMagic = 0xcafebad4u;   // (the word at 0x4b9ae0)
u8* mgr() { return g_00577ea8; }
be<u32>& mw(u32 off) { return *reinterpret_cast<be<u32>*>(g_00577ea8 + off); }
be<f32>& wait() { return *reinterpret_cast<be<f32>*>(g_00577ea8 + 0x7c4); }
be<s32>& answer() { return *reinterpret_cast<be<s32>*>(g_00543718); }
be<s32>& step() { return *reinterpret_cast<be<s32>*>(g_00543718 + 0xc); }
be<s32>& slot() { return *reinterpret_cast<be<s32>*>(g_00543718 + 0x10); }
u32 game() { return u32(g_005761f4); }
be<u32>& gw(u32 off) { return *ptr<be<u32>>(game() + off); }
// the game object's prompt page set and its movies drawn again
void page(u32 p) {
    gw(0x38c) = p;
    game_prompts_redraw2(game());
}
// slot record i (0x10 bytes from the manager's +0x3c0: +0 its index, +4 the magic, +8 the play time, +0xc the save
// point, +0xe the difficulty, +0xf the bonus flag)
u8* rec(s32 i) { return g_00577ea8 + 0x3c0 + i * 16; }
be<u32>& rw(s32 i, u32 off) { return *reinterpret_cast<be<u32>*>(rec(i) + off); }
// the manager's save request words cleared, +0xc 1 and +0x14 the slot
void request_clear(s32 s) {
    mw(8) = 0u;
    mw(0x1c) = 0u;
    mw(0xc) = 1u;
    mw(0x20) = 0u;
    mw(0x18) = 0u;
    mw(0x10) = 0u;
    mw(0x24) = 0u;
    mgr()[0x28] = 0;
    mw(0x14) = u32(s);
}
}  // namespace

// @gow2 000b4794  the flow block's level words (+0xb4, 0xa8 bytes) copied to p
void level_words_copy2(u8* p) { std::memmove(p, g_00577c30 + 0xb4, 0xa8); }   // @lib gow2 0036b3a4 memmove

// @gow2 000bb49c  (GOW1 save_master_check) the save data made again, a step a frame (status +8): step 0 clears the
// ten slot records (+0x3c0: each its index, the rest 0), +0x460 / +0x464, the 0x280 bytes at +0x470 and 0xa8 at
// +0x6f0 and the request words, and starts the AUTO_RC_SAVE thread; step 1 waits for it (+8 2): failed (+0xc) ends at
// once, else step 2 describes the slots and sets +0x7c0. 1 when done, else 0.
s32 save_data_recreate_step2() {
    be<s32>& st = *reinterpret_cast<be<s32>*>(g_00543718 + 8);
    switch (s32(st)) {
    case 0:
        for (s32 i = 0; i < 10; ++i) {
            rw(i, 0) = u32(i);
            rec(i)[0xf] = 0;
            rw(i, 4) = 0u;
            rw(i, 8) = 0u;
            *reinterpret_cast<be<u16>*>(rec(i) + 0xc) = u16(0);
            rec(i)[0xe] = 0;   // (the step's value, 0 here)
        }
        mw(0x460) = 0u;
        mw(0x464) = 0u;
        std::memset(mgr() + 0x470, 0, 0x280);   // @lib gow2 00376e44 memset
        std::memset(mgr() + 0x6f0, 0, 0xa8);    // @lib gow2 00376e44 memset
        mw(0x14) = 0xffffffffu;
        mw(8) = 0u;
        mgr()[0x28] = 0;
        mw(0xc) = 1u;
        mw(0x1c) = 0u;
        mw(0x20) = 0u;
        mw(0x18) = 0u;
        mw(0x10) = 0u;
        mw(0x24) = 0u;
        savedata::save_auto_recreate_start(reinterpret_cast<SaveManager*>(mgr()));
        st = s32(st) + 1;
        return 0;
    case 1:
        if (s32(u32(mw(8))) != 2) return 0;
        if (u32(mw(0xc)) != 0) break;
        st = 2;
        return 0;
    case 2:
        mw(0x7c0) = save_check_slots2() != 0 ? 0u : 1u;
        break;
    default:
        return 0;
    }
    st = 0;
    return 1;
}

// @gow2 000bc364  (GOW1 save_screen_step 0xa9324) the save screen, a step a frame (status +0xc): -1 left without
// saving, 1 saved, 0 running. The answer (status +0) is -1 until the player chose; -1 with the menu being left
// (0x577e48) leaves at once. Pages (the game object's +0x38c): 0x10 a save file is needed, 0x11 saving, 0x16 the
// slots, 0xf overwrite, 0x12 saved, 0x13 failed, 4 no space, 0x19 closed.
s32 save_screen_step2() {
    const s32 a = s32(answer());
    if (a == -1 && u32(g_00577e48) != 0) {
        step() = -1;
        return -1;
    }
    switch (u32(s32(step()))) {
    case 0:
        step() = 1;
        return 0;
    case 1:
        gw(0x2e8) = 1u;
        if (save_auto_load_step2() == 0) return 0;
        if (u32(mw(0x7c0)) != 0) {
            if (mgr()[0x28] != 0) {
                step() = 0x15;
                return 0;
            }
            const s32 v = s32(u32(mw(0x2c4)));
            const s32 m = (v ^ (v >> 31)) - (v >> 31);   // (|v| - 1) < 0 only for 0: 10, else 5
            slot() = -1;
            step() = (((m - 1) >> 31) & 5) + 5;
            return 0;
        }
        if (s32(u32(mw(0xc))) == 1) break;   // no save data: make it first
        step() = s32(u32(mw(0xc))) == 2 ? 0x11 : 0x13;
        return 0;
    case 2:
        save_manager_2b8_clear2();
        answer() = -1;
        page(0x10);
        break;
    case 3:
        if (a == 1) {
            page(0x11);
            step() = s32(step()) + 1;
            save_data_checksum_set2();
            return 0;
        }
        if (a == 0) {
            step() = -1;
            return -1;
        }
        return 0;
    case 4:
        if (save_data_recreate_step2() == 0) return 0;
        if (u32(mw(0x7c0)) == 0) {
            step() = 0xf;
            return 0;
        }
        if (u32(mw(0x2c4)) != 0) break;
        slot() = -1;
        step() = 10;
        return 0;
    case 5: {   // the slot screen: each used slot's save point picture
        save_manager_2b8_clear2();
        be<s32> pts[10];
        for (s32 i = 0; i < 10; ++i)
            pts[i] = rw(i, 4) == kSlotMagic ? s32(s16(u16(*reinterpret_cast<be<u16>*>(rec(i) + 0xc)))) : -1;
        game_memory_card_images_set2(ptr<u8>(game()), pts);
        slot() = s32(u32(gw(0x2ec))) - 1;
        save_slot_describe2(slot());
        answer() = -1;
        page(0x16);
        break;
    }
    case 6:
        if (a == 0) {
            step() = -1;
            return -1;
        }
        if (a == 1) {
            step() = rw(slot(), 4) == kSlotMagic ? 7 : 9;
            return 0;
        }
        {   // the highlighted slot described when it changes
            const s32 s = s32(u32(gw(0x2ec))) - 1;
            if (s == s32(slot())) return 0;
            slot() = s;
            save_slot_describe2(s);
        }
        return 0;
    case 7:   // overwrite the slot?
        answer() = -1;
        page(0xf);
        break;
    case 8:
        if (a == 1) {
            step() = 9;
            return 0;
        }
        if (a == 0) {
            step() = 5;
            return 0;
        }
        return 0;
    case 9:
        page(0x11);
        save_data_checksum_set2();
        wait() = 2.0f;
        break;
    case 10: {   // the slot record written, the old one kept
        if (u32(mw(0x2c4)) == 0) {
            page(0x11);
            wait() = 2.0f;
        }
        request_clear(slot());
        if (s32(slot()) >= 0) {
            const s32 s = slot();
            for (u32 k = 0; k < 4; ++k) mw(0x7c8 + 4 * k) = rw(s, 4 * k);
            rw(s, 0) = u32(s);
            rw(slot(), 4) = kSlotMagic;
            rw(slot(), 8) = u32(g_00581910);
            *reinterpret_cast<be<u16>*>(rec(slot()) + 0xc) = u16(u32(g_0058b920));
            rec(slot())[0xe] = u8(u16(g_005434a0));
            rec(slot())[0xf] = u8(u32(g_0057678c));
        }
        mw(0x460) = u32(mw(0x460)) | u32(mw(0x2b0));
        mw(0x464) = 0u;
        if (u32(gw(0x3b4)) != 0) mw(0x464) = 1u;
        if (u32(gw(0x3b8)) != 0) mw(0x464) = u32(mw(0x464)) | 2u;
        for (u32 i = 0; i < 4; ++i)   // the four difficulty records with play time kept for the save
            if (!(f32(*reinterpret_cast<be<f32>*>(mgr() + 0x8c + i * 0xa0)) <= 0.0f))
                std::memmove(mgr() + 0x470 + i * 0xa0, mgr() + 0x30 + i * 0xa0, 0xa0);   // @lib gow2 0036b3a4 memmove
        if (s32(u32(mw(0x2c0))) == 5) level_words_copy2(mgr() + 0x6f0);
        break;
    }
    case 0xb:
        savedata::save_auto_save_start(reinterpret_cast<SaveManager*>(mgr()));
        step() = s32(step()) + 1;
        wait() = f32(wait()) - f32(g_0056baec);
        return 0;
    case 0xc:
        if (s32(u32(mw(8))) == 2) step() = u32(mw(0xc)) != 0 ? 0xf : 0xd;
        wait() = f32(wait()) - f32(g_0056baec);
        return 0;
    case 0xd:   // saved: the message stays up until the wait ran out
        wait() = f32(wait()) - f32(g_0056baec);
        if (!(f32(wait()) <= 0.0f)) return 0;
        save_manager_2b8_clear2();
        answer() = -1;
        page(0x12);
        break;
    case 0xe:
        if (a != 1) return 0;
        page(0x19);
        step() = -1;
        return 1;
    case 0xf:   // failed: the old slot record back
        wait() = f32(wait()) - f32(g_0056baec);
        if (!(f32(wait()) <= 0.0f)) return 0;
        save_manager_2b8_clear2();
        answer() = -1;
        page(0x13);
        if (s32(slot()) >= 0) {
            const s32 s = slot();
            rw(s, 0xc) = u32(mw(0x7d4));
            rw(s, 0) = u32(mw(0x7c8));
            rw(s, 4) = u32(mw(0x7cc));
            rw(s, 8) = u32(mw(0x7d0));
        }
        break;
    case 0x14:
        if (a == 0) {   // no: the save data is made again
            page(0x11);
            step() = 4;
            return 0;
        }
        [[fallthrough]];
    case 0x10:
    case 0x12:
    case 0x16:
        if (a == 1) {
            step() = -1;
            return -1;
        }
        return 0;
    case 0x11:   // no space
        save_manager_2b8_clear2();
        answer() = -1;
        page(4);
        break;
    case 0x13:   // the save data could not be read: load it again?
        wait() = f32(wait()) - f32(g_0056baec);
        if (!(f32(wait()) <= 0.0f)) return 0;
        save_manager_2b8_clear2();
        answer() = -1;
        savedata::save_dialog_retry_load(&answer());
        break;
    case 0x15:   // made by another user
        save_manager_2b8_clear2();
        answer() = -1;
        gw(0x2e8) = 1u;
        savedata::save_dialog_notice_other_user(&answer());
        break;
    default:
        return 0;
    }
    step() = s32(step()) + 1;
    return 0;
}

}  // namespace gowc::game
