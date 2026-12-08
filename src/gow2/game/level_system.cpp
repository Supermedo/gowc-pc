// SuperMedo God of War Collection PC - decompiled GOW2: the level system's set-up (GOW1: src/gow1/game/level_loader.cpp
// level_system_init 0x374b0). GOW2 keeps its level system at 0x5761f8 in another layout (only the fields the
// set-up touches are named so far). The set-up shows the legal screens first: "R_LglScA" is loaded at once, its
// screens are taken (src/gow2/boot/legal_screens.cpp) and drawn between the pumps of the permanent level
// "R_Perm<language letter>"; then the legal level is dropped, the permanent level activated, the global object
// "GBL_Global" read (its fog colours, sound globals, heaps), and the permanent level's wad lists applied.
#include "engine/platform/movie.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/level_set.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/level_system.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/scream/plugin.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/engine/level_file.h"
#include "gow2/game/level_system2.h"

extern "C" {
extern gowc::u8 g_005761f8[0x638];      // the level system (LevelSystem2, 0x570), then the 0x576758 block (0xd8; ends 0x576830) in one storage so they overlap as on the PS3
extern gowc::u8 g_00543448[0x58];       // +0x40 "R_PermX" (X: the language letter); +0x4c.. three SMPD 0x1e handles
extern gowc::be<gowc::u32> g_00576790;  // the "GBL_Global" object
extern gowc::bep<gowc::engine::SkipMap> g_00578694;   // the handle sets by level (GOW1 0x53b61c)
extern gowc::be<gowc::u32> g_00577518;  // the slot table (GOW1 0x53a6b4)
extern gowc::u8 g_0056b918[0x30];       // the global's colours: +0 a scale, +4 six floats, +0x20 six reds, +0x28 six greens
extern gowc::u8 g_007f0e30[8];          // six blues
}

namespace gowc::engine {
void* find_named2(const char* name, u8* level);   // 0x23301c (src/gow2/engine/named_find.cpp)
void level_note_current2(u8* level, u32 cur);      // 0x2ba9f8 (src/gow2/engine/level_file.cpp)
void instance_prefill_hash2(u32 hash, s32 count);  // 0x24eb04 (src/gow2/engine/instance2.cpp)
void sound_banks_service2();                      // 0x2a90dc (src/gow2/sound/sound_banks.cpp)
}
namespace gowc::snd {
void sound_globals_set(const char* name);          // 0x2a7808 (src/gow2/sound/sound_banks.cpp)
}
namespace gowc::orb {
void handle_sets_init();                           // 0xc3534 (src/engine/orb/handle_sets.cpp)
}
namespace gowc::boot {
void legal_screens_take(u8* level);                // 0xb3a54 (src/gow2/boot/legal_screens.cpp)
void legal_screens_frame();                        // 0xb3910
}

