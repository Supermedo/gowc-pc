// SuperMedo God of War Collection PC - decompiled GOW2: the flash player's update (class 33's server update, once a
// frame per instance; GOW1 src/gow1/engine/flash_display.cpp). GOW2 keeps GOW1's order: the pools and the root
// sprite made the first time, the movie's frame from the video frame counter (the rate in 8.8 over a fixed 60 Hz),
// the variable sources told a frame begins, the pads read, the root and the extra sprites updated, the input edges
// cleared and the queued actions run. GOW2's player has one stage matrix (m0), made again every frame from the drawn
// view (*0x7f2e4c), and no view of its own: it takes the drawn view's packet word (+0x3b8).
#include <cmath>
#include <cstring>

#include "engine/mem/heap.h"
#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/engine/flash_player2.h"
#include "platform/rsx/gcm_state.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f2e4c;   // the view the frame is drawn in (render_view2.cpp)
extern gowc::be<gowc::u32> g_007f437c;   // the slot lists (draw_system.cpp slot_lists2)
extern gowc::be<gowc::u32> g_007f2e50;   // which pair of slot lists this frame fills (0 / 1)
extern gowc::be<gowc::u32> g_007f2e60;   // the render server's frame scratch ...
extern gowc::be<gowc::u32> g_007f2e64;   // ... and the bytes of it used this frame
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads (0x7c each from +0x20: +0xa buttons, +0x50.. the sticks)

}

