// SuperMedo God of War Collection PC - decompiled GOW1: the Flash player's text characters and shape draws.
// A shape is drawn by queueing it on the render server's slot list 4 (with a colour entry first when the
// colour transform changed) under the player's matrix; a static text walks its SWF text records (style
// records set the font, colour and position; glyph records list glyphs and advances); an edit text shows a
// variable: when the value changes it is laid out again (glyphs, and sprites named in [brackets]; "[*n]"
// picks message style n), then the glyphs are drawn each frame, with a drop shadow when the sprite has one
// and the messages' type-on limiting how many appear.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/flash_movie.h"
#include "gow1/engine/flash_player.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_0069e7e8[0x40];          // +0x34 / +0x38 two movies whose characters are skipped
extern gowc::u8 g_0069e7e4[4];             // the message styles' style 1 blue / style 2 red
extern gowc::be<gowc::f32> g_0052b74c;     // the frame time (seconds)
extern gowc::be<gowc::u32> g_006a24a8;     // the render server's slot lists (draw_system.cpp)
extern gowc::be<gowc::u32> g_006a0ffc;     // the draw set (0 / 1) of the view being drawn
extern gowc::be<gowc::u32> g_006a0fd8;     // the render server's frame scratch ...
extern gowc::be<gowc::u32> g_006a0fdc;     // ... and the bytes of it used this frame
}

