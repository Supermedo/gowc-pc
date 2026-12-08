// SuperMedo God of War Collection PC - decompiled GOW1: the Flash instance's small operations the game code
// calls (extra sprites for the button prompts, play head control, font scales, the view drop) and a few
// player helpers left between the decompiled flash units. The player itself is
// engine/flash_*.cpp.
#include <cstring>

#include "gow1/engine/flash_movie.h"
#include "gow1/engine/flash_player.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
s32 label_frame(const char* label, FlashSprite* s);   // 0x1741c8 engine/flash_actions.cpp
}

namespace gowc::flash {

using namespace engine;

namespace {

// a display object's table as engine/flash_display.cpp lays it out (0 destructor, 1 deleting, 2 is-sprite)
struct FlashObjVt {
    void (*dtor)(FlashObj* o);
    void (*destroy)(FlashObj* o);
    u32 (*is_sprite)(FlashObj* o);
};

// 0x1741c8 label_frame lives in engine/flash_actions.cpp (declared at the top of this file)

FlashFont* fonts(FlashPlayer* p) { return reinterpret_cast<FlashFont*>(p->movie->p2.get()); }
const char* font_name(FlashPlayer* p, const FlashFont* f) {
    return ptr<const char>(addr_of(p->movie->p10.get()) + u32(*reinterpret_cast<const be<u16>*>(f->_04)));
}

}  // namespace

// @gow1 00173e78 @gow2-twin 00269184  push a word (value type 9) on the action stack
void stack_push_word(FlashStack* st, u32 word) {
    st->e[s32(st->count)].type = 9;
    st->e[s32(st->count)].off = u16(u32(st->top));
    st->count = s32(st->count) + 1;
    *reinterpret_cast<be<u32>*>(st->data + u32(st->top)) = word;
    st->top = u32(st->top) + 4;
}

// @gow1 0017407c @gow2-twin 00269494  (an empty function, no callers)
void flash_nop() {}

// 0x1773a4 utf8_char moved to src/engine/engine/flash_values.cpp (GOW2's edit text layout calls it)

// @gow1 001775c8  the named font's big-shape threshold set from a scale (scale squared / 0x20000)
void font_set_scale(FlashPlayer* p, const char* name, f32 scale) {
    const u32 n = p->movie->n2;
    FlashFont* f = fonts(p);
    for (u32 i = 0; i < n; ++i, ++f) {
        if (std::strcmp(name, font_name(p, f)) == 0) {
            f->big_min = scale * scale * 7.62939453125e-06f;
            return;
        }
    }
}

// @gow1 00177690  the named font's big-shape threshold (0: no such font)
f32 font_big_min(FlashPlayer* p, const char* name) {
    const u32 n = p->movie->n2;
    FlashFont* f = fonts(p);
    for (u32 i = 0; i < n; ++i, ++f)
        if (std::strcmp(name, font_name(p, f)) == 0) return f->big_min;
    return 0.0f;
}

// @gow1 0017b198
void inst_set_cf4(FlashInst* f, u32 v) { f->player->_cf4 = v; }
// @gow1 0017b1a4  1: the root sprite wraps to frame 0 at its end
void inst_set_loop(FlashInst* f, u32 v) { f->player->_cf8 = v; }
// @gow1 0017b1b0  the root sprite's frame (-1: no root yet)
s32 inst_frame(FlashInst* f) {
    FlashSprite* root = f->player->root.get();
    return root ? s32(root->frame) : -1;
}

// @gow1 0017b1d4  the root sprite to `frame` (ignored when negative), then playing (play != 0, by its
// magnitude) or stopped
void inst_goto(FlashInst* f, s32 frame, s32 play) {
    FlashSprite* root = f->player->root.get();
    if (!root) return;
    const s32 mag = play < 0 ? s32(0u - u32(play)) : play;
    if (frame < 0) return;
    root->next = frame;
    f->player->root->cmd = 0x81u + (u32(mag - 1) >> 31);
}

// @gow1 001813b8  the same to a frame label
void inst_goto_label(FlashInst* f, const char* label, s32 play) {
    FlashSprite* root = f->player->root.get();
    if (!root) return;
    inst_goto(f, label_frame(label, root), play);
}

// @gow1 0017b90c @gow2-twin 00270e70  remove one of the instance's extra sprites (1: it was one)
u32 inst_remove_sprite(FlashInst* f, FlashSprite* s) {
    for (int i = 0; i < 4; ++i) {
        if (f->objs[i].get() == s) {
            static_cast<const FlashObjVt*>(s->vt.get())->dtor(s);
            flash_free(s);
            f->objs[i] = nullptr;
            return 1;
        }
    }
    return 0;
}

// @gow1 0018116c  an instance of the movie's exported sprite `name` in a free extra slot (null: no free slot
// or no such sprite)
FlashSprite* inst_add_sprite(FlashInst* f, const char* name) {
    for (int i = 0; i < 4; ++i) {
        if (f->objs[i]) continue;
        auto* def = reinterpret_cast<const FlashSpriteDef*>(flash_sprite_find(f->player.get(), name));
        if (!def) return nullptr;
        FlashSprite* s = flash_sprite_new(nullptr, nullptr, def, f->player.get());
        f->objs[i] = s;
        return s;
    }
    return nullptr;
}

// @gow1 00181340 @gow2-open 002767a8 @gow2-open 002767f8
void inst_set_font_scale(FlashInst* f, const char* name, f32 scale) { font_set_scale(f->player.get(), name, scale); }
// @gow1 00181368 @gow2-open 002767d0
f32 inst_font_big_min(FlashInst* f, const char* name) { return font_big_min(f->player.get(), name); }

// @gow1 00180a74  the player's view freed (the next update makes a new one)
void inst_drop_view(FlashInst* f) {
    FlashPlayer* p = f->player.get();
    if (p->view) {
        mem::free(p->view.get());
        p = f->player.get();
    }
    p->view = nullptr;
}

// @gow1 00181e44  record type 200: the instance named at +8 started
FlashInst* record_start(u8* rec) { return flash_inst_start(reinterpret_cast<const char*>(rec + 8)); }

}  // namespace gowc::flash