namespace gowc::game {

namespace {

LevelSystem2& L() { return *reinterpret_cast<LevelSystem2*>(g_005761f8); }

u8* raw(void* p) { return static_cast<u8*>(p); }

template <class T> T& at(u8* p, u32 off) { return *reinterpret_cast<T*>(p + off); }

// a self-relative list word: the low 12 bits count its entries, the rest (>> 12) is the offset of the first
// entry from the word itself (0: none)
u8* rel_list(be<u32>* w) {
    const s32 v = s32(u32(*w));
    return v ? reinterpret_cast<u8*>(w) + (v >> 12) : nullptr;
}

}  // namespace

LevelSystem2& level_system2() { return L(); }

// @gow2 00044330  the language's letter ("AFGIJKRSU"; -1: the current language)
char language_letter(s32 lang) {
    if (lang < 0) lang = L().language;
    return "AFGIJKRSU"[lang];
}

// @gow2 000402fc  "R_PermX" with the current language's letter
const char* perm_level_name() {
    g_00543448[0x46] = u8(language_letter(-1));
    return reinterpret_cast<const char*>(g_00543448 + 0x40);
}

// @gow2 000411d4  a heap sized by the permanent level's value `size_var` (and 1/16 more, + 0x300), from the top of Root
mem::Heap* level_named_heap2(const char* size_var, const char* name) {
    mem::heap_push(mem::g_root_heap.get());
    u32 found;
    const u32 bytes = u32(engine::level_find_s(reinterpret_cast<u8*>(L().perm.get()), size_var, &found));
    const u32 size = (((bytes + 0x300) >> 4) + bytes + 0x303) & ~3u;
    void* m = mem::heap_alloc_top(mem::heap_current(), size, 8);
    mem::Heap* h = mem::heap_create(m, size, name, 0, 0);
    mem::heap_pop();
    return h;
}

// @gow2 00040cbc  the permanent level, else the world's innermost current level (GOW1 0x36de8, over GOW2's system)
u8* level_perm_or_innermost2() {
    if (L().perm) return reinterpret_cast<u8*>(L().perm.get());
    engine::ObjClass* w = engine::world_class();
    u8* l = ptr<u8>(w->vt->slot_48(w));
    while (u32(at<be<u32>>(l, 0x50))) l = ptr<u8>(u32(at<be<u32>>(l, 0x50)));
    return l;
}

// @gow2 00072240 @gow2 000721c0  GOW1 slot_table_init 0x6627c with free entries marked 0xc0000000
void slot_table_init2(be<u32>* t) {
    t[1] = 0;
    t[0] = u32(t[0]) & 0xfff;
    for (u32 i = 0; i < 0x200; ++i) t[i * 3 + 2] = ((i + 1) & 0x1fffffff) | 0xc0000000;
}

// @gow2 00072324  GOW1 slot_table_create 0x663cc: the table made once, in the permanent level
void slot_table_create2() {
    if (u32(g_00577518)) return;
    u8* l = level_perm_or_innermost2();
    engine::ObjHdr* h = reinterpret_cast<engine::ObjHdr*>(l + 4);
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
    auto* t = static_cast<be<u32>*>(mem::alloc(0x1808));
    slot_table_init2(t);
    engine::ObjClass* w = engine::world_class();
    g_00577518 = addr_of(t);
    w->vt->slot_44(w);
}

// @gow2 000c3404  the level's handle set (made on first use; GOW1 inlines this in handle_register 0xaf044)
orb::HandleSet* handle_set_for(void* level) {
    be<u32> key;
    key = addr_of(level);
    auto* s = static_cast<orb::HandleSet*>(engine::skipmap_find(g_00578694.get(), &key));
    if (s) return s;
    s = static_cast<orb::HandleSet*>(mem::alloc(sizeof(orb::HandleSet)));
    orb::handle_set_construct(s, level);
    engine::skipmap_insert(g_00578694.get(), &key, s);
    return s;
}

// @gow2 0003ff18  a wad's instance list (+0: {name hash, count}) made up front in the current level
void wad_instances_prefill(u8* wad) {
    LevelSystem2& g = L();
    g.prefilling = 1;
    auto* w = reinterpret_cast<be<u32>*>(wad);
    const s32 n = s32(u32(*w) & 0xfff);
    for (s32 i = 0; i < n; ++i) {
        u8* e = rel_list(w) + i * 8;
        engine::instance_prefill_hash2(u32(at<be<u32>>(e, 0)), s32(u16(at<be<u16>>(e, 4))));
    }
    g.prefilling = 0;
}

// @gow2 0003ffc0  a wad's dyna list (+4: {descriptor hash, count}) reserved for the level's heap (+0x9c), then
// made into pools; the reservations are dropped again
void wad_dyna_prefill(u8* level, u8* wad) {
    const u32 heap = at<be<u32>>(level, 0x9c);
    auto* w = reinterpret_cast<be<u32>*>(wad + 4);
    const s32 n = s32(u32(*w) & 0xfff);
    for (s32 i = 0; i < n; ++i) {
        u8* e = rel_list(w) + i * 8;
        engine::dyna_reserve(u32(at<be<u32>>(e, 0)), heap, s32(u16(at<be<u16>>(e, 4))));
        // (PC test aid: GOWC_ARROWLOG prints each level's "odbArrow" reservation)
        static const bool alog = std::getenv("GOWC_ARROWLOG") != nullptr;
        static const u32 arrow_hash = engine::name_hash("odbArrow", 0);
        if (alog && u32(at<be<u32>>(e, 0)) == arrow_hash)
            std::fprintf(stderr, "[arrow] level %08x (%s) heap %08x reserves %u arrows\n", addr_of(level),
                         ptr<const char>(u32(at<be<u32>>(level, 0x34)) + 0x38), heap, u32(u16(at<be<u16>>(e, 4))));
    }
    engine::dyna_reserves_make(heap);
    engine::dyna_reserves_drop(heap);
}

// @gow2 0004147c  a level's wad object ("WAD_<level>") applied: the world level of that name entered, its dyna
// pools and instances made, the permanent level noted on it, its handle set made
void level_wad_prefill(const char* name) {
    engine::ObjClass* w = engine::world_class();
    // the world's current default level: the top of its level stack (+0x24 entries of 0xc, index +0x44), the
    // entry's link at index +0xd4 (null: none)
    u8* wb = reinterpret_cast<u8*>(w);
    u8* entry = ptr<u8>(u32(at<be<u32>>(wb, 0x24)) + u32(at<be<u32>>(wb, 0x44)) * 0xc);
    const u32 link = at<be<u32>>(ptr<u8>(u32(at<be<u32>>(entry, 0))), u32(at<be<u32>>(wb, 0xd4)) * 4);
    auto* lc = ptr<engine::LevelClass>(link ? link - 4 : 0);
    engine::WorldLevel* wl = engine::level_class_find(lc, name);
    auto* wad = static_cast<u8*>(engine::find_named2(name, nullptr));
    u8* lvl = reinterpret_cast<u8*>(wl);
    {
        engine::ObjHdr* h = reinterpret_cast<engine::ObjHdr*>(lvl + 4);
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->slot_40(c, h);
    }
    if (std::getenv("GOWC_ARROWLOG")) std::fprintf(stderr, "[arrow] %s is level %08x\n", name, addr_of(lvl));   // (PC test aid, k8)
    wad_dyna_prefill(lvl, wad);
    wad_instances_prefill(wad);
    u8* perm = reinterpret_cast<u8*>(L().perm.get());
    if (lvl != perm) engine::level_note_current2(lvl, addr_of(perm));
    handle_set_for(lvl);
    w = engine::world_class();
    w->vt->slot_44(w);
}

// @gow2 0026caac  the global object's six colours (r, g, b as bytes of 0..1 * 255) and six values, and a scale
void global_colors_set(f32 scale, const be<f32>* colors, const be<f32>* values) {
    *reinterpret_cast<be<f32>*>(g_0056b918) = scale;
    const f32 k = 255.0f;
    for (s32 i = 0; i < 6; ++i) {
        const be<f32>* c = colors + i * 4;
        g_0056b918[0x20 + i] = u8(s64(f32(c[0]) * k));
        g_0056b918[0x28 + i] = u8(s64(f32(c[1]) * k));
        g_007f0e30[i] = u8(s64(f32(c[2]) * k));
        reinterpret_cast<be<f32>*>(g_0056b918 + 4)[i] = f32(values[i]);
    }
}

// @gow2 002bf47c  the global object's movie list (data, count) handed to the movie player (src/engine/platform/movie.h
// MoviePlayer +0x614 / +0x618: the movies' subtitle modes)
void global_list_set(u32 data, u32 count) {
    media::g_movie.list_count = count;
    media::g_movie.list = ptr<media::MovieListEntry2>(data);
}

// @gow2 00041d44  the level system: its slot records, the legal screens, the permanent level loaded to the end
// (with a 24 MB "Levels" heap), the global object, the Hero and Upgrade heaps and the permanent wad's lists
void level_system_init2() {
    LevelSystem2& g = L();
    for (auto& p : g.levels) {
        auto* s = static_cast<u8*>(mem::alloc(0x28));
        p = reinterpret_cast<LevelSlot2*>(s);
        s[0] = 0;
        at<be<u32>>(raw(p.get()), 0x14) = 0;
        at<be<u32>>(raw(p.get()), 0x18) = 0;
        at<be<u16>>(raw(p.get()), 0x1c) = 0;
        at<be<s32>>(raw(p.get()), 0x20) = -1;
        at<be<u32>>(raw(p.get()), 0x24) = 0;
    }
    {
        auto* s = static_cast<u8*>(mem::alloc(0x20));
        g.zone = reinterpret_cast<NamedSlot2*>(s);
        s[0] = 0;
        at<be<u32>>(raw(g.zone.get()), 0x14) = 0;
        at<be<u32>>(raw(g.zone.get()), 0x1c) = 0;
    }
    for (auto& p : g.areas) {
        auto* s = static_cast<u8*>(mem::alloc(0x1c));
        p = reinterpret_cast<AreaSlot2*>(s);
        s[0] = 0;
        at<be<u32>>(raw(p.get()), 0x14) = 0;
        at<be<u32>>(raw(p.get()), 0x18) = 0;
    }
    {
        auto* h = static_cast<u8*>(mem::alloc(0xc));
        g.hero = reinterpret_cast<HeroSlot*>(h);
        at<be<u32>>(h, 0) = 0;
        at<be<s32>>(raw(g.hero.get()), 4) = -1;
        at<be<u32>>(raw(g.hero.get()), 8) = 0;
    }
    for (auto& p : g.items) {
        auto* s = static_cast<u8*>(mem::alloc(0x20));
        p = reinterpret_cast<NamedSlot2*>(s);
        at<be<u32>>(s, 0x14) = 0;
        at<be<s32>>(raw(p.get()), 0x18) = -1;
        at<be<u32>>(raw(p.get()), 0x1c) = 0;
    }
    g.count = 0;
    g.current = -1;
    snd::plugin_call5(0x534d5044, 0x1f, 0xffffffffu, 0, 0, 0, 0);   // 'SMPD' function 31 (a nop)

    mem::heap_push(mem::g_root_heap.get());
    void* m = mem::heap_alloc_top(mem::heap_current(), 0x1800300, 8);
    g.levels_heap = mem::heap_create(m, 0x1800300, "Levels", 0, 0);
    mem::heap_pop();

    // the legal screens' level, loaded at once into the Levels heap
    engine::LevelLoader2& ld = engine::level_loader2();
    ld.heap = g.levels_heap.get();
    engine::level_file_start2("R_LglScA", 0x10000210);
    engine::ObjClass* legal = ld.last_level.get();
    {
        engine::ObjClass* w = engine::world_class();
        w->vt->slot_44(w);
    }
    boot::legal_screens_take(reinterpret_cast<u8*>(legal));
    ld.heap = mem::g_root_heap.get();

    // the permanent level, the legal screens shown while it loads
    engine::level_file_start2(perm_level_name(), media::kFileWad);
    while (engine::level_file_pump2()) {
        engine::sound_banks_service2();
        boot::legal_screens_frame();
    }
    level_unload(legal);
    g.perm = ld.last_level.get();
    level_activate(g.perm.get());
    level_materials_ready();

    // the global object
    auto* glob = static_cast<u8*>(engine::find_named2("GBL_Global", nullptr));
    g_00576790 = addr_of(glob);
    be<f32> colors[6 * 4];
    be<f32> values[6];
    for (s32 i = 0; i < 6; ++i) {
        std::memcpy(&colors[i * 4], glob + 0x410 + i * 0x10, 0x10);
        values[i] = f32(at<be<f32>>(glob, 0x470 + i * 4));
    }
    global_colors_set(at<be<f32>>(glob, 0x488), colors, values);
    snd::sound_globals_set("SND_Globals");
    g.hero_heap = level_named_heap2("HERO_HEAP_SIZE", "Hero");
    g.upgrade_heap = level_named_heap2("UPGRADE_HEAP_SIZE", "Upgrade");
    u8* gl = ptr<u8>(u32(g_00576790));
    auto* sounds = reinterpret_cast<be<u32>*>(g_00543448 + 0x4c);
    sounds[0] = u32(snd::plugin_call5(0x534d5044, 0x1e, u32(s32(at<be<s32>>(gl, 0x3f8))), u32(s32(at<be<s32>>(gl, 0x3fc))), 0, 0, 0));
    gl = ptr<u8>(u32(g_00576790));
    sounds[1] = u32(snd::plugin_call5(0x534d5044, 0x1e, u32(s32(at<be<s32>>(gl, 0x400))), u32(s32(at<be<s32>>(gl, 0x404))), 0, 0, 0));
    sounds[2] = u32(snd::plugin_call5(0x534d5044, 0x1e, 0xffffffffu, 0xffffffffu, 0, 0, 0));
    orb::handle_sets_init();
    slot_table_create2();
    level_wad_prefill("WAD_R_Perm");
    gl = ptr<u8>(u32(g_00576790));
    auto* list = reinterpret_cast<be<u32>*>(gl + 0x48c);
    global_list_set(addr_of(rel_list(list)), u32(*list) & 0xfff);
}

}  // namespace gowc::game