namespace gowc::engine {

void pc_stick_label_drawn(const u8* entry, FlpMovie* flp);   // PC feature (flash_movie.cpp)
void pc_res_label_drawn(const u8* entry, FlpMovie* flp);     // issue #85 (flash_movie.cpp)
bool hud_shape_offscreen(const u8* shape, FlashPlayer* p, const Mat4* m);   // PC feature (flash_display.cpp)

void part_shader_hook(u32);   // 0x19fac8 (c13_frame.cpp, empty)

FlashTypeOn g_flash_type_on;   // @gow1 0069e7c8 @gow2 007f0dc0
FlashMsgStyle g_flash_msg_style = {50.0f, {0xdc, 0x6e}, {0xdc, 0xdc}, {0.2f, 0.2f}};   // @gow1 0052b288

// @gow1 00177278 @gow2 0026c33c
void flash_type_on_start(const char* first, const char* last) {
    FlashTypeOn& t = g_flash_type_on;
    t.time = 0.0f;
    t.first = first;
    t.last = last;
    t.shown = 0;
    t.active = 0;
    t.at_first = 0;
    t.done = 0;
}

// @gow1 001772a4 @gow2 0026c368
void flash_type_on_stop() {
    FlashTypeOn& t = g_flash_type_on;
    t.time = 0.0f;
    t.shown = 0;
    t.first = nullptr;
    t.last = nullptr;
    t.active = 0;
    t.at_first = 0;
    t.done = 0;
}

// @gow1 001772d0 @gow2 0026c394  1 when the type-on had shown everything, else it is made to (0)
u32 flash_type_on_finish() {
    if (u32(g_flash_type_on.done) != 0) return 1;
    g_flash_type_on.done = 1;
    return 0;
}

namespace {

FlpMovie* movie_of(FlashPlayer* p) { return p->movie.get(); }
const char* movie_string(FlpMovie* mv, u32 off) { return reinterpret_cast<const char*>(mv->p10.get() + off); }
const FlashFont* font_of(FlpMovie* mv, u32 chr) {
    const u32 idx = *reinterpret_cast<const be<u16>*>(mv->p0.get() + chr * 4 + 2);
    return reinterpret_cast<const FlashFont*>(mv->p2.get() + idx * 0x24);
}
u16 rd16le(const u8* b) { return u16(b[0] | b[1] << 8); }

// the slot list 4 of the draw set being built: an entry appended
struct SlotEntry {
    bep<SlotEntry> next;   // 0x00
    be<u32> type;          // 0x04 0 a shape, 1 a colour
};
struct SlotColor : SlotEntry {
    be<s16> cx[4];         // 0x08
};
GOWC_SIZE(SlotColor, 0x10);
struct SlotShape : SlotEntry {
    bep<FlashPlayer> player;   // 0x08
    bep<Mat4> matrix;          // 0x0c in the frame arena
    bep<const u8> shape;       // 0x10
    be<u32> flag;              // 0x14
};
GOWC_SIZE(SlotShape, 0x18);

void slot_append(SlotEntry* e) {
    u8* lists = ptr<u8>(u32(g_006a24a8));
    const u32 set = g_006a0ffc;
    auto* head = reinterpret_cast<bep<SlotEntry>*>(lists + set * 0x28 + 0x20);
    if (head[1]) head[1]->next = e;
    else head[0] = e;
    e->next = nullptr;
    head[1] = e;
}
u8* slot_alloc(u32 size) {
    u8* lists = ptr<u8>(u32(g_006a24a8));
    auto* count = reinterpret_cast<be<u32>*>(lists + g_006a0ffc * 0x14 + 0x60);
    *count = u32(*count) + 1;
    const u32 used = g_006a0fdc;
    g_006a0fdc = used + size;
    return ptr<u8>(used + u32(g_006a0fd8));
}

// a glyph's translation: (x, y, z) through m's rows into out's last row
void put_translation(Mat4* out, const Mat4* m, f32 x, f32 y, f32 z) {
    for (u32 c = 0; c < 4; ++c) {
        out->m[12 + c] = std::fmaf(f32(m->m[8 + c]), z, std::fmaf(x, f32(m->m[c]), y * f32(m->m[4 + c]))) +
                         f32(m->m[12 + c]);
    }
}

// the font's shapes for this scale (big / small by its flags)
const u8* font_shapes(const FlashFont* font, f32 sx, f32 sy, bool have_scale) {
    switch (u32(font->flags) & 6) {
        case 4: return font->shapes_small.get();
        case 6:
            if (have_scale && std::fmaf(sx, sx, sy * sy) > f32(font->big_min)) return font->shapes_big.get();
            return font->shapes_small.get();
        case 2: return font->shapes_big.get();
        default: return nullptr;
    }
}

// @gow1 001772f8  a character's glyph by search of the codes (0xffff: none)
u16 glyph_search(const FlashFont* font, u16 c) {
    const u32 n = font->count;
    if (n == 0) return 0xffff;
    const be<u16>* codes = font->codes.get();
    for (u16 i = 0; u32(i) < n; ++i) {
        if (u16(codes[i]) == c) return i;
    }
    return 0xffff;
}

u16 glyph_of(const FlashFont* font, bool mapped, u8 c) {
    if (!mapped) return glyph_search(font, u16(s16(s8(c))));
    return font->codes.get()[c];
}

// @gow1 00177360  glyph k of the layout
void edit_put_glyph(FlashEdit* o, const u8* shape, s32 k, s16 x, s16 style) {
    if (s32(o->glyphs) <= k) return;
    FlashGlyph& g = o->items.get()[k];
    g.what = addr_of(shape);
    g.x = x;
    g.style = style;
}

// @gow1 00177834  the layout's arrays
void edit_alloc(FlashEdit* o, s32 glyphs, s32 sprites, const char*) {
    o->glyphs = glyphs;
    o->sprites = sprites;
    o->items = static_cast<FlashGlyph*>(flash_alloc(u32(glyphs + sprites) * 8));
}

// @gow1 00177a64  sprite k of the layout: an instance of the exported sprite (no parent, no name)
// @gow1-inline 00173d68 @gow2-inline 00269058 @gow2-inline 00269064
void edit_put_sprite(FlashEdit* o, const FlashSpriteDef* def, s32 k, s16 x, s16 style) {
    const s32 at = k + s32(o->glyphs);
    FlashSprite* s = flash_sprite_new(nullptr, nullptr, def, o->player.get());
    FlashGlyph& g = o->items.get()[at];
    g.what = addr_of(s);
    g.x = x;
    g.style = style;
}

// @gow1 00177c14  the text laid out: first counted (glyphs and the [sprites] found, their width), then the
// start from the box and alignment, then each glyph / sprite placed at its advance
void edit_layout(const FlashEditDef* def, FlashEdit* o, const Mat4* m, const char* text) {
    FlashPlayer* p = o->player.get();
    const FlashFont* font = font_of(movie_of(p), def->font);
    const bool mapped = (u32(font->flags) & 1) != 0;
    flash_edit_clear(o);
    s32 n = s32(std::strlen(text));
    const u32 max_len = def->max_len;
    if (max_len != 0 && n > s32(max_len)) n = s32(max_len);
    if (n <= 0) {
        edit_alloc(o, 0, 0, text);
        return;
    }
    char name[32];
    s16 widths[16];
    const FlashSpriteDef* sprites[16];
    s32 starts[16], lens[16];
    s32 glyphs = 0, nspr = 0, open = -1;
    u32 width = 0;
    for (s32 i = 0; i < n; ++i) {
        const u8 c = u8(text[i]);
        if (c == '[') {
            open = i + 1;
            continue;
        }
        if (c == ']' && open >= 0) {
            if (i <= open) continue;   // "[]": still inside
            s32 len = i - open;
            if (len > 0x1e) len = 0x1f;
            std::strncpy(name, text + open, u32(len));
            name[len] = 0;
            if (name[0] != '*') {
                if (auto* s = reinterpret_cast<const FlashSpriteDef*>(flash_sprite_find(p, name))) {
                    lens[nspr] = len;
                    starts[nspr] = open;
                    sprites[nspr] = s;
                    const u16 w = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(s) + 0xa);
                    widths[nspr] = s16(w);
                    width += w;
                    if (nspr++ == 0xf) break;
                }
            }
            open = -1;
            continue;
        }
        if (open >= 0) continue;
        const u16 g = glyph_of(font, mapped, c);
        if (g == 0xffff || u32(font->count) <= g) continue;
        ++glyphs;
        width += u16(font->advances.get()[g]);
    }
    edit_alloc(o, glyphs, nspr, text);
    if (nspr + glyphs == 0) return;

