// SuperMedo God of War Collection PC - decompiled GOW1: the Flash player's update (class 33's server update,
// once per frame per instance). The movie's frame follows the video frame counter (its frame rate in 8.8 over
// 60 Hz); when a frame went by, every sprite's timeline steps: a depth shows the last placement at or before
// the sprite's frame (characters made, swapped or removed as the placements change), the frame's actions are
// queued, and each placed character is updated under the sprite's matrix and colour transform. The queued
// actions run at the end.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/camera.h"
#include "gow1/engine/flash_movie.h"
#include "gow1/engine/flash_player.h"
#include "gow1/engine/view_packet.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"

extern "C" {
extern gowc::u8 g_006d0754[];             // the pads (0x7c each from +0x20: +0xa buttons, +0x50.. the sticks)
extern gowc::u8 g_0069e7e8[0x40];         // +0x30 the variable tables' pool, +0x34 / +0x38 two movies
extern gowc::be<gowc::f32> g_0052b744;    // the video frame time (1/60)
}

namespace gowc::engine {

void pc_flash_start(const void* player);         // src/engine/engine/pc_options.cpp (PC: unlocked frame rate)
s32 pc_flash_ticks(const void* player, s32 ticks);
// PC feature (src/engine/engine/pc_button_icons.cpp): a named PlayStation button sprite drawn as the PC's icon;
// true: its own shapes are not drawn
bool pc_button_sprite(FlashPlayer* p, const FlashSpriteDef* def, const Mat4* world, const be<u16>* cx);
void pc_button_sprite_done(FlashPlayer* p, const FlashSpriteDef* def);   // after its timeline

// PC feature (ultrawide HUD): nonzero while updating a corner-anchored gameplay HUD sprite (defined in flash_text.cpp)
extern int g_uw_hud_anchor_depth;

namespace {

const FlashObj* g_uw_main_meter_sprite = nullptr;
f32 g_uw_main_meter_delta_x = 0.0f;
const FlashObj* g_uw_wide_menu_sprite = nullptr;
int g_uw_wide_menu_kind = 0;   // 1 PowerUpMenu, 2 StatusMenu
f32 g_uw_wide_menu_edge_dx = 0.0f;

f32 uw_menu_track_dir(int kind, u32 d) {
    if (kind == 1) {   // FLP_HUD PowerUpMenu (24 depths)
        switch (d) {
            case 2: case 3: case 4: case 6: case 7: case 12: case 13: case 14: case 15:
                return -1.0f;   // left stone tablet, medallion chain, scroll, orb counters
            case 1:
                return 1.0f;    // bottom-right corner flourish
            case 5: case 8: case 9: case 10: case 11: case 16: case 17: case 18: case 19: case 20: case 21:
                return 0.20f;   // right header banner, description, needed orbs, button legend
            default:
                return 0.0f;    // d=0 full-stage backdrop, d=22/23 centered popups
        }
    }
    if (kind == 2) {   // FLP_HUD StatusMenu (16 depths, mirrored)
        switch (d) {
            case 1: case 2: case 3: case 4: case 6: case 11:
                return 1.0f;    // right stone tablet, medallion chain, scroll
            case 7:
                return -1.0f;   // bottom-left corner flourish
            case 5: case 8: case 9: case 10: case 12: case 13: case 14: case 15:
                return -0.20f;  // left header banner, status text, button legend
            default:
                return 0.0f;
        }
    }
    return 0.0f;
}

f32 uw_hud_sprite_dir(const char* name, s32 frame, bool& is_main_meter) {
    is_main_meter = false;
    if (!name || !*name) return 0.0f;
    if (std::strcmp(name, "MainMeter") == 0) {
        is_main_meter = true;
        if (frame == 12 || frame == 13) return 0.0f;
        if (frame == 11 || frame == 14) return -0.25f;
        if (frame == 10 || frame == 15) return -0.50f;
        if (frame == 9 || frame == 16) return -0.75f;
        return -1.0f;
    }
    if (std::strcmp(name, "HourGlassMeter") == 0) return -1.0f;
    if (std::strcmp(name, "Loading") == 0 || std::strcmp(name, "HitCounterFX") == 0 ||
        std::strcmp(name, "HitCounter") == 0 || std::strcmp(name, "CoolMeter") == 0 ||
        std::strcmp(name, "Commend") == 0 || std::strcmp(name, "ComboMilestone") == 0 ||
        std::strcmp(name, "ComboEXP") == 0) {
        return 1.0f;
    }
    return 0.0f;
}

using Dtor = void (*)(FlashObj*);
using IsSprite = u32 (*)(FlashObj*);
struct FlashObjVt {
    Dtor dtor;            // 0x00
    Dtor destroy;         // 0x04 the destructor, then the memory freed
    IsSprite is_sprite;   // 0x08
};

void flash_obj_dtor(FlashObj* o);
void flash_obj_destroy(FlashObj* o);
void sprite_dtor(FlashObj* o);
void sprite_destroy(FlashObj* o);
void button_dtor(FlashObj* o);
void button_destroy(FlashObj* o);
void text_dtor(FlashObj* o);
void text_destroy(FlashObj* o);
void edit_dtor(FlashObj* o);
void edit_destroy(FlashObj* o);
// @gow1 00389008 @gow2-twin 00421738
u32 flash_obj_no(FlashObj*) { return 0; }
// @gow1 00389010 @gow2-twin 00421740
u32 flash_obj_yes(FlashObj*) { return 1; }

const FlashObjVt k_flash_obj_vt = {flash_obj_dtor, flash_obj_destroy, flash_obj_no};   // @gow1 004d52e8 @gow2-twin 00516060
const FlashObjVt k_sprite_vt = {sprite_dtor, sprite_destroy, flash_obj_yes};          // @gow1 004d52d0
const FlashObjVt k_edit_vt = {edit_dtor, edit_destroy, flash_obj_no};                 // @gow1 004d52a0
const FlashObjVt k_text_vt = {text_dtor, text_destroy, flash_obj_no};                // @gow1 004d52b8
const FlashObjVt k_button_vt = {button_dtor, button_destroy, flash_obj_no};          // @gow1 004d5300

const FlashObjVt* vt_of(FlashObj* o) { return static_cast<const FlashObjVt*>(o->vt.get()); }

// a display object's destructor run and its memory given back to the flash pools
void obj_release(bep<FlashObj>& slot) {
    vt_of(slot.get())->dtor(slot.get());
    flash_free(slot.get());
    slot = nullptr;
}

// @gow1 00389048  (GOW2 flash_obj_dtor2, src/gow2/engine/flash_display2.cpp)
void flash_obj_dtor(FlashObj* o) { o->vt = &k_flash_obj_vt; }
// @gow1 00389018  (GOW2 flash_obj_destroy2)
void flash_obj_destroy(FlashObj* o) {
    o->vt = &k_flash_obj_vt;
    mem::free_checked(o);
}
// @gow1 00177a4c @gow1 00177a58 @gow2-twin 0026d3c4  (GOW2 0x26d3b8: text_dtor2, flash_display2.cpp)
void text_dtor(FlashObj* o) { o->vt = &k_flash_obj_vt; }
// @gow1 00177a1c  (GOW2 text_destroy2)
void text_destroy(FlashObj* o) {
    o->vt = &k_flash_obj_vt;
    mem::free_checked(o);
}
// @gow1 0017790c @gow1 00177994  its text copy (a text value) and the layout freed
void edit_dtor(FlashObj* o) {
    o->vt = &k_edit_vt;
    flash_edit_release(static_cast<FlashEdit*>(o));
    o->vt = &k_flash_obj_vt;
}
// @gow1 00177878
void edit_destroy(FlashObj* o) {
    o->vt = &k_edit_vt;
    flash_edit_release(static_cast<FlashEdit*>(o));
    o->vt = &k_flash_obj_vt;
    mem::free_checked(o);
}

// @gow1 00176fe0 @gow1 00175850  a sprite's variable table freed: each bucket's entries (name, value, next) and the table
void vars_free(bep<void>* vars) {
    auto* table = static_cast<bep<be<u32>>*>(vars->get());
    if (!table) return;
    for (u32 b = 0; b != 0x165; ++b) {
        for (be<u32>* e = table[b].get(); e;) {
            be<u32>* next = ptr<be<u32>>(u32(e[2]));
            flash_value_free(ptr<void>(u32(e[0])));
            flash_value_free(ptr<void>(u32(e[1])));
            flash_free(e);
            e = next;
        }
        table = static_cast<bep<be<u32>>*>(vars->get());
    }
    mem::pool_free(reinterpret_cast<bep<mem::Pool>*>(g_0069e7e8 + 0x30)->get(), table);
}

// the objects in a timeline's slots released, then the slots
void slots_release(bep<FlashSlot>& slots, const FlashSpriteDef* def) {
    for (u32 i = 0; s32(i) < s32(u32(def->depths)); ++i) {
        if (slots.get()[i].obj) obj_release(slots.get()[i].obj);
    }
    flash_free(slots.get());
}

// @gow1 00389054
void sprite_dtor(FlashObj* o) {
    auto* s = static_cast<FlashSprite*>(o);
    s->vt = &k_sprite_vt;
    slots_release(s->slots, s->def.get());
    vars_free(&s->vars);
    s->vt = &k_flash_obj_vt;
}
// @gow1 00389358
void sprite_destroy(FlashObj* o) {
    sprite_dtor(o);
    mem::free_checked(o);
}

// a button instance (0x10, vtable 0x4d5300): its definition's sub-timeline and slots
struct FlashButton : FlashObj {
    bep<const FlashSpriteDef> def;   // 0x08
    bep<FlashSlot> slots;            // 0x0c
};
GOWC_SIZE(FlashButton, 0x10);

// @gow1 0038924c
void button_dtor(FlashObj* o) {
    auto* b = static_cast<FlashButton*>(o);
    b->vt = &k_button_vt;
    slots_release(b->slots, b->def.get());
    b->vt = &k_flash_obj_vt;
}
// @gow1 00389150
void button_destroy(FlashObj* o) {
    button_dtor(o);
    mem::free_checked(o);
}

// zeroed depth slots for a timeline
FlashSlot* slots_new(const FlashSpriteDef* def) {
    auto* s = static_cast<FlashSlot*>(flash_alloc((u32(def->depths) << 3) & 0x7fff8));
    for (s32 i = 0; i < s32(u32(def->depths)); ++i) {
        s[i].place = nullptr;
        s[i].obj = nullptr;
    }
    return s;
}

}  // namespace

// @gow1 0017745c  the nearest sprite from an object up its parents
FlashSprite* sprite_of(FlashObj* o) {
    for (; o; o = o->parent.get()) {
        if (vt_of(o)->is_sprite(o)) return static_cast<FlashSprite*>(o);
    }
    return nullptr;
}

namespace {

// @gow1 001740b4  an action queued on the sprite's player: at the end (the sprite's first frame) or in front
void action_queue(u8* code, FlashObj* s, u32 at_end) {
    FlashPlayer* p = sprite_of(s)->player.get();
    auto* a = static_cast<FlashAction*>(flash_alloc(0xc));
    a->code = code;
    a->next = nullptr;
    a->obj = s;
    if (at_end) {
        if (!p->actions_tail) p->actions = a;
        else p->actions_tail->next = a;
        p->actions_tail = a;
        return;
    }
    if (!p->actions) p->actions_tail = a;
    else a->next = p->actions;
    p->actions = a;
}

// @gow1 00174018  each variable source told a frame begins (its vtable slot 4)
void sources_frame(FlashPlayer* p) {
    for (FlashVarSource* s = p->sources.get(); s; s = s->next.get()) vcall<void>(s, 4);
}

// @gow1 001774ec  a pad's buttons with its two sticks past half way as bits 16.. (up, right, down, left)
u32 pad_bits(u32 pad) {
    const u32 base = pad * 0x7c;
    u32 bits = *reinterpret_cast<const be<u16>*>(g_006d0754 + base + 0x2a);
    for (u32 i = 0, bit = 0x10; i < 2; ++i, bit += 4) {
        const u8* st = g_006d0754 + base + 0x38 + i * 0x20;
        const f32 y = *reinterpret_cast<const be<f32>*>(st + 0x1c);
        const f32 x = *reinterpret_cast<const be<f32>*>(st + 0x18);
        if (!(y <= 0.5f)) bits |= 1u << bit;
        if (!(x <= 0.5f)) bits |= 1u << (bit + 1);
        if (!(y >= -0.5f)) bits |= 1u << (bit + 2);
        if (!(x >= -0.5f)) bits |= 1u << (bit + 3);
    }
    return bits;
}

void put_row(Mat4* m, u32 r, f32 a, f32 b, f32 c, f32 d) {
    m->m[r * 4 + 0] = a;
    m->m[r * 4 + 1] = b;
    m->m[r * 4 + 2] = c;
    m->m[r * 4 + 3] = d;
}

// @gow1 001785dc  the frame's input (both pads' bits, what came on / went off) and, the first time, the view
// the movie is drawn in: the movie's stage (16 units a pixel) to the screen; then the view's packet
void player_frame_input(FlashPlayer* p) {
    u32 b = pad_bits(0);
    p->pressed0 = u32(p->pressed0) | (b & ~u32(p->pad[0]));
    p->released0 = u32(p->released0) | (u32(p->pad[0]) & ~b);
    p->pad[0] = b;
    b = pad_bits(1);
    p->pressed1 = u32(p->pressed1) | (b & ~u32(p->pad[1]));
    p->released1 = u32(p->released1) | (u32(p->pad[1]) & ~b);
    p->pad[1] = b;
    if (!p->view) {
        auto* v = static_cast<render::View*>(mem::heap_alloc(mem::heap_current(), 0x3b8, 0x10));
        render::view_construct(v);
        p->view = v;
        put_row(&p->m0, 0, 16.0f, 0.0f, 0.0f, 0.0f);
        put_row(&p->m0, 1, 0.0f, 16.0f, 0.0f, 0.0f);
        put_row(&p->m0, 2, 0.0f, 0.0f, 1.0f, 0.0f);
        put_row(&p->m0, 3, 0.0f, 0.0f, 0.0f, 1.0f);
        const FlpMovie* mv = p->movie.get();
        const f32 half_w = f32(u32(mv->c)) * -0.5f;   // c: the stage width, d: its height
        const u32 h = mv->d;
        auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
        render::ViewLink* l = v->cameras.next.get();
        Camera* cam = l != head ? l->camera.get() : nullptr;
        if (u32(v->dirty) != 0 || (cam && (u32(cam->dirty) | u32(cam->attached)) != 0)) render::view_update(v);
        const f32 w = f32(u32(mv->c));
        const f32 r = (w / f32(h)) / f32(render::g_video.aspect);
        put_row(&p->m1, 0, 0.1f, 0.0f, 0.0f, 0.0f);
        put_row(&p->m1, 1, 0.0f, r * -0.1f, 0.0f, 0.0f);
        put_row(&p->m1, 2, 0.0f, 0.0f, 0.1f, 0.0f);
        put_row(&p->m1, 3, half_w * 0.1f, (f32(h) * 0.5f) * (r * 0.1f), (half_w / f32(v->tan_x)) * 0.1f, 0.1f);
        Mat4 t;
        render::mat4_mul(&t, &p->m0, &p->m1);
        p->m2 = t;
    }
    p->packet = view_packet_new(static_cast<render::View*>(p->view.get()));
    for (auto& c : p->_d28) c = 0;
}

// @gow1 001775a8  once a frame went by the edges are taken: cleared for the next one
void player_clear_edges(FlashPlayer* p) {
    if (u32(p->same_frame)) return;
    p->released1 = 0;
    p->pressed0 = 0;
    p->released0 = 0;
    p->pressed1 = 0;
}

// @gow1 00176f50  the queued actions run (when a frame went by) and freed; the queue emptied
void player_run_actions(FlashPlayer* p) {
    if (!u32(p->same_frame)) {
        p->stack.top = 0;
        p->stack.count = 0;
        for (FlashAction* a = p->actions.get(); a;) {
            flash_run_action(a->code.get(), a->obj.get());
            FlashAction* next = a->next.get();
            flash_free(a);
            a = next;
        }
    }
    p->actions_tail = nullptr;
    p->actions = nullptr;
}

}  // namespace

// @gow1 0017709c  a placement's matrix (2x2 in 16.16, translation in twips as halfwords) times the parent's
void place_matrix(Mat4* out, const u8* rec, const Mat4* m) {
    auto W = [&](u32 off) { return f32(s32(*reinterpret_cast<const be<s32>*>(rec + off))) * 1.52587890625e-05f; };
    auto H = [&](u32 off) { return f32(s32(*reinterpret_cast<const be<s16>*>(rec + off))); };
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

void timeline_update(const FlashSpriteDef* def, FlashObj* parent, FlashSlot* slots, FlashPlayer* p, u32 depth,
                     const Mat4* m, const be<u16>* cx, u32 frame);

// a button's definition (the movie's p5 entries): its states' timeline and its conditions
struct FlashButtonCond {
    be<u32> _00;                   // 0x00
    bep<u8> code;                  // 0x04 the action
    be<u32> mask;                  // 0x08 the pad bits it watches
    be<u16> flags;                 // 0x0c 1 / 2: pad 0 / 1; 4: on press, 8: on release; 0x10: on a redraw
    u8 _0e[2];
};
GOWC_SIZE(FlashButtonCond, 0x10);
struct FlashButtonDef {
    bep<const FlashSpriteDef> states;   // 0x00 frame 0 up, frame 2 down
    bep<const FlashButtonCond> conds;   // 0x04
    be<u16> count;                      // 0x08
    u8 _0a[2];
};
GOWC_SIZE(FlashButtonDef, 0x0c);

// @gow1 0017af5c  a button's frame: down while a watched pad bit is held; (when a frame went by) the actions
// of the conditions met (a press or release of their pad, or the player's redraw) queued; then its states'
// timeline at frame 2 (down) or 0
void button_update(const FlashButtonDef* def, FlashButton* b, FlashPlayer* p, u32 depth, const Mat4* m,
                   const be<u16>* cx) {
    u32 held = 0;
    for (u32 i = 0; i < u32(def->count); ++i) {
        const FlashButtonCond& c = def->conds.get()[i];
        const u32 f = c.flags, mask = c.mask;
        if (f & 1) held |= mask & u32(p->pad[0]);
        if (f & 2) held |= mask & u32(p->pad[1]);
        if (u32(p->same_frame)) continue;
        u32 fire = 0;
        if (mask & u32(p->pressed0)) fire = (f & 5) == 5;
        if (mask & u32(p->pressed1)) fire |= (f & 6) == 6;
        if (mask & u32(p->released0)) fire |= (f & 9) == 9;
        if (mask & u32(p->released1)) fire |= (f & 0xa) == 0xa;
        if ((f & 0x10) && u32(p->redraw)) {
            p->redraw = 0;
            fire = 1;
        }
        if (fire) action_queue(c.code.get(), b, 0);
    }
    timeline_update(def->states.get(), b, b->slots.get(), p, u16(depth), m, cx, held ? 2 : 0);
}

}  // namespace

// a sprite instance as the timelines make it (inlined at 0x182188 and 0x17a5a8)
FlashSprite* flash_sprite_new(FlashObj* parent, const char* name, const FlashSpriteDef* def, FlashPlayer* p) {
    auto* s = static_cast<FlashSprite*>(flash_alloc(0x58));
    s->vt = &k_flash_obj_vt;
    s->parent = parent;
    s->vt = &k_sprite_vt;
    s->vars = nullptr;
    s->playing = 1;
    s->frame = -1;
    s->name = name;
    s->cmd = 0;
    s->next = 0;
    s->def = def;
    s->player = p;
    s->slots = slots_new(def);
    s->_30 = 0.1f;
    s->alpha = 100.0f;
    s->_2c = 0xff0f0f0f;
    s->yscale = 100.0f;
    s->rotation = 0.0f;
    s->visible = 1;
    s->y = 0.0f;
    s->x = 0.0f;
    s->xscale = 100.0f;
    s->_4c = 0.0f;
    s->_48 = 0.0f;
    return s;
}

// @gow1 00179130  a sprite's frame: (when a movie frame went by) its command or play head picks the frame
// (wrapping at the end, or the root holding its last one), a new frame queues its actions; then its matrix
// (scale, rotation, position) under the parent's and its alpha into the colour transform, and its timeline
void flash_sprite_update(const FlashSpriteDef* def, FlashSprite* s, u32 depth, const Mat4* m, const be<u16>* cx) {
    if (!u32(s->visible)) return;
    FlashPlayer* p = s->player.get();
    if (!u32(p->same_frame)) {
        s32 cur = s->frame;
        const u32 first = cur == -1 ? 1 : 0;
        const s32 old = cur;
        const u32 cmd = s->cmd;
        switch (cmd) {
            case 1:
                s->playing = 1;
                cur = s->next;
                s->frame = cur;
                break;
            case 2:
                s->playing = 0;
                break;
            case 0x81:
                cur = s->next;
                s->frame = cur;
                s->playing = 1;
                break;
            case 0x82:
                s->playing = 0;
                cur = s->next;
                s->frame = cur;
                break;
            default:
                if (u32(s->playing)) {
                    cur = s->next;
                    s->frame = cur;
                }
                break;
        }
        const u32 frames = def->frames;
        if (u32(cur) >= frames) {
            if (!s->parent && !u32(p->_cf8)) {
                cur = s32(frames) - 1;
            } else {
                cur = 0;
            }
            s->frame = cur;
        }
        if (old != cur || u32(s->playing) || cmd == 0x81 || cmd == 0x82) {
            const u32 n = def->labels;
            const FlashFrameActions* e = def->actions.get();
            const FlashFrameActions* hit = nullptr;
            for (u32 i = 0; i < n; ++i, ++e) {
                if (cur == s32(u32(e->frame))) {
                    hit = e;
                    break;
                }
                if (u32(cur) < u32(e->frame)) break;
            }
            if (hit) {
                for (u32 j = 0; j < u32(hit->count); ++j) {
                    action_queue(ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(hit->list.get() + j * 8 + 4))), s,
                                 first);
                }
            }
            if (u32(s->playing)) s->next = s32(s->frame) + 1;
        }
        s->cmd = 0;
    }
    Mat4 local;
    const f32 xs = s->xscale, ys = s->yscale;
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
    const f32 rot = s->rotation;
    if (rot != 0.0f) {
        Mat4 r;
        for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
        mat_rotate_z(&r, (rot / 180.0f) * std::bit_cast<f32>(0x40490fd8u));
        Mat4 t;
        render::mat4_mul(&t, &local, &r);
        local = t;
    }
    local.m[14] = 0.0f;
    local.m[15] = 1.0f;
    local.m[13] = f32(s->y) * 20.0f;
    local.m[12] = f32(s->x) * 20.0f;
    Mat4 world;
    render::mat4_mul(&world, &local, m);
    bool anchored = false;
    bool is_main_meter = false;
    int wide_menu_kind = 0;
    f32 anchor_dx = 0.0f;
    f32 menu_edge_dx = 0.0f;
    if (rsx::hud_anchor_enabled() && s->parent.get() == p->root.get() && p->movie.get() &&
        addr_of(p->movie.get()) == u32(*reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x38))) {
        const char* nm = s->name.get();
        const f32 sx = rsx::game_hud_scale_x();
        const f32 edge_dx = (f32(u32(p->movie->c)) * 0.05f) * (1.0f / sx - 1.0f);
        const f32 dir = uw_hud_sprite_dir(nm, s32(s->frame), is_main_meter);
        if (dir != 0.0f) {
            anchor_dx = dir * edge_dx;
            world.m[12] = f32(world.m[12]) + anchor_dx;
            anchored = true;
        } else if (nm && std::strcmp(nm, "PowerUpMenu") == 0) {
            wide_menu_kind = 1;
            menu_edge_dx = edge_dx;
        } else if (nm && std::strcmp(nm, "StatusMenu") == 0) {
            wide_menu_kind = 2;
            menu_edge_dx = edge_dx;
        }
    }
    be<u16> c[4] = {cx[0], cx[1], cx[2], cx[3]};
    const f32 alpha = s->alpha;
    if (alpha != 100.0f) {
        const f32 a = alpha * f32(s32(s16(u16(cx[3]))));
        c[3] = u16(s32(a));
    }
    const FlashObj* prev_mm = g_uw_main_meter_sprite;
    const f32 prev_mm_dx = g_uw_main_meter_delta_x;
    const FlashObj* prev_wm = g_uw_wide_menu_sprite;
    const int prev_wm_kind = g_uw_wide_menu_kind;
    const f32 prev_wm_dx = g_uw_wide_menu_edge_dx;
    if (anchored) ++g_uw_hud_anchor_depth;
    if (is_main_meter && anchored) {
        g_uw_main_meter_sprite = s;
        g_uw_main_meter_delta_x = anchor_dx;
    }
    if (wide_menu_kind != 0) {
        g_uw_wide_menu_sprite = s;
        g_uw_wide_menu_kind = wide_menu_kind;
        g_uw_wide_menu_edge_dx = menu_edge_dx;
    }
    if (!pc_button_sprite(p, def, &world, c)) {   // PC feature (not PS3 code): the PC's button icon
        timeline_update(def, s, s->slots.get(), p, depth, &world, c, u16(u32(s->frame)));
        pc_button_sprite_done(p, def);            // PC feature: a HUD button prompt's sprite ends
    }
    g_uw_main_meter_sprite = prev_mm;
    g_uw_main_meter_delta_x = prev_mm_dx;
    g_uw_wide_menu_sprite = prev_wm;
    g_uw_wide_menu_kind = prev_wm_kind;
    g_uw_wide_menu_edge_dx = prev_wm_dx;
    if (anchored) --g_uw_hud_anchor_depth;
}

