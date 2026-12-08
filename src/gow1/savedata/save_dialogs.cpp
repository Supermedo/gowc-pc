// SuperMedo God of War Collection PC - decompiled GOW1: the save data's system dialogs (0x102c40-0x1034a0): the
// "owned by a different user" notice, the "retry loading?" question (cellMsgDialogOpen2, each opened from its
// own short thread) and the "not enough space" error (cellGameContentErrorDialog, after which the system
// quits the game). The menu reads the answer from the word the caller passed (-1 until the dialog closed).
#include "gow1/core/log.h"
#include "gow1/game/std_string.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/render/draw_context.h"
#include "gow1/savedata/save_data.h"
#include "sdk/ps3_api.h"

namespace gowc::savedata {

// the dialog thread's parameters (0x5626cc, after g_sysutil)
struct SaveDialogState {
    bep<be<s32>> answer;     // +0x00 1 yes / ok, 0 no; -1 while open
    bep<const char> msg;     // +0x04 the message shown
    be<s32> error_type;      // +0x08 cellGameContentErrorDialog's type
    be<s32> need_kb;         // +0x0c ... its missing space
};
GOWC_SIZE(SaveDialogState, 0x10);
SaveDialogState g_save_dialog;   // @gow1 005626cc @gow2 006b8730

namespace {

constexpr u16 kModuleSysutilGame = 0x3e;          // CELL_SYSMODULE_SYSUTIL_GAME
constexpr s32 kErrDialogNoSpaceExit = 0x66;       // CELL_GAME_ERRDIALOG_NOSPACE_EXIT

// the two dialogs: OK / YES-NO, no cancel, normal sound (0x474754)
const u32 kDialogType[2] = {0xa1, 0x91};
const char kMsgRetryLoad[] =   // 0x482968
    "There was an error loading the God of War\xc2\xae Collection save data and this data will be overwritten if "
    "you proceed. Would you like to retry loading the save data?";
const char kMsgOtherUser[] =   // 0x482a10
    "Save data is owned by a different user, God of War\xc2\xae Collection trophies will not be unlocked and "
    "progress will not be saved.";

}  // namespace

// @gow1 00102c40 @gow2 00194910  the dialog's callback: button 1 (yes / ok) -> 1, button 2 (no) -> 0
void save_dialog_closed(s32 button, void*) {
    be<s32>* answer = g_save_dialog.answer.get();
    if (!answer) return;
    if (button == 1) {
        *answer = button;
        return;
    }
    if (button != 2) return;
    *answer = 0;
}

// @gow1 00102ed0 @gow2 00194ba0  the dialog thread: dialog `arg` opened, the thread ends (the callback answers)
void save_dialog_thread(u64 arg) {
    const u32 i = u32(arg);
    if (be<s32>* answer = g_save_dialog.answer.get()) *answer = -1;
    cellMsgDialogOpen2(kDialogType[i], g_save_dialog.msg.get(), save_dialog_closed, nullptr, nullptr);
    sys_ppu_thread_exit(0);
}

static void dialog_open(be<s32>* answer, const char* msg, u64 which) {
    core::game_log("ps3_cellGameContentDialog: msg: %s\n", msg);
    cellSysmoduleLoadModule(kModuleSysutilGame);
    g_save_dialog.answer = answer;
    g_save_dialog.msg = msg;
    be<u64> id;
    sys_ppu_thread_create(&id, save_dialog_thread, which, 0x3e9, 0x4000, 0, "gameContentDialog");
}

// @gow1 00102e4c @gow2 00194b1c
void save_dialog_notice_other_user(be<s32>* answer) { dialog_open(answer, kMsgOtherUser, 0); }

// @gow1 001034a0 @gow2 00195170
void save_dialog_retry_load(be<s32>* answer) { dialog_open(answer, kMsgRetryLoad, 1); }

// @gow1 00103024 @gow2 00194cf4  the error dialog's thread
void save_error_dialog_thread(u64) {
    const s32 r = cellGame_B0A1F8C6(s32(g_save_dialog.error_type), s32(g_save_dialog.need_kb), nullptr);
    sys_ppu_thread_exit(u64(s64(r)));
}

// @gow1 00102f3c @gow2 00194c0c  "not enough space" (the system quits the game after it): frames go on until it asks to exit
s32 save_dialog_no_space(s32 need_kb) {
    core::game_log("ps3_cellGameContentErrorDialog: %d needSize: %d\n", kErrDialogNoSpaceExit, need_kb);
    cellSysmoduleLoadModule(kModuleSysutilGame);
    g_save_dialog.error_type = kErrDialogNoSpaceExit;
    g_save_dialog.need_kb = need_kb;
    be<u64> id;
    sys_ppu_thread_create(&id, save_error_dialog_thread, 0, 0x3e9, 0x4000, 1, "gameContentErrorDialog");
    while (platform::g_sysutil->exit_requested == 0) {
        cellSysutilCheckCallback();
        sys_timer_usleep(500);
        render::draw_context_end_frame(render::g_draw_context.get());
        render::draw_context_flip(render::g_draw_context.get());
    }
    be<u64> status;
    return sys_ppu_thread_join(u64(id), &status);
}

// ---- two fixed names next to the dialogs (not called): each builds a std::string in
// place (_Tidy, then assign(text, n) with its "the text is inside this string" check, never true here)

// @gow1 00103524 @gow2 001951f4  the user name: "ps3_user"
game::StdString* save_user_name(game::StdString* out) {
    game::construct(out, "ps3_user");
    return out;
}

// @gow1 001038c0 @gow2 00195590  the host name: "localhost"
game::StdString* save_host_name(game::StdString* out) {
    game::construct(out, "localhost");
    return out;
}

}  // namespace gowc::savedata