    u32 x = u32(def->x0) + u32(def->x1) + u32(def->x2);
    const f32 scale = f32(u32(def->height)) * 0.0009765625f;
    if (const u32 align = def->align) {
        const u32 d = u32(def->width) - u32(s32(scale * f32(s16(width))));
        const u32 room = s16(d) >= 0 ? d : 0;
        if (align == 1) x += room;
        else if (align == 2) x += u32(s16(room) >> 1);
    }
    const u8* shapes = font_shapes(font, scale * f32(m->m[0]), scale * f32(m->m[5]), true);

    s32 k = 0, ks = 0;
    s16 style = 0;
    for (s32 i = 0; i < n; ++i) {
        const u8 c = u8(text[i]);
        s16 adv;
        if (c == '[') {
            ++i;
            if (text[i] == '*') {
                ++i;
                style = 0;
                if (text[i] != ']') style = s16(s8(text[i++]) - 0x30);
                continue;
            }
            if (nspr <= ks || starts[ks] != i) continue;
            i += lens[ks];
            edit_put_sprite(o, sprites[ks], ks, s16(x), style);
            adv = widths[ks];
            ++ks;
        } else {
            const u16 g = glyph_of(font, mapped, c);
            if (g == 0xffff || u32(font->count) <= g) continue;
            edit_put_glyph(o, shapes + u32(g) * 8, k, s16(x), style);
            ++k;
            adv = s16(u16(font->advances.get()[g]));
        }
        x += u32(s32(scale * f32(adv)));
    }
}

// the edit text's cached value compared with the variable's and taken; 1: changed (2: nothing to show)
u32 edit_take_value(FlashEdit* o, u32 type, const void* val, bool first) {
    auto set_text = [&](const char* v) {
        auto* c = static_cast<char*>(value_alloc(s32(std::strlen(v) + 1)));
        o->value = addr_of(c);
        std::strcpy(c, v);
    };
    switch (type) {
        case 0: {
            const char* v = static_cast<const char*>(val);
            char* old = ptr<char>(u32(o->value));
            if (first) {
                if (!v) {
                    o->value = 0;
                    return 2;
                }
                set_text(v);
                return 1;
            }
            if (!v) {
                if (!old) return 2;
                flash_value_free(old);
                o->value = 0;
                return 1;
            }
            if (!old) {
                set_text(v);
                return 1;
            }
            if (std::strcmp(old, v) == 0) return 0;
            flash_value_free(old);
            set_text(v);
            return 1;
        }
        case 1: {
            const f32 v = *static_cast<const be<f32>*>(val);
            const u32 changed = first ? 1 : (std::bit_cast<f32>(u32(o->value)) != v ? 1 : 0);
            o->value = std::bit_cast<u32>(v);
            return changed;
        }
        case 5: {
            const u32 v = *static_cast<const u8*>(val);
            const u32 changed = first ? 1 : (v != u32(o->value));
            o->value = v;
            return changed;
        }
        case 7: {
            const u32 v = *static_cast<const be<u32>*>(val);
            const u32 changed = first ? 1 : (v != u32(o->value));
            o->value = v;
            return changed;
        }
        case 2: return 2;
        default: return first ? 1 : 0;   // 3, 4, 6 and anything above 7
    }
}

be<u16> mul_color(u32 byte, s16 c) { return u16((s32(byte + 1) * s32(c)) >> 8); }

}  // namespace

