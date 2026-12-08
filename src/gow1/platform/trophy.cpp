// SuperMedo God of War Collection PC - decompiled GOW1: trophies. A thread ("BPETrophyInitThread") sets up the
// sceNpTrophy context, then waits on an event queue: the game posts {0, id} to unlock trophy `id` (each one
// at most once) and {1} to stop.
#include "gow1/platform/trophy.h"

#include <atomic>

#include "gow1/core/log.h"
#include "gowc/game.h"
#include "gow1/platform/sysutil_manager.h"
#include "sdk/ps3_api.h"

namespace gowc::platform {

namespace {

constexpr u16 kTrophyModule = 0xf035;   // CELL_SYSMODULE_SYSUTIL_NP_TROPHY
constexpr s32 kInsufficientSpace = s32(0x80022910);
constexpr s32 kEventCanceled = s32(0x80010013);
constexpr u32 kTrophyCount = GOWC_PICK(36, 35);

std::atomic<u32>& busy() { return reinterpret_cast<std::atomic<u32>&>(g_trophy.busy); }
void set_busy(u32 v) { busy().store(v); }

// the names the developers gave the trophies (debug only)
const char* const kTrophyNames[kTrophyCount] = {   // @gow1 004d0448 @gow2 00510564
#if GOWC_GAME == 2
    "Platinum",
    "Acquire_Windbow",
    "Acquire_Titan_Mode",
    "Acquire_Electric_Turret",
    "Acquire_Golden_Fleece",
    "Acquire_Medusa_Head",
    "Acquire_Icarus_Wings",
    "Acquire_Earthquake_Stomp",
    "Win_the_first_pegasus_fight",
    "Exiting_the_Hades_Hand_Area",
    "Beat_the_3rd_rock_creature",
    "Win_the_trainer_and_cyclops_challenge__NOTE_one_outside_of_the_palace",
    "Melt_the_lift_door_in_the_Palace_Ice_Room_Puzzle",
    "Move_the_horses",
    "Beat_the_temple_topple",
    "Beat_the_grapple_bridge",
    "Stone_X__num__of_enemies",
    "Get_X__num__hit_combo",
    "Power_Up_Any_Item_for_the_1st_Time",
    "Collect_all_Gorgon_Eyes",
    "Collect_all_Phoenix_Feathers",
    "Collect_X_amount_of_Cyclops_eyes",
    "Kill_the_Colossus_and_Black_Griffin_Rider_and_Theseus",
    "Kill_BBK_and_Euryale_and_Perseus",
    "Kill_Kraken_and_2_sisters_and_Clotho",
    "Beat_Zeus",
    "Awaken_the_Phoenix",
    "Open_the_spire",
    "Open_the_Golden_Fleece_Door_in_the_Bog",
    "Max_out_all_weapons_and_magic",
    "Beat_Game",
    "Collect_and_use_at_least_2_Urns",
    "Beat_the_Challenge_of_the_Titans",
    "Beat_the_stairway_to_hell_in_X_amount_of_time",
    "Collect_all_uber_chests",
#else
    "Platinum",
    "Acquire Poseidon\x92s Rage",
    "Acquire Medusa\x92s Gaze",
    "Acquire Zeus\x92 Fury",
    "Acquire Artemis Blade",
    "Acquire Army of Hades",
    "Win 1st Minotaur fight",
    "Win 1st Satyr fight",
    "Win 1st Cerberus fight",
    "Win Siren Challenge",
    "Win Centaur Challenge",
    "Win Box Kick puzzle (moved to cliffs of madness, spike box puzzle)",
    "Win \x91sex mini-game\x92 once",
    "Beat Oracle\x92s Puzzle with 10 seconds left",
    "Win Atlas\x92 challenge (ball crashes through door)",
    "Sacrafice Human",
    "Kiss the Nyad",
    "Climb out of Hades",
    "Open Health Chest when Health is full",
    "Get 100 hit combo",
    "Die enough times to get offered Easy mode",
    "Collect all Gorgon Eyes",
    "Collect all Phoenix Feathers",
    "Kill the Hydra (get Captain\x92s Key)",
    "Kill Minotaur Boss",
    "Kill Ares",
    "Obtain Architect\x92s wife head",
    "Get Pandora\x92s Box",
    "Get 200 hit combo",
    "Watch the Deimos backstory in Extras",
    "Max out all weapons and Magic",
    "Beat Game",
    "Make it through a Hades blade without taking damage",
    "Beat Challenge of the Gods",
    "Beat game in 5 hours",
    "Collect All Muse Keys ",
#endif
};

// the trophy pack's communication id and signature (0x4746a8, 0x4746b4)
#if GOWC_GAME == 2
const char kCommId[12] = "NPWR00951";
#else
const char kCommId[12] = "NPWR00950";
#endif
extern "C" gowc::u8 g_004746b4[0xa0];

}  // namespace

TrophyState g_trophy;            // @gow1 00562580 @gow2 0058e288
TrophyStatus g_trophy_status = {-1, s32(0x80022902)};   // @gow1 0050e90c @gow2 0054ed34

// @gow1 000ff110 @gow2 00149534
const char* trophy_name(s32 id) { return kTrophyNames[id]; }

// sceNpTrophyRegisterContext's progress callback; stops the registration when the player quits the game
// @gow1 000fdc9c @gow2 0014827c
static s32 trophy_status(u32, s32 status, s32, s32, void*) {
    if (g_trophy_status.status != status) g_trophy_status.status = status;
    if (g_sysutil->exit_requested) {
        g_trophy.failed = 1;
        return -1;
    }
    return 0;
}

// @gow1 000fdce4 @gow2 001482c4
bool trophy_initializing() { return busy().load() == 1; }

// in KB
// @gow1 000fdd28 @gow2 00148308
s32 trophy_required_space_kb() { return s32((u64(g_trophy.required_space) + 0x3ff) >> 10); }

// @gow1 000fdd40 @gow2 00148320
s32 trophy_register_result() { return g_trophy_status.register_result; }

// @gow1 000fdd50 @gow2 00148330
void trophy_disable() { g_trophy.disabled = 1; }

// asks the thread to unlock trophy `id` (once); while it is still starting up the request waits in the queue
// @gow1 000fdd60 @gow2 00148340
void trophy_unlock(s32 id) {
    if (g_trophy.disabled) return;
    if (!g_trophy.ready && !trophy_initializing()) return;
    if (g_trophy.requested[id]) return;
    g_trophy.requested[id] = 1;
    const s32 err = sys_event_port_send(g_trophy.port, 0, u64(u32(id)), 0);
    if (err != 0) core::log_printf("sys_event_port_send error: %d\n", err);
}

// @gow1 000fdf28 @gow2 00148508
static void trophy_thread(u64) {
    cellSysmoduleLoadModule(kTrophyModule);
    if (sceNpTrophyInit(nullptr, 0, 0xffffffffu, 0) < 0) {
        sceNpTrophyTerm();
        cellSysmoduleUnloadModule(kTrophyModule);
        return;
    }
    TrophyState& t = g_trophy;
    if (sceNpTrophyCreateContext(&t.context, kCommId, g_004746b4, 0) < 0) {
        sceNpTrophyTerm();
        cellSysmoduleUnloadModule(kTrophyModule);
        set_busy(0);
        sys_ppu_thread_exit(0);
    }
    if (sceNpTrophyCreateHandle(&t.handle) < 0) {
        sceNpTrophyDestroyContext(t.context);
        sceNpTrophyTerm();
        cellSysmoduleUnloadModule(kTrophyModule);
        set_busy(0);
        sys_ppu_thread_exit(0);
    }
    g_sysutil->_05 = 0;
    g_trophy_status.register_result = sceNpTrophyRegisterContext(t.context, t.handle, trophy_status, nullptr, 0);
    g_sysutil->_05 = 1;
    sceNpTrophyGetRequiredDiskSpace(t.context, t.handle, &t.required_space, 0);
    if (g_trophy_status.register_result < 0) {
        if (g_trophy_status.register_result == kInsufficientSpace) t.failed = 1;
        sceNpTrophyDestroyHandle(t.handle);
        sceNpTrophyDestroyContext(t.context);
        sceNpTrophyTerm();
        cellSysmoduleUnloadModule(kTrophyModule);
        set_busy(0);
        sys_ppu_thread_exit(0);
    }
    t.ready = 1;
    set_busy(0);
    for (;;) {
        sys_event_t ev{};
        const s32 r = sys_event_queue_receive(t.queue, &ev, 0);
        if (r != kEventCanceled) {
            if (ev.data1 == 0) {
                be<s32> platinum;
                platinum = -1;
#if GOWC_GAME == 2
                g_sysutil->_05 = 0;
                sceNpTrophyUnlockTrophy(t.context, t.handle, s32(ev.data2), &platinum);
                g_sysutil->_05 = 1;
#else
                sceNpTrophyUnlockTrophy(t.context, t.handle, s32(ev.data2), &platinum);
#endif
                trophy_name(s32(ev.data2));
                continue;
            }
            if (ev.data1 != 1) continue;
        }
        t.ready = 0;
        sceNpTrophyDestroyHandle(t.handle);
        sceNpTrophyDestroyContext(t.context);
        sceNpTrophyTerm();
        cellSysmoduleUnloadModule(kTrophyModule);
        sys_ppu_thread_exit(0);
    }
}

// @gow1 000fde50 @gow2 00148430
void trophy_init() {
    TrophyState& t = g_trophy;
    if (t.ready) return;
    set_busy(1);
    sys_event_port_create(&t.port, 1, 0);
    ps3::sys_event_queue_attribute_t attr{};
    attr.protocol = 1;
    attr.type = 1;
    sys_event_queue_create(&t.queue, &attr, 0, 0x20);
    sys_event_port_connect_local(t.port, t.queue);
    sys_ppu_thread_create(&t.thread, trophy_thread, 0, 0x3e9, 0x8000, 1, "BPETrophyInitThread");
}

// waits for the start-up, then stops the thread and frees the queue and port
// @gow1 000fe2b0 @gow2 001488bc
void trophy_shutdown() {
    while (trophy_initializing()) sys_timer_usleep(1000);
    TrophyState& t = g_trophy;
    if (!t.ready) return;
    sys_event_port_send(t.port, 1, 0, 0);
    be<u64> status;
    sys_ppu_thread_join(t.thread, &status);
    sys_event_queue_destroy(t.queue, 1);
    sys_event_port_destroy(t.port);
}

}  // namespace gowc::platform
