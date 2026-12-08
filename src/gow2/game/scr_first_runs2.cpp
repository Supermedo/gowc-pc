// SuperMedo God of War Collection PC - decompiled GOW2: the first runs of several script object types (GOW1's pattern,
// e.g. fog.cpp scr_fog_first_run / ghost_trail_b.cpp scr_ghost_trail_first_run): the type's state made on the first
// call (from the object's words at +0x54 + +0x5c, or from the object alone), the release set; then, only when the
// object is active (state bit 2) and its owner is not hidden (bit 0), the run set and, unless the object waits
// (delay < 0), the type's frame done now.
// The class-4 object in GOW2: state +4, owner +0x18, delay +0x2a, run +0x3c, release +0x48, type state +0x50,
// data +0x54, its words at +0x5c.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/script_types.h"

extern "C" {
// not decompiled yet (GOW2): the types' state constructors and frames
// the runs already written (vslots_hi2.cpp)
void scr_camera_shake_run2(gowc::engine::C4Obj* o);   // 0x3b45ec = 0x3b4598
void scr_camera_sway_run2(gowc::engine::C4Obj* o);    // 0x3b4594
void scr_hermes_beam_run2(gowc::engine::C4Obj* o);    // 0x3b5f3c = 0x3b5f30
}

namespace gowc::game {
void air_current_frame_b177(u32 state, engine::C4Obj* o);          // 0xfbca8 SCR_AirCurrent frame (air_current_b177.cpp)
void camera_shake_state_c9(u32 state, engine::C4Obj* o, u32 words);   // 0x100b78 (cam_states_c9.cpp)
void camera_sway_state_c9(u32 state, engine::C4Obj* o);              // 0x100ea4 (cam_states_c9.cpp)
void hermes_beam_state_c10(u32 state, engine::C4Obj* o, u32 rec);   // 0x112800 (scripts_c10.cpp)
void hermes_beam_frame_c10(u32 state, engine::C4Obj* o);            // 0x113360 (scripts_c10.cpp)
void anim_random_clip_reset_c10(u32 state, engine::C4Obj* o);        // 0x13ed9c (scripts_c10.cpp)
void anim_random_clip_c10(u32 state, engine::C4Obj* o);              // 0x13ea74 (scripts_c10.cpp)
}  // namespace gowc::game

namespace gowc::rope {
void scr_rope_skinned_release2(u8* o);    // 0x3b60a8 (rope2.cpp)
}

namespace gowc::game {
u8* copy24_b173(u8* dst, void*, const u8* src);   // 0xfb7dc SCR_AirCurrent state: 24 bytes copied (twins_b173.cpp)
void scr_state_free2(u8* o);              // 0x3b4304 / 0x3b4634 / 0x3b6aa8 (script_objects2.cpp)
void rumble_handle_release2(u8* o);       // 0x3b5ee8 / 0x3b6310 / 0x3b6e58 (rumble2.cpp)
void scr_cloth_release2(u8* o);           // 0x3b45f8 (cloth2.cpp)
void camera_shake_frame2(u32 state, engine::C4Obj* o);   // 0x100b24 (camera_scripts.cpp)
void weather_frame2(u32 state, engine::C4Obj* o);        // 0x141c28 (weather2.cpp)
void weather_state2(u32 state, engine::C4Obj* o, u32 words);   // 0x142634 (weather2.cpp)
void pendulum_frame2(engine::C4Obj* o);                         // 0x12d670 (camera_scripts.cpp)
void lens_flare_state2(u32 state, engine::C4Obj* o, u32 words);  // 0x115550 (lens_flare2.cpp)
void pendulum_state_init2(u32 p, engine::C4Obj* o, u32 d);   // 0x12cdc0 (camera_scripts.cpp)

namespace {
using engine::C4Fn;
using engine::C4Obj;

template <class T> T& fld(C4Obj* o, u32 off) { return *reinterpret_cast<T*>(reinterpret_cast<u8*>(o) + off); }
u32 state_of(C4Obj* o) { return fld<be<u32>>(o, 0x50); }
u32 words_of(C4Obj* o) { return u32(fld<be<u32>>(o, 0x54)) + u32(fld<be<u32>>(o, 0x5c)); }
C4Fn* as_c4(void (*f)(u8*)) { return reinterpret_cast<C4Fn*>(f); }

// the release set; then the run when the object is active and its owner shown. True when the frame may run now
// (the run was set and the object does not wait)
bool first_run_rest(C4Obj* o, C4Fn* release, C4Fn* run) {
    fld<bfn<C4Fn>>(o, 0x48) = release;
    if (!(u32(fld<be<u16>>(o, 4)) & 4)) return false;
    if (const u32 owner = fld<be<u32>>(o, 0x18); owner && (u32(*ptr<be<u16>>(owner + 4)) & 1)) return false;
    fld<bfn<C4Fn>>(o, 0x3c) = run;
    return s16(u16(fld<be<u16>>(o, 0x2a))) >= 0;
}
}  // namespace

// @gow2 003b42f8  SCR_AirCurrent's run: the type's frame on the state at +0x50
void scr_air_current_run2(C4Obj* o) { air_current_frame_b177(state_of(o), o); }

// @gow2 003b4340  SCR_AirCurrent's first run (0x18-byte state from the words; released by scr_state_free2)
void scr_air_current_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::alloc(0x18);
        copy24_b173(static_cast<u8*>(s), o, ptr<u8>(words));   // the state: the script's 24 bytes
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(scr_state_free2), scr_air_current_run2)) air_current_frame_b177(state_of(o), o);
}