// @gow1 00177764  the layout's sprites destroyed and its arrays freed
void flash_edit_clear(FlashEdit* o) {
    for (s32 i = 0; i < s32(o->sprites); ++i) {
        auto* s = ptr<FlashObj>(u32(o->items.get()[s32(o->glyphs) + i].what));
        reinterpret_cast<void (*const*)(FlashObj*)>(s->vt.get())[0](s);
        flash_free(s);
    }
    if (o->items) {
        flash_free(o->items.get());
        o->items = nullptr;
    }
    o->glyphs = 0;
    o->sprites = 0;
}

// the edit text destructors' common part (0x17790c / 0x177878): its text copy, the layout
void flash_edit_release(FlashEdit* o) {
    if (u32(o->type) == 0) {
        if (char* v = ptr<char>(u32(o->value))) flash_value_free(v);
    }
    flash_edit_clear(o);
    if (o->items) flash_free(o->items.get());
}

// @gow1 001781a4  a shape queued for drawing (slot list 4) under the player's matrix: a colour entry first
// when the colour transform differs from the last one queued
// PC feature (src/engine/engine/pc_button_icons.cpp): the PlayStation button art drawn as the PC's icons
bool pc_button_shape(FlashPlayer* p, const u8* shape, const Mat4* m, const be<u16>* cx);
void pc_button_queued(be<u32>* flag);
void flash_shape_draw(const u8* shape, FlashPlayer* p, u32 depth, const Mat4* m, const be<u16>* cx, u32 flag) {
    (void)depth;
    const u16 idx = *reinterpret_cast<const be<u16>*>(shape);
    if (idx == 0xffff || s16(u16(cx[3])) == 0) return;
#if GOWC_GAME == 1
    if (hud_shape_offscreen(shape, p, m)) return;
#endif
    if (pc_button_shape(p, shape, m, cx)) return;   // PC feature (not PS3 code): drawn as the PC's button icon
    if (u16(p->_d28[0]) != u16(cx[0]) || u16(p->_d28[1]) != u16(cx[1]) || u16(p->_d28[2]) != u16(cx[2]) ||
        u16(p->_d28[3]) != u16(cx[3])) {
        auto* e = reinterpret_cast<SlotColor*>(slot_alloc(sizeof(SlotColor)));
        e->type = 1;
        for (u32 i = 0; i < 4; ++i) e->cx[i] = s16(u16(cx[i]));
        slot_append(e);
        for (u32 i = 0; i < 4; ++i) p->_d28[i] = cx[i];
    }
    mem::Arena* arena = render::g_video.arena.get();
    auto* mm = reinterpret_cast<Mat4*>(arena->hi.get()) - 1;
    arena->hi = reinterpret_cast<u8*>(mm);
    Mat4 t;
    render::mat4_mul(&t, &p->m0, m);
    *mm = t;
    auto* e = reinterpret_cast<SlotShape*>(slot_alloc(sizeof(SlotShape)));
    e->type = 0;
    e->matrix = mm;
    e->flag = flag;
    e->player = p;
    e->shape = shape;
    slot_append(e);
    pc_button_queued(&e->flag);   // PC feature: a disc taken back when its button symbol follows

    // the model's shape record: its part count added to the frame's total
    auto shape_count = [&]() {
        const u8* base = ptr<u8>(u32(*ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(
            reinterpret_cast<const u8*>(p->model.get()) + 0xe8)))));
        const u8* rec = base + u32(*reinterpret_cast<const be<u32>*>(base + 0x50 + idx * 4));
        const u8* sub = rec + u32(*reinterpret_cast<const be<u32>*>(rec + 4));
        return u32(*reinterpret_cast<const be<u32>*>(sub + 4));
    };
    u8* lists = ptr<u8>(u32(g_006a24a8));
    auto* total = reinterpret_cast<be<u32>*>(lists + 0x78);
    *total = u32(*total) + shape_count();
    const u32 n = shape_count();
    const u8* parts = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(shape + 4)));
    for (u32 i = 0; i != n; ++i) {
        if (const u32 s = *reinterpret_cast<const be<u32>*>(parts + i * 8 + 4)) part_shader_hook(s);
    }
}

