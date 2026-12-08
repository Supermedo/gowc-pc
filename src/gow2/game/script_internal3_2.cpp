// SuperMedo God of War Collection PC - decompiled GOW2: the Internal3 variable table's functions (its vtable
// 0x510fd8 slot 0x0c, 0x29ad8; GOW1 internal3_call 0x29974): the level scripts' calls into the game. A switch over
// the function's index (0 .. 0x6b); the arguments are popped from the script value stack (the last argument on top),
// the result goes to `out` (0 unless the function gives one). Every index has its case: the 33 that the PS3 jump
// table (0x29b44) sends straight to the end (0x29e10) and any index above 0x6b do nothing.
#include <bit>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/script_entities.h"
#include "gow1/scream/plugin.h"
#include "gow2/game/level_system2.h"
#include "gow2/render/effects.h"
#include "gowc/types.h"
#include "sdk/libc.h"

namespace gowc {
void not_decompiled(u32 ps3_addr);
}
namespace gowc::engine { void list_entry_start_c14(u8* o, u32 a, u32 b, f32 v18, f32 v10, f32 v14); }   // 0x278794 (small_c14.cpp)
namespace gowc::render {
u32 effect_find2(const char* name, engine::ObjClass* level);   // 0x278508 (effects.cpp)
void render_effect_ramp_start2(RenderEffect* e, u32 owner, s32 key, f32 length, f32 ease_a, f32 ease_b);   // 0x278654
}

extern "C" {
extern gowc::be<gowc::u32> g_0058b930;   // the music player (music2.cpp)
extern gowc::be<gowc::u32> g_00572178;   // the script object running (GOW1 the running handler)
extern gowc::u8 g_005706cc[];
extern gowc::u8 g_0058cabc[];           // the visited records (0x7c bytes each; +0x78 their level)
// (the script variables' words 0x570588 +0x4c08 / +0x4c0c / +0x4d38 are their own globals here: gen_stubs splits the
// block at the known globals, so they must not be reached through 0x570588)
extern gowc::be<gowc::u32> g_00575190;   // the level of function 4 may be entered (GOW1 _dc)
extern gowc::be<gowc::u32> g_00575194;   // a script call requested (GOW1 script_call_request)
extern gowc::be<gowc::u32> g_005752c0;   // the level of function 4 is active (GOW1 _d8)
extern gowc::u8 g_00543398[0xa4];        // +0x50 the level slot to enter (-1 none)
extern gowc::be<gowc::u32> g_00575188;   // the script object of the last checkpoint (GOW1 _4150)
extern gowc::be<gowc::f32> g_0057518c;   // a checkpoint time (GOW1 _4154; not written here in GOW2)
extern gowc::be<gowc::u32> g_005751b0;   // a checkpoint save asked (GOW1 req_checkpoint)
extern gowc::be<gowc::f32> g_00575268;   // the script time
extern gowc::be<gowc::f32> g_0057526c;   // the restart time
extern gowc::be<gowc::u32> g_005761f4;   // the game object (+0x224 nonzero: no hero swaps)
extern gowc::be<gowc::u32> g_005774f0;   // the live effects' list (+0 the first)
extern gowc::be<gowc::u32> g_00576768;   // whole seconds played
extern gowc::u8 g_005775b8[0x3b4];       // the hero state (+0x6c, +0x95)
extern gowc::be<gowc::u32> g_00577658;   // the hero state flags (0x40, 0x10000)
extern gowc::be<gowc::u32> g_005752d8;   // the entity being run (GOW1 .current)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_005751a0;   // GOW1 req_flow_e
extern gowc::be<gowc::u32> g_005751a4;   // a checkpoint kind asked (2 / 3; function 0x63)
extern gowc::be<gowc::s32> g_005751b4;   // a checkpoint reached (GOW1 req_checkpoint_at)
extern gowc::be<gowc::s32> g_005751b8;   // GOW1 req_flow_f
extern char g_00575398[0x18];           // a copy of the follow camera's volume name (function 0xd)
extern char g_005753b0[0x20];           // ... of its last volume name (function 0xe)
extern gowc::be<gowc::u32> g_0057795c;   // the followed entity (script_frame2.cpp)
extern gowc::be<gowc::u32> g_00578158;   // the bonus bits earned
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty
extern gowc::be<gowc::u32> g_00577968;   // the player            // script variables: +0x28 the four countdowns' flags
}

