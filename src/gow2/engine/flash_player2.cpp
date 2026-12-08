// SuperMedo God of War Collection PC - decompiled GOW2: the flash player's lookups and the movie start (GOW1
// src/gow1/engine/flash_player.cpp). GOW2's player keeps its movie at +0xc50, its variable sources at +0xc60 and its
// model at +0xc64 (GOW1 +0xce0 / +0xce4); its movie (FLP) tables: +4 the characters (kind, index), +8 the buttons
// (8 bytes: names +0, count +6), +0x1c the sprites (0x18 bytes), +0x20 the root sprite, +0x2c the strings, +0x38 the
// character count. A sprite: its frames at +0, their count at +0xa; a frame: its placements at +0, their count at +6;
// a placement (10 bytes): its character +2, its name +8 (0xffff: none).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/core/ps2clock.h"
#include "gow1/engine/c13_part.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/flash_player2.h"
#include "gowc/arena.h"

extern "C" {
extern gowc::be<gowc::u32> g_007eec70[];   // +4.. the child slots by class (GOW1 g_child_slot)
extern gowc::u8 g_007f0e38[0x3c];          // the flash state (flp_load2.cpp): +0x24 the flash parts' class 8 array
}

namespace gowc::engine {

namespace {
u32 w32(u32 a) { return *ptr<be<u32>>(a); }
u16 h16(u32 a) { return *ptr<be<u16>>(a); }
}  // namespace

// @gow2 00276290  a sprite placed by name in one of `sprite`'s frames (its sprite definition, character kind 7); with
// no sprite: in the root, else in any sprite definition (first found)
u32 flash_sprite_find2(u32 player, const char* name, u32 sprite) {
    if (!sprite) {
        if (const u32 s = flash_sprite_find2(player, name, w32(w32(player + 0xc50) + 0x20))) return s;
        for (u32 i = 0; i < w32(w32(player + 0xc50) + 0x38); ++i) {
            const u32 m = w32(player + 0xc50);
            const u32 ch = w32(m + 4) + 4 * i;
            if (h16(ch) != 7) continue;
            if (const u32 s = flash_sprite_find2(player, name, w32(m + 0x1c) + 0x18 * h16(ch + 2))) return s;
        }
        return 0;
    }
    const u16 frames = h16(sprite + 0xa);
    for (u16 f = 0; f != frames; ++f) {
        const u32 frame = w32(sprite) + 8 * f;
        const u16 n = h16(frame + 6);
        for (u16 i = 0; i != n; ++i) {
            const u32 place = w32(frame) + 10 * i;
            const u16 name_off = h16(place + 8);
            if (name_off == 0xffff) continue;
            const u32 m = w32(player + 0xc50);
            const u32 s = name_off + w32(m + 0x2c);
            if (!s || std::strcmp(ptr<const char>(s), name) != 0) continue;
            const u32 ch = w32(m + 4) + 4 * h16(place + 2);
            if (h16(ch) == 7) return w32(m + 0x1c) + 0x18 * h16(ch + 2);
        }
    }
    return 0;
}

// @gow2 00276538  GOW1 flash_button_find 0x180d74: the first button (character kind 1) placed in the named sprite
// that has a resolved name
u32 flash_button_find2(u32 player, const char* sprite_name) {
    const u32 sprite = flash_sprite_find2(player, sprite_name, 0);
    if (!sprite) return 0;
    const u16 frames = h16(sprite + 0xa);
    for (u16 f = 0; f != frames; ++f) {
        const u32 frame = w32(sprite) + 8 * f;
        const u16 n = h16(frame + 6);
        if (!n) continue;
        const u32 m = w32(player + 0xc50);
        for (u16 i = 0; i != n; ++i) {
            const u32 ch = w32(m + 4) + 4 * h16(w32(frame) + 10 * i + 2);
            if (h16(ch) != 1) continue;
            const u32 button = w32(m + 8) + 8 * h16(ch + 2);
            const u16 names = h16(button + 6);
            for (u16 k = 0; k != names; ++k)
                if (w32(w32(button) + 8 * k + 4)) return button;
        }
    }
    return 0;
}

// @gow2 00269978  GOW1 flash_player_set_source 0x174524: src added at the front of the list (+0xc60) under `prefix`;
// null: the source named `prefix` unlinked
void flash_player_set_source2(u32 player, const char* prefix, u32 src) {
    auto& head = *ptr<be<u32>>(player + 0xc60);
    if (src) {
        *ptr<be<u32>>(src + 4) = addr_of(prefix);
        *ptr<be<u32>>(src + 8) = u32(std::strlen(prefix));
        *ptr<be<u32>>(src + 0xc) = 0u;
        *ptr<be<u32>>(src + 0x10) = u32(head);
        head = src;
        return;
    }
    u32 prev = 0;
    for (u32 s = head; s; prev = s, s = w32(s + 0x10)) {
        if (std::strcmp(ptr<const char>(w32(s + 4)), prefix) != 0) continue;
        if (prev) *ptr<be<u32>>(prev + 0x10) = w32(s + 0x10);
        else head = w32(s + 0x10);
        return;
    }
}

// @gow2 002767f8  GOW1 flash_inst_set_source 0x181390
void flash_inst_set_source2(u32 inst, const char* prefix, u32 src) { flash_player_set_source2(w32(inst + 0xdc), prefix, src); }

// @gow2 002773a0  GOW1 flash_inst_start 0x181c9c: the named instance's movie "FLP_<name past its 2 letters>" (GOW1:
// "FLP_<name>"; the instances are "go<name>") started on it: a new flash
// instance drawn on the instance's first model (its class 15 child), activated (0: no such instance or movie)
u32 flash_inst_start2(const char* name) {
    char buf[64];
    std::strcpy(buf, name);
    auto* inst_def = static_cast<u8*>(find_named(buf));
    if (!inst_def) return 0;
    std::sprintf(buf, "FLP_%s", name + 2);   // GOW2: the movie is named without the instance's "go" prefix
    auto* movie = static_cast<u8*>(find_named(buf));
    if (!movie) return 0;
    ObjClass* ic = obj_class_by_index(h16(addr_of(inst_def) + 2));
    const u32 inst = addr_of(ic->vt->create(ic, reinterpret_cast<const ObjDef*>(inst_def)));
    const u32 link = w32(inst + 0xb8 + 4 * u32(g_007eec70[1 + 15]));
    const u32 model = link ? link - 0x14 : 0;
    ObjClass* mc = obj_class_by_index(h16(addr_of(movie) + 2));
    ObjHdr* f = mc->vt->create(mc, reinterpret_cast<const ObjDef*>(movie));
    *ptr<be<u32>>(w32(addr_of(f) + 0xdc) + 0xc64) = model;
    ObjClass* fc = obj_class_by_index(h16(addr_of(f) + 2));
    fc->vt->activate(fc, f);
    return addr_of(f);
}

// @gow2 002772b0  GOW1 flash_inst_stop 0x181e50 (near: GOW2's model owner is at +0x18): the model's instance
// destroyed, the flash instance deactivated and destroyed
void flash_inst_stop2(u32 f) {
    if (!f) return;
    const u32 owner = w32(w32(w32(f + 0xdc) + 0xc64) + 0x18);
    ObjClass* oc = obj_class_by_index(h16(owner + 2));
    oc->vt->destroy(oc, ptr<ObjHdr>(owner));
    ObjClass* fc = obj_class_by_index(h16(f + 2));
    fc->vt->deactivate(fc, ptr<ObjHdr>(f));
    fc = obj_class_by_index(h16(f + 2));
    fc->vt->destroy(fc, ptr<ObjHdr>(f));
}

// @gow2 0027095c @gow2 002780a8  (GOW1 flash_inst_construct 0x182db0's player part) the player: its matrix identity, the colour
// transform 1, the movie `def`, no root / actions / sources / model / view, frame and start -1, the pads clear
void flash_player_init2(FlashPlayer2* p, const ObjDef* def) {
    for (u32 i = 0; i < 16; ++i) p->m0.m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
    for (auto& c : p->cx) c = 0x100;
    p->movie = reinterpret_cast<u8*>(const_cast<ObjDef*>(def));
    p->root = nullptr;
    p->actions = nullptr;
    p->actions_tail = nullptr;
    p->sources = nullptr;
    p->model = nullptr;
    p->view = nullptr;
    p->start_ms = 0;
    p->_c70 = 0;
    p->_c74 = 0;
    p->same_frame = 0;
    p->redraw = 0;
    p->frame = -1;
    p->_cb8 = 2;
    p->start = -1;
    p->_cb4 = 0;
    p->ticks = 0;
    for (auto* w : {&p->pad[0], &p->pad[1], &p->pressed0, &p->released0, &p->pressed1, &p->released1}) *w = 0;
}

// @gow2 00277af8 @gow2 00277c7c  GOW1 flash_inst_construct 0x182db0: the render part (class 8 array 0x7f0e5c, mask 0x40000000),
// +0xd4 4, a 0xcbc-byte player, the start clock (as GOW1's: 512-cycle units carried past 32 bits, / 0x24a), no
// extra sprites
void flash_inst_construct2(FlashInst* f, const ObjDef* def) {
    c13_part_base(reinterpret_cast<C13Part*>(f), def, g_007f0e38 + 0x24);
    c13_part_mask(reinterpret_cast<C13Part*>(f), 0x40000000u);
    f->sounds = 4;
    auto* p = static_cast<FlashPlayer2*>(mem::heap_alloc(mem::heap_current(), 0xcbc, 0x10));
    flash_player_init2(p, def);
    f->player = reinterpret_cast<FlashPlayer*>(p);
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& c = ps2clock::g_clock;
    if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
    c.counters.a = t;
    p->start_ms = u32((u64(t) + u64(c.total_a)) / 0x24a);
    for (auto& o : f->objs) o = nullptr;
}

// @gow2 00277c1c  GOW1 flash_inst_make 0x183080 (the flash server's alloc)
ObjHdr* flash_inst_make2(ObjClass*, const ObjDef* def) {
    auto* f = static_cast<FlashInst*>(mem::heap_alloc(mem::heap_current(), 0xf0, 0x10));
    flash_inst_construct2(f, def);
    return f;
}

// @gow2 00270d88 @gow2 00270dfc  (GOW1 does this inside flash_inst_release 0x182024) the player's root sprite destroyed and freed
void flash_player_release2(FlashPlayer2* p) {
    if (void* r = p->root.get()) {
        vcall<void>(r, 0);
        flash_free2(p->root.get());
    }
}

// @gow2 00276c70 @gow2 00276d6c  GOW1 flash_inst_release 0x182024 (GOW2 frees no view): the player's root destroyed, the player
// freed, the instance's four display objects (+0xe0) destroyed, the instance detached
void flash_inst_release2(u32 f) {
    flash_player_release2(ptr<FlashPlayer2>(w32(f + 0xdc)));
    mem::free(ptr<void>(w32(f + 0xdc)));
    for (u32 i = 0; i < 4; ++i) {
        if (const u32 d = w32(f + 0xe0 + 4 * i)) {
            vcall<void>(ptr<void>(d), 0);
            flash_free2(ptr<void>(w32(f + 0xe0 + 4 * i)));
        }
    }
    obj_detach(ptr<Obj>(f));
}

// @gow2 00276d28  GOW1 flash_inst_free 0x182124 (the flash server's free slot)
void flash_inst_free2(ObjClass*, ObjHdr* o) {
    if (!o) return;
    flash_inst_release2(addr_of(o));
    mem::free(o);
}

// @gow2 002708b8  a flash instance's player (+0xdc) gets +0xc74 = v
void flash_inst_set_c74_2(u32 inst, u32 v) { *ptr<be<u32>>(w32(inst + 0xdc) + 0xc74) = v; }

// @gow2 00277548  record type 0x11: the flash movie named by the record (its name past the 8-byte header) started
// on its instance, its player's +0xc74 set
void flash_record_load2(void* record, void*) {
    if (const u32 f = flash_inst_start2(static_cast<const char*>(record) + 8)) flash_inst_set_c74_2(f, 1);
}

}  // namespace gowc::engine