// @gow1 00178968  a static text: its SWF text records under the placement's matrix; a style record (bit 7)
// sets the font and height (8), colour (4), x (2), y (1) and is followed by a glyph record (a count, then
// 4 bytes a glyph: index, advance); the glyphs drawn with the sprite's drop shadow first
void flash_text_update(const u8* text, FlashObj* o, u32 depth, const Mat4* m, const be<u16>* cx) {
    FlashSprite* s = sprite_of(o);
    FlashPlayer* p = s->player.get();
    FlpMovie* mv = p->movie.get();
    pc_stick_label_drawn(text, mv);   // PC feature: the Controller Display's right-stick labels (flash_movie.cpp)
    pc_res_label_drawn(text, mv);     // (issue #85) the Options lists' Resolution values (flash_movie.cpp)
    f32 x = 0.0f, y = 0.0f, scale = 1.0f;
    Mat4 sm{};
    sm.m[0] = 1.0f;
    sm.m[5] = 1.0f;
    sm.m[10] = 1.0f;
    sm.m[15] = 1.0f;
    Mat4 tm;
    place_matrix(&tm, text, m);
    const FlashFont* font = nullptr;
    s16 col[4] = {0x100, 0x100, 0x100, 0x100};   // the record's colour bytes + 1, as 0x19e / 0x1ae / 0x1be / 0x18e
    const u8* at = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(text + 0x18)));
    auto end = [&]() {
        return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(text + 0x18)) +
                       u32(*reinterpret_cast<const be<u32>*>(text + 0x14)));
    };
    bool glyphs_next = false;
    while (end() > at) {
        const u8 b = *at++;
        const bool style = !glyphs_next && (b >> 7) != 0;
        glyphs_next = style;
        if (style) {
            if (b & 8) {
                const u16 fid = rd16le(at);
                const u16 h = rd16le(at + 2);
                at += 4;
                font = font_of(mv, fid);
                scale = f32(u32(h)) * 0.0009765625f;
                sm.m[0] = scale;
                sm.m[5] = scale;
            }
            if (b & 4) {
                col[0] = s16(at[0] + 1);
                col[1] = s16(at[1] + 1);
                col[2] = s16(at[2] + 1);
                col[3] = s16(at[3] + 1);
                at += 4;
            }
            if (b & 2) {
                x = f32(s16(rd16le(at)));
                at += 2;
            }
            if (b & 1) {
                y = f32(s16(rd16le(at)));
                at += 2;
            }
            continue;
        }
        const u32 count = b;
        const u8* shapes;
        if ((u32(font->flags) & 6) == 6) {
            Mat4 q;
            render::mat4_mul(&q, &sm, &tm);
            shapes = font_shapes(font, f32(q.m[0]), f32(q.m[5]), true);
        } else {
            shapes = font_shapes(font, 0.0f, 0.0f, false);
        }
        Mat4 gm;
        render::mat4_mul(&gm, &sm, &tm);
        const u32 shadow = s->_2c;
        bool shadowed = false;
        if (shadow & 0xff000000u) {
            const f32 off = (scale * f32(s->_30)) * f32(u32(font->height));
            if (std::fabs(off) > 0.0001f) {
                shadowed = true;
                be<u16> sc[4];
                sc[0] = mul_color((shadow >> 16) & 0xff, s16(u16(cx[0])));
                sc[1] = mul_color((shadow >> 8) & 0xff, s16(u16(cx[1])));
                sc[2] = mul_color(shadow & 0xff, s16(u16(cx[2])));
                sc[3] = mul_color(shadow >> 24, s16(u16(cx[3])));
                const f32 sy = y + off;
                f32 sx = x;
                const u8* e = at;
                for (u32 i = 0; i < count;) {
                    const u16 g = rd16le(e);
                    const s16 adv = s16(u16(e[2] | e[3] << 8));
                    e += 4;
                    ++i;
                    if (u32(font->count) > g) {
                        put_translation(&gm, &tm, sx, sy, 0.0f);
                        flash_shape_draw(shapes + u32(g) * 8, p, u16(depth), &gm, sc, 1);
                    }
                    if (i == count) break;
                    sx += f32(adv);
                }
            }
        }
        (void)shadowed;
        be<u16> c[4];
        c[0] = u16((s32(col[2]) * s32(s16(u16(cx[0])))) >> 8);
        c[1] = u16((s32(col[1]) * s32(s16(u16(cx[1])))) >> 8);
        c[2] = u16((s32(col[0]) * s32(s16(u16(cx[2])))) >> 8);
        c[3] = u16((s32(col[3]) * s32(s16(u16(cx[3])))) >> 8);
        for (u32 i = 0; i < count;) {
            const u16 g = rd16le(at);
            const s16 adv = s16(u16(at[2] | at[3] << 8));
            at += 4;
            ++i;
            if (u32(font->count) > g) {
                put_translation(&gm, &tm, x, y, 0.0f);
                flash_shape_draw(shapes + u32(g) * 8, p, u16(depth), &gm, c, 1);
            }
            x += f32(adv);
        }
    }
}