// @gow2 003b46dc  SCR_CameraSway's first run: a 0x54-byte state (16-aligned on the current heap) made from the
// object; the run set when active and shown, never run now
void scr_camera_sway_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        void* s = mem::heap_alloc(mem::heap_current(), 0x54, 0x10);
        camera_sway_state_c9(addr_of(s), o);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    fld<bfn<C4Fn>>(o, 0x48) = as_c4(scr_cloth_release2);
    if (!(u32(fld<be<u16>>(o, 4)) & 4)) return;
    if (const u32 owner = fld<be<u32>>(o, 0x18); owner && (u32(*ptr<be<u16>>(owner + 4)) & 1)) return;
    fld<bfn<C4Fn>>(o, 0x3c) = scr_camera_sway_run2;
}

// @gow2 003b4794  SCR_CameraShake's first run (0x10-byte state from the words)
void scr_camera_shake_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::alloc(0x10);
        camera_shake_state_c9(addr_of(s), o, words);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(scr_state_free2), scr_camera_shake_run2)) camera_shake_frame2(state_of(o), o);
}

// @gow2 003b5f48  SCR_HermesBeam's first run (0x18-byte state from the words)
void scr_hermes_beam_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::alloc(0x18);
        hermes_beam_state_c10(addr_of(s), o, words);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(rumble_handle_release2), scr_hermes_beam_run2)) hermes_beam_frame_c10(state_of(o), o);
}

// @gow2 003b60a4  SCR_LensFlare's run: nothing
void scr_lens_flare_run2(C4Obj*) {}

// @gow2 003b610c  (GOW1 0x356d08) SCR_LensFlare's first run: a 0x30-byte state (16-aligned on the current heap)
// from the words; the (empty) run set when active and shown, never run now
void scr_lens_flare_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::heap_alloc(mem::heap_current(), 0x30, 0x10);
        lens_flare_state2(addr_of(s), o, words);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    fld<bfn<C4Fn>>(o, 0x48) = as_c4(rope::scr_rope_skinned_release2);
    if (!(u32(fld<be<u16>>(o, 4)) & 4)) return;
    if (const u32 owner = fld<be<u32>>(o, 0x18); owner && (u32(*ptr<be<u16>>(owner + 4)) & 1)) return;
    fld<bfn<C4Fn>>(o, 0x3c) = scr_lens_flare_run2;
}

// @gow2 003b6450  SCR_Pendulum's run: its frame, by the object
void scr_pendulum_run2(C4Obj* o) { pendulum_frame2(o); }

// @gow2 003b6358  (GOW1 scr_fog_first_run 0x354bc0's shape) SCR_Pendulum's first run (0x58-byte state from the
// words); its frame takes the object
void scr_pendulum_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::alloc(0x58);
        pendulum_state_init2(addr_of(s), o, words);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(rumble_handle_release2), scr_pendulum_run2)) pendulum_frame2(o);
}

// @gow2 003b69f4  SCR_AresSky's run
void scr_ares_sky_run2(C4Obj* o) { anim_random_clip_c10(state_of(o), o); }

// @gow2 003b6b20  (GOW1 scr_ghost_trail_first_run 0x3555cc's shape) SCR_AresSky's first run (an 8-byte state made
// from the object)
void scr_ares_sky_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        void* s = mem::alloc(8);
        anim_random_clip_reset_c10(addr_of(s), o);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(scr_state_free2), scr_ares_sky_run2)) anim_random_clip_c10(state_of(o), o);
}

// @gow2 003b6ea0  SCR_Weather's run
void scr_weather_run2(C4Obj* o) { weather_frame2(state_of(o), o); }

// @gow2 003b6eac  SCR_Weather's first run (0x98-byte state from the words)
void scr_weather_first_run2(C4Obj* o) {
    if (!state_of(o)) {
        const u32 words = words_of(o);
        void* s = mem::alloc(0x98);
        weather_state2(addr_of(s), o, words);
        fld<be<u32>>(o, 0x50) = addr_of(s);
    }
    if (first_run_rest(o, as_c4(rumble_handle_release2), scr_weather_run2)) weather_frame2(state_of(o), o);
}

}  // namespace gowc::game