namespace gowc::game {

void music_play2(f32 fade, u32 player, const char* track, s32 cross, s32 flag, s32 sync);   // 0xcdd50 (music2.cpp)
void music_stop_all2(void* player, f32 fade);   // 0xcd318 (music2.cpp)
void music_fades_set2(f32 time, void* player, s32 mask, s32 level);   // 0xcbc6c (music2.cpp)
void music_switch2(f32 fade, f32 wait, f32 switch_fade, void* player, const char* track, s32 n);   // 0xcca08 (music2.cpp)
void music_play_track2(f32 fade_in, f32 fade_out, void* player, const char* track, s32 mode);   // 0xcdf78 (music2.cpp)
void visited_levels_keep_current2();   // 0xf4a70 (records_save2.cpp)
void controls_lock_set2(s32 which, s32 on);     // 0x4475c (follow_cam2.cpp)
void hero_cam_set_volumes2(u32 on);             // 0x56650 (follow_cam2.cpp)
void trophy_camera2(const char* volume);         // 0x14934c (trophy_watch2.cpp)
void hero_swap_keep_c17(s32 n);                                   // 0x406f8 (small_c17.cpp)
void follow_volume_kept_weight_c17(const char* name, f32 w);      // 0x570c4 (small_c17.cpp)
void follow_volume_kept_drop_c17(const char* name);               // 0x57168 (small_c17.cpp)
void follow_volume_keep_c17(const char* name);                    // 0x57274 (small_c17.cpp)
u8* follow_list_find_c17(u8* list, u32 obj, s32 joint);           // 0x61224 (small_c17.cpp)
void follow_entry_attach_c17(u8* e, engine::Instance* in, s32 joint, f32 t, engine::Vec4 off);   // 0x61b40 (small_c17.cpp)
u8* follow_list_add2(u8* list, s32 prio);                         // 0x60c70 (follow_list2.cpp)
void follow_entry_fade2(f32 a, f32 b, f32 c, u8* e);              // 0x60918 (follow_list2.cpp)
void follow_entry_fade_out2(f32 a, f32 b, f32 c, u8* e, u8 keep); // 0x60fcc (follow_list2.cpp)
void handler_camera_select2(u32 obj, const char* volume);   // 0x2301c (script_spawn2.cpp)
void trophy_prompt2(s32 id, f32 t);              // 0x148a3c (trophy_watch2.cpp)
void prompt_queue_show2(s32 id, f32 t, u32, s32 kind);   // 0xb40a4 (player_steps2.cpp)
// (the rest of the switch)
u32 handler_find2(const char* name, const char* level);           // 0x1fb60 (level_warp2.cpp)
void player_place_at2(u32 obj, const char* volume);               // 0x297b0 (script_spawn2.cpp)
void prompt_queue_note2(s32 id, s32 kind);                        // 0xb4054 (game_flow2.cpp)
const char* follow_cam_volume_name2();                            // 0x573b0 (twins_b173.cpp)
const char* follow_cam_last_volume_name2();                       // 0x5739c (twins_b173.cpp)
void game_zone_choice_set2(u8* g, s32 v);                         // 0x31ad8 (game_object2.cpp)
void game_prompts_redraw2(u32 g);                                 // 0x31bc0 (game_object2.cpp)
void music_player_mode_set2(void* player, u32 mode);              // 0xcbaec (music2.cpp)
void music_player_set_mix2(f32 fade, void* player, u32 mix);      // 0xcb810 (music2.cpp)
void passive_target_message_c12(u32 msg);                         // 0x1492cc (misc_c12.cpp)
void level_slot_post_activate2(s32 slot, s32 arg);                // 0x403d8 (script_entity_call2.cpp)
void level_zone_load2(const char* name, s32 slot);                // 0x3f2f0 (level_queue2.cpp)
void trophy_30_unlock_c7();                                       // 0x148a14 (vslots_c7.cpp)
void save_player_to_record2(s32 d);                               // 0xbae58 (save2.cpp)
void save_unlocks_set2(u32 v);                                    // 0xbaa98 (save2.cpp)
const char* go_name2(const char* name);                           // 0x17f94 (act_level_obj2.cpp)
u8* grapple_point_find_c9(const char* name);                      // 0x10f514 (name_finds_c9.cpp)
void grapple_point_on2(u32 pt);                                   // 0x10fb6c (game_systems2.cpp)
void grapple_point_off2(u32 pt);                                  // 0x10fd94 (game_systems2.cpp)
u8* hermes_obj_find_c9(const char* name);                         // 0x112ef8 (name_finds_c9.cpp)
void fates_mode_set2(s32 on, s32 drain, s32 follow, s32 restart); // 0x112968 (fates_bar2.cpp)
u8* screen_obj2();                                                // 0x11f528 (camera_object2.cpp)
void lock_on_clear2(u8* s, f32 v);                                // 0x11fc64 (camera_object2.cpp)
s32 peg_flight_next_path_c11(u8* r, u8* arg);                     // 0x126c48 (pegasus_spline_c11.cpp)

namespace {
// the arguments on the value stack, popped from the top (GOW1 script_internal3.cpp Args)
struct Args2 {
    engine::ScriptStack* s;
    u32 pop() { return u32(s->v[--s->n]); }
    f32 popf() { return std::bit_cast<f32>(pop()); }
    const char* popstr() { return ptr<const char>(pop()); }
};
// the player lives: a player with a creature whose health (+0x170) is not <= 0 (fcmpu + cror lt|eq: NaN lives)
bool player_alive2() {
    const u32 pl = g_00577968;
    const u32 c = pl ? u32(*ptr<be<u32>>(pl + 4)) : 0u;
    return c != 0 && !(f32(*ptr<be<f32>>(c + 0x170)) <= 0.0f);
}
// the level slot that holds the running script object's level (its +0x5c through class 1's
// slot 0x50, the level's record +0x88 against the slots' +0x14): 0 or 1, else 2 (functions 0x20 / 0x42 take 1 - it)
s32 running_level_slot2() {
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(*ptr<be<u32>>(u32(g_00572178) + 0x5c)))));
    const u32 rec = u32(*reinterpret_cast<be<u32>*>(lvl + 0x88));
    LevelSystem2& ls = level_system2();
    if (addr_of(ls.levels[0]->level.get()) == rec) return 0;
    return addr_of(ls.levels[1]->level.get()) == rec ? 1 : 2;
}
}  // namespace