// @gow1 001796f8  an edit text: the variable (set to the initial text the first time it is not set) laid out
// again when its value changed; the glyphs drawn (each style with its colour and slant, a drop shadow
// first), then the sprites; the type-on counts the glyphs and stops at its rate's limit
void flash_edit_update(const FlashEditDef* def, FlashEdit* o, u32 depth, const Mat4* m, const be<u16>* cx) {
    FlashSprite* s = sprite_of(o);
    FlashPlayer* p = s->player.get();
    FlpMovie* mv = p->movie.get();
    u32 type;
    const void* val;
    if (u32(o->shown) == 0 && u32(def->var) != 0xffff && u32(def->text) != 0xffff) {
        if (get_variable(s, movie_string(mv, def->var), &type, &val) != 0) {
            set_variable(s, movie_string(mv, def->var), 0, movie_string(mv, def->text));
        }
    }
    const u32 was_shown = o->shown;
    o->shown = 1;
    const u32 var = def->var;
    if (var == 0xffff || u32(def->font) == 0 || u32(def->height) == 0) return;
    if (addr_of(mv) == u32(*reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x34))) {
        if (var == 0x483) return;
    } else if (addr_of(mv) == u32(*reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x38)) && var == 0xa19) {
        return;
    }
    if (get_variable(s, movie_string(mv, var), &type, &val) != 0) return;
    o->type = type;
    const bool first = was_shown == 0;
    const u32 changed = edit_take_value(o, type, val, first);
    if (changed == 2) return;

    FlashTypeOn& t = g_flash_type_on;
    if (t.first) {
        const u32 at = sdk::stricmp(movie_string(mv, var), t.first.get()) == 0 ? 1 : 0;
        t.at_first = at;
        if (u32(t.active) == 0) t.active = at;
    }
    if (changed) {
        const char* text;
        if (type != 0) text = value_text(type, val);
        else text = val ? static_cast<const char*>(val) : "";
        edit_layout(def, o, m, text);
        if (type != 0) flash_value_free(const_cast<char*>(text));
        if (u32(t.at_first)) {
            t.shown = 0;
            t.time = 0.0f;
        }
    } else if (u32(t.at_first)) {
        t.shown = 0;
        t.time = f32(g_0052b74c) + f32(t.time);
    }
    if (!o->items) return;
    const s32 limit = u32(t.done) ? 9999 : s32(f32(g_flash_msg_style.rate) * f32(t.time));

    // the colours of the three styles: the text's own, then the message styles' (with the bytes at 0x69e7e4)
    const u32 color = def->color;
    const s16 c0 = s16(u16(cx[0])), c1 = s16(u16(cx[1])), c2 = s16(u16(cx[2])), c3 = s16(u16(cx[3]));
    be<u16> cols[3][4];
    cols[0][0] = mul_color((color >> 16) & 0xff, c0);
    cols[0][1] = mul_color((color >> 8) & 0xff, c1);
    cols[0][2] = mul_color(color & 0xff, c2);
    cols[0][3] = mul_color(color >> 24, c3);
    const FlashMsgStyle& ms = g_flash_msg_style;
    cols[1][0] = mul_color(ms.style1_rg[0], c0);
    cols[1][1] = mul_color(ms.style1_rg[1], c1);
    cols[1][2] = mul_color(g_0069e7e4[0], c2);
    cols[1][3] = u16(c3);
    cols[2][0] = mul_color(g_0069e7e4[1], c0);
    cols[2][1] = mul_color(ms.style2_gb[0], c1);
    cols[2][2] = mul_color(ms.style2_gb[1], c2);
    cols[2][3] = u16(c3);

    // the styles' matrices: scaled to the height, styles 1 and 2 slanted
    const f32 scale = f32(u32(def->height)) * 0.0009765625f;
    Mat4 sm{};
    sm.m[0] = scale;
    sm.m[5] = scale;
    sm.m[10] = 1.0f;
    sm.m[15] = 1.0f;
    Mat4 ms_[3];
    Mat4 tmp;
    render::mat4_mul(&tmp, &sm, m);
    ms_[0] = tmp;
    sm.m[4] = -f32(ms.slant[0]);
    render::mat4_mul(&tmp, &sm, m);
    ms_[1] = tmp;
    sm.m[4] = -f32(ms.slant[1]);
    render::mat4_mul(&tmp, &sm, m);
    ms_[2] = tmp;

    const FlashFont* font = font_of(movie_of(p), def->font);
    const f32 fh = f32(u32(font->height));
    const u16 base = u16(u32(s32(scale * fh)));
    const s16 baseline = s16(base);

    if (u32(s->_2c) & 0xff000000u) {
        const f32 off = fh * (scale * f32(s->_30));
        if (std::fabs(off) > 0.0001f) {
            const u32 sh = s->_2c;
            be<u16> sc[4];
            sc[0] = mul_color((sh >> 16) & 0xff, c0);
            sc[1] = mul_color((sh >> 8) & 0xff, c1);
            sc[2] = mul_color(sh & 0xff, c2);
            sc[3] = mul_color(sh >> 24, c3);
            const s32 saved = t.shown;
            const FlashGlyph* g = o->items.get();
            for (s32 i = 0; i < s32(o->glyphs); ++i, ++g) {
                if (u32(t.active)) {
                    if (limit <= s32(t.shown)) break;
                    t.shown = s32(t.shown) + 1;
                }
                Mat4& gm = ms_[s16(g->style)];
                put_translation(&gm, m, off + f32(s16(g->x)), off + f32(baseline), 0.0f);
                flash_shape_draw(ptr<u8>(u32(g->what)), p, u16(depth), &gm, sc, 1);
            }
            t.shown = saved;
        }
    }

    s32 drawn = 0;
    u16 last_x = 0;
    const FlashGlyph* g = o->items.get();
    const s32 glyphs = o->glyphs;
    for (; drawn < s32(o->glyphs); ++g) {
        if (u32(t.active)) {
            if (limit <= s32(t.shown)) break;
            t.shown = s32(t.shown) + 1;
            last_x = u16(g->x);
        }
        const s16 st = g->style;
        put_translation(&ms_[st], m, f32(s16(g->x)), f32(baseline), 0.0f);
        ++drawn;
        flash_shape_draw(ptr<u8>(u32(g->what)), p, u16(depth), &ms_[st], cols[st], 1);
    }
    const u32 all = drawn == s32(o->glyphs) ? 1 : 0;
    (void)glyphs;
    bool stopped = false;
    if (s32(o->sprites) > 0) {
        const FlashGlyph* e = o->items.get() + s32(o->glyphs);
        for (s32 j = 0; j < s32(o->sprites); ++j, ++e) {
            if (u32(t.active) && !all && s16(last_x) < s16(e->x)) {
                stopped = true;
                break;
            }
            put_translation(&ms_[0], m, f32(s16(e->x)), f32(baseline), 0.0f);
            auto* sp = ptr<FlashSprite>(u32(e->what));
            flash_sprite_update(sp->def.get(), sp, u16(depth), &ms_[0], cx);
        }
    }
    if (!stopped && u32(t.active) == 0) return;
    const u32 still = sdk::stricmp(movie_string(mv, var), t.last.get()) != 0 ? 1 : 0;
    t.active = still;
    if (!still) t.done = all;
}

}  // namespace gowc::engine
