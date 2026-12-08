// SuperMedo God of War Collection PC - decompiled GOW1: the level system (0x539770, level_system.h): its
// setup with the permanent level R_Perm, the level file loader object (0x5c bytes, at +0x458) and its record
// type 500 (the level's name table).
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "gow1/game/level_system.h"
#include "gow1/game/game_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/engine/record_types.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/collision.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/vfs/tweak_template.h"

extern "C" {
extern gowc::be<gowc::u32> g_00478298;            // HERO_HEAP_SIZE override (0x1f5000)
extern gowc::bep<gowc::engine::SkipMap> g_0053b61c;
extern gowc::bep<void> g_0053a6b4;
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561e5c;
extern gowc::be<gowc::u32> g_006d03ec;             // every class paused
extern gowc::bep<void> g_00563984;                 // the collision world
}

namespace gowc::boot {
void loading_frame();   // 0xa2298 (legal_screen.cpp)
}

namespace gowc::orb { void handle_sets_init(); }

namespace gowc::game {

void wad_info_prefill(vfs::TemplateInstance* wad);   // 0xde264

using engine::LevelFile;

LevelSystem g_level_system;   // @gow1 00539770

// @gow1 00036a3c
u32 level_named_heap(const char* size_var, u32 count, const char* name) {
    u32 found = 0;
    s32 bytes = engine::level_find_s(reinterpret_cast<u8*>(g_level_system.perm.get()), size_var, &found);
    (void)found;
    if (size_var[0] == 'H') bytes = s32(u32(g_00478298));
    const u32 size = u32(bytes) * count + 0x300;
    mem::heap_push(mem::g_root_heap.get());
    void* m = mem::heap_alloc_top(mem::heap_current(), size, 8);
    mem::Heap* h = mem::heap_create(m, size, name, 0x40);
    mem::heap_pop();
    return addr_of(h);
}

// @gow1 00036de8
u8* level_perm_or_innermost() {
    u8* l = reinterpret_cast<u8*>(g_level_system.perm.get());
    if (l) return l;
    engine::ObjClass* world = g_006cffd0[27].get();
    l = gowc::ptr<u8>(world->vt->slot_48(world));
    while (u32(*reinterpret_cast<be<u32>*>(l + 0x50))) {
        l = gowc::ptr<u8>(u32(*reinterpret_cast<be<u32>*>(l + 0x50)));
    }
    return l;
}

// @gow1 000662fc @gow1 0006627c
void slot_table_init(be<u32>* t) {
    t[1] = 0;
    t[0] = u32(t[0]) & 0xfff;
    for (u32 i = 0; i < 0x200; ++i) t[i * 3 + 2] = ((i + 1) & 0x1fffffff) | 0x80000000;
}

// @gow1 000663cc
void slot_table_create() {
    if (g_0053a6b4) return;
    u8* l = level_perm_or_innermost();
    engine::ObjHdr* h = reinterpret_cast<engine::ObjHdr*>(l + 4);
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
    auto* t = static_cast<be<u32>*>(mem::alloc(0x1808));
    slot_table_init(t);
    g_0053a6b4 = t;
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 000364b0  record 500, a level's neighbours (24-byte names, up to four): kept in the loading slot as
// their names and their "R_" resource names
void level_neighbours_record(void* record, void* payload) {
    LevelSlot* s = g_level_system.levels[s32(g_level_system.current)].get();
    const u32 count = u32(*reinterpret_cast<const be<u32>*>(static_cast<u8*>(record) + 4)) / 24;
    const char* name = static_cast<const char*>(payload);
    for (u32 i = 0; i < 4; ++i) {
        if (i < count) {
            std::strcpy(s->names_b[i], name);
            std::sprintf(s->names_a[i], "R_%s", name);
            name += 0x18;
        } else {
            s->names_b[i][0] = 0;
            s->names_a[i][0] = 0;
        }
    }
}

// @gow1 000369e4
void level_loader_init() {
    auto* l = static_cast<LevelFile*>(mem::alloc(0x5c));
    engine::level_file_construct(l);
    g_level_system.loader = l;
    engine::record_type_add(500, level_neighbours_record);
}

// @gow1 000373d0  WadInfo "R_Perm" into the world's instance cache; notes the permanent level when not already
void level_perm_wad_prefill(u8* level) {
    auto* wl = reinterpret_cast<engine::WorldLevel*>(level);
    engine::ObjClass* c = engine::obj_class_of(&wl->hdr);
    c->vt->slot_40(c, &wl->hdr);
    wad_info_prefill(vfs::template_find_named(g_00561e5c.get(), "R_Perm"));
    u8* perm = reinterpret_cast<u8*>(g_level_system.perm.get());
    if (level != perm) engine::world_level_note_current(wl, addr_of(perm));
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// level_activate: src/engine/game/level_helpers.cpp

void visited_level_enter(engine::ObjClass* level);   // behaviours.cpp 0xddb1c

// @gow1 00037960  a level slot's level entered: its materials, its world level, its WadInfo, its context object
// (CXT_default, made once and activated), its collision; then the world's level told
void level_slot_enter(s32 slot) {
    level_materials_ready();
    LevelSlot* s = g_level_system.levels[slot].get();
    auto* wl = reinterpret_cast<engine::WorldLevel*>(s->level.get());
    const char* name = wl->def->name + 4;   // past the record's "WAD_"
    engine::world_level_enter(wl);
    engine::ObjClass* lc = engine::obj_class_of(&s->level->hdr);
    lc->vt->slot_40(lc, &s->level->hdr);
    engine::SkipNode* cached = wl->instances.head.get();   // the instance cache empty: the WadInfo's prefill
    if (!cached || !cached->next[0]) {
        if (vfs::TemplateInstance* wad = vfs::template_find_named(g_00561e5c.get(), name)) wad_info_prefill(wad);
    }
    visited_level_enter(s->level.get());
    void* frame = engine::current_frame();
    if (engine::frame_has(frame, "CXT_default")) {
        if (!s->_60) {
            auto* def = ptr<engine::ObjDef>(engine::frame_get(engine::current_frame(), "CXT_default"));
            engine::ObjClass* c = g_006cffd0[engine::obj_class(def->id)].get();
            engine::ObjHdr* h = c->vt->create(c, def);
            s->_60 = h ? reinterpret_cast<engine::ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
        }
        engine::ObjClass* ctx = s->_60.get();
        if (!(u16(ctx->hdr.state) & engine::kObjStateActive)) {
            engine::ObjClass* c = engine::obj_class_of(&ctx->hdr);
            c->vt->activate(c, &ctx->hdr);
        }
    }
    engine::level_entered_notify(g_00563984.get(), s->level.get());
    game_level_movie_start(g_game_statics.game.get(), name);
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 0003701c  a level slot's level left: its movie stopped and its context object (CXT_default)
// deactivated when it is active
void level_slot_leave(s32 slot) {
    LevelSlot* s = g_level_system.levels[slot].get();
    auto* wl = reinterpret_cast<engine::WorldLevel*>(s->level.get());
    game_level_movie_stop(g_game_statics.game.get(), wl->def->name + 4);
    engine::ObjClass* ctx = s->_60.get();
    if (!ctx || !(u16(ctx->hdr.state) & engine::kObjStateActive)) return;
    engine::ObjClass* c = engine::obj_class_of(&ctx->hdr);
    c->vt->deactivate(c, &ctx->hdr);
}

// @gow1 000398c0  the shell entered: level slot 0's level told, the menu events reset, the shell movie
// restarted; with `buttons` its memory card buttons found; then the world told
void level_shell_enter(u32 buttons) {
    engine::ObjClass* level = g_level_system.levels[0]->level.get();
    engine::ObjClass* c = engine::obj_class_of(&level->hdr);
    c->vt->slot_40(c, &level->hdr);
    game_events_reset(g_game_statics.game.get());
    game_shell_movie_stop();
    game_shell_movie_start();
    if (buttons) game_memory_card_buttons_find(g_game_statics.game.get(), "Shell");
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
}

// @gow1 00037d4c  a level slot's level activated and entered (with every class paused, they run for it)
void level_slot_activate(s32 slot) {
    engine::ObjClass* level = g_level_system.levels[slot]->level.get();
    if (u16(level->hdr.state) & engine::kObjStateActive) return;
    engine::ObjClass* c0 = g_006cffd0[0].get();
    if (!u32(g_006d03ec)) {
        level_activate(level);
        level_slot_enter(slot);
        return;
    }
    c0->vt->resume_all(c0);
    level_activate(level);
    level_slot_enter(slot);
    c0->vt->pause_all(c0);
}

// level_materials_ready: src/engine/game/level_helpers.cpp

// @gow1 000374b0  the level system: its slot records, then the permanent level "R_Perm" loaded to the end,
// then the "Levels" heap (16 MB + 0x300) and the Hero, Slots and Upgrade heaps
void level_system_init() {
    LevelSystem& g = g_level_system;
    for (int i = 0; i < 2; ++i) {
        auto* p = static_cast<LevelSlot*>(mem::alloc(0x6c));
        g.levels[i] = p;
        p->name[0] = 0;
        for (int k = 0; k < 4; ++k) {
            p->names_a[k][0] = 0;
            p->names_b[k][0] = 0;
        }
        p->level = nullptr;
        p->_60 = nullptr;
        p->arg = -1;
        p->flags = 0;
    }
    auto* hero = static_cast<HeroSlot*>(mem::alloc(0xc));
    g.hero = hero;
    hero->level = nullptr;
    hero->index = -1;
    hero->flags = 0;
    for (int i = 0; i < 4; ++i) {
        auto* r = static_cast<AreaSlot*>(mem::alloc(0x14));
        g.areas[i] = r;
        r->name[0] = 0;
        r->level = nullptr;
        r->flags = 0;
    }
    for (int i = 0; i < 6; ++i) {
        auto* s = static_cast<ItemSlot*>(mem::alloc(0xc));
        g.items[i] = s;
        s->level = nullptr;
        s->number = 0xffff;
        s->_06 = 0xffff;
        s->flags = 0;
    }

    engine::g_types.ready = 1;
    engine::g_types.heap = mem::g_root_heap.get();
    g.current = -1;
    g.count = 0;
    LevelFile* loader = g.loader.get();
    engine::level_file_start(loader, "R_Perm", media::kFileWad);
    while (engine::level_file_pump(loader)) {
        engine::sound_banks_service();
        boot::loading_frame();
    }
    level_activate(loader->last_level.get());
    level_materials_ready();
    g.perm = g.loader->last_level.get();   // the permanent level

    mem::heap_push(mem::g_root_heap.get());
    void* m = mem::heap_alloc_top(mem::heap_current(), 0x1000300, 8);
    g.levels_heap = mem::heap_create(m, 0x1000300, "Levels", 0x40);
    mem::heap_pop();
    g.hero_heap = ptr<mem::Heap>(level_named_heap("HERO_HEAP_SIZE", 1, "Hero"));
    g.slots_heap = ptr<mem::Heap>(level_named_heap("SLOT_HEAP_SIZE", 4, "Slots"));
    g.upgrade_heap = ptr<mem::Heap>(level_named_heap("UPGRADE_HEAP_SIZE", 1, "Upgrade"));
    orb::handle_sets_init();   // 0xaf234 (src/engine/orb/handle_sets.cpp)
    slot_table_create();
    level_perm_wad_prefill(reinterpret_cast<u8*>(g.perm.get()));
    g.first_load = 1;
}

}  // namespace gowc::game