const char* handler_level_name2(u32 obj);                         // 0x1f850 (script_spawn2.cpp)
void script_movie_cancel2();                                      // 0x18030 (script_entity_call2.cpp)
s32 level_load_pair2(const char* a, const char* b, s32 arg);      // 0x3f684 (level_queue2.cpp)
void level_load_next2(const char* lv);                            // 0x1f8e8 (level_warp2.cpp)
void level_wait_for2(const char* level);                          // 0x40a28 (level_queue2.cpp)
void trophy_checkpoint2(const char* handler, const char* level);  // 0x148b0c (trophy_watch2.cpp)
s32 gbl_level_index2(const char* name, be<u32>* hash_out);         // 0x443ec (level_queue2.cpp)
s32 gbl_level_word2(s32 i);                                       // 0x4490c (level_queue2.cpp)


// @gow2 00017be8  (GOW1 script_call_request 0x1895c, with a flag) a script call requested (+0x4c0c); `enter` also
// lets the loaded level be entered (+0x4c08)
void script_call_request2(u32 enter) {
    if (enter) g_00575190 = 1u;
    g_00575194 = 1u;
}

// @gow2 00029ad8
void internal3_call2(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack) {
    Args2 a{reinterpret_cast<engine::ScriptStack*>(stack)};
    *out = 0u;
    {   // (PC test aid, not PS3 code; GOWC_LVLLOG=1): every function a level script calls
        static const bool lvllog = std::getenv("GOWC_LVLLOG") != nullptr;
        if (lvllog) {
            const u32 o = u32(g_00572178);
            std::fprintf(stderr, "lvlfn %u by %s\n", u32(index), o ? ptr<LevelScriptObj>(o)->name.get() : "-");
        }
    }
    switch (index) {
    case 0: {   // a checkpoint here, with the player alive, a second after a restart and (for the same object) 5 s
                // after the last; the checkpoint's level word noted (0x543398 +0xa0). GOW2 does not store the time
                // (GOW1 does). Checked against the asm (0x29e4c).
        if (!player_alive2()) return;
        const f32 now = g_00575268;
        if (now - f32(g_0057526c) < 1.0f) return;
        const u32 o = g_00572178;
        if (u32(g_00575188) == o && !(f32(g_0057518c) <= now - 5.0f)) return;
        trophy_checkpoint2(ptr<const char>(u32(*ptr<be<u32>>(o + 0x58))), handler_level_name2(o));
        g_005751b0 = 1u;
        g_00575188 = o;
        *reinterpret_cast<be<s32>*>(g_00543398 + 0xa0) = gbl_level_word2(gbl_level_index2(handler_level_name2(u32(g_00572178)), nullptr));
        return;
    }
    case 3: {   // go to a level unless it is this one: both slots loaded as (lv, here), the warp state cleared
                // (GOW1 3). Checked against the asm (0x2a13c).
        const char* lv = a.popstr();
        if (!player_alive2()) return;
        const char* here = handler_level_name2(u32(g_00572178));
        if (sdk::stricmp(lv, here) == 0) return;   // @lib gow2 00373190 stricmp
        script_movie_cancel2();
        level_load_pair2(lv, here, 0);
        g_00575190 = 0u;
        g_005752c0 = 0u;
        *reinterpret_cast<be<s32>*>(g_00543398 + 0x50) = -1;
        return;
    }
    case 4: {   // a level loaded next to this one, kept until function 5 says go (GOW1 4). Checked against the asm
                // (0x2a1f0).
        const char* lv = a.popstr();
        if (!player_alive2()) return;
        level_load_next2(lv);
        return;
    }
    case 6: {   // the game waits for a level, when the player lives (GOW1 6). Checked against the asm (0x29f8c).
        const char* lv = a.popstr();
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn 6: wait for %s\n", lv);
        if (!player_alive2()) return;
        level_wait_for2(lv);
        return;
    }
    case 5:   // the level loaded by function 4 may be entered, when the player lives; a script call is requested when
              // that level is active (GOW1 5). Checked against the asm (0x29f30).
        if (!player_alive2()) return;
        g_00575190 = 1u;
        if (u32(g_005752c0) != 0) script_call_request2(0);
        return;
    case 8: {   // a camera volume (GOW1 8)
        const char* vol = a.popstr();
        trophy_camera2(vol);
        handler_camera_select2(u32(g_00572178), vol);
        return;
    }
    case 9:   // the camera volumes looked up at the hero (1) or not (GOW1 9)
        hero_cam_set_volumes2(a.pop() == 1 ? 1u : 0u);
        return;
    case 0xa: {   // a prompt message shown for a time (GOW1 10)
        const f32 t = a.popf();
        const s32 id = s32(a.pop());
        trophy_prompt2(id, t);
        prompt_queue_show2(id, t, 0, 0);
        return;
    }
    case 0xc: {   // control lock 0 (GOW1 12)
        const s32 on = s32(a.pop());
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn 12: control lock %d\n", on);   // (n1 test aid)
        controls_lock_set2(0, on);
        return;
    }
    case 0x14: {   // a countdown started (the first free of four; all four running: the PS3 writes past them, i 4):
                   // its seconds at +8 and +0x18, its flag (+0x28) 1; its number (1..4) given (GOW1 20)
        const u32 secs = a.pop();
        u32 i = 0;
        while (i < 4 && g_005706cc[0x28 + i] != 0) ++i;
        *reinterpret_cast<be<u32>*>(g_005706cc + 8 + 4 * i) = secs;
        g_005706cc[0x28 + i] = 1;
        *reinterpret_cast<be<u32>*>(g_005706cc + 0x18 + 4 * i) = secs;
        *out = i + 1;
        return;
    }
    case 0x15: {   // a countdown (1..4) paused: flag bit 2 (GOW1 21)
        u8& fl = g_005706cc[0x27 + a.pop()];
        if (fl) fl = u8(fl | 2);
        return;
    }
    case 0x16: {   // a countdown stopped: bits 1 and 2 cleared (GOW1 22)
        u8& fl = g_005706cc[0x27 + a.pop()];
        if (fl) fl = u8(fl & ~3u);
        return;
    }
    case 0x17: {   // a countdown dropped (GOW1 23)
        u8& fl = g_005706cc[0x27 + a.pop()];
        if (fl) fl = 0;
        return;
    }
    case 0x18: {   // the seconds left of a countdown (1..4) (GOW1 24)
        const s32 t = s32(a.pop());
        *out = u32(*reinterpret_cast<be<u32>*>(g_005706cc + u32(4 + 4 * t)));
        return;
    }
    case 0x19: {   // the countdown shown on the HUD (GOW1 25): the shown bit (4) cleared on the bytes 0x27..0x2a (the
                   // PS3's off-by-one range, as GOW1), then set on countdown t (1..4) when it runs. Only bit 4: the
                   // rlwinm 29,1,31 + rotlwi 3 at 0x2a728 keeps the on bits (a ~7 mask stopped shown countdowns at once)
        const s32 t = s32(a.pop());
        for (u32 off = 0x27; off <= 0x2a; ++off) g_005706cc[off] = u8(g_005706cc[off] & ~4u);
        if (t == 0) return;
        u8& fl = g_005706cc[u32(0x27 + t)];
        if (fl) fl = u8(fl | 4);
        return;
    }
    case 0x1b:   // a music track: 0x1b crossfaded, 0x37 not, 0x54 crossfaded without the channel flag (GOW1 27 / 56)
    case 0x37:
    case 0x54: {
        const f32 fade = a.popf();
        const char* track = a.popstr();
        music_play2(fade, u32(g_0058b930), track, index != 0x37, index != 0x54, 1);
        return;
    }
    case 0x1c:   // the music off over a fade (GOW1 28)
        music_stop_all2(ptr<void>(u32(g_0058b930)), a.popf());
        return;
    case 0x2d: {   // hero n swapped in where the hero stands, unless the game object forbids swaps (+0x224). Checked
                   // against the asm (0x2a9d8).
        const s32 n = s32(a.pop());
        if (u32(*ptr<be<u32>>(u32(g_005761f4) + 0x224)) != 0) return;
        hero_swap_keep_c17(n);
        return;
    }
    case 0x43:   // a camera definition kept as a follow volume (0x57274) / 0x44 dropped (0x57168) / 0x45 given a weight
    case 0x44:   // (0x570c4): the running script's level object (class 1's slot 0x50 on its +0x5c) has its record
    case 0x45: { // (+0x88) visited (its class's slot 0x40), then class 0x16's slot 0x44. (0x43 / 0x44 first call the
                 // empty 0x1489d0 / 0x1489d4.) Checked against the asm (0x2b2ac / 0x2b388 / 0x2b464).
        const f32 wt = index == 0x45 ? a.popf() : 0.0f;
        const char* name = a.popstr();
        engine::ObjClass* c1 = engine::obj_class_by_index(1);
        const u32 so = u32(g_00572178);
        u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(*ptr<be<u32>>(so + 0x5c)))));
        const u32 rec = u32(*reinterpret_cast<be<u32>*>(lvl + 0x88));
        engine::ObjClass* cr = engine::obj_class_by_index(u16(*ptr<be<u16>>(rec + 6)));
        cr->vt->slot_40(cr, ptr<engine::ObjHdr>(rec + 4));
        if (index == 0x43) follow_volume_keep_c17(name);
        else if (index == 0x44) follow_volume_kept_drop_c17(name);
        else follow_volume_kept_weight_c17(name, wt);
        engine::ObjClass* c16 = engine::obj_class_by_index(0x16);
        c16->vt->slot_44(c16);
        return;
    }
    case 0x46: {   // an effect entry tied to the running script's object at its joint (+0x5c / +0x44) with its offset
                   // (+0x34..+0x40), time t, then faded in over `fade`. Checked against the asm (0x2b550).
        const f32 t = a.popf();
        const f32 fade = a.popf();
        const u32 so = u32(g_00572178);
        const u16 joint = u16(*ptr<be<u16>>(so + 0x44));
        const u32 obj = u32(*ptr<be<u32>>(so + 0x5c));
        const engine::Vec4 off{f32(*ptr<be<f32>>(so + 0x34)), f32(*ptr<be<f32>>(so + 0x38)),
                               f32(*ptr<be<f32>>(so + 0x3c)), f32(*ptr<be<f32>>(so + 0x40))};
        u8* e = follow_list_add2(reinterpret_cast<u8*>(&g_005774f0), 0);
        if (!e) return;
        follow_entry_attach_c17(e, ptr<engine::Instance>(obj), joint, t, off);
        follow_entry_fade2(fade, 0.0f, 0.0f, e);
        return;
    }
    case 0x47:   // the running script object's effect entry (0x61224) faded out over f (0x47) / its time set (0x48).
    case 0x48: { // Checked against the asm (0x2b05c / 0x2b0bc).
        const f32 v = a.popf();
        const u32 so = u32(g_00572178);
        u8* e = follow_list_find_c17(reinterpret_cast<u8*>(&g_005774f0), u32(*ptr<be<u32>>(so + 0x5c)),
                                     u16(*ptr<be<u16>>(so + 0x44)));
        if (!e) return;
        if (index == 0x47) follow_entry_fade_out2(v, 0.0f, 0.0f, e, 0);
        else *reinterpret_cast<be<f32>*>(e + 0x20) = v;
        return;
    }
    case 0x1d: {   // the music channels' fades (0xcbc6c). Checked against the asm (0x2a7e8).
        const f32 t = a.popf();
        const s32 level = s32(a.pop());
        const s32 mask = s32(a.pop());
        music_fades_set2(t, ptr<void>(u32(g_0058b930)), mask, level);
        return;
    }
    case 0x33: {   // a music switch with no wait (-1) (0xcca08). Checked against the asm (0x2ab0c).
        const f32 sw = a.popf();
        const f32 fade = a.popf();
        const s32 n = s32(a.pop());
        const char* track = a.popstr();
        music_switch2(fade, -1.0f, sw, ptr<void>(u32(g_0058b930)), track, n);
        return;
    }
    case 0x34: {   // a music track played in a mode (0xcdf78). Checked against the asm (0x2ab8c).
        const f32 out = a.popf();
        const f32 in = a.popf();
        const s32 mode = s32(a.pop());
        const char* track = a.popstr();
        music_play_track2(in, out, ptr<void>(u32(g_0058b930)), track, mode);
        return;
    }
    case 0x36: {   // a music switch with a wait (0xcca08). Checked against the asm (0x2ac9c).
        const f32 wait = a.popf();
        const f32 sw = a.popf();
        const f32 fade = a.popf();
        const s32 n = s32(a.pop());
        const char* track = a.popstr();
        music_switch2(fade, wait, sw, ptr<void>(u32(g_0058b930)), track, n);
        return;
    }
    case 0x67:   // only the levels in use kept in the store (0xf4a70). Checked against the asm (0x2b850).
        visited_levels_keep_current2();
        return;
    case 0x6b:   // the player's creature's slot 6 (0x18), when there is a player (GOW2 only). Checked against the asm
                 // (0x2b85c).
        if (const u32 pl = g_00577968) engine::vcall<void>(ptr<u8>(u32(*ptr<be<u32>>(pl + 4))), 6);
        return;
    // ---- the rest of the switch, each checked against the asm (case address in brackets) ----
    case 1:   // the play time: the whole seconds played as a float [0x29f08]
        *out = std::bit_cast<u32>(f32(u32(g_00576768)));
        return;
    case 2: {   // go to whichever of two levels is not this one (both this one, or neither: nothing) (GOW1 2) [0x29cf4]
        const char* b = a.popstr();
        const char* lv = a.popstr();
        if (!player_alive2()) return;
        const char* here = handler_level_name2(u32(g_00572178));
        const bool b_here = sdk::stricmp(b, here) == 0;
        const bool a_here = sdk::stricmp(lv, here) == 0;
        if (b_here == a_here) return;
        script_movie_cancel2();
        level_load_pair2(b_here ? lv : b, here, 0);
        g_00575190 = 0u;
        g_005752c0 = 0u;
        *reinterpret_cast<be<s32>*>(g_00543398 + 0x50) = -1;
        return;
    }
    case 7: {   // the player put at a polled handler (a start point) of a visited level, when its record's level has
                // bit 4 at +8 (GOW1 7); the empty hook 0x1489cc is left out [0x29ff0]
        const char* name = a.popstr();
        if (!player_alive2()) return;
        const u32 o = handler_find2(name, nullptr);
        if (!o) return;
        const u32 lvl = u32(*reinterpret_cast<be<u32>*>(g_0058cabc + 0x7c * s32(s16(u16(*ptr<be<u16>>(o + 0x4e)))) + 0x78));
        if (!(u16(*ptr<be<u16>>(lvl + 8)) & 4)) return;
        auto& code_at = *ptr<be<s32>>(o + 0xa8);
        if (s32(code_at) != -1) {
            g_00572178 = o;
            auto* code = ptr<be<u32>>(o + 0x60);
            *ptr<be<u32>>(o + 0xac) = engine::script_eval(code, u32(*code) + u32(s32(code_at)), 3);
        }
        player_place_at2(o, ptr<const char>(u32(*ptr<be<u32>>(o + 0xac))));
        return;
    }
    case 0xb:   // prompt n noted (kind 0) (GOW1 11); the empty hook 0x1489d8 left out [0x2a2f4]
        prompt_queue_note2(s32(a.pop()), 0);
        return;
    case 0xd:   // a copy of the follow camera's volume name ("" without one) (GOW1 13) [0x2a364]
    case 0xe: { // ... of its last volume name (GOW1 14) [0x2a394]
        char* dst = index == 0xd ? g_00575398 : g_005753b0;
        const char* src = index == 0xd ? follow_cam_volume_name2() : follow_cam_last_volume_name2();
        if (src) std::strcpy(dst, src);   // @lib gow2 00372ad8 strcpy
        else dst[0] = 0;
        *out = addr_of(dst);
        return;
    }
    case 0xf:   // the checkpoint id to save with (GOW1 15) [0x2a3c4]
        g_005751b4 = s32(a.pop());
        return;
    case 0x10: {   // the zone name shown: the game object's zone choice, its +0x37c set, its prompts drawn again
                   // (GOW1 16) [0x2a3ec]
        const s32 z = s32(a.pop());
        game_zone_choice_set2(ptr<u8>(u32(g_005761f4)), z);
        *ptr<be<u32>>(u32(g_005761f4) + 0x37c) = 1u;
        game_prompts_redraw2(u32(g_005761f4));
        return;
    }
    case 0x11: {   // a float (+0x180) of the running entity's instance's first linked object with a live handle,
                   // else of the player's creature (GOW1 17, there +0x170) [0x2a438]
        const f32 v = a.popf();
        u32 target = 0;
        if (const u32 e = g_005752d8) {
            const u32 head = u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(e + 0x18)) + 0xf4));
            u32 h = 0;
            if (head != 0) {
                for (u32 n = u32(*ptr<be<u32>>(head)); n != head; n = u32(*ptr<be<u32>>(n))) {
                    const u32 hv = u32(*ptr<be<u32>>(n + 8));
                    if ((hv & 0xe0000000u) == 0) {
                        h = hv;
                        break;
                    }
                }
            }
            if ((h & 0xe0000000u) == 0) {
                const u32 entry = u32(g_00577518) + (h & 0x1ffu) * 12 + 8;
                if (u32(*ptr<be<u32>>(entry)) == h) target = u32(*ptr<be<u32>>(entry + 8));
            }
        }
        if (target == 0) {
            const u32 pl = g_00577968;
            if (!pl) return;
            target = u32(*ptr<be<u32>>(pl + 4));
            if (!target) return;
        }
        *ptr<be<f32>>(target + 0x180) = v;
        return;
    }
    case 0x12: {   // the hero state's +0x6c, when there is a player (GOW1 18) [0x2a518]
        const f32 v = a.popf();
        if (u32(g_00577968) == 0) return;
        *reinterpret_cast<be<f32>*>(g_005775b8 + 0x6c) = v;
        return;
    }
    case 0x13:   // game flow state 0xe asked (GOW1 19) [0x2a550]
        g_005751a0 = 1u;
        return;
    case 0x1a:   // the music player's 0xcb5b0, an empty slot (GOW1 26): the argument dropped [0x2a788]
        a.pop();
        return;
    case 0x1e:   // the music player's current channel's mode (GOW1 30) [0x2a850]
        music_player_mode_set2(ptr<void>(u32(g_0058b930)), u32(s32(a.pop())));
        return;
    case 0x1f: {   // a prompt (id, time, kind): the passive-targets message hook, then queued (GOW1 31) [0x2a884]
        const s32 kind = s32(a.pop());
        const f32 t = a.popf();
        const s32 id = s32(a.pop());
        passive_target_message_c12(u32(id));
        prompt_queue_show2(id, t, 0, kind);
        return;
    }
    case 0x20: {   // the other level slot (not the running object's) activated, the warp state cleared (GOW1 32)
                   // [0x2a904]
        if (!player_alive2()) return;
        level_slot_post_activate2(1 - running_level_slot2(), 0);
        g_00575190 = 0u;
        g_005752c0 = 0u;
        *reinterpret_cast<be<s32>*>(g_00543398 + 0x50) = -1;
        return;
    }
    case 0x2e: {   // the game's end (how): trophy 30, the record of this difficulty, the bonus bits by difficulty
                   // (0: 1, 1: 2, 2: 4, 3: 8) and flow request f (0 / 1: 2, 2: 3, 3: 4; else 0) [0x2aa18]
        a.pop();   // (how: passed in r3 to 0x148a14, which does not read it)
        trophy_30_unlock_c7();
        const s32 d = s16(u16(g_005434a0));
        u32 bits = 0, flow = 0;
        if (d == 0) bits = 1, flow = 2;
        else if (d == 1) bits = 2, flow = 2;
        else if (d == 2) bits = 4, flow = 3;
        else if (d == 3) bits = 8, flow = 4;
        save_player_to_record2(d);
        save_unlocks_set2(bits | u32(g_00578158));
        g_005751b8 = s32(flow);
        return;
    }
    case 0x30: {   // a music mix (GOW1 49) [0x2aac0]
        const f32 fade = a.popf();
        const s32 mix = s32(a.pop());
        music_player_set_mix2(fade, ptr<void>(u32(g_0058b930)), u32(mix));
        return;
    }
    case 0x35: {   // the SMPD plugin's function 0x1b: a name (0x18) and a value (GOW1 54) [0x2ac08]
        const u32 value = a.pop();
        const char* name = a.popstr();
        struct {
            char name[0x18];
            be<u32> value;
            be<u32> _1c;
            be<u32> _20;
        } msg;
        std::memset(&msg, 0xed, sizeof msg);
        std::strncpy(msg.name, name, 0x18);
        msg.value = value;
        msg._20 = 0u;
        msg._1c = 0u;
        snd::plugin_call(0x534d5044, 0x1b, 0x24, addr_of(&msg));
        return;
    }
    case 0x39:   // the game object's +0x208 [0x2ad30]
        *ptr<be<u32>>(u32(g_005761f4) + 0x208) = a.pop();
        return;
    case 0x3b: {   // the player's creature's state +0x168: its low half 8 (0) or 0x4000 (else) [0x2ad5c]
        const u32 v = a.pop();
        const u32 pl = g_00577968;
        if (!pl) return;
        auto& st = *ptr<be<u32>>(u32(*ptr<be<u32>>(pl + 4)) + 0x168);
        st = (u32(st) & 0xffff0000u) | (v == 0 ? 8u : 0x4000u);
        return;
    }
    case 0x3c:   // a grapple point (by its "go" name) on [0x2adac]
    case 0x3d: { // ... off [0x2b724]
        u8* g = grapple_point_find_c9(go_name2(a.popstr()));
        if (!g) return;
        if (index == 0x3c) grapple_point_on2(addr_of(g));
        else grapple_point_off2(addr_of(g));
        return;
    }
    case 0x41: {   // the player's creature has state bits: n >= 0 tests +0x168, n < 0 tests +0x16c (bit 31 off)
                   // [0x2b618]
        const s32 n = s32(a.pop());
        u32 r = 0;
        if (const u32 pl = g_00577968) {
            const u32 c = u32(*ptr<be<u32>>(pl + 4));
            const u32 st = u32(*ptr<be<u32>>(c + (n < 0 ? 0x16c : 0x168)));
            r = (st & (u32(n) & 0x7fffffffu)) != 0 ? 1u : 0u;
        }
        *out = r;
        return;
    }
    case 0x42: {   // a zone loaded beside the running object's level, given the other slot (1 - its slot) [0x2b674]
        const char* name = a.popstr();
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn 0x42: zone %s slot %d\n", name, 1 - running_level_slot2());
        level_zone_load2(name, 1 - running_level_slot2());
        return;
    }
    case 0x49: {   // the followed entity's +0x20 [0x2b108]
        const f32 v = a.popf();
        if (const u32 e = g_0057795c) *ptr<be<f32>>(e + 0x20) = v;
        return;
    }
    case 0x4f: {   // (player alive) function 5's go, then the screen object's flight block (+0x30c) reset: +0x1cc..
                   // +0x1f0 and +0x200..+0x238 cleared, +0x1fc 1 [0x2b140]
        if (!player_alive2()) return;
        g_00575190 = 1u;
        if (u32(g_005752c0) != 0) script_call_request2(0);
        u8* f = screen_obj2() + 0x30c;
        for (u32 off = 0x1cc; off <= 0x1f0; off += 4) *reinterpret_cast<be<u32>*>(f + off) = 0u;
        for (u32 off = 0x200; off <= 0x238; off += 4) *reinterpret_cast<be<u32>*>(f + off) = 0u;
        *reinterpret_cast<be<u32>*>(f + 0x1fc) = 1u;
        return;
    }
    case 0x50:   // the screen object's lock-on cleared [0x2b214]
        lock_on_clear2(screen_obj2(), a.popf());
        return;
    case 0x51:   // hero state flag 0x10000 on [0x2b298] / 0x52 off [0x2b24c]
        g_00577658 = u32(g_00577658) | 0x10000u;
        return;
    case 0x52:
        g_00577658 = u32(g_00577658) & ~0x10000u;
        return;
    case 0x53:   // the screen object's flight goes on to its next path [0x2b264]
        if (u8* s = screen_obj2()) peg_flight_next_path_c11(s + 0x30c, ptr<u8>(u32(*reinterpret_cast<be<u32>*>(s + 4))));
        return;
    case 0x56:   // a Hermes object (by its "go" name): +0x14 bit 1 on [0x2ae5c] / 0x57 off [0x2aea0]
    case 0x57:
    case 0x59:   // a grapple point: +0x10 bit 1 on [0x2aee4] / 0x5a off [0x2af28]
    case 0x5a: {
        const bool hermes = index == 0x56 || index == 0x57;
        const char* name = go_name2(a.popstr());
        u8* o = hermes ? hermes_obj_find_c9(name) : grapple_point_find_c9(name);
        if (!o) return;
        auto& fl = *reinterpret_cast<be<u32>*>(o + (hermes ? 0x14 : 0x10));
        fl = (index == 0x56 || index == 0x59) ? (u32(fl) | 1u) : (u32(fl) & ~1u);
        return;
    }
    case 0x5b: {   // the time bar's mode (on, follow) [0x2af6c]
        const s32 follow = s32(a.pop());
        const s32 on = s32(a.pop());
        fates_mode_set2(on, 0, follow, 0);
        return;
    }
    case 0x5c:   // the game object's +0x344, its prompts drawn again [0x2afbc]
        *ptr<be<u32>>(u32(g_005761f4) + 0x344) = a.pop();
        game_prompts_redraw2(u32(g_005761f4));
        return;
    case 0x5d: {   // hero state flag 0x40: on for 0, off otherwise (with a player) [0x2aff4]
        const u32 v = a.pop();
        if (u32(g_00577968) == 0) return;
        g_00577658 = v == 0 ? (u32(g_00577658) | 0x40u) : (u32(g_00577658) & ~0x40u);
        return;
    }
    case 0x61:   // 1: there is a screen object [0x2b03c]
        *out = screen_obj2() != nullptr ? 1u : 0u;
        return;
    case 0x62: {   // the hero state's byte +0x95, with a player [0x2b9c0]
        const u32 v = a.pop();
        if (u32(g_00577968) == 0) return;
        g_005775b8[0x95] = u8(v);
        return;
    }
    case 0x63: {   // (player alive) a checkpoint kind asked: 2 for a name, 3 for "" (the empty hook 0x1489dc left
                   // out) [0x2b89c]
        const char* name = a.popstr();
        if (!player_alive2()) return;
        g_005751a4 = name[0] != 0 ? 2u : 3u;
        return;
    }
    case 0x64:   // a named render effect ramped (key 3; length, ease a, ease b) [0x2b920]
    case 0x65: { // a named effect's list entry started (key 3; three values) [0x2b768]
        const f32 c = a.popf();
        const f32 b = a.popf();
        const f32 a0 = a.popf();
        const char* name = a.popstr();
        const u32 e = render::effect_find2(name, nullptr);
        if (!e) return;
        u8* rec = ptr<u8>(u32(*ptr<be<u32>>(e + 8)));
        if (index == 0x64) render::render_effect_ramp_start2(reinterpret_cast<render::RenderEffect*>(rec), e, 3, a0, b, c);
        else engine::list_entry_start_c14(rec, e, 3, a0, b, c);
        return;
    }
    case 0x66: {   // prompt n noted with a kind [0x2b808]
        const s32 kind = s32(a.pop());
        const s32 id = s32(a.pop());
        prompt_queue_note2(id, kind);
        return;
    }
    case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2a:
    case 0x2b: case 0x2c: case 0x2f: case 0x31: case 0x32: case 0x38: case 0x3a: case 0x3e: case 0x3f: case 0x40:
    case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x55: case 0x58: case 0x5e: case 0x5f: case 0x60:
    case 0x68: case 0x69: case 0x6a:
        return;   // nothing: the table sends these straight to the end (0x29e10)
    default:
        return;   // an index above 0x6b: the PS3 code goes to the end too (0x29b24 bgt 0x29e10)
    }
}

}  // namespace gowc::game
