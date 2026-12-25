// SuperMedo God of War Collection PC - decompiled GOW2: the flash player's update (class 33's server update, once a
// frame per instance; GOW1 src/gow1/engine/flash_display.cpp). GOW2 keeps GOW1's order: the pools and the root
// sprite made the first time, the movie's frame from the video frame counter (the rate in 8.8 over a fixed 60 Hz),
// the variable sources told a frame begins, the pads read, the root and the extra sprites updated, the input edges
// cleared and the queued actions run. GOW2's player has one stage matrix (m0), made again every frame from the drawn
// view (*0x7f2e4c), and no view of its own: it takes the drawn view's packet word (+0x3b8).
#include <cmath>
#include <cstring>
#include <unordered_set>

#include "engine/mem/heap.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/mesh.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/engine/flash_player2.h"
#include "platform/settings.h"

extern "C" {
extern gowc::be<gowc::s32> g_00577de8;   // GOW2 flow state (11 playing, 12 pause, 13 power_up, 14 death, 15/17 save)
extern gowc::be<gowc::u32> g_007f2e4c;   // the view the frame is drawn in (render_view2.cpp)
extern gowc::be<gowc::u32> g_007f437c;   // the slot lists (draw_system.cpp slot_lists2)
extern gowc::be<gowc::u32> g_007f2e50;   // which pair of slot lists this frame fills (0 / 1)
extern gowc::be<gowc::u32> g_007f2e60;   // the render server's frame scratch ...
extern gowc::be<gowc::u32> g_007f2e64;   // ... and the bytes of it used this frame
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads (0x7c each from +0x20: +0xa buttons, +0x50.. the sticks)

}

namespace gowc::render {
f32 gfx_aspect_now();   // src/gow2/render/shadow_volume.cpp
}