namespace gowc::engine {

void pc_flash_start(const void* player);         // src/engine/engine/pc_options.cpp (PC: unlocked frame rate)
s32 pc_flash_ticks(const void* player, s32 ticks);
extern u32 g_flp_huda_addr2;                     // src/gow2/engine/flp_load2.cpp

// PC feature (ultrawide HUD): nonzero while updating a corner-anchored gameplay HUD sprite
int g_uw_hud_anchor_depth2 = 0;
bool uw_hud_anchored2() { return g_uw_hud_anchor_depth2 > 0; }

namespace {

u32 g_uw_main_meter_sprite2 = 0;
f32 g_uw_main_meter_delta_x2 = 0.0f;
u32 g_uw_wide_menu_sprite2 = 0;
int g_uw_wide_menu_kind2 = 0;   // 1 PowerUpMenu, 2 StatusMenu
f32 g_uw_wide_menu_edge_dx2 = 0.0f;

f32 uw_menu_track_dir2(int kind, u32 d) {
    if (kind == 1) {   // FLP_HUDA PowerUpMenu (22 depths)
        switch (d) {
            case 1: case 2: case 3: case 4: case 5: case 6: case 13: case 20: case 21:
                return -1.0f;   // left Spartan helmet, blood vial/bubbles ScreenGO, chain, medallions, orbs, fire
            case 9:
                return 1.0f;    // bottom-right bronze relic gear (SubWeapon)
            case 7: case 8: case 10: case 11: case 12: case 14: case 15: case 16:
                return 0.20f;   // right header banner + skull flame ScreenGO, upgrade text, needed orbs, button legend
            default:
                return 0.0f;    // d=0 BG, d=17 LevelUpScreen, d=18 FirstTimeScreen, d=19 Overlay
        }
    }
    if (kind == 2) {   // FLP_HUDA StatusMenu (13 depths, mirrored)
        switch (d) {
            case 1: case 2: case 3: case 4: case 5: case 6: case 12:
                return 1.0f;    // right Spartan helmet, fill/overlay, chain, medallions, fire
            case 7: case 8: case 9:
                return -0.20f;  // left header banner + skull flame ScreenGO, upgrade info, button legend
            case 10:
                return 0.20f;   // Cannot prompt
            default:
                return 0.0f;    // d=0 BG, d=11 Overlay
        }
    }
    return 0.0f;
}

f32 uw_hud_sprite_dir2(const char* name, s32 frame, bool& is_main_meter) {
    is_main_meter = false;
    if (!name || !*name) return 0.0f;
    if (std::strcmp(name, "MainMeterT") == 0) {
        is_main_meter = true;
        if (frame == 13 || frame == 14) return 0.0f;
        if (frame == 12 || frame == 15) return -0.25f;
        if (frame == 11 || frame == 16) return -0.50f;
        if (frame == 10 || frame == 17) return -0.75f;
        return -1.0f;
    }
    if (std::strcmp(name, "Loading") == 0 || std::strcmp(name, "HourGlassMeter") == 0 ||
        std::strcmp(name, "HitCounterFX") == 0 || std::strcmp(name, "HitCounter") == 0 ||
        std::strcmp(name, "ComboMilestone") == 0 || std::strcmp(name, "ComboEXP") == 0 ||
        std::strcmp(name, "TMA") == 0) {
        return 1.0f;
    }
    return 0.0f;
}

u32 w32(u32 a) { return *ptr<be<u32>>(a); }
be<u32>& wr(u32 a) { return *ptr<be<u32>>(a); }
be<f32>& fr(u32 a) { return *ptr<be<f32>>(a); }
be<u16>& hr(u32 a) { return *ptr<be<u16>>(a); }

// @gow2 0026c55c  (GOW1 pad_bits 0x1774ec) a pad's buttons with its two sticks past half way as bits 16.. (up,
// right, down, left)
u32 engine_pad_bits2(u32 pad) {
    const u32 base = pad * 0x7c;
    u32 bits = *reinterpret_cast<const be<u16>*>(g_00822544 + base + 0x2a);
    for (u32 i = 0, bit = 0x10; i < 2; ++i, bit += 4) {
        const u8* st = g_00822544 + base + 0x38 + i * 0x20;
        const f32 y = *reinterpret_cast<const be<f32>*>(st + 0x1c);
        const f32 x = *reinterpret_cast<const be<f32>*>(st + 0x18);
        if (!(y <= 0.5f)) bits |= 1u << bit;
        if (!(x <= 0.5f)) bits |= 1u << (bit + 1);
        if (!(y >= -0.5f)) bits |= 1u << (bit + 2);
        if (!(x >= -0.5f)) bits |= 1u << (bit + 3);
    }
    return bits;
}

// @gow2 00421740  (the sprite vtable's slot 2) a sprite
u32 flash_obj_yes2(void*) { return 1; }

// @gow2 00421738  (the other objects' slot 2) not a sprite
u32 flash_obj_no2(void*) { return 0; }

using Fn = void (*)();
#define GOWC_FN(f) reinterpret_cast<Fn>(f)
extern const Fn k_obj_vt2[];
extern const Fn k_sprite_vt2[];
extern const Fn k_text_vt2[];
extern const Fn k_button_vt2[];
extern const Fn k_edit_vt2[];

void set_vt(u32 o, const Fn* vt) { wr(o) = addr_of(vt); }

// a timeline's depth slots (8 bytes, the object at +0) released: each object's destructor (vtable slot 0) and its
// memory back to the pools, then the slots (inlined in each destructor)
void slots_free2(u32 slots, u32 def) {
    for (s32 i = 0; i < s32(u32(hr(def + 0xa))); ++i) {
        const u32 o = w32(slots + u32(i) * 8);
        if (!o) continue;
        vcall<void>(ptr<void>(o), 0);
        flash_free2(ptr<void>(w32(slots + u32(i) * 8)));
    }
    flash_free2(ptr<void>(slots));
}

// @gow2 0026c0f4 @gow2 002694cc  (GOW1 vars_free 0x176fe0, a list here) a sprite's variables freed: each entry (name, value, next)
void vars_free2(u32 vars) {
    for (u32 e = w32(vars); e != 0;) {
        const u32 next = w32(e + 8);
        flash_value_free(ptr<void>(w32(e)));
        flash_value_free(ptr<void>(w32(e + 4)));
        flash_free2(ptr<void>(e));
        e = next;
    }
}

}  // namespace

// @gow2 0026c83c  (GOW1 flash_edit_release) an edit text's glyph objects (+0xc, from +0x16, +0x18 of them) released,
// the list freed and emptied
void edit_release2(u32 o) {
    for (s32 i = 0; i < s32(u32(hr(o + 0x18))); ++i) {
        const u32 g = w32(w32(o + 0xc) + (u32(hr(o + 0x16)) + u32(i)) * 8);
        vcall<void>(ptr<void>(g), 0);
        flash_free2(ptr<void>(g));
    }
    if (w32(o + 0xc)) {
        flash_free2(ptr<void>(w32(o + 0xc)));
        wr(o + 0xc) = 0;
    }
    hr(o + 0x16) = 0;
    hr(o + 0x18) = 0;
}

namespace {

// @gow2 00421778 @gow2 0026d3c4  (GOW1 flash_obj_dtor; 0x26d3c4: the text object's, the same code) the base display object's destructor
void flash_obj_dtor2(void* o) { set_vt(addr_of(o), k_obj_vt2); }
// @gow2 00421748  (GOW1 flash_obj_destroy)
void flash_obj_destroy2(void* o) {
    set_vt(addr_of(o), k_obj_vt2);
    mem::free_checked(o);
}

// @gow2 004219d8  (GOW1 sprite_dtor 0x389054) a sprite: its matrix hook told it goes (2), its depths' objects
// released, its variables freed
void sprite_dtor2(void* p) {
    const u32 s = addr_of(p);
    set_vt(s, k_sprite_vt2);
    if (auto hook = *ptr<bfn<void(u32, u32, Mat4*)>>(s + 0x5c)) hook(s, 2, nullptr);
    slots_free2(w32(s + 0x28), w32(s + 0x1c));
    vars_free2(s + 0x24);
    set_vt(s, k_obj_vt2);
}
// @gow2 00421890  (GOW1 sprite_destroy 0x389358)
void sprite_destroy2(void* p) {
    sprite_dtor2(p);
    mem::free_checked(p);
}

// @gow2 00421784  (GOW1 button_dtor 0x38924c) a button (+8 its definition, +0xc its slots)
void button_dtor2(void* p) {
    const u32 b = addr_of(p);
    set_vt(b, k_button_vt2);
    slots_free2(w32(b + 0xc), w32(b + 8));
    set_vt(b, k_obj_vt2);
}
// @gow2 00421b08  (GOW1 button_destroy 0x389150)
void button_destroy2(void* p) {
    button_dtor2(p);
    mem::free_checked(p);
}

// @gow2 0026d3b8  (GOW1 text_dtor)
void text_dtor2(void* o) { set_vt(addr_of(o), k_obj_vt2); }
// @gow2 0026d388  (GOW1 text_destroy)
void text_destroy2(void* o) {
    set_vt(addr_of(o), k_obj_vt2);
    mem::free_checked(o);
}

// @gow2 0026d2a0 @gow2 0026d314  (GOW1 edit_dtor) an edit text: its own text copy (+0x10, when flag 0x4000 of +0x18's word says it
// owns one) freed, then its glyph objects
void edit_dtor2(void* p) {
    const u32 o = addr_of(p);
    set_vt(o, k_edit_vt2);
    if ((w32(o + 0x18) & 0x4000) && w32(o + 0x10)) flash_value_free(ptr<void>(w32(o + 0x10)));
    edit_release2(o);
    set_vt(o, k_obj_vt2);
}
// @gow2 0026d220  (GOW1 edit_destroy 0x177878)
void edit_destroy2(void* p) {
    edit_dtor2(p);
    mem::free_checked(p);
}

const Fn k_obj_vt2[] = {GOWC_FN(flash_obj_dtor2), GOWC_FN(flash_obj_destroy2), GOWC_FN(flash_obj_no2)};      // @gow2 00516060
const Fn k_sprite_vt2[] = {GOWC_FN(sprite_dtor2), GOWC_FN(sprite_destroy2), GOWC_FN(flash_obj_yes2)};    // @gow2 00516048
const Fn k_text_vt2[] = {GOWC_FN(text_dtor2), GOWC_FN(text_destroy2), GOWC_FN(flash_obj_no2)};           // @gow2 00516030
const Fn k_button_vt2[] = {GOWC_FN(button_dtor2), GOWC_FN(button_destroy2), GOWC_FN(flash_obj_no2)};     // @gow2 00516078
const Fn k_edit_vt2[] = {GOWC_FN(edit_dtor2), GOWC_FN(edit_destroy2), GOWC_FN(flash_obj_no2)};           // @gow2 00516018
#undef GOWC_FN

}  // namespace

// the player's small-object pools (0x56b948; GOW1 0x52b498 had five): the first one with elements >= the size and a
// free element
FlashPoolSlot g_flash_pools2[8] = {   // @gow2 0056b948
    {8, 0x1e0, nullptr},   {0x10, 0x190, nullptr}, {0x20, 0xc8, nullptr}, {0x40, 0x50, nullptr},
    {0x64, 0x12c, nullptr}, {0xa0, 0x18, nullptr},  {0x100, 0x18, nullptr}, {0x200, 8, nullptr},
};

// @gow2 00270f3c  (GOW1 flash_alloc 0x17b9d8)
void* flash_alloc2(u32 size) {
    for (FlashPoolSlot& s : g_flash_pools2) {
        if (u32(s.elem_size) >= size && s.pool->free.get()) return mem::pool_alloc(s.pool.get());
    }
    return nullptr;
}

// @gow2 00270ce8  (GOW1 flash_free 0x17b878; a pointer outside every pool is left alone)
void flash_free2(void* p) {
    const u32 a = addr_of(p);
    for (FlashPoolSlot& s : g_flash_pools2) {
        const u32 first = addr_of(s.pool.get()) + 0x18;
        if (first <= a && a <= u32(s.elem_size) * u32(s.count) + first) {
            mem::pool_free(s.pool.get(), p);
            return;
        }
    }
}

// @gow2 00269064  a sprite's variables: none
void flash_vars_clear2(u32 vars) { wr(vars) = 0; }

// @gow2 0026c4cc  (GOW1 sprite_of 0x17745c) the nearest sprite from an object up its parents (vtable slot 2)
u32 sprite_of2(u32 o) {
    for (; o; o = w32(o + 4)) {
        if (vcall<u32>(ptr<void>(o), 2)) return o;
    }
    return 0;
}

// a slot list entry from the render server's frame scratch, appended to slot list (set * 2 + list) (links at +0)
u32 slot_entry2(u32 list, u32 size) {
    const u32 lists = g_007f437c;
    const u32 t = u32(g_007f2e50) * 2 + list;
    wr(lists + 0x20 + t * 4) = w32(lists + 0x20 + t * 4) + 1;
    const u32 used = g_007f2e64;
    g_007f2e64 = used + size;
    return used + u32(g_007f2e60);
}
void slot_append2(u32 list, u32 e) {
    const u32 head = g_007f437c + (u32(g_007f2e50) * 2 + list) * 8;
    if (const u32 tail = w32(head + 4)) wr(tail) = e;
    else wr(head) = e;
    wr(e) = 0;
    wr(head + 4) = e;
}

// PC feature (src/engine/engine/pc_button_icons.cpp): a face-button symbol taken off (and its disc), icon on the overlay
void pc_button_shape2(u32 p, u32 shape, u32 parts, const Mat4* mm, const be<u16>* cx, u32 e);
// a level movie's button sprite ("PB_<name>") drawn: its shapes go through pc_button_shape2 inside it
void pc_button_sprite2(u32 def, u32 p, const Mat4* world, const be<u16>* cx);
void pc_button_sprite2_done(u32 def);

// @gow2 0026cb8c  (GOW1 flash_shape_draw 0x1781a4) a shape (+0 its parts, 8 bytes: +4 the shader; +4 its model shape)
// queued for drawing on slot list `list` (0 / 1) under the matrix (its first two rows scaled by 16): a colour entry
// first when the colour transform differs from the last one queued on that list (the player's +0xca4 / +0xcac); the
// shape's part count added to the lists' +0x30
void flash_shape_draw2(u32 shape, u32 parent, u32 depth, const Mat4* m, const be<u16>* cx, s32 list, u32 extra) {
    (void)depth;
    if (u16(hr(shape + 4)) == 0xffff || u16(cx[3]) == 0) return;
    const u32 p = w32(sprite_of2(parent) + 0x20);
    const u32 cache = p + 0xca4 + u32(list) * 8;
    if (s16(u16(hr(cache))) != s16(u16(cx[0])) || s16(u16(hr(cache + 2))) != s16(u16(cx[1])) ||
        s16(u16(hr(cache + 4))) != s16(u16(cx[2])) || s16(u16(hr(cache + 6))) != s16(u16(cx[3]))) {
        const u32 e = slot_entry2(u32(list), 0x10);
        wr(e + 4) = 1;
        for (u32 i = 0; i < 4; ++i) hr(e + 8 + 2 * i) = cx[i];
        slot_append2(u32(list), e);
        for (u32 i = 0; i < 4; ++i) hr(cache + 2 * i) = cx[i];
    }
    mem::DoubleArenaStats* arena = render::g_video.arena.get();
    auto* mm = reinterpret_cast<Mat4*>(arena->hi.get()) - 1;
    arena->hi = reinterpret_cast<u8*>(mm);
    for (u32 i = 0; i < 8; ++i) mm->m[i] = f32(m->m[i]) * 16.0f;
    for (u32 i = 8; i < 16; ++i) mm->m[i] = m->m[i];
    const u32 e = slot_entry2(u32(list), 0x18);
    wr(e + 4) = 0;
    wr(e + 0xc) = addr_of(mm);
    wr(e + 0x14) = extra | (uw_hud_anchored2() ? 0x40000000u : 0u);
    wr(e + 8) = p;
    wr(e + 0x10) = shape;
    slot_append2(u32(list), e);
    // the model's shape record: its part count added to the frame's total
    const u32 base = w32(w32(w32(p + 0xc64) + 0xe8));
    const u32 rec = base + w32(base + 0x18 + u32(hr(shape + 4)) * 4);
    const u32 n = hr(rec + w32(rec + 4) + 4);
    wr(g_007f437c + 0x30) = w32(g_007f437c + 0x30) + n;
    // each part's shader goes to an empty function (0x2973e8; GOW1 part_shader_hook)
    pc_button_shape2(p, shape, n, mm, cx, e);   // PC feature: PS button icons shown as the PC's (pc_button_icons.cpp)
}

// @gow2 00269538  (GOW1 action_queue 0x1740b4) an action queued on the object's sprite's player: at the end (the
// sprite's first frame) or in front. GOW2's action: +0 the code, +4 the object, +8 the next.
void action_queue2(u32 code, u32 obj, u32 at_end) {
    const u32 p = w32(sprite_of2(obj) + 0x20);
    const u32 a = addr_of(flash_alloc2(0xc));
    wr(a) = code;
    wr(a + 8) = 0;
    wr(a + 4) = obj;
    if (at_end) {
        if (!w32(p + 0xc5c)) wr(p + 0xc58) = a;
        else wr(w32(p + 0xc5c) + 8) = a;
        wr(p + 0xc5c) = a;
        return;
    }
    if (!w32(p + 0xc58)) wr(p + 0xc5c) = a;
    else wr(a + 8) = w32(p + 0xc58);
    wr(p + 0xc58) = a;
}

void flash_sprite_update2(u32 def, u32 s, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag);

// @gow2 0026c160  (GOW1 place_matrix 0x17709c) a placement's matrix (2x2 in 16.16, translation in twips as halfwords)
// times the parent's
void place_matrix2(Mat4* out, u32 rec, const Mat4* m) {
    auto W = [&](u32 off) { return f32(s32(w32(rec + off))) * 1.52587890625e-05f; };
    auto H = [&](u32 off) { return f32(s32(s16(u16(hr(rec + off))))); };
    auto M = [&](u32 i) { return f32(m->m[i]); };
    const f32 a = W(0), b = W(4), c = W(8), d = W(0xc), tx = H(0x10), ty = H(0x12);
    for (u32 i = 0; i < 4; ++i) {
        out->m[i] = std::fmaf(M(i), a, b * M(4 + i));
        out->m[4 + i] = std::fmaf(M(i), c, d * M(4 + i));
        out->m[8 + i] = M(8 + i);
        out->m[12 + i] = std::fmaf(M(i), tx, ty * M(4 + i)) + M(12 + i);
    }
}

namespace {

// a depth's object released: its destructor (vtable slot 0) and the memory back to the pools
void slot_release2(u32 slot) {
    const u32 o = w32(slot);
    if (!o) return;
    vcall<void>(ptr<void>(o), 0);
    flash_free2(ptr<void>(w32(slot)));
    wr(slot) = 0;
}

// zeroed depth slots for a timeline (8 bytes: +0 the object, +4 the placement shown)
u32 slots_new2(u32 def) {
    const u32 slots = addr_of(flash_alloc2((u32(hr(def + 0xa)) << 3) & 0x7fff8));
    for (s32 i = 0; i < s32(u32(hr(def + 0xa))); ++i) {
        wr(slots + 8 * i + 4) = 0;
        wr(slots + 8 * i) = 0;
    }
    return slots;
}

}  // namespace

// a sprite instance as the timelines make it (0x64 bytes; inlined at 0x276898, 0x26f640 and 0x26d3d0)
u32 sprite_new2(u32 parent, u32 name, u32 def, u32 p) {
    const u32 o = addr_of(flash_alloc2(0x64));
    wr(o) = addr_of(k_sprite_vt2);
    wr(o + 4) = parent;
    flash_vars_clear2(o + 0x24);
    wr(o + 0x10) = u32(-1);   // frame
    wr(o + 8) = name;
    wr(o + 0xc) = 1;          // playing
    hr(o + 0x1a) = 0;
    wr(o + 0x14) = 0;         // next frame
    hr(o + 0x18) = 0;         // command
    wr(o + 0x1c) = def;
    wr(o + 0x20) = p;
    wr(o + 0x28) = slots_new2(def);
    wr(o + 0x2c) = 0xff0f0f0fu;
    fr(o + 0x30) = 0.1f;
    fr(o + 0x54) = 100.0f;    // alpha
    fr(o + 0x48) = 100.0f;    // y scale
    wr(o + 0x58) = 0;         // rotation
    wr(o + 0x38) = 1;         // visible
    wr(o + 0x60) = 0;
    wr(o + 0x34) = 0;
    wr(o + 0x40) = 0;         // y
    wr(o + 0x3c) = 0;         // x
    fr(o + 0x44) = 100.0f;    // x scale
    wr(o + 0x50) = 0;
    wr(o + 0x4c) = 0;
    wr(o + 0x5c) = 0;         // matrix hook
    return o;
}

namespace {

void button_update2(u32 def, u32 b, u32 p, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag);

// @gow2 0026f640  (GOW1 timeline_update 0x17a5a8) a timeline at a frame: per depth (the def's tracks at +0, 8 bytes:
// +0 the placements, +4 the depth, +6 their count; a placement is 10 bytes: +0 frame, +2 character, +4 matrix, +6
// colour transform, +8 name) the placement shown (stepping forward from the one shown, or back when the frame went
// back; a change of character on the way remakes the object), then the character updated with the placement's
// matrix and colour transform under the parent's: shapes (1), texts (4), edit texts (5), buttons (6) and sprites
// (7); hidden (alpha 0) shapes and texts are skipped. The movie's tables: +4 the characters (kind, index), +8 the
// shapes, +0x10 the texts (0x1c), +0x14 the edit texts (0x20), +0x18 the buttons (0xc), +0x1c the sprites (0x18),
// +0x24 the matrices (0x14), +0x28 the colour transforms (8), +0x2c the strings.
void timeline_update2(u32 def, u32 parent, u32 slots, u32 p, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag,
                      u32 frame) {
    const u32 mv = w32(p + 0xc50);
    for (u32 d = 0; d < u32(hr(def + 0xa)); ++d) {
        const u32 slot = slots + 8 * d;
        const u32 track = w32(def) + 8 * d;
        const u32 places = w32(track);
        u32 rec = w32(slot + 4);
        u32 changed = 0;
        if (!rec) {
            rec = places;
            if (u32(hr(rec)) > frame) continue;
        } else if (u32(hr(rec)) > frame) {
            const u32 chr = hr(rec + 2);
            u32 q = rec - 10;
            bool found = false;
            for (; q >= places; q -= 10) {
                if (u32(hr(q + 2)) != chr) changed = 1;
                if (u32(hr(q)) <= frame) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                wr(slot + 4) = 0;
                slot_release2(slot);
                continue;
            }
            rec = q;
        }
        while (u32(hr(rec)) < frame) {
            if ((rec - places) / 10 == u32(hr(track + 6)) - 1) break;
            const u32 nx = rec + 10;
            if (u32(hr(nx)) > frame) break;
            if (hr(rec + 2) != hr(nx + 2)) changed = 1;
            rec = nx;
        }
        wr(slot + 4) = rec;
        const u32 chr = hr(rec + 2);
        if (chr == 0) {
            slot_release2(slot);
            continue;
        }
        if (w32(slot) && changed) slot_release2(slot);
        const u32 at = depth + u32(hr(track + 4));
        Mat4 pm;
        if (u32(hr(rec + 4)) == 0) pm = *m;
        else place_matrix2(&pm, w32(mv + 0x24) + u32(hr(rec + 4)) * 0x14, m);
        bool track_anchored = false;
        if (parent == g_uw_wide_menu_sprite2 && g_uw_wide_menu_kind2 != 0) {
            const f32 dir = uw_menu_track_dir2(g_uw_wide_menu_kind2, d);
            if (dir != 0.0f) {
                pm.m[12] = f32(pm.m[12]) + dir * g_uw_wide_menu_edge_dx2;
                track_anchored = true;
                ++g_uw_hud_anchor_depth2;
            }
        }
        be<u16> c[4];
        if (u32(hr(rec + 6)) == 0) {
            for (u32 i = 0; i < 4; ++i) c[i] = cx[i];
        } else {
            const u32 e = w32(mv + 0x28) + u32(hr(rec + 6)) * 8;
            for (u32 i = 0; i < 4; ++i) c[i] = u16((s32(s16(u16(hr(e + 2 * i)))) * s32(s16(u16(cx[i])))) >> 8);
        }
        const u32 ch = w32(mv + 4) + chr * 4;
        const u32 idx = hr(ch + 2);
        switch (u32(hr(ch))) {
            case 1:
                if (u32(c[3]) != 0) {
                    if (parent == g_uw_main_meter_sprite2 && d == 0) {
                        // MainMeterT's d=0 track is a full-stage dimming veil during MeterBarGrow: keep centered and full-width.
                        Mat4 um = pm;
                        um.m[12] = f32(um.m[12]) - g_uw_main_meter_delta_x2;
                        const int saved = g_uw_hud_anchor_depth2;
                        g_uw_hud_anchor_depth2 = 0;
                        flash_shape_draw2(w32(mv + 8) + idx * 8, parent, u16(at), &um, c, flag, 0);
                        g_uw_hud_anchor_depth2 = saved;
                    } else {
                        flash_shape_draw2(w32(mv + 8) + idx * 8, parent, u16(at), &pm, c, flag, 0);
                    }
                }
                break;
            case 4:
                if (u32(c[3]) == 0) break;
                if (!w32(slot)) {
                    const u32 o = addr_of(flash_alloc2(0xc));
                    wr(o) = addr_of(k_text_vt2);
                    wr(o + 4) = parent;
                    wr(o + 8) = p;
                    wr(slot) = o;
                }
                text_update2(w32(mv + 0x10) + idx * 0x1c, w32(slot), u16(at), &pm, c, flag);
                break;
            case 5:
                if (u32(c[3]) == 0) break;
                if (!w32(slot)) {
                    const u32 o = addr_of(flash_alloc2(0x1c));
                    wr(o) = addr_of(k_edit_vt2);
                    wr(o + 4) = parent;
                    hr(o + 0x18) = 0;
                    hr(o + 0x1a) = u16(u16(hr(o + 0x1a)) & 0x3fff);
                    hr(o + 0x14) = 0;
                    wr(o + 0x10) = 0;
                    wr(o + 8) = p;
                    wr(o + 0xc) = 0;
                    hr(o + 0x16) = 0;
                    wr(slot) = o;
                }
                edit_update2(w32(mv + 0x14) + idx * 0x20, w32(slot), u16(at), &pm, c, flag);
                break;
            case 6: {
                const u32 bdef = w32(mv + 0x18) + idx * 0xc;
                if (!w32(slot)) {
                    const u32 o = addr_of(flash_alloc2(0x10));
                    wr(o) = addr_of(k_button_vt2);
                    wr(o + 4) = parent;
                    wr(o + 8) = w32(bdef);
                    wr(o + 0xc) = slots_new2(w32(bdef));
                    wr(slot) = o;
                }
                button_update2(bdef, w32(slot), p, u16(at), &pm, c, flag);
                break;
            }
            case 7: {
                const u32 sdef = w32(mv + 0x1c) + idx * 0x18;
                if (!w32(slot)) {
                    u32 name = 0;
                    if (u32(hr(rec + 8)) != 0xffff) name = u32(hr(rec + 8)) + w32(mv + 0x2c);
                    wr(slot) = sprite_new2(parent, name, sdef, p);
                }
                flash_sprite_update2(sdef, w32(slot), u16(at), &pm, c, flag);
                break;
            }
            default:
                break;
        }
        if (track_anchored) --g_uw_hud_anchor_depth2;
    }
}


// @gow2 0026fff8  (GOW1 button_update 0x17af5c) a button's frame (its def: +0 the states' timeline, +4 the conditions
// (0x10 bytes: +0 the action, +8 the pad bits, +0xc flags: 1 / 2 pad 0 / 1, 4 on press, 8 on release, 0x10 on a
// redraw), +8 their count): down while a watched pad bit is held; (when a frame went by) the actions of the conditions
// met queued; then its states' timeline at frame 2 (down) or 0
void button_update2(u32 def, u32 b, u32 p, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag) {
    u32 held = 0;
    for (u32 i = 0; i < u32(hr(def + 8)); ++i) {
        const u32 c = w32(def + 4) + 0x10 * i;
        const u32 f = hr(c + 0xc);
        if (f & 1) held |= w32(c + 8) & w32(p + 0xc8c);
        if (f & 2) held |= w32(c + 8) & w32(p + 0xc90);
        if (w32(p + 0xc78)) continue;
        const u32 mask = w32(c + 8);
        u32 fire = 0;
        if (mask & w32(p + 0xc94)) fire = (f & 5) == 5;
        if (mask & w32(p + 0xc9c)) fire |= (f & 6) == 6;
        if (mask & w32(p + 0xc98)) fire |= (f & 9) == 9;
        if (mask & w32(p + 0xca0)) fire |= (f & 0xa) == 0xa;
        if ((f & 0x10) && w32(p + 0xc7c)) {
            wr(p + 0xc7c) = 0;
            fire = 1;
        }
        if (fire) action_queue2(w32(c), b, 0);
    }
    timeline_update2(w32(def), b, w32(b + 0xc), p, u16(depth), m, cx, flag, held ? 2 : 0);
}

}  // namespace

// @gow2 0027024c  (GOW1 flash_sprite_update 0x179130) a sprite's frame (0x64 bytes: +0xc playing, +0x10 frame, +0x14
// next, +0x18 command, +0x1a a forced timeline flag (2), +0x1c def, +0x20 player, +0x28 depth slots, +0x38 visible,
// +0x3c x, +0x40 y, +0x44 / +0x48 x / y scale, +0x54 alpha, +0x58 rotation, +0x5c a matrix hook): (when a movie frame
// went by) its command or play head picks the frame (wrapping at the end, or the root holding its last one unless
// the player's +0xc74 loops it), a new frame queues its actions; then its matrix (scale, rotation, position) under
// `m`, its alpha into the colour transform, and its timeline. `flag` is passed on to the timeline (or +0x1a == 2).
void flash_sprite_update2(u32 def, u32 s, u32 depth, const Mat4* m, const be<u16>* cx, s32 flag) {
    if (!w32(s + 0x38)) return;
    if (hr(s + 0x1a)) flag = u16(hr(s + 0x1a)) == 2;
    const u32 p = w32(s + 0x20);
    if (!w32(p + 0xc78)) {
        const s32 old = s32(w32(s + 0x10));
        const u32 first = old == -1 ? 1 : 0;
        const u32 cmd = hr(s + 0x18);
        s32 cur = old;
        u32 playing;
        if (cmd == 1 || cmd == 0x81) {
            playing = 1;
            wr(s + 0xc) = 1;
            cur = s32(w32(s + 0x14));
            wr(s + 0x10) = u32(cur);
        } else if (cmd == 2) {
            playing = 0;
            wr(s + 0xc) = 0;
        } else if (cmd == 0x82) {
            playing = 0;
            wr(s + 0xc) = 0;
            cur = s32(w32(s + 0x14));
            wr(s + 0x10) = u32(cur);
        } else {
            playing = w32(s + 0xc);
            if (playing) {
                cur = s32(w32(s + 0x14));
                wr(s + 0x10) = u32(cur);
            }
        }
        const u32 frames = hr(def + 8);
        if (u32(cur) >= frames) {
            if (w32(s + 4) || w32(p + 0xc74)) wr(s + 0x10) = 0;
            else wr(s + 0x10) = frames - 1;
        }
        if ((playing && s32(w32(s + 0x10)) != old) || cmd == 0x81 || cmd == 0x82) {
            const u32 n = hr(def + 0xc);
            const s32 at = s32(w32(s + 0x10));
            u32 e = w32(def + 4);
            for (u32 i = 0; i < n; ++i, e += 0xc) {
                const u32 f = hr(e + 4);
                if (at == s32(f)) {
                    for (u32 j = 0; j < u32(hr(e + 6)); ++j) action_queue2(w32(w32(e) + j * 8), s, first);
                    playing = w32(s + 0xc);
                    break;
                }
                if (u32(at) < f) break;
            }
        }
        if (playing) wr(s + 0x14) = w32(s + 0x10) + 1;
        hr(s + 0x18) = 0;
    }
    Mat4 local;
    const f32 xs = fr(s + 0x44), ys = fr(s + 0x48);
    for (u32 i = 0; i < 16; ++i) local.m[i] = 0.0f;
    if (xs == 100.0f && ys == 100.0f) {
        local.m[0] = 1.0f;
        local.m[5] = 1.0f;
    } else {
        local.m[0] = xs * 0.01f;
        local.m[5] = ys * 0.01f;
    }
    local.m[10] = 1.0f;
    local.m[15] = 1.0f;
    const f32 rot = fr(s + 0x58);
    if (rot != 0.0f) {
        Mat4 r;
        for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
        mat_rotate_z(&r, (rot / 180.0f) * 3.14159274f);
        Mat4 t;
        render::mat4_mul(&t, &local, &r);
        local = t;
    }
    local.m[14] = 0.0f;
    local.m[15] = 1.0f;
    local.m[13] = f32(fr(s + 0x40)) * 20.0f;
    local.m[12] = f32(fr(s + 0x3c)) * 20.0f;
    Mat4 world;
    render::mat4_mul(&world, &local, m);
    local = world;
    bool anchored = false;
    bool is_main_meter = false;
    int wide_menu_kind = 0;
    f32 anchor_dx = 0.0f;
    f32 menu_edge_dx = 0.0f;
    const u32 mv = w32(p + 0xc50);
    if (rsx::hud_anchor_enabled() && g_flp_huda_addr2 && mv == g_flp_huda_addr2 &&
        w32(s + 4) == w32(p + 0xc54) && w32(s + 8) != 0) {
        const char* nm = ptr<const char>(w32(s + 8));
        const f32 sx = rsx::game_hud_scale_x();
        const f32 edge_dx = (f32(u32(hr(mv + 0x34))) * 0.05f) * (1.0f / sx - 1.0f);
        const f32 dir = uw_hud_sprite_dir2(nm, s32(w32(s + 0x10)), is_main_meter);
        if (dir != 0.0f) {
            anchor_dx = dir * edge_dx;
            local.m[12] = f32(local.m[12]) + anchor_dx;
            anchored = true;
        } else if (std::strcmp(nm, "PowerUpMenu") == 0) {
            wide_menu_kind = 1;
            menu_edge_dx = edge_dx;
        } else if (std::strcmp(nm, "StatusMenu") == 0) {
            wide_menu_kind = 2;
            menu_edge_dx = edge_dx;
        }
    }
    be<u16> c[4];
    for (u32 i = 0; i < 4; ++i) c[i] = cx[i];
    const f32 alpha = fr(s + 0x54);
    if (alpha != 100.0f) c[3] = u16(s32((alpha / 100.0f) * f32(s32(s16(u16(cx[3]))))));
    const u32 prev_mm = g_uw_main_meter_sprite2;
    const f32 prev_mm_dx = g_uw_main_meter_delta_x2;
    const u32 prev_wm = g_uw_wide_menu_sprite2;
    const int prev_wm_kind = g_uw_wide_menu_kind2;
    const f32 prev_wm_dx = g_uw_wide_menu_edge_dx2;
    if (anchored) ++g_uw_hud_anchor_depth2;
    if (is_main_meter && anchored) {
        g_uw_main_meter_sprite2 = s;
        g_uw_main_meter_delta_x2 = anchor_dx;
    }
    if (wide_menu_kind != 0) {
        g_uw_wide_menu_sprite2 = s;
        g_uw_wide_menu_kind2 = wide_menu_kind;
        g_uw_wide_menu_edge_dx2 = menu_edge_dx;
    }
    if (auto hook = *ptr<bfn<void(u32, u32, Mat4*)>>(s + 0x5c)) hook(s, 0, &local);
    pc_button_sprite2(def, p, &local, c);   // PC feature: a level movie's button sprite starts
    timeline_update2(def, s, w32(s + 0x28), p, u16(depth), &local, c, flag, hr(s + 0x12));
    pc_button_sprite2_done(def);            // PC feature
    g_uw_main_meter_sprite2 = prev_mm;
    g_uw_main_meter_delta_x2 = prev_mm_dx;
    g_uw_wide_menu_sprite2 = prev_wm;
    g_uw_wide_menu_kind2 = prev_wm_kind;
    g_uw_wide_menu_edge_dx2 = prev_wm_dx;
    if (anchored) --g_uw_hud_anchor_depth2;
}

namespace {

// @gow2 00269324  (GOW1 sources_frame 0x174018) each variable source told a frame begins (its vtable slot 4)
void sources_frame2(FlashPlayer2* p) {
    for (u32 s = addr_of(p->sources.get()); s; s = w32(s + 0x10)) vcall<void>(ptr<void>(s), 4);
}

// @gow2 0026cfd8  (GOW1 player_frame_input 0x1785dc) both pads' bits (what came on / went off), then the stage
// matrix from the drawn view: the movie's stage (in twips: 0.1) to the view, at a fixed 4:3; then the view's packet
void player_frame_input2(FlashPlayer2* p) {
    u32 b = engine_pad_bits2(0);
    p->pressed0 = u32(p->pressed0) | (b & ~u32(p->pad[0]));
    p->released0 = u32(p->released0) | (u32(p->pad[0]) & ~b);
    p->pad[0] = b;
    b = engine_pad_bits2(1);
    p->pressed1 = u32(p->pressed1) | (b & ~u32(p->pad[1]));
    p->released1 = u32(p->released1) | (u32(p->pad[1]) & ~b);
    p->pad[1] = b;
    const u32 mv = addr_of(p->movie.get());
    const u32 v = g_007f2e4c;
    const f32 half_w = f32(u32(hr(mv + 0x34))) * -0.5f;
    const u32 h = hr(mv + 0x36);
    const u32 head = v + 0x360;
    const u32 l = w32(head);
    const u32 cam = l != head ? w32(l + 8) : 0;
    if (w32(v + 0x3a0) != 0 || (cam && (w32(cam + 0x100) & 3) != 0)) render::view_update(ptr<render::View>(v));
    const f32 r = (f32(u32(hr(mv + 0x34))) / f32(h)) / 1.33333337f;
    const f32 tan_x = fr(v + 0x380);
    auto row = [&](u32 i, f32 a, f32 bb, f32 c, f32 d) {
        p->m0.m[i * 4 + 0] = a;
        p->m0.m[i * 4 + 1] = bb;
        p->m0.m[i * 4 + 2] = c;
        p->m0.m[i * 4 + 3] = d;
    };
    row(0, 0.1f, 0.0f, 0.0f, 0.0f);
    row(1, 0.0f, r * -0.1f, 0.0f, 0.0f);
    row(2, 0.0f, 0.0f, 0.1f, 0.0f);
    row(3, half_w * 0.1f, (f32(h) * 0.5f) * (r * 0.1f), (half_w / tan_x) * 0.1f, 0.1f);
    p->view = ptr<void>(w32(v + 0x3b8));
    std::memset(p->_ca4, 0, sizeof(p->_ca4));
}

// @gow2 0026c618  (GOW1 player_clear_edges 0x1775a8) once a frame went by the edges are taken
void player_clear_edges2(FlashPlayer2* p) {
    if (u32(p->same_frame)) return;
    p->released1 = 0;
    p->pressed0 = 0;
    p->released0 = 0;
    p->pressed1 = 0;
}

// @gow2 0026c064  (GOW1 player_run_actions 0x176f50) the queued actions run (when a frame went by) and freed
void player_run_actions2(FlashPlayer2* p) {
    if (!u32(p->same_frame)) {
        const u32 st = addr_of(p) + 0x48;
        wr(st + 0xc04) = 0;
        wr(st + 0xc00) = 0;
        for (u32 a = addr_of(p->actions.get()); a;) {
            flash_run_action2(w32(a), w32(a + 4));
            const u32 next = w32(a + 8);
            flash_free2(ptr<void>(a));
            a = next;
        }
    }
    p->actions_tail = nullptr;
    p->actions = nullptr;
}

}  // namespace

// @gow2 00276898  (GOW1 flash_inst_advance 0x182188) the instance's frame: the pools made (the first time), the
// root sprite (first time; GOW1 flash_sprite_new inlined, 0x64 bytes), the movie's frame from the clock; then the
// sources and input, the root and the extra sprites, the input edges and the queued actions
void flash_inst_advance2(FlashInst* f) {
    if (!g_flash_pools2[0].pool) {
        mem::heap_push(mem::g_root_heap.get());
        for (FlashPoolSlot& s : g_flash_pools2) {
            s.pool = mem::pool_create(mem::heap_current(), s.elem_size, s.count, 0, 8);
        }
        mem::heap_pop();
    }
    FlashPlayer2* p = player2(f);
    if (!p->root) {
        p->root = ptr<void>(sprite_new2(0, 0, w32(addr_of(p->movie.get()) + 0x20), addr_of(p)));
        p = player2(f);
    }
    s32 ticks;
    if (s32(p->start) < 0) {
        p->start = render::g_video.frame;
        pc_flash_start(p);
        ticks = 0;
    } else {
        ticks = s32(render::g_video.frame) - s32(p->start);
        if (s32(u32(p->ticks)) == ticks) return;
    }
    p->ticks = u32(ticks);
    const s64 frame = (s64(pc_flash_ticks(p, s32(u32(p->ticks)))) * s64(u32(hr(addr_of(p->movie.get()) + 0x32)))) / 0x3c00;
    if (s32(p->frame) < 0 || s32(frame) > s32(p->frame)) {
        p->frame = s32(frame);
        p->same_frame = 0;
    } else {
        p->same_frame = 1;
    }
    sources_frame2(p);
    player_frame_input2(p);
    p = player2(f);
    flash_sprite_update2(w32(addr_of(p->movie.get()) + 0x20), addr_of(p->root.get()), 0, &p->m0, p->cx, 0);
    for (u32 i = 0; i < 4; ++i) {
        const u32 o = w32(addr_of(f) + 0xe0 + 4 * i);
        if (!o) continue;
        FlashPlayer2* pl = player2(f);
        flash_sprite_update2(w32(o + 0x1c), o, 0, &pl->m0, pl->cx, 0);
    }
    player_clear_edges2(player2(f));
    player_run_actions2(player2(f));
}

// @gow2 00276c20  (class 33's server: update; GOW1 flash_inst_update 0x182518) skipped while the server is paused (its
// state bit 0x10); the instance being updated is kept at the server's +0x50 meanwhile
void flash_inst_update2(ObjClass* c, ObjHdr* o) {
    if (u16(c->hdr.state) & 0x10) return;
    auto& cur = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x50);
    cur = addr_of(o);
    flash_inst_advance2(static_cast<FlashInst*>(o));
    cur = 0;
}