namespace {

// @gow1 0017a5a8  a timeline at a frame: per depth the placement shown (stepping forward from the one shown,
// or back when the frame went back; a change of character on the way remakes the object), then the character
// updated with the placement's matrix and colour transform under the parent's: shapes (1), texts (4), edit
// texts (5), buttons (6) and sprites (7); hidden (alpha 0) shapes and texts are skipped
void timeline_update(const FlashSpriteDef* def, FlashObj* parent, FlashSlot* slots, FlashPlayer* p, u32 depth,
                     const Mat4* m, const be<u16>* cx, u32 frame) {
    FlpMovie* mv = p->movie.get();
    const u8* mvb = reinterpret_cast<const u8*>(mv);
    auto table = [&](u32 off) { return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(mvb + off))); };
    for (u32 d = 0; d < u32(def->depths); ++d) {
        FlashSlot* slot = &slots[d];
        const FlashTrack* track = &def->tracks.get()[d];
        const FlashPlace* rec = slot->place.get();
        u32 changed = 0;
        if (!rec) {
            rec = track->places.get();
            if (u32(rec->frame) > frame) continue;
        } else if (u32(rec->frame) > frame) {
            // the frame went back: the last placement at or before it
            const u32 chr = rec->chr;
            const FlashPlace* q = rec - 1;
            bool found = false;
            for (; q >= track->places.get(); --q) {
                if (u32(q->chr) != chr) changed = 1;
                if (u32(q->frame) <= frame) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                slot->place = nullptr;
                if (slot->obj) obj_release(slot->obj);
                continue;
            }
            rec = q;
        }
        while (u32(rec->frame) < frame) {
            if (u32(rec - track->places.get()) == u32(track->count) - 1) break;
            const FlashPlace* nx = rec + 1;
            if (u32(nx->frame) > frame) break;
            if (u32(rec->chr) != u32(nx->chr)) changed = 1;
            rec = nx;
        }
        slot->place = rec;
        const u32 chr = rec->chr;
        if (chr == 0) {
            if (slot->obj) obj_release(slot->obj);
            continue;
        }
        if (slot->obj && changed) obj_release(slot->obj);
        const u32 at = depth + u32(track->depth);
        Mat4 pm;
        if (u32(rec->matrix) == 0) {
            pm = *m;
        } else {
            place_matrix(&pm, table(0x4c) + u32(rec->matrix) * 0x14, m);
        }
        bool track_anchored = false;
        if (parent == g_uw_wide_menu_sprite && g_uw_wide_menu_kind != 0) {
            const f32 dir = uw_menu_track_dir(g_uw_wide_menu_kind, d);
            if (dir != 0.0f) {
                pm.m[12] = f32(pm.m[12]) + dir * g_uw_wide_menu_edge_dx;
                track_anchored = true;
                ++g_uw_hud_anchor_depth;
            }
        }
        be<u16> c[4];
        if (u32(rec->cxform) == 0) {
            for (u32 i = 0; i < 4; ++i) c[i] = cx[i];
        } else {
            const u8* e = table(0x54) + u32(rec->cxform) * 8;
            for (u32 i = 0; i < 4; ++i) {
                const s32 k = s16(u16(*reinterpret_cast<const be<u16>*>(e + 2 * i)));
                c[i] = u16((k * s32(s16(u16(cx[i])))) >> 8);
            }
        }
        const u8* ch = table(0x10) + chr * 4;
        const u32 kind = *reinterpret_cast<const be<u16>*>(ch);
        const u32 idx = *reinterpret_cast<const be<u16>*>(ch + 2);
        switch (kind) {
            case 1:
                if (addr_of(mv) == u32(*reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x38)) && idx == 0xc2) break;
                if (addr_of(mv) == u32(*reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x34)) && idx == 6) break;
                if (u32(c[3]) != 0) {
                    if (parent == g_uw_main_meter_sprite && d == 0) {
                        // MainMeter's d=0 track is a full-stage dimming veil during MeterBarGrow: keep centered and full-width.
                        Mat4 um = pm;
                        um.m[12] = f32(um.m[12]) - g_uw_main_meter_delta_x;
                        const int saved = g_uw_hud_anchor_depth;
                        g_uw_hud_anchor_depth = 0;
                        flash_shape_draw(table(0x18) + idx * 8, p, u16(at), &um, c, 0);
                        g_uw_hud_anchor_depth = saved;
                    } else {
                        flash_shape_draw(table(0x18) + idx * 8, p, u16(at), &pm, c, 0);
                    }
                }
                break;
            case 4: {
                if (u32(c[3]) == 0) break;
                if (!slot->obj) {
                    auto* o = static_cast<FlashObj*>(flash_alloc(0xc));
                    o->vt = &k_text_vt;
                    o->parent = parent;
                    *reinterpret_cast<bep<FlashPlayer>*>(reinterpret_cast<u8*>(o) + 8) = p;
                    slot->obj = o;
                }
                flash_text_update(table(0x28) + idx * 0x24, slot->obj.get(), u16(at), &pm, c);
                break;
            }
            case 5: {
                if (u32(c[3]) == 0) break;
                if (!slot->obj) {
                    auto* o = static_cast<FlashObj*>(flash_alloc(0x24));
                    o->vt = &k_edit_vt;
                    o->parent = parent;
                    auto* w = reinterpret_cast<be<u32>*>(o);
                    w[8] = 0;
                    w[2] = 0;
                    w[3] = 0;
                    w[4] = 0;
                    w[7] = 0;
                    w[5] = addr_of(p);
                    w[6] = 0;
                    slot->obj = o;
                }
                flash_edit_update(reinterpret_cast<const FlashEditDef*>(table(0x30) + idx * 0x20),
                                  static_cast<FlashEdit*>(slot->obj.get()), u16(at), &pm, c);
                break;
            }
            case 6: {
                const u8* bdef = table(0x38) + idx * 0xc;
                if (!slot->obj) {
                    auto* b = static_cast<FlashButton*>(flash_alloc(0x10));
                    b->vt = &k_button_vt;
                    b->parent = parent;
                    b->def = ptr<const FlashSpriteDef>(u32(*reinterpret_cast<const be<u32>*>(bdef)));
                    b->slots = slots_new(b->def.get());
                    slot->obj = b;
                }
                button_update(reinterpret_cast<const FlashButtonDef*>(bdef), static_cast<FlashButton*>(slot->obj.get()), p,
                              u16(at), &pm, c);
                break;
            }
            case 7: {
                const auto* sdef = reinterpret_cast<const FlashSpriteDef*>(table(0x40) + idx * 0x18);
                if (!slot->obj) {
                    const char* name = nullptr;
                    if (u32(rec->name) != 0xffff) name = reinterpret_cast<const char*>(table(0x5c) + u32(rec->name));
                    slot->obj = flash_sprite_new(parent, name, sdef, p);
                }
                flash_sprite_update(sdef, static_cast<FlashSprite*>(slot->obj.get()), u16(at), &pm, c);
                break;
            }
            default:
                break;
        }
        if (track_anchored) --g_uw_hud_anchor_depth;
    }
}

}  // namespace