namespace gowc::engine {

void pc_flash_start(const void* player);         // src/engine/engine/pc_options.cpp (PC: unlocked frame rate)
s32 pc_flash_ticks(const void* player, s32 ticks);
u32 mesh_handle2(ModelObj* o, s32 part, s32 group, s32 level, s32 entry);   // src/gow2/engine/model_draw2.cpp
extern u32 g_pc_flp_hud2;                        // src/gow2/engine/flp_load2.cpp
extern u32 g_pc_flp_shell2;                      // src/gow2/engine/flp_load2.cpp

namespace {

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

namespace {
f32 hud_aspect_scale2();
bool g_hud_cur_scaled2 = false;
f32 g_hud_cur_anchor2 = 0.0f;
std::unordered_set<u32> g_hud_left_prompt_defs2;
}

// PC feature (called from game_flow2.cpp game_movie_sprites_register2): note R1/R2 bottom-left context prompts
void pc_hud_register_prompt_def2(u32 def, const char* name) {
    if (!def || !name) return;
    if (std::strncmp(name, "R1Btn", 5) == 0 || std::strncmp(name, "R2Btn", 5) == 0) {
        g_hud_left_prompt_defs2.insert(def);
    }
}

// @gow2 0026cb8c  (GOW1 flash_shape_draw 0x1781a4) a shape (+0 its parts, 8 bytes: +4 the shader; +4 its model shape)
// queued for drawing on slot list `list` (0 / 1) under the matrix (its first two rows scaled by 16): a colour entry
// first when the colour transform differs from the last one queued on that list (the player's +0xca4 / +0xcac); the
// shape's part count added to the lists' +0x30
void flash_shape_draw2(u32 shape, u32 parent, u32 depth, const Mat4* m, const be<u16>* cx, s32 list, u32 extra) {
    (void)depth;
    if (u16(hr(shape + 4)) == 0xffff || u16(cx[3]) == 0) return;
    const u32 p = w32(sprite_of2(parent) + 0x20);
    // PC feature: cull Flash shapes that lay completely outside the original 4:3 stage (e.g. off-stage RGB swatches)
    if (g_hud_cur_scaled2) {
        if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
            const u32 h = mesh_handle2(ptr<ModelObj>(w32(p + 0xc64)), 0, s32(u32(hr(shape + 4))), 0, 0);
            if (render::RenderNode* rn = render::draw_context_node(render::g_draw_context.get(), h); rn && u32(rn->_10)) {
                if (const render::Mesh* mesh = ptr<render::MeshNode>(u32(rn->_10))->mesh.get()) {
                    const f32 x0 = f32(mesh->bounds.min[0]), x1 = f32(mesh->bounds.max[0]);
                    const f32 y0 = f32(mesh->bounds.min[1]), y1 = f32(mesh->bounds.max[1]);
                    if (x1 > x0 && y1 > y0 && std::fabs(x0) < 1e6f && std::fabs(x1) < 1e6f) {
                        const f32 m0 = f32(m->m[0]) * 16.0f, m4 = f32(m->m[4]) * 16.0f, m12 = f32(m->m[12]);
                        const f32 vx0 = x0 * m0 + y0 * m4 + m12;
                        const f32 vx1 = x1 * m0 + y0 * m4 + m12;
                        const f32 vx2 = x0 * m0 + y1 * m4 + m12;
                        const f32 vx3 = x1 * m0 + y1 * m4 + m12;
                        const f32 vmin = std::fmin(std::fmin(vx0, vx1), std::fmin(vx2, vx3));
                        const f32 vmax = std::fmax(std::fmax(vx0, vx1), std::fmax(vx2, vx3));
                        const f32 half_v = 0.5f * f32(u32(hr(w32(p + 0xc50) + 0x34))) * 0.1f;
                        const f32 shift = g_hud_cur_anchor2 * (1.0f - hs) * half_v;
                        const f32 orig_min = (vmin - shift) / hs;
                        const f32 orig_max = (vmax - shift) / hs;
                        if (std::isfinite(orig_min) && std::isfinite(orig_max) &&
                            (orig_max <= -half_v * 1.001f || orig_min >= half_v * 1.001f))
                            return;
                    }
                }
            }
        }
    }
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
    wr(e + 0x14) = extra;
    wr(e + 8) = p;
    wr(e + 0x10) = shape;
    slot_append2(u32(list), e);
    // the model's shape record: its part count added to the frame's total
    const u32 base = w32(w32(w32(p + 0xc64) + 0xe8));
    const u32 rec = base + w32(base + 0x18 + u32(hr(shape + 4)) * 4);
    const u32 n = hr(rec + w32(rec + 4) + 4);
    wr(g_007f437c + 0x30) = w32(g_007f437c + 0x30) + n;
    // PC feature: keep full-screen dark menu backdrops/veils (both FLP_HUDA and FLP_ShellA) spanning 100% of 16:9 width
    if (n == 1 && s32(g_00577de8) != 11) {
        if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
            const u32 pp = w32(shape);
            if (pp && w32(pp + 4) == 0) {
                const u32 col = w32(pp);
                if (((col >> 16) & 0xff) < 0x30 && ((col >> 8) & 0xff) < 0x30 && (col & 0xff) < 0x30) {
                    const u32 h = mesh_handle2(ptr<ModelObj>(w32(p + 0xc64)), 0, s32(u32(hr(shape + 4))), 0, 0);
                    if (render::RenderNode* rn = render::draw_context_node(render::g_draw_context.get(), h); rn && u32(rn->_10)) {
                        if (const render::Mesh* mesh = ptr<render::MeshNode>(u32(rn->_10))->mesh.get()) {
                            const f32 bw = f32(mesh->bounds.max[0]) - f32(mesh->bounds.min[0]);
                            const f32 span_v = std::fabs(bw * f32(mm->m[0]));
                            const f32 full_v = f32(u32(hr(w32(p + 0xc50) + 0x34))) * 0.1f * hs;
                            if (span_v >= full_v * 0.85f) {
                                const f32 inv = 1.0f / hs;
                                mm->m[0] = f32(mm->m[0]) * inv;
                                mm->m[4] = f32(mm->m[4]) * inv;
                                mm->m[8] = f32(mm->m[8]) * inv;
                                mm->m[12] = f32(mm->m[12]) * inv;
                            }
                        }
                    }
                }
            }
        }
    }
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

// PC feature: GOW2 4:3 Flash HUD aspect correction & 16:9 corner anchoring (settings.ini HudAspect)
f32 hud_aspect_scale2() {
    if (platform::settings::get(platform::settings::kHudAspect) == 0) return 1.0f;
    const f32 disp = render::gfx_aspect_now();
    constexpr f32 k43 = 4.0f / 3.0f;
    if (disp <= k43 + 1e-4f) return 1.0f;
    return k43 / disp;
}

bool is_full_width_sprite2(const char* name) {
    if (!name) return false;
    return std::strcmp(name, "FadeOutBlk") == 0 || std::strcmp(name, "FadeOut") == 0 ||
           std::strcmp(name, "DrkCorners") == 0;
}

bool is_split_menu2(u32 p, const char* name) {
    if (platform::settings::get(platform::settings::kHudAspect) != 2) return false;
    if (!name || w32(p + 0xc50) != g_pc_flp_hud2) return false;
    return std::strcmp(name, "PowerUpMenu") == 0 || std::strcmp(name, "StatusMenu") == 0;
}

f32 split_menu_child_anchor2(const char* parent_name, const char* child_name, u32 kind, u32 idx, f32 orig_nx) {
    if (!parent_name) return 0.0f;
    if (child_name && (std::strcmp(child_name, "BG") == 0 || std::strcmp(child_name, "LevelUpScreen") == 0 ||
                       std::strcmp(child_name, "FirstTimeScreen") == 0))
        return 0.0f;
    if (std::strcmp(parent_name, "PowerUpMenu") == 0) {
        if (kind == 1 && idx == 132) return -1.0f;   // Spartan helmet art
        if (child_name && (std::strcmp(child_name, "Overlay") == 0 || std::strcmp(child_name, "MainFill") == 0 ||
                           std::strcmp(child_name, "Chain") == 0 || std::strcmp(child_name, "ChainDS") == 0 ||
                           std::strcmp(child_name, "Medallions") == 0 || std::strcmp(child_name, "CheatLoop") == 0 ||
                           std::strcmp(child_name, "PowerUpEmpty") == 0))
            return -1.0f;
        if (kind == 5 && idx == 518) return 1.0f;
        if (orig_nx < -0.05f) return -1.0f;
        if (orig_nx > 0.05f) return 1.0f;
        return 0.0f;
    }
    if (std::strcmp(parent_name, "StatusMenu") == 0) {
        if (kind == 1 && idx == 132) return 1.0f;    // mirrored Spartan helmet art
        if (child_name && (std::strcmp(child_name, "Overlay") == 0 || std::strcmp(child_name, "MainFill") == 0 ||
                           std::strcmp(child_name, "Chain") == 0 || std::strcmp(child_name, "ChainDS") == 0 ||
                           std::strcmp(child_name, "Medallions") == 0 || std::strcmp(child_name, "Cannot") == 0))
            return 1.0f;
        if (child_name && (std::strcmp(child_name, "Plate") == 0 || std::strcmp(child_name, "UpgradeInfo") == 0))
            return -1.0f;
        if (orig_nx < -0.05f) return -1.0f;
        if (orig_nx > 0.05f) return 1.0f;
        return 0.0f;
    }
    return 0.0f;
}

f32 shell_root_anchor2(u32 p, f32 orig_nx) {
    if (platform::settings::get(platform::settings::kHudAspect) != 2) return 0.0f;
    if (w32(p + 0xc50) != g_pc_flp_shell2 || s32(g_00577de8) != 3) return 0.0f;
    return orig_nx < -0.12f ? -1.0f : 0.0f;
}

f32 hud_sprite_anchor2(u32 p, const char* name) {
    if (platform::settings::get(platform::settings::kHudAspect) != 2) return 0.0f;
    if (!name || w32(p + 0xc50) != g_pc_flp_hud2) return 0.0f;
    // Loading indicator is always right-anchored even when flow != 11 (loading screen).
    if (std::strcmp(name, "Loading") == 0) return 1.0f;
    // Only anchor gameplay HUD corners during active gameplay (flow 11) so they never peek past 4:3 menu backdrops.
    if (s32(g_00577de8) != 11) return 0.0f;
    if (std::strcmp(name, "MainMeterT") == 0) return -1.0f;
    if (std::strcmp(name, "TMA") == 0 || std::strcmp(name, "HourGlassMeter") == 0 ||
        std::strcmp(name, "HitCounter") == 0 || std::strcmp(name, "HitCounterFX") == 0 ||
        std::strcmp(name, "ComboMilestone") == 0 || std::strcmp(name, "ComboEXP") == 0)
        return 1.0f;
    return 0.0f;
}

void apply_hud_aspect_x2(Mat4& m, u32 p, f32 s, f32 anchor) {
    const u32 mv = w32(p + 0xc50);
    const f32 half_v = 0.5f * f32(u32(hr(mv + 0x34))) * 0.1f;
    const f32 shift = anchor * (1.0f - s) * half_v;
    m.m[0] = f32(m.m[0]) * s;
    m.m[4] = f32(m.m[4]) * s;
    m.m[8] = f32(m.m[8]) * s;
    m.m[12] = f32(m.m[12]) * s + shift;
}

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
        be<u16> c[4];
        if (u32(hr(rec + 6)) == 0) {
            for (u32 i = 0; i < 4; ++i) c[i] = cx[i];
        } else {
            const u32 e = w32(mv + 0x28) + u32(hr(rec + 6)) * 8;
            for (u32 i = 0; i < 4; ++i) c[i] = u16((s32(s16(u16(hr(e + 2 * i)))) * s32(s16(u16(cx[i])))) >> 8);
        }
        const u32 ch = w32(mv + 4) + chr * 4;
        const u32 idx = hr(ch + 2);
        const u32 kind = u32(hr(ch));
        const u32 root = w32(p + 0xc54);
        const bool prev_scaled = g_hud_cur_scaled2;
        const f32 prev_anchor = g_hud_cur_anchor2;
        if (!g_hud_cur_scaled2 && kind != 7 && root != 0) {
            if (parent == root) {
                if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
                    f32 a = 0.0f;
                    if (w32(p + 0xc50) == g_pc_flp_shell2 && kind != 6) {
                        const f32 half_v = 0.5f * f32(u32(hr(mv + 0x34))) * 0.1f;
                        const f32 orig_nx = half_v > 0.0f ? f32(pm.m[12]) / half_v : 0.0f;
                        a = shell_root_anchor2(p, orig_nx);
                    }
                    apply_hud_aspect_x2(pm, p, hs, a);
                    g_hud_cur_scaled2 = true;
                    g_hud_cur_anchor2 = a;
                }
            } else if (parent != 0 && w32(parent + 4) == root) {
                const u32 pna = w32(parent + 8);
                const char* pn = pna ? ptr<const char>(pna) : nullptr;
                if (is_split_menu2(p, pn)) {
                    if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
                        const f32 half_v = 0.5f * f32(u32(hr(mv + 0x34))) * 0.1f;
                        const f32 orig_nx = half_v > 0.0f ? f32(pm.m[12]) / half_v : 0.0f;
                        const f32 a = split_menu_child_anchor2(pn, nullptr, kind, idx, orig_nx);
                        apply_hud_aspect_x2(pm, p, hs, a);
                        g_hud_cur_scaled2 = true;
                        g_hud_cur_anchor2 = a;
                    }
                }
            }
        }
        switch (kind) {
            case 1:
                if (u32(c[3]) != 0) flash_shape_draw2(w32(mv + 8) + idx * 8, parent, u16(at), &pm, c, flag, 0);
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
        g_hud_cur_scaled2 = prev_scaled;
        g_hud_cur_anchor2 = prev_anchor;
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
    be<u16> c[4];
    for (u32 i = 0; i < 4; ++i) c[i] = cx[i];
    const f32 alpha = fr(s + 0x54);
    if (alpha != 100.0f) c[3] = u16(s32((alpha / 100.0f) * f32(s32(s16(u16(cx[3]))))));
    if (auto hook = *ptr<bfn<void(u32, u32, Mat4*)>>(s + 0x5c)) hook(s, 0, &local);
    const u32 root = w32(p + 0xc54);
    const bool prev_scaled = g_hud_cur_scaled2;
    const f32 prev_anchor = g_hud_cur_anchor2;
    if (!g_hud_cur_scaled2 && root != 0) {
        const u32 par = w32(s + 4);
        const u32 sna = w32(s + 8);
        const char* sn = sna ? ptr<const char>(sna) : nullptr;
        if (par == root) {
            if (!is_full_width_sprite2(sn) && !is_split_menu2(p, sn)) {
                if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
                    f32 a = hud_sprite_anchor2(p, sn);
                    if (a == 0.0f && w32(p + 0xc50) == g_pc_flp_shell2) {
                        const u32 mv = w32(p + 0xc50);
                        const f32 half_v = 0.5f * f32(u32(hr(mv + 0x34))) * 0.1f;
                        const f32 orig_nx = half_v > 0.0f ? f32(local.m[12]) / half_v : 0.0f;
                        a = shell_root_anchor2(p, orig_nx);
                    }
                    apply_hud_aspect_x2(local, p, hs, a);
                    g_hud_cur_scaled2 = true;
                    g_hud_cur_anchor2 = a;
                }
            }
        } else if (par != 0 && w32(par + 4) == root) {
            const u32 pna = w32(par + 8);
            const char* pn = pna ? ptr<const char>(pna) : nullptr;
            if (is_split_menu2(p, pn)) {
                if (const f32 hs = hud_aspect_scale2(); hs < 1.0f) {
                    const u32 mv = w32(p + 0xc50);
                    const f32 half_v = 0.5f * f32(u32(hr(mv + 0x34))) * 0.1f;
                    const f32 orig_nx = half_v > 0.0f ? f32(local.m[12]) / half_v : 0.0f;
                    const f32 a = split_menu_child_anchor2(pn, sn, 7, 0, orig_nx);
                    apply_hud_aspect_x2(local, p, hs, a);
                    g_hud_cur_scaled2 = true;
                    g_hud_cur_anchor2 = a;
                }
            }
        }
    }
    pc_button_sprite2(def, p, &local, c);   // PC feature: a level movie's button sprite starts
    timeline_update2(def, s, w32(s + 0x28), p, u16(depth), &local, c, flag, hr(s + 0x12));
    pc_button_sprite2_done(def);            // PC feature
    g_hud_cur_scaled2 = prev_scaled;
    g_hud_cur_anchor2 = prev_anchor;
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
    const f32 extra_hs = hud_aspect_scale2();
    for (u32 i = 0; i < 4; ++i) {
        const u32 o = w32(addr_of(f) + 0xe0 + 4 * i);
        if (!o) continue;
        FlashPlayer2* pl = player2(f);
        Mat4 em = pl->m0;
        const u32 sna = w32(o + 8);
        const char* sn = sna ? ptr<const char>(sna) : nullptr;
        const bool prev_scaled = g_hud_cur_scaled2;
        const f32 prev_anchor = g_hud_cur_anchor2;
        if (extra_hs < 1.0f && !is_full_width_sprite2(sn)) {
            f32 a = hud_sprite_anchor2(addr_of(pl), sn);
            if (a == 0.0f && platform::settings::get(platform::settings::kHudAspect) == 2 &&
                s32(g_00577de8) == 11 && g_hud_left_prompt_defs2.count(w32(o + 0x1c))) {
                a = -1.0f;
            }
            apply_hud_aspect_x2(em, addr_of(pl), extra_hs, a);
            g_hud_cur_scaled2 = true;
            g_hud_cur_anchor2 = a;
        }
        flash_sprite_update2(w32(o + 0x1c), o, 0, &em, pl->cx, 0);
        g_hud_cur_scaled2 = prev_scaled;
        g_hud_cur_anchor2 = prev_anchor;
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