// @gow2 00270e70  (GOW1 flash::inst_remove_sprite 0x17b90c) one of the instance's extra sprites (+0xe0, 4 slots)
// removed: its destructor (slot 0) and its memory back to the pools (1: it was one)
s32 flash_inst_remove_sprite2(u32 inst, u32 s) {
    for (u32 i = 0; i < 4; ++i) {
        if (w32(inst + 0xe0 + 4 * i) != s) continue;
        vcall<void>(ptr<void>(s), 0);
        flash_free2(ptr<void>(s));
        wr(inst + 0xe0 + 4 * i) = 0;
        return 1;
    }
    return 0;
}

// @gow2 002776a4  (GOW1 flash::inst_add_sprite 0x18116c, which finds the def by name) a sprite of the movie's
// sprite def `def` (one of the player's (+0xdc) movie's +0xc50 sprite defs: +0x1c the first, +0x50 the count, 0x18
// each) in the instance's first free extra slot (+0xe0, 4 slots): 0 when `def` is not one of them or no slot is free
u32 flash_inst_add_sprite2(u32 inst, u32 def) {
    const u32 p = w32(inst + 0xdc);
    const u32 defs = w32(p + 0xc50);
    const u32 first = w32(defs + 0x1c);
    if (first > def) return 0;
    if (first + w32(defs + 0x50) * 0x18 <= def) return 0;
    for (u32 i = 0; i < 4; ++i) {
        if (w32(inst + 0xe0 + 4 * i)) continue;
        const u32 s = sprite_new2(0, 0, def, p);
        wr(inst + 0xe0 + 4 * i) = s;
        return s;
    }
    return 0;
}

}  // namespace gowc::engine