// @gow1 00182188  the instance's frame: the flash pools made (the first time), the root sprite (first time),
// the movie's frame from the clock; then (whatever the frame) the sources and input, the root and the extra
// sprites, the input edges and the queued actions
void flash_inst_advance(FlashInst* f) {
    if (!g_flash_pools[0].pool) {
        mem::heap_push(mem::g_root_heap.get());
        for (FlashPoolSlot& s : g_flash_pools) {
            s.pool = mem::pool_create(mem::heap_current(), s.elem_size, s.count, 0, 8);
        }
        *reinterpret_cast<bep<mem::Pool>*>(g_0069e7e8 + 0x30) = mem::pool_create(mem::heap_current(), 0x594, 4, 4, 8);
        mem::heap_pop();
    }
    FlashPlayer* p = f->player.get();
    if (!p->root) {
        const auto* def = reinterpret_cast<const FlashSpriteDef*>(p->movie->p7.get());
        p->root = flash_sprite_new(nullptr, nullptr, def, p);
        p = f->player.get();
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
    const s32 hz = s32(1.0f / f32(g_0052b744) + 0.5f);
    const s64 fr = (s64(pc_flash_ticks(p, s32(u32(p->ticks)))) * s64(u32(p->movie->b))) / s64(s32(hz << 8));
    if (s32(p->frame) < 0 || s32(fr) > s32(p->frame)) {
        p->frame = s32(fr);
        p->same_frame = 0;
    } else {
        p->same_frame = 1;
    }
    sources_frame(p);
    player_frame_input(p);
    flash_sprite_update(reinterpret_cast<const FlashSpriteDef*>(p->movie->p7.get()), p->root.get(), 0, &p->m1, p->cx);
    for (auto& o : f->objs) {
        if (FlashSprite* s = o.get()) flash_sprite_update(s->def.get(), s, 0, &p->m1, p->cx);
    }
    player_clear_edges(p);
    player_run_actions(p);
}

// @gow1 00182518  (class 33's server: update) skipped while the server is paused (its state bit 0x10)
void flash_inst_update(ObjClass* c, ObjHdr* o) {
    if (u16(c->hdr.state) & 0x10) return;
    flash_inst_advance(static_cast<FlashInst*>(o));
}

}  // namespace gowc::engine
