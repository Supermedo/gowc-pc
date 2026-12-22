// SuperMedo God of War Collection PC - decompiled GOW2: the level system's command queue frame (0x4227c, GOW1
// game::level_queue_frame 0x37e48 in src/gow1/game/level_queue.cpp). As in GOW1 one command runs at a time and a
// load pumps the level file a slice per frame, but GOW2 has 26 commands over its own slots (level_system2.h): two
// level slots with sixteen area slots, a zone slot, the hero, six item slots (the save point in [0]), the shell, and
// two plain calls. An activation waits one frame (the `wait` counter) before the old level's leftovers go.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/engine/coll_fields.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/ring_buffer.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/scream/plugin.h"
#include "gow2/engine/level_file.h"
#include "gow2/game/level_system2.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_005761f8[0x638];       // +0x53c: the materials' bitfield offsets are known
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
// the materials' bitfield offsets (GOW1 g_coll_material_flags.. 0x539c3c)
extern gowc::be<gowc::u32> g_00576838, g_0057683c, g_00576840, g_00576844, g_0057685c, g_00576848, g_0057684c,
    g_00576850, g_00576854;
// not decompiled yet (GOW2): the hero level set-up's
extern gowc::u8 g_00543448[0x58];        // +0: the level name the game waits for; +0x4c.. three SMPD 0x1e handles
extern gowc::be<gowc::u32> g_00577e94;   // cleared with the wait (GOW1 0x53b118)
extern gowc::be<gowc::u32> g_00577968;   // the player (+4 its actor)
extern gowc::be<gowc::u32> g_005761f4;   // the game object (game_init.cpp)
extern gowc::be<gowc::u32> g_0058b930;   // the music player
extern gowc::u8 g_005753f8[0xd90];       // the game object's prompt block: +0 three alternative levels, +0xc their names
extern gowc::be<gowc::u32> g_00576834;   // set: a level's neighbours come from the game's three level links
extern gowc::be<gowc::u32> g_00577e5c;   // ... unless this is set too
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block: +0x3ec / +0x3f0 the level heap sizes by name
// not decompiled yet (GOW2)
#ifdef _WIN32
extern "C++" { extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
#else
#include <execinfo.h>
extern "C++" {
static inline unsigned short RtlCaptureStackBackTrace(unsigned long, unsigned long max_n, void** bt, unsigned long*) {
    int n = ::backtrace(bt, int(max_n));
    return n > 0 ? static_cast<unsigned short>(n) : 0;
}
#endif
extern gowc::be<gowc::f32> g_00575268;   // the script time (n1 test aid logs)

namespace gowc::game { void script_level_release2(gowc::engine::ObjClass* level); } }   // 0x22af0 (script_frame2.cpp)
extern "C++" { namespace gowc::game { void level_queue_cancel_drop2(); } }   // 0x3e128 (below)
extern "C++" { namespace gowc::game { void game_script_groups_destroy2(); } }   // 0x3f2c0 (vslots_b173.cpp)
extern gowc::u8 g_0058c6d0[0x4e4];                   // the visited levels (script_vars.cpp)
extern gowc::be<gowc::u32> g_008223e4;   // set: the classes run paused (GOW1 0x6d03ec)
extern "C++" { namespace gowc::engine { gowc::u32 anim_player_relink2(gowc::u8* anim, const gowc::u8* level); } }   // 0x20eed0 (class3_track2.cpp)
}

namespace gowc::engine {
void level_note_current2(u8* level, u32 cur);   // 0x2ba9f8 (level_file.cpp)
void level_current_clear2(u8* level);           // 0x2baab4 (level_file.cpp)
}  // namespace gowc::engine

namespace gowc::engine {
u32 anim_player_uses_heap2(u8* anim, const u8* level);   // 0x20ef88 (class3_track2.cpp)
}
namespace gowc::game {
void player_unfreeze2();   // 0x13fd84 (detach_scripts2.cpp)
void script_player_drop2();   // 0x20f6c (script_spawn2.cpp): the hero's script entity dropped, one frame before its level goes
void level_page_stop2(s32 slot);   // 0x40e88 (below)
void hero_level_gone2(engine::ObjClass* level);   // 0x8c304 (hero_stats2.cpp)
void actor_sleep_tree2(u8* a);   // 0x65c4c (creature2.cpp)
void game_memory_card_buttons_find2(u32 game, const char* name);   // 0x3377c (game_flow2.cpp)
u32 game_level_movie_start2(u32 game, const char* level);   // 0x33f08 (game_flow2.cpp)
}
namespace gowc::engine {
bool named_exists2(const char* name, u8* level);   // 0x232fd0 (named_find.cpp)
void* find_named2(const char* name, u8* level);    // 0x23301c
void instance_cache_prefill_named2(const char* name, s32 count);   // 0x24eb9c (instance2.cpp)
struct WorldLevel2;
void world_level_enter2(WorldLevel2* l);           // 0x2bc2e0 (world_level2.cpp)
void level_record_objects_make2(ObjClass* l);       // 0x2539f0 (world_level2.cpp)
}  // namespace gowc::engine
namespace gowc::render {
void level_unloaded_nop(engine::ObjClass* level);   // draw_system.cpp 0x23fb98
}

namespace gowc::boot { void legal_screens_finish2(); }   // 0xb39cc (src/gow2/boot/legal_screens.cpp)

namespace gowc::game {
void hero_reset2(u8* p);                // 0x8c3f4 the hero reset (hero_stats2.cpp)
void hero_items_frame2(u32 player);     // 0x8d340 the player's frame step (hero_stats2.cpp)
void level_handles_release2(u8* level);   // 0xc38b4 a level's effect handles released (hero_stats2.cpp)
char language_letter(s32 lang);           // 0x44330 (level_system.cpp)
void game_level_movie_stop2(u32 game, const char* name);   // 0x33914 (game_object2.cpp)
void game_state_reset2(void* gv);         // 0x32838 (game_object2.cpp)
const char* shell_level_name2();          // 0x401b0
}  // namespace gowc::game

namespace gowc::engine { void world_level_empty2(ObjClass* c); }   // 0x2bbf34 (world_level2.cpp): a level kept loaded
namespace gowc::game {
void follow_cam_level_gone_any2(engine::ObjClass* level);   // 0x59e98 (follow_cam2.cpp)
void enemy_ai_level_gone2(engine::ObjClass* level);         // 0x46ec8 (enemy1_2.cpp)
void reactive_level_gone2(engine::ObjClass* level);         // 0x98878 (reactive2.cpp)
void music_level_gone2(u32 player, engine::ObjClass* level);   // 0xccd58 (music2.cpp)
void grapple_points_level_gone2(engine::ObjClass* level);   // 0x110250 (game_systems2.cpp)
void hermes_list_level_gone2(engine::ObjClass* level);      // 0x112fa8 (game_systems2.cpp)
void shields_level_gone2(engine::ObjClass* level);          // 0x1361fc (shield2.cpp)
}  // namespace gowc::game

namespace gowc::game {
void player_state_restore2(const u8* src);   // 0x95224 (hero_stats2.cpp)
void visited_level_enter2(engine::ObjClass* level);   // 0xf7584 (below)
void record_read2(u8* rec, u8* slot);   // 0xf6c88 (records_save2.cpp)
s32 checkpoint_load2(const char* name, s32 step);   // 0xcb14c (save_stream2.cpp)
void anim_ctl_reset2(u8* ac);   // 0xcf5a4 (creature2.cpp)
void hit_volumes_clear2(u8* hv);   // 0xe56a0 (creature2.cpp)

void game_set_savept_level2(u32 game, engine::ObjClass* level);   // 0x2f668 (game_object2.cpp)

namespace {

using engine::ObjClass;
using engine::ObjHdr;

constexpr u32 kSmpd = 0x534d5044;   // 'SMPD'
constexpr s32 kArgKeepLoaded = 4;

LevelSystem2& L() { return level_system2(); }
engine::LevelLoader2& loader() { return engine::level_loader2(); }

be<u32>* sounds() { return reinterpret_cast<be<u32>*>(g_00543448 + 0x4c); }   // [0] hero, [1] items, [2] levels

// the command at the head taken off the queue; its index
s32 take() {
    LevelSystem2& g = L();
    const s32 i = g.head;
    g.head = i + 1;
    if (s32(g.head) > 0x1f) g.head = 0;
    g.count = s32(g.count) - 1;
    return i;
}

LevelSlot2* level_slot() { return L().levels[s32(L().current)].get(); }
AreaSlot2* area_slot() { return L().areas[s32(L().current)].get(); }
NamedSlot2* item_slot() { return L().items[s32(L().current)].get(); }

void world_slot_44() {
    ObjClass* w = engine::world_class();
    w->vt->slot_44(w);
}

// the manager of a level's own object (its header) entered / told (slot 0x40)
void level_slot_40(ObjClass* level) {
    ObjClass* m = engine::obj_class_of(&level->hdr);
    m->vt->slot_40(m, &level->hdr);
}

void level_slot_clear(LevelSlot2* s) {
    s->flags = 0;
    s->name[0] = 0;
    s->level = nullptr;
    s->_18 = 0;
}

void area_slot_clear(AreaSlot2* s) {
    s->flags = 0;
    s->name[0] = 0;
    s->level = nullptr;
}

// 0x8228a8 / 0x8228a4: the heap the next level goes in, and whether it is the second slot
void loads_into(mem::Heap* heap, u32 second) {
    loader().heap = heap;
    loader().ready = second;
}

u32 second_slot(s32 slot) { return slot != 0 ? 1u : 0u; }

struct LeaveCallback {
    bfn<void(u32 arg)> fn;   // 0x00
    be<u32> arg;             // 0x04
};
struct LeaveRing {
    bep<LeaveRing> next, prev;     // 0x00
    bep<LeaveCallback> callback;   // 0x08
};

// a level's leave ring (+0xa4): every callback run, then the links freed
void leave_ring_run(ObjClass* level) {
    auto* ring = reinterpret_cast<LeaveRing*>(reinterpret_cast<u8*>(level) + 0xa4);
    for (LeaveRing* n = ring->next.get(); n != ring; n = n->next.get()) n->callback->fn(n->callback->arg);
    for (LeaveRing* n = ring->next.get(); n != ring;) {
        LeaveRing* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    ring->prev = ring;
    ring->next = ring;
}

u32 player_actor() { return *ptr<be<u32>>(u32(g_00577968) + 4); }
u8* actor_anim_owner(u32 actor) { return engine::vcall<u8*>(ptr<void>(actor), 13); }
u32 anim_of(u8* o) { return *reinterpret_cast<be<u32>*>(o + 0x90); }

// true: the player still plays animations out of `level`; it is told to let go and the command waits
bool player_holds(ObjClass* level) {
    if (u32(g_00577968) == 0) return false;
    const u32 actor = player_actor();
    if (engine::anim_player_uses_heap2(ptr<u8>(anim_of(actor_anim_owner(actor))), reinterpret_cast<const u8*>(level)) == 0) return false;
    hero_reset2(ptr<u8>(u32(g_00577968)));
    return true;
}

// the player's actor lets go of an item / level it uses
void actor_let_go(u32 actor) {
    hit_volumes_clear2(ptr<u8>(u32(*ptr<be<u32>>(actor + 0x1c0))));
    anim_ctl_reset2(actor_anim_owner(actor));
}

void tell(s32 slot, s32 arg) {
    if (L().on_level) L().on_level(slot, arg);
}

}  // namespace

// @gow2 0003df88  the area slot of a level slot's i-th area: slot 0 counts up from 0, slot 1 down from 15
s32 area_index2(s32 slot, s32 i) { return slot != 0 ? 0xf - i : i; }

namespace {
be<u32>& gword(u32 game, u32 off) { return *ptr<be<u32>>(game + off); }
be<u32>& link_block(u32 i) { return reinterpret_cast<be<u32>*>(g_005753f8)[i]; }
}  // namespace

// @gow2 0002f9c8  how many of the game object's three level links are set (+0x2b8 / +0x2c8 / +0x2d8 a level and
// +0x2c4 / +0x2d4 / +0x2e4 a nonzero value)
s32 game_level_links_count2(u32 game) {
    s32 n = 0;
    for (u32 k = 0; k < 3; ++k)
        if (u32(gword(game, 0x2b8 + k * 0x10)) != 0 && s32(u32(gword(game, 0x2c4 + k * 0x10))) != 0) ++n;
    return n;
}

// @gow2 0002fa3c  the n-th set level link: its name (0x575404 + 4k) returned, the level (the alternative one at
// 0x5753f8 + 4k when the value is negative) put in *level and the link's number in *kind when asked; 0 when there
// is none (the third link is only taken as the first one left)
u32 game_level_link2(u32 game, s32 n, be<u32>* level, be<u32>* kind) {
    for (u32 k = 0; k < 3; ++k) {
        const u32 lv = gword(game, 0x2b8 + k * 0x10);
        const s32 value = s32(u32(gword(game, 0x2c4 + k * 0x10)));
        if (k == 2) {
            if (lv == 0 || value == 0 || n != 0) return 0;
        } else if (lv == 0 || value == 0) {
            continue;
        } else if (n-- != 0) {
            continue;
        }
        if (level) *level = value < 0 ? u32(link_block(k)) : lv;
        if (kind) *kind = k;
        return link_block(3 + k);
    }
    return 0;
}

// @gow2 0003fc3c  record 0x12 (GOW1 record 500 0x364b0), a level's neighbours: the current level slot's area slots
// named "R_<name>" (24-byte names), their count kept at the slot's +0x1c. With 0x576834 set (and 0x577e5c clear)
// the names come from the game's level links instead, each once; "Cerbus00" brings "Cerpup00" and "Priest10"
// brings "Orders10" with it.
// @lib gow2 00372ad8 strcpy
// @lib gow2 00373190 stricmp
void level_neighbours_record2(void* record, void* payload) {
    LevelSystem2& g = level_system2();
    LevelSlot2* slot = g.levels[s32(g.current)].get();
    auto put = [&](s32 i, const char* name) {
        char* n = g.areas[area_index2(s32(g.current), i)]->name;
        n[2] = 0;
        n[0] = 'R';
        n[1] = '_';
        std::strcpy(n + 2, name);
    };
    if (u32(g_00576834) == 0 || u32(g_00577e5c) != 0) {
        const u32 count = u32(*reinterpret_cast<const be<u32>*>(static_cast<u8*>(record) + 4)) / 24;
        slot->area_count = u16(count);
        const char* name = static_cast<const char*>(payload);
        for (s32 i = 0; s32(u16(slot->area_count)) > i; ++i) {
            put(i, name);
            name += 0x18;
        }
        return;
    }
    const u32 game = g_005761f4;
    const s32 links = game_level_links_count2(game);
    s32 n = 0;
    for (s32 j = 0; j < links; ++j) {
        const char* name = ptr<const char>(game_level_link2(u32(g_005761f4), j, nullptr, nullptr));
        for (;;) {
            bool known = false;
            for (s32 i = 0; i < n; ++i) {
                if (sdk::stricmp(name, g.areas[area_index2(s32(g.current), i)]->name + 2) == 0) {
                    known = true;
                    break;
                }
            }
            if (known) break;
            put(n, name);
            ++n;
            if (sdk::stricmp(name, "Cerbus00") == 0) name = "Cerpup00";
            else if (sdk::stricmp(name, "Priest10") == 0) name = "Orders10";
            else break;
        }
    }
    slot->area_count = u16(n);
}

void wad_instances_prefill(u8* wad);           // 0x3ff18 (level_system.cpp)
void wad_dyna_prefill(u8* level, u8* wad);      // 0x3ffc0

// @gow2 00041084  GOW1 level_bind_coll_fields 0x13e948's offsets part: once, the default level's material bitfields'
// offsets (bitfield0..3, MaterialFX, PartType, WallHangTimer, Damage, AIDamage); again while bitfield0 has none
void level_bitfields_bind2() {
    auto& done = *reinterpret_cast<be<u32>*>(g_005761f8 + 0x53c);
    if (u32(done)) return;
    void* level = ptr<void>(u32(g_006b9ce8));
    g_00576838 = engine::level_bitfield_offset(level, "bitfield0");
    g_0057683c = engine::level_bitfield_offset(level, "bitfield1");
    g_00576840 = engine::level_bitfield_offset(level, "bitfield2");
    g_00576844 = engine::level_bitfield_offset(level, "bitfield3");
    g_0057685c = engine::level_bitfield_offset(level, "MaterialFX");
    g_00576848 = engine::level_bitfield_offset(level, "PartType");
    g_0057684c = engine::level_bitfield_offset(level, "WallHangTimer");
    g_00576850 = engine::level_bitfield_offset(level, "Damage");
    g_00576854 = engine::level_bitfield_offset(level, "AIDamage");
    if (u32(g_00576838)) done = 1u;
}

// @gow2 0004182c  GOW1 level_slot_enter 0x37960: a level slot's level entered. GOW2 first enters its area slots'
// levels, prefills from "WAD_<name>" (a named object, not a WadInfo template), keeps its context object
// (CXT_default) at the slot's +0x18, and at the end starts the game's "go<name>" page.
// @lib gow2 00376e44 memset
void level_slot_enter2(s32 slot) {
    level_materials_ready();
    LevelSystem2& g = level_system2();
    LevelSlot2* s = g.levels[slot].get();
    const char* name = ptr<const char>(u32(*ptr<be<u32>>(addr_of(s->level.get()) + 0x34)) + 0x38);   // its def's
    // (PC test aid, GOWC_HEAPLOG=1) the level's own heap (+0x9c) before and after its objects are made (issue #89)
    static const bool hlog = std::getenv("GOWC_HEAPLOG") != nullptr;
    auto heap_note = [&](const char* when) {
        auto* h = ptr<mem::Heap>(u32(*ptr<be<u32>>(addr_of(s->level.get()) + 0x9c)));
        if (hlog && addr_of(h))
            std::fprintf(stderr, "[heap] %s %s: '%s' %u free, %u in one piece\n", when, name, h->name,
                         mem::heap_free_bytes(h, nullptr), mem::heap_largest_free(h, 4));
        for (s32 k = 0; hlog && k < 2; ++k) {   // both level slots' heaps
            LevelSlot2* o = g.levels[k].get();
            if (!o || !o->level || !(u32(o->flags) & kSlot2Loaded)) continue;
            auto* oh = ptr<mem::Heap>(u32(*ptr<be<u32>>(addr_of(o->level.get()) + 0x9c)));
            if (addr_of(oh)) std::fprintf(stderr, "[heap]   slot %d '%s' %u free\n", k, oh->name, mem::heap_free_bytes(oh, nullptr));
        }
    };
    heap_note("enter");
    for (s32 i = 0; s32(u16(g.levels[slot]->area_count)) > i; ++i)
        engine::world_level_enter2(reinterpret_cast<engine::WorldLevel2*>(g.areas[area_index2(slot, i)]->level.get()));
    engine::world_level_enter2(reinterpret_cast<engine::WorldLevel2*>(s->level.get()));
    ObjClass* lc = engine::obj_class_of(&s->level->hdr);
    lc->vt->slot_40(lc, &s->level->hdr);
    const u32 cached = *ptr<be<u32>>(addr_of(s->level.get()) + 0x1d0);   // the instance cache's head
    if (!cached || !u32(*ptr<be<u32>>(cached + 0xc))) {
        char wad_name[0x40];
        std::snprintf(wad_name, sizeof wad_name, "WAD_%s", name);
        if (engine::named_exists2(wad_name, nullptr)) {
            if (auto* wad = static_cast<u8*>(engine::find_named2(wad_name, nullptr))) {
                wad_dyna_prefill(reinterpret_cast<u8*>(s->level.get()), wad);
                wad_instances_prefill(wad);
            }
        }
    }
    visited_level_enter2(s->level.get());
    if (engine::frame_has(engine::current_frame(), "CXT_default")) {
        if (!u32(s->_18)) {
            auto* def = ptr<engine::ObjDef>(engine::frame_get(engine::current_frame(), "CXT_default"));
            ObjClass* c = engine::obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(def) + 2)));
            ObjHdr* h = c->vt->create(c, def);
            s->_18 = h ? addr_of(h) - 4 : 0u;
        }
        auto* ctx = ptr<ObjClass>(u32(s->_18));
        if (!(u16(ctx->hdr.state) & engine::kObjStateActive)) {
            ObjClass* c = engine::obj_class_of(&ctx->hdr);
            c->vt->activate(c, &ctx->hdr);
        }
    }
    engine::level_record_objects_make2(s->level.get());
    char page[0x40];
    page[0] = 'g';
    page[1] = 'o';
    page[2] = 0;
    std::memset(page + 3, 0, 0x3d);
    std::strcpy(page + 2, name);
    game_level_movie_start2(u32(g_005761f4), page);
    ObjClass* world = engine::obj_class_by_index(22);
    world->vt->slot_44(world);
    level_bitfields_bind2();
    heap_note("entered");
}

// @gow2 00041c48  GOW1 level_slot_activate 0x37d4c: a level slot's level activated and entered (with the classes
// paused, class 0 resumed around it)
void level_slot_activate2(s32 slot) {
    ObjClass* level = level_system2().levels[slot]->level.get();
    if (u16(level->hdr.state) & engine::kObjStateActive) return;
    ObjClass* c0 = engine::obj_class_by_index(0);
    if (!u32(g_008223e4)) {
        level_activate(level);
        level_slot_enter2(slot);
        return;
    }
    c0->vt->resume_all(c0);
    level_activate(level);
    level_slot_enter2(slot);
    c0->vt->pause_all(c0);
}

// a self-relative table word of the GBL_Global block: the low 12 bits a count, the rest (arithmetic >> 12) the
// offset of the table from the word itself (0: none)
namespace {
u32 gbl_table(u32 word_addr) {
    const s32 w = s32(u32(*ptr<be<u32>>(word_addr)));
    return w != 0 ? u32((w >> 12) + s32(word_addr)) : 0u;
}
}  // namespace

// @gow2 000443ec  a level's index in the GBL_Global block's level table (+0x3ec: name_hash(name, the cased hash of
// "WAD_") of each), -1 when it is not there; the hash goes to *hash_out when asked
s32 gbl_level_index2(const char* name, be<u32>* hash_out) {
    const u32 word = u32(g_00576790) + 0x3ec;
    const u32 table = gbl_table(word);
    const u32 count = u32(*ptr<be<u32>>(word)) & 0xfff;
    const u32 h = engine::name_hash(name, engine::name_hash_cased("WAD_", 0));
    if (hash_out) *hash_out = h;
    for (u32 i = 0; i < count; ++i)
        if (u32(*ptr<be<u32>>(table + i * 4)) == h) return s32(i);
    return -1;
}

// @gow2 0004490c  the GBL_Global block's word for level i (+0x3f4, one per level), -1 when there is none
s32 gbl_level_word2(s32 i) {
    if (i < 0) return -1;
    const u32 word = u32(g_00576790) + 0x3f4;
    if (!u32(*ptr<be<u32>>(word))) return -1;
    const u32 table = gbl_table(word);
    if (!table) return -1;
    return s32(u32(*ptr<be<u32>>(table + u32(i) * 4)));
}

// @gow2 000f7584  a level entered: its visited record (GOW1 visited_level_enter). Two records (+0x3ec, +0x468:
// level at +0x78, entry at +0x70) and 0x32 entries of 0x14 bytes from +4 (the level's name hash, its GBL word,
// the record's data), the count at +0
void visited_level_enter2(engine::ObjClass* level) {
    u8* b = g_0058c6d0;
    auto rec_level = [&](u32 off) { return u32(*reinterpret_cast<be<u32>*>(b + off + 0x78)); };
    const u32 lv = u32(addr_of(level));
    if (lv == rec_level(0x3ec)) return;
    u32 rec = 0x3ec;
    if (rec_level(0x3ec)) {
        if (lv == rec_level(0x468)) return;
        rec = 0x468;
    }
    const char* name = ptr<char>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(level) + 0x34))) + 0x38;
    be<u32> hash;
    const s32 idx = gbl_level_index2(name, &hash);
    s32 i = 0;
    for (; i < 0x32; ++i) {
        u8* e = b + i * 0x14;
        const u32 w = *reinterpret_cast<be<u32>*>(e + 4);
        if (w == 0) {
            auto* count = reinterpret_cast<be<u32>*>(b);
            *count = u32(*count) + 1;
            *reinterpret_cast<be<u32>*>(e + 4) = u32(hash);
            *reinterpret_cast<be<s32>*>(e + 8) = gbl_level_word2(idx);
            break;
        }
        if (w == u32(hash)) {
            record_read2(b + rec, e + 0xc);
            break;
        }
    }
    *reinterpret_cast<be<u32>*>(b + rec + 0x78) = lv;
    *reinterpret_cast<be<u16>*>(b + rec + 0x70) = u16(i);
}

// @gow2 0003ee64  a level load starts: a level the GBL_Global block lists gets its heap size from there (+0x3f0,
// one word per level) as the loader's next heap size
void level_size_hint2(const char* name) {
    const s32 i = gbl_level_index2(name, nullptr);
    if (i < 0) return;
    const u32 sizes = gbl_table(u32(g_00576790) + 0x3f0);
    const u32 size = *ptr<be<u32>>(sizes + u32(i) * 4);
    loader()._21c = 0;
    loader().next_size = size;
}

// @gow2 0003f298  the level file pumped one slice (true while loading)
bool level_pump2() { return engine::level_file_pump2(); }

// @gow2 0003f478  GOW1 level_slot_wait_done 0x35438 over GOW2's wait name: the slot that started is the level the
// game waited for: the wait is over
void level_slot_wait_done2(const char* slot_name) {
    char* wait = reinterpret_cast<char*>(g_00543448);
    if (sdk::stricmp(wait, slot_name) == 0) {
        wait[0] = 0;
        g_00577e94 = 0;
    }
}

// @gow2 0003eee0  GOW1 level_post 0x35be0: a command queued at the back, or (an area unloaded or loaded, a level
// started) at the front
void level_post2(u32 kind, s32 slot, s32 arg, const char* name) {
    LevelSystem2& l = level_system2();
    if (std::getenv("GOWC_LVLLOG")) {   // (n1 test aid: every level command posted, and who posted it)
        std::fprintf(stderr, "[lvlq] post kind %u slot %d arg %d name %s at %.2f\n", kind, slot, arg, name ? name : "-", f32(g_00575268));
        if (std::getenv("GOWC_LVLQBT")) {
            void* bt[10];
            const unsigned short n = RtlCaptureStackBackTrace(0, 10, bt, nullptr);
            std::fprintf(stderr, "[lvlq] bt");
            for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
            std::fprintf(stderr, "\n");
        }
    }
    s32 at;
    if (kind - kLvl2UnloadArea <= 1 || kind == kLvl2Start) {
        l.count = s32(l.count) + 1;
        if (s32(l.head) <= 0) l.head = 0x20;
        l.head = s32(l.head) - 1;
        at = l.head;
    } else {
        at = l._048;
        l.count = s32(l.count) + 1;
        l._048 = at + 1;
        if (at + 1 > 0x1f) l._048 = 0;
    }
    LevelCommand& c = l.queue[at];
    c.kind = u16(kind);
    c.slot = u16(slot);
    c.arg = arg;
    if (name) {
        std::strncpy(c.name, name, 0x17);
        c.name[0x17] = 0;
    } else {
        c.name[0] = 0;
    }
}

// @gow2 00040964  (GOW1 level_item_load 0x35d6c's place) item slot `slot` asked to load the level `name` with argument
// `arg`: unless a request is pending already (flag 1), a loaded level is unloaded first (0xf), then the load (0x10)
// queued; the slot pending, the name kept in the slot
void level_item_load2(const char* name, s32 slot, s32 arg) {
    LevelSystem2& l = level_system2();
    const u32 flags = l.items[slot]->flags;
    if (flags & kSlot2Pending) return;
    if (flags & kSlot2Loading) level_post2(kLvl2UnloadItem, slot, 0, nullptr);
    level_post2(kLvl2LoadItem, slot, arg, nullptr);
    l.items[slot]->flags = u32(l.items[slot]->flags) | kSlot2Pending;
    std::strcpy(l.items[slot]->name, name);   // @lib gow2 00372ad8 strcpy
}

// @gow2 0003dfcc  GOW1 level_queue_drop 0x351d4: the queued commands of kinds a, b or c dropped (the later ones move
// up)
void level_queue_drop2(s32 a, s32 b, s32 c) {
    LevelSystem2& l = level_system2();
    const s32 n = l.count;
    s32 pos = l.head;
    s32 removed = 0;
    if (n > 0) {
        s32 tail = l._048;
        for (s32 i = 0; i < n;) {
            const s32 kind = u16(l.queue[pos].kind);
            if (kind != a && kind != b && kind != c) {
                pos = (pos + 1) % 32;
                ++i;
                continue;
            }
            ++removed;
            const s32 old_tail = tail;
            if (pos != tail) {
                s32 j = pos;
                s32 next;
                do {
                    next = (j + 1) % 32;
                    l.queue[j] = l.queue[next];
                    j = next;
                } while (next != tail);
            }
            tail = tail - 1;
            ++i;
            if (tail < 0) tail = old_tail + 0x1f;
        }
        l._048 = tail;
    }
    l.count = n - removed;
}

void wad_dyna_prefill(u8* level, u8* wad);   // 0x3ffc0 (level_system.cpp)
void level_slot_hero_anims2(s32 slot, s32 kind);   // 0x3e708 (below)
void hero_spawn2();                          // 0x27118 (script_spawn2.cpp)
void zone_level_anims2(u32 on);                       // 0x3e370 (below)
void player_entity_thaw2(const char* name);  // 0x2c110 (script_spawn2.cpp)

// @gow2 00040548  (posted by hero_load2 once R_Hero is in) the hero level's set-up: noted at +0x490 while it runs;
// the "WAD_<name>" object of the world's "WAD_R_Hero" level gets its dyna pools; the hero spawned and its entity
// thawed; with `restore` the saved hero state (+0x498) put back; then the loading level slots and the zone get their
// hero hooks (level_slot_hero_anims2 with 13, 0x3e370)
void hero_level_ready2(u32 restore) {
    LevelSystem2& g = level_system2();
    g.hero_restore = restore;
    u8* wb = reinterpret_cast<u8*>(engine::world_class());
    u8* entry = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(wb + 0x24)) + u32(*reinterpret_cast<be<u32>*>(wb + 0x44)) * 0xc);
    const u32 lk = *ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(entry)) + u32(*reinterpret_cast<be<u32>*>(wb + 0xd4)) * 4);
    engine::WorldLevel* wl = engine::level_class_find(ptr<engine::LevelClass>(lk ? lk - 4 : 0), "WAD_R_Hero");
    u8* lvl = reinterpret_cast<u8*>(wl);
    char name[0x40];
    std::sprintf(name, "WAD_%s", ptr<const char>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x34)) + 0x38));
    if (engine::named_exists2(name, lvl)) {
        if (auto* wad = static_cast<u8*>(engine::find_named2(name, lvl))) wad_dyna_prefill(lvl, wad);
    }
    hero_spawn2();
    player_entity_thaw2(nullptr);
    if (restore) player_state_restore2(g.hero_saved);
    if (u32(g.levels[0]->flags) & kSlot2Loading) level_slot_hero_anims2(0, 0xd);
    if (u32(g.levels[1]->flags) & kSlot2Loading) level_slot_hero_anims2(1, 0xd);
    if (u32(g.zone->flags) & kSlot2Loading) zone_level_anims2(1);
    g.hero_restore = 0;
}

// @gow2 00040dd0  hero `n` wanted (R_Hero<n>): unless it is the one asked for last, the queued hero loads dropped,
// the hero unloaded (when its slot is loading), loaded, and 0x40548 called once it is in
void hero_load2(s32 n) {
    be<s32>& last = *reinterpret_cast<be<s32>*>(g_00543448 + 0x48);
    if (s32(last) == n) return;
    level_queue_drop2(kLvl2LoadHero, kLvl2UnloadHero, 0);
    if (u32(level_system2().hero->flags) & kSlot2Loading) level_post2(kLvl2UnloadHero, 0, 0, nullptr);
    level_post2(kLvl2LoadHero, 0, n, nullptr);
    level_post2(kLvl2Call, 0, s32(u32(bfn<void(u32)>(hero_level_ready2).addr)), nullptr);
    last = n;
}

// @gow2 0003e1e4  an item level's animation groups tied to (on) or cut from the hero's animation record `anim`: every
// class-3 object of sub-type 1 the level loaded (its ring +0x1bc, world_level_obj_add2) whose +8 is `hash` is linked
// into that record's chain for its index (+0xc) once, or taken off it (as class3_level_end2 / anim_group_unlink2)
void level_anim_groups_bind2(u32 on, ObjClass* item, ObjClass* hero, u32 hash, const char* anim) {
    auto word = [](u32 a) -> be<u32>& { return *ptr<be<u32>>(a); };
    const u32 head = word(addr_of(item) + 0x1bc);
    if (head == 0) return;
    for (u32 n = word(head); n != head; n = word(n)) {
        const u32 g = word(n + 8);
        if (g == 0 || u32(word(g + 8)) != hash) continue;
        const u32 record = engine::level_find(reinterpret_cast<u8*>(hero), anim);
        const u32 node = g + 0xc;
        const u32 off = node - record;
        u32 at = record + u32(word(node)) * 4 + 0x18;
        if (on != 0) {
            const u32 first = word(at);
            if (off == first) continue;
            word(node + 0x30) = first;
            word(at) = off;
            word(node + 8) = u32(word(node + 8)) | 0x100000u;
            continue;
        }
        for (u32 v = word(at); v != 0; v = word(at)) {
            if (v == off) {
                word(at) = u32(word(node + 0x30));
                break;
            }
            at = record + v + 0x30;
        }
    }
}

namespace {
// one animation group record `group` (its node at +0xc: +0 the chain index, +8 flags, +0x30 the next link) tied into
// (on) or cut from the chain of the animation record `record` for its index (record + 0x18 + 4 * index); links are
// offsets from `record` (as level_anim_groups_bind2)
void anim_group_tie(u32 group, u32 record, bool on) {
    auto word = [](u32 a) -> be<u32>& { return *ptr<be<u32>>(a); };
    const u32 node = group + 0xc;
    const u32 off = node - record;
    u32 at = record + u32(word(node)) * 4 + 0x18;
    if (on) {
        const u32 first = word(at);
        if (off == first) return;
        word(node + 0x30) = first;
        word(at) = off;
        word(node + 8) = u32(word(node + 8)) | 0x100000u;
        return;
    }
    for (u32 v = word(at); v != 0; v = word(at)) {
        if (v == off) {
            word(at) = u32(word(node + 0x30));
            return;
        }
        at = record + v + 0x30;
    }
}

// "ANM_hero_<name>" of `level` tied to / cut from the hero level's "ANM_hero" record
void hero_anim_tie(ObjClass* level, const char* name, bool on) {
    char buf[0x48];
    std::sprintf(buf, "ANM_hero_%s", name);   // @lib gow2 00373638 sprintf
    const u32 group = engine::level_find(reinterpret_cast<u8*>(level), buf);
    if (group == 0) return;
    std::strcpy(buf, "ANM_hero");
    const u32 record = engine::level_find(reinterpret_cast<u8*>(level_system2().hero_level.get()), buf);
    if (record == 0) return;
    anim_group_tie(group, record, on);
}
}  // namespace

// @gow2 0003e708  a level slot's animation groups tied to the hero (kind != 1) or cut from it (kind 1, the slot
// going): the slot level's "ANM_hero_<slot>" into the hero's "ANM_hero" record, its HERO class-3 groups
// (level_anim_groups_bind2), then for every area that has a level: unless kind is 13 (the hero just loaded), the slot
// level's "ANM_<area>_<slot>" into the area level's "ANM_<area>" record, and the area level's "ANM_hero_<area>" into
// the hero's record. (Area names are read from +2 of the area slot's name.)
void level_slot_hero_anims2(s32 slot, s32 kind) {
    LevelSystem2& g = level_system2();
    LevelSlot2* ls = g.levels[slot].get();
    hero_anim_tie(ls->level.get(), ls->name, kind != 1);
    const bool on = kind != 1;
    level_anim_groups_bind2(on, ls->level.get(), g.hero_level.get(), engine::name_hash("HERO", 0), "ANM_hero");
    for (s32 i = 0; i < s32(u16(ls->area_count)); ++i) {
        AreaSlot2* area = g.areas[area_index2(slot, i)].get();
        if (area->level.get() == nullptr) continue;
        const char* an = area->name + 2;
        if (kind != 0xd) {
            char buf[0x48];
            std::sprintf(buf, "ANM_%s_%s", an, ls->name);   // @lib gow2 00373638 sprintf
            const u32 group = engine::level_find(reinterpret_cast<u8*>(ls->level.get()), buf);
            if (group != 0) {
                std::sprintf(buf, "ANM_%s", an);
                const u32 record = engine::level_find(reinterpret_cast<u8*>(area->level.get()), buf);
                if (record != 0) anim_group_tie(group, record, on);
            }
        }
        hero_anim_tie(area->level.get(), an, on);
    }
}

// @gow2 0003e370  the zone level's animation groups tied to (on) or cut from the hero and the loaded levels: its
// HERO class-3 groups (level_anim_groups_bind2), then for each level slot with a level, that level's
// "ANM_<zone>_<slot>" and every one of its areas' "ANM_<zone>_<area>" into the zone level's "ANM_<zone>" record.
// (The zone's and areas' names are read from +2.) Checked against the asm.
void zone_level_anims2(u32 on) {
    LevelSystem2& g = level_system2();
    NamedSlot2* z = g.zone.get();
    level_anim_groups_bind2(on, z->level.get(), g.hero_level.get(), engine::name_hash("HERO", 0), "ANM_hero");
    const char* zn = z->name + 2;
    // `group` into the zone's record (looked up again each time, as the PS3)
    auto tie = [&](ObjClass* level, const char* name) {
        char buf[0x40];
        std::sprintf(buf, "ANM_%s_%s", zn, name);   // @lib gow2 00373638 sprintf
        const u32 group = engine::level_find(reinterpret_cast<u8*>(level), buf);
        if (group == 0) return;
        std::sprintf(buf, "ANM_%s", zn);
        const u32 record = engine::level_find(reinterpret_cast<u8*>(g.zone->level.get()), buf);
        if (record != 0) anim_group_tie(group, record, on != 0);
    };
    for (s32 slot = 0; slot < 2; ++slot) {
        LevelSlot2* ls = g.levels[slot].get();
        if (ls->level.get() == nullptr) continue;
        tie(ls->level.get(), ls->name);
        for (s32 i = 0; i < s32(u16(ls->area_count)); ++i) {
            AreaSlot2* area = g.areas[area_index2(slot, i)].get();
            if (area->level.get() != nullptr) tie(area->level.get(), area->name + 2);
        }
    }
}

// @gow2 0003f018  a level slot's areas: on, the slot started (kLvl2Start) and every area of it loaded by its name;
// off, every area unloaded and the slot's area count cleared
void level_slot_areas2(s32 slot, u32 on) {
    LevelSystem2& g = level_system2();
    if (on != 0) level_post2(kLvl2Start, slot, 0, nullptr);
    LevelSlot2* ls = g.levels[slot].get();
    for (s32 i = 0; i < s32(u16(ls->area_count)); ++i) {
        const s32 a = area_index2(slot, i);
        if (on != 0) level_post2(kLvl2LoadArea, a, 0, g.areas[a]->name);
        else level_post2(kLvl2UnloadArea, a, 0, nullptr);
    }
    if (on == 0) ls->area_count = u16(on);
}

// @gow2 000416c0  a level slot made free: the first one loaded but not kept (flag 2 without 8), else the third word
// (the PS3 reads +0x45c as a slot then); its level unloaded and the slot cleared (+0x24, the name, +0x14, +0x18).
// Checked against the asm.
void level_slot_free2() {
    LevelSystem2& g = level_system2();
    u32 i = 2;
    for (u32 k = 0; k < 2; ++k) {
        const u32 f = g.levels[k]->flags;
        if ((f & 2) && !(f & 8)) {
            i = k;
            break;
        }
    }
    auto* sl = reinterpret_cast<LevelSlot2*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(
        reinterpret_cast<u8*>(&g) + 0x454 + (i & 3) * 4))));
    level_unload(sl->level.get());
    sl->flags = 0u;
    sl->name[0] = 0;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(sl) + 0x14) = 0u;
    sl->_18 = 0u;
}

// @gow2 00041770  a level slot dropped: each of its areas' levels emptied in place (kept loaded), a slot made free
// (0x416c0), then its areas switched off. Checked against the asm.
void level_slot_drop2(s32 slot) {
    LevelSystem2& g = level_system2();
    for (s32 j = 0; j < s32(u16(g.levels[slot]->area_count)); ++j) {
        if (engine::ObjClass* l = g.areas[area_index2(slot, j)]->level.get()) engine::world_level_empty2(l);
    }
    level_slot_free2();
    level_slot_areas2(slot, 0);
}

// @gow2 0003ec1c  a level slot's level gets its areas' levels as its "current" ones (cleared first); with no areas,
// the permanent level
void level_slot_note_areas2(s32 slot) {
    LevelSystem2& g = level_system2();
    LevelSlot2* ls = g.levels[slot].get();
    engine::level_current_clear2(reinterpret_cast<u8*>(ls->level.get()));
    s32 i = 0;
    while (i < s32(u16(ls->area_count))) {
        const s32 a = area_index2(slot, i);
        ++i;
        engine::level_note_current2(reinterpret_cast<u8*>(ls->level.get()), addr_of(g.areas[a]->level.get()));
    }
    if (i == 0) engine::level_note_current2(reinterpret_cast<u8*>(ls->level.get()), addr_of(g.perm.get()));
}

// @gow2 0003ee20  (GOW1 level_slot_keep 0x35b0c) a level slot's level kept loaded: +0x18 cleared, the level emptied
// in place (0x2bbf34)
void level_slot_keep2(s32 slot) {
    LevelSlot2* s = L().levels[slot].get();
    s->_18 = 0u;
    engine::world_level_empty2(s->level.get());
}

// @gow2 0003e128  a cancelled load's queue drop: level_queue_drop2(10, 9, 0x12). Checked against the asm.
void level_queue_cancel_drop2() { level_queue_drop2(10, 9, 0x12); }

// @gow2 0004227c  the level queue's frame: the running command's step, or the next command started
void level_queue_frame2() {
    LevelSystem2& g = L();
    if (u32(g.paused) != 0) return;
    const s32 head = g.head;   // (command 20 uses the entry taken, read before the step)
    if (u32(g.command) == 0) {
        if (s32(g.count) == 0) return;
        g.command = u32(g.queue[head].kind);
        if (std::getenv("GOWC_LVLLOG"))
            std::fprintf(stderr, "[lvlq] run kind %u slot %u arg %d name %s at %.2f\n", u32(g.command), u32(u16(g.queue[head].slot)), s32(g.queue[head].arg),
                         g.queue[head].name, f32(g_00575268));
    }
    if (u32(g.command) > kLvl2Tell) return;
    switch (u32(g.command)) {
    case kLvl2Activate: {
        g.current = s32(u16(g.queue[head].slot));
        if ((u32(level_slot()->flags) & kSlot2Loading) && u32(g_00577968) != 0) {
            const u32 actor = player_actor();
            if (gowc::engine::anim_player_relink2(gowc::ptr<gowc::u8>(anim_of(actor_anim_owner(actor))), reinterpret_cast<const gowc::u8*>(level_slot()->level.get())) == 0) actor_let_go(actor);
        }
        const s32 i = take();
        const s32 arg = g.queue[i].arg;
        level_slot()->arg = arg;
        if (u32(level_slot()->flags) & kSlot2Loading) {
            level_page_stop2(g.current);
            level_deactivate(level_slot()->level.get());
            if (arg != kArgKeepLoaded) level_slot_hero_anims2(g.current, 1);
            g.wait = 1;
            g.command = kLvl2ActivateStep;
            return;
        }
        level_slot_clear(level_slot());
        level_slot_areas2(g.current, 0);
        if (s32(level_slot()->arg) != 0 && g.on_level) g.on_level(g.current, level_slot()->arg);
        g.command = 0;
        return;
    }
    case kLvl2ActivateStep: {
        if (s32(g.wait) != 0) {
            g.wait = s32(g.wait) - 1;
            return;
        }
        ObjClass* level = level_slot()->level.get();
        script_level_release2(level);
        render::level_unloaded_nop(level);
        level_handles_release2(reinterpret_cast<u8*>(level));
        follow_cam_level_gone_any2(level);
        enemy_ai_level_gone2(level);
        reactive_level_gone2(level);
        hero_level_gone2(level);
        music_level_gone2(u32(g_0058b930), level);
        grapple_points_level_gone2(level);
        hermes_list_level_gone2(level);
        shields_level_gone2(level);
        for (s32 i = 0; i < s32(u16(level_slot()->area_count)); ++i)
            engine::world_level_empty2(g.areas[area_index2(g.current, i)]->level.get());
        if (s32(level_slot()->arg) == kArgKeepLoaded) {
            level_slot_keep2(g.current);
        } else {
            level_unload(level);
            level_slot_clear(level_slot());
            level_slot_areas2(g.current, 0);
            if (s32(level_slot()->arg) != 0 && g.on_level) level_post2(kLvl2Tell, g.current, level_slot()->arg, nullptr);
        }
        g.command = 0;
        return;
    }
    case kLvl2Load: {
        const s32 i = take();
        g.current = s32(u16(g.queue[i].slot));
        const char* name = g.queue[i].name;
        const s32 arg = g.queue[i].arg;
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Loading;
        level_slot()->arg = arg;
        level_slot()->_18 = 0;
        loads_into(g.levels_heap.get(), second_slot(g.current));
        snd::plugin_call5(kSmpd, 0x1f, sounds()[2], loader().ready, 0, 0, 0);
        std::strncpy(level_slot()->name, name, 0x14);
        level_size_hint2(name);
        if (engine::level_file_start2(name, media::kFileWad)) {
            g.command = kLvl2LoadPump;
            return;
        }
        tell(g.current, -1);
        level_slot()->flags = 0;
        level_slot()->level = nullptr;
        world_slot_44();
        world_slot_44();
        g.command = 0;
        return;
    }
    case kLvl2LoadPump: {
        ObjClass* last = loader().last_level.get();
        if (last && u32(g.cancel) != 0 && s32(loader().stop) < 1) {
            g.cancel = 0;
            engine::level_file_abort2();
            level_unload(last);
            level_slot()->flags = 0;
            level_slot()->name[0] = 0;
            level_slot()->level = nullptr;
            level_slot()->_18 = 0;
            level_slot_areas2(g.current, 0);
            g.command = 0;
            return;
        }
        if (level_pump2()) return;
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Loaded;
        level_slot()->level = loader().last_level.get();
        world_slot_44();
        level_slot_areas2(g.current, 1);
        g.command = 0;
        return;
    }
    case kLvl2UnloadZone: {
        NamedSlot2* z = g.zone.get();
        const s32 arg = g.queue[head].arg;
        if (u32(z->flags) & kSlot2Loading) {
            ObjClass* level = z->level.get();
            if (arg != kArgKeepLoaded) leave_ring_run(level);
            if (player_holds(level)) return;
        }
        take();
        z->arg = arg;
        if ((u32(z->flags) & kSlot2Loading) == 0) {
            g.command = 0;
            return;
        }
        if (arg != kArgKeepLoaded) zone_level_anims2(0);
        follow_cam_level_gone_any2(z->level.get());
        game_script_groups_destroy2();
        level_deactivate(z->level.get());
        g.wait = 1;
        g.command = kLvl2UnloadZoneStep;
        return;
    }
    case kLvl2UnloadZoneStep: {
        if (s32(g.wait) != 0) {
            g.wait = s32(g.wait) - 1;
            return;
        }
        ObjClass* level = g.zone->level.get();
        render::level_unloaded_nop(level);
        level_handles_release2(reinterpret_cast<u8*>(level));
        shields_level_gone2(level);
        if (s32(g.zone->arg) == kArgKeepLoaded) {
            engine::world_level_empty2(level);
        } else {
            level_unload(level);
            g.zone->flags = 0;
            g.zone->name[0] = 0;
            g.zone->level = nullptr;
        }
        g.command = 0;
        return;
    }
    case kLvl2LoadZone: {
        const s32 i = take();
        const char* name = g.queue[i].name;
        g.current = s32(u16(g.queue[i].slot));
        g.zone->flags = u32(g.zone->flags) | kSlot2Loading;
        std::strcpy(g.zone->name, name);
        const u32 snd_handle = sounds()[2];
        loads_into(g.levels_heap.get(), second_slot(g.current));
        snd::plugin_call5(kSmpd, 0x1f, snd_handle, loader().ready, 0, 0, 0);
        level_size_hint2(name);
        engine::level_file_start2(name, media::kFileWad);
        g.command = kLvl2LoadZonePump;
        return;
    }
    case kLvl2LoadZonePump: {
        if (level_pump2()) return;
        g.zone->flags = u32(g.zone->flags) | kSlot2Loaded;
        g.zone->level = loader().last_level.get();
        level_zone_enter2();
        zone_level_anims2(1);
        level_slot_wait_done2(g.zone->name);
        world_slot_44();
        g.command = 0;
        return;
    }
    case kLvl2UnloadArea: {
        g.current = s32(u16(g.queue[head].slot));
        if (u32(g.cancel) == 0 && (u32(area_slot()->flags) & kSlot2Loading)) {
            ObjClass* level = area_slot()->level.get();
            leave_ring_run(level);
            if (player_holds(level)) return;
        }
        take();
        if (u32(area_slot()->flags) & kSlot2Loading) {
            ObjClass* level = area_slot()->level.get();
            render::level_unloaded_nop(level);
            level_handles_release2(reinterpret_cast<u8*>(level));
            level_unload(level);
        }
        area_slot_clear(area_slot());
        g.command = 0;
        return;
    }
    case kLvl2LoadArea: {
        const s32 i = take();
        const char* name = g.queue[i].name;
        g.current = s32(u16(g.queue[i].slot));
        // the area goes with the second level slot when its number is past the first slot's areas
        const u32 second = u32(u16(g.levels[0]->area_count)) <= u32(s32(g.current)) ? 1u : 0u;
        if (u32(g.cancel) != 0) {
            g.cancel = 0;
            level_queue_cancel_drop2();
            level_slot_drop2(s32(second));
            g.command = 0;
            return;
        }
        loader().ready = second;
        area_slot()->flags = u32(area_slot()->flags) | kSlot2Loading;
        loader().heap = g.levels_heap.get();
        snd::plugin_call5(kSmpd, 0x1f, sounds()[2], loader().ready, 0, 0, 0);
        engine::level_stack2().outer = addr_of(g.levels[second]->level.get());
        level_size_hint2(name);
        engine::level_file_start2(name, media::kFileWad);
        g.command = kLvl2LoadAreaPump;
        return;
    }
    case kLvl2LoadAreaPump: {
        const u32 first_areas = u16(g.levels[0]->area_count);
        ObjClass* last = loader().last_level.get();
        if (last && u32(g.cancel) != 0 && s32(loader().stop) < 1) {
            const s32 cur = g.current;
            g.cancel = 0;
            engine::level_file_abort2();
            level_unload(last);
            area_slot_clear(area_slot());
            level_queue_cancel_drop2();
            level_slot_drop2(s32(first_areas) <= cur ? 1 : 0);
            g.command = 0;
            engine::level_stack2().outer = 0;
            return;
        }
        if (level_pump2()) return;
        engine::level_stack2().outer = 0;
        area_slot()->flags = u32(area_slot()->flags) | kSlot2Loaded;
        area_slot()->level = loader().last_level.get();
        level_activate(area_slot()->level.get());
        world_slot_44();
        g.command = 0;
        return;
    }
    case kLvl2UnloadHero: {
        HeroSlot* h = g.hero.get();
        if (s32(g.wait) == 0) {
            take();
            if ((u32(h->flags) & kSlot2Loading) == 0) {
                h->flags = 0;
                h->index = -1;
                h->level = nullptr;
                g.command = 0;
                g.hero_level = nullptr;
                return;
            }
            // the player is told first; the level goes two frames later
            auto& actor_flags = *ptr<be<u32>>(player_actor() + 0x16c);
            actor_flags = u32(actor_flags) | 0x20000;
            actor_sleep_tree2(ptr<u8>(player_actor()));
            g.wait = 2;
            return;
        }
        g.wait = s32(g.wait) - 1;
        if (s32(g.wait) == 1) {
            script_player_drop2();
            return;
        }
        ObjClass* level = h->level.get();
        render::level_unloaded_nop(level);
        level_handles_release2(reinterpret_cast<u8*>(level));
        level_unload(level);
        h->flags = 0;
        h->index = -1;
        h->level = nullptr;
        g.command = 0;
        g.hero_level = nullptr;
        return;
    }
    case kLvl2LoadHero: {
        const s32 i = take();
        const s32 n = g.queue[i].arg;
        char name[0x28];
        std::snprintf(name, sizeof(name), "R_Hero%02d", n);
        HeroSlot* h = g.hero.get();
        h->flags = u32(h->flags) | kSlot2Loading;
        h->index = n;
        const u32 snd_handle = sounds()[0];
        loads_into(g.hero_heap.get(), 0);
        snd::plugin_call5(kSmpd, 0x1f, snd_handle, 0, 0, 0, 0);
        level_slot_40(g.perm.get());
        engine::level_stack2().outer = addr_of(g.perm.get());
        engine::level_file_start2(name, media::kFileWad);
        g.command = kLvl2LoadHeroPump;
        return;
    }
    case kLvl2LoadHeroPump: {
        if (level_pump2()) return;
        HeroSlot* h = g.hero.get();
        h->flags = u32(h->flags) | kSlot2Loaded;
        h->level = loader().last_level.get();
        level_activate(h->level.get());
        level_materials_ready();
        g.hero_level = h->level.get();
        engine::level_stack2().outer = 0;
        engine::instance_cache_prefill_named2("goHero", 1);
        world_slot_44();
        world_slot_44();
        for (auto& it : g.items) {
            ObjClass* hero = g.hero_level.get();
            if (u32(it->flags) & kSlot2Loading)
                level_anim_groups_bind2(1, it->level.get(), hero, engine::name_hash("HERO", 0), "ANM_hero");
        }
        g.command = 0;
        return;
    }
    case kLvl2UnloadItem: {
        g.current = s32(u16(g.queue[head].slot));
        ObjClass* level = item_slot()->level.get();
        if (u32(g_00577968) != 0) {
            const u32 actor = player_actor();
            if (engine::anim_player_uses_heap2(ptr<u8>(anim_of(actor_anim_owner(actor))), reinterpret_cast<const u8*>(level)) != 0) {
                if (engine::vcall<u32>(ptr<void>(actor), 28) != 0) {
                    player_unfreeze2();
                    return;
                }
                actor_let_go(actor);
                return;
            }
        }
        take();
        hero_level_gone2(level);
        render::level_unloaded_nop(level);
        level_handles_release2(reinterpret_cast<u8*>(level));
        {
            ObjClass* hero = g.hero_level.get();
            level_anim_groups_bind2(0, item_slot()->level.get(), hero, engine::name_hash("HERO", 0), "ANM_hero");
        }
        level_unload(level);
        item_slot()->flags = u32(item_slot()->flags) & ~0xeu;   // (rotlwi pair: the pending bit 1 is kept; b127 fix)
        item_slot()->level = nullptr;
        if (s32(g.current) == 0) {
            game_set_savept_level2(u32(g_005761f4), nullptr);
            g.savept_loaded = 0;
        }
        g.command = 0;
        return;
    }
    case kLvl2LoadItem: {
        const s32 i = take();
        const u32 arg = u32(g.queue[i].arg);
        g.current = s32(u16(g.queue[i].slot));
        char name[0x28];
        std::snprintf(name, sizeof(name), "%s%d", g.items[u16(g.queue[i].slot)]->name, s32(arg & 0xffff));
        item_slot()->flags = u32(item_slot()->flags) | kSlot2Loading;
        item_slot()->arg = s32(arg);
        const u32 snd_handle = sounds()[1];
        loads_into(g.upgrade_heap.get(), 0);
        snd::plugin_call5(kSmpd, 0x1f, snd_handle, 0, 0, 0, 0);
        world_slot_44();
        engine::level_stack2().outer = addr_of(g.perm.get());
        engine::level_file_start2(name, media::kFileWad);
        level_slot_40(g.perm.get());
        g.command = kLvl2LoadItemPump;
        return;
    }
    case kLvl2LoadItemPump: {
        world_slot_44();
        if (level_pump2()) {
            level_slot_40(g.perm.get());
            return;
        }
        item_slot()->flags = u32(item_slot()->flags) | kSlot2Loaded;
        item_slot()->level = loader().last_level.get();
        item_slot()->flags = u32(item_slot()->flags) & ~kSlot2Pending;
        level_activate(item_slot()->level.get());
        level_materials_ready();
        {
            ObjClass* hero = g.hero_level.get();
            level_anim_groups_bind2(1, item_slot()->level.get(), hero, engine::name_hash("HERO", 0), "ANM_hero");
        }
        engine::level_stack2().outer = 0;
        world_slot_44();
        level_slot_40(g.perm.get());
        g.command = 0;
        return;
    }
    case kLvl2Start: {
        const s32 i = take();
        g.current = s32(u16(g.queue[i].slot));
        if (u32(g.cancel) != 0) {
            g.cancel = 0;
            level_slot_drop2(s32(u16(g.queue[i].slot)));
            g.command = 0;
            return;
        }
        level_slot_note_areas2(g.current);
        level_slot_hero_anims2(g.current, kLvl2Start);
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Started;
        level_slot_wait_done2(level_slot()->name);
        tell(g.current, level_slot()->arg);
        g.command = 0;
        return;
    }
    case kLvl2Named: {
        const s32 i = take();
        checkpoint_load2(g.queue[i].name, 0);
        level_post2(kLvl2NamedOn, 0, 0, g.queue[i].name);
        g.command = 0;
        return;
    }
    case kLvl2NamedOn:
        take();
        checkpoint_load2(g.queue[head].name, 1);
        g.command = 0;
        return;
    case kLvl2LoadShell: {
        take();
        g.current = 0;
        const char* name = shell_level_name2();
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Loading;
        level_slot()->arg = 0;
        level_slot()->_18 = 0;
        const u32 snd_handle = sounds()[2];
        loads_into(g.levels_heap.get(), 0);
        snd::plugin_call5(kSmpd, 0x1f, snd_handle, 0, 0, 0, 0);
        std::strncpy(level_slot()->name, name, 0x14);
        level_size_hint2(name);
        if (engine::level_file_start2(name, 0x10000010)) {
            g.command = kLvl2LoadShellPump;
            return;
        }
        level_slot()->flags = 0;
        level_slot()->level = nullptr;
        world_slot_44();
        g.command = 0;
        return;
    }
    case kLvl2LoadShellPump: {
        if (level_pump2()) return;
        boot::legal_screens_finish2();
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Loaded;
        level_slot()->flags = u32(level_slot()->flags) | kSlot2Started;
        level_slot()->level = loader().last_level.get();
        level_slot_activate2(g.current);
        g.shell_loaded = 1;
        world_slot_44();
        g.command = 0;
        return;
    }
    case kLvl2LoadSavePt: {
        take();
        g.current = 0;
        g.items[0]->flags = u32(g.items[0]->flags) | kSlot2Loading;
        item_slot()->arg = -1;
        loads_into(g.upgrade_heap.get(), 0);
        snd::plugin_call5(kSmpd, 0x1f, sounds()[1], 0, 0, 0, 0);
        engine::level_file_start2("R_SavePt", 0x10000010);
        g.command = kLvl2LoadSavePtPump;
        return;
    }
    case kLvl2LoadSavePtPump: {
        if (level_pump2()) return;
        item_slot()->flags = u32(item_slot()->flags) | kSlot2Loaded;
        item_slot()->level = loader().last_level.get();
        item_slot()->flags = u32(item_slot()->flags) & ~kSlot2Pending;
        {
            ObjClass* level = item_slot()->level.get();
            ObjHdr* h = level ? &level->hdr : nullptr;
            ObjClass* m = engine::obj_class_of(h);
            m->vt->activate(m, h);
        }
        level_materials_ready();
        game_set_savept_level2(u32(g_005761f4), item_slot()->level.get());
        g.savept_loaded = 1;
        world_slot_44();
        // the memory card icon read at once into the loader's (now idle) ring
        media::File f;
        media::file_construct(&f);
        engine::RingBuffer* ring = loader().scratch.get();
        g.icon = ring->data.get();
        ring->count = 0;
        ring->read = 0;
        ring->write = 0;
        media::file_open_asset(&f, "R_MCIcon", media::kFileWad | media::kFileSync);
        media::file_read(&f, g.icon.get(), u32(s32(f.size)));   // (the PS3 also passes the ring's room, unused)
        media::file_close(&f);
        g.command = 0;
        g.paused = 1;
        media::file_destruct(&f);
        return;
    }
    case kLvl2Call: {
        const s32 i = take();
        reinterpret_cast<bfn<void(u32 slot)>&>(g.queue[i].arg)(u16(g.queue[i].slot));
        g.command = 0;
        return;
    }
    case kLvl2Tell: {
        const s32 i = take();
        g.on_level(s32(u16(g.queue[i].slot)), g.queue[i].arg);
        g.command = 0;
        return;
    }
    default:
        return;
    }
}

// @gow2 0003f4c4  a level load stopped unless it is one of the named ones: the queued level loads dropped (with the
// zone load too when one is queued), then a level slot that is loading and not started yet has its load cancelled
// unless its name is `a` or `b` (both null: always)
void level_load_cancel_except2(const char* a, const char* b) {
    LevelSystem2& g = level_system2();
    bool zone_queued = false;
    if (s32(g.count) > 0) {
        s32 i = g.head;
        for (s32 n = g.count; n > 0; --n) {
            if (u16(g.queue[i].kind) == kLvl2LoadZone) {
                zone_queued = true;
                break;
            }
            if (++i > 31) i = 0;
        }
    }
    level_queue_drop2(kLvl2Load, zone_queued ? 0 : kLvl2Activate, 0);
    LevelSlot2* slot = g.levels[0].get();
    if (!(u32(slot->flags) & kSlot2Loading) || (u32(slot->flags) & kSlot2Started)) {
        slot = g.levels[1].get();
        if (!(u32(slot->flags) & kSlot2Loading) || (u32(slot->flags) & kSlot2Started)) return;
    }
    if (a && sdk::stricmp(a, slot->name) == 0) return;
    if (b && sdk::stricmp(b, slot->name) == 0) return;
    g.cancel = 1;
}

// @gow2 0003f640  (GOW1 level_checkpoint_restart 0x3617c) the game restarted from the checkpoint: the queued loads
// dropped (no level kept), then kLvl2Named posted with `name` (the checkpoint read back in two steps, 19 and 20)
void level_checkpoint_restart2(const char* name) {
    level_load_cancel_except2(nullptr, nullptr);
    level_post2(kLvl2Named, 0, 0, name);
}

// @gow2 0003f12c  the zone level let go: the queued zone loads and unloads dropped, and a zone that is in unloaded
// (keeping its level loaded: arg 4)
void level_zone_release2() {
    level_queue_drop2(kLvl2LoadZone, kLvl2UnloadZone, 0);
    if (u32(L().zone->flags) & kSlot2Loading) level_post2(kLvl2UnloadZone, 0, kArgKeepLoaded, nullptr);
}

// @gow2 000403a0  (GOW1 level_slot_reactivate 0x36b14) level slot `slot` (when in use) activated again, keeping the
// old level loaded (arg 4)
void level_slot_reactivate2(s32 slot) {
    if (!(u32(L().levels[slot]->flags) & kSlot2Loading)) return;
    level_post2(kLvl2Activate, slot, kArgKeepLoaded, nullptr);
}

// @gow2 00041290  the zone level entered once it is in: made active, the materials readied, entered into the world,
// its own object told (slot 0x40), its "WAD_<zone name>" prefilled when there is one, the world told (slot 0x44)
void level_zone_enter2() {
    NamedSlot2* z = L().zone.get();
    ObjClass* level = z->level.get();
    level_activate(level);
    level_materials_ready();
    engine::world_level_enter2(reinterpret_cast<engine::WorldLevel2*>(level));
    level_slot_40(level);
    char wad_name[0x40];
    std::sprintf(wad_name, "WAD_%s", L().zone->name);   // @lib gow2 00373638 sprintf
    if (engine::named_exists2(wad_name, reinterpret_cast<u8*>(level))) {
        if (auto* wad = static_cast<u8*>(engine::find_named2(wad_name, reinterpret_cast<u8*>(level)))) {
            wad_dyna_prefill(reinterpret_cast<u8*>(level), wad);
            wad_instances_prefill(wad);
        }
    }
    world_slot_44();
}

// @gow2 0003f2f0  the zone level `name` loaded with level slot `slot`: the queued zone loads and unloads dropped; a
// zone that is in and not `name` unloaded (none named: unloaded too); a level slot that is loading is made current
// first
void level_zone_load2(const char* name, s32 slot) {
    level_queue_drop2(kLvl2LoadZone, kLvl2UnloadZone, 0);
    LevelSystem2& g = level_system2();
    const bool named = name && name[0] != 0;
    if (u32(g.zone->flags) & kSlot2Loading) {
        if (named && sdk::stricmp(name, g.zone->name) == 0) return;
        level_post2(kLvl2UnloadZone, 0, 0, nullptr);
    }
    if (!named) return;
    if (u32(g.levels[slot]->flags) & kSlot2Loading) {
        level_queue_drop2(kLvl2Activate, 0, 0);
        level_post2(kLvl2Activate, slot, 0, nullptr);
    }
    level_post2(kLvl2LoadZone, slot, 0, name);
}

// @gow2 00040418  a new game's levels: the zone dropped (no zone named), every load but none cancelled, each level
// slot that is loading (kSlot2Loading) cleared (activate with no level), then `a` loaded into slot 0 and `b` into slot 1 (each when
// named) with `arg`
void game_levels_start2(const char* a, const char* b, s32 arg) {
    level_zone_load2(nullptr, 0);
    level_load_cancel_except2(nullptr, nullptr);
    LevelSystem2& g = level_system2();
    if (u32(g.levels[0]->flags) & kSlot2Loading) level_post2(kLvl2Activate, 0, 0, nullptr);
    if (u32(g.levels[1]->flags) & kSlot2Loading) level_post2(kLvl2Activate, 1, 0, nullptr);
    if (a) level_post2(kLvl2Load, 0, arg, a);
    if (b) level_post2(kLvl2Load, 1, arg, b);
}

// ---------------------------------------------------------------------------------------------------------
// the shell's names and steps (the 0x543448 block holds the names with an X where the language letter goes)

namespace {
char* lang_name(u32 off, u32 letter_at) {
    g_00543448[letter_at] = u8(language_letter(-1));
    return reinterpret_cast<char*>(g_00543448 + off);
}
}  // namespace

// @gow2 000400a4  "goShell<letter>": the shell's page
const char* shell_page_name2() { return lang_name(0x18, 0x1f); }

// @gow2 000401b0  "R_Shell<letter>": the shell level
const char* shell_level_name2() { return lang_name(0x28, 0x2f); }

// @gow2 0004021c  "goHUD<letter>": the HUD page
const char* hud_page_name2() { return lang_name(0x38, 0x3d); }

// @gow2 0003f218  every area slot with a level (flag 2) unloaded
void level_areas_unload2() {
    LevelSystem2& l = level_system2();
    for (s32 i = 0; i < 16; i++)
        if (u32(l.areas[i]->flags) & 2) level_post2(kLvl2UnloadArea, i, 0, nullptr);
}

// @gow2 00040330  with a player: the item slots' arguments forgotten (-1), then the player's frame step
void hero_items_drop2() {
    const u32 player = g_00577968;
    if (!player) return;
    LevelSystem2& l = level_system2();
    for (auto& it : l.items) it->arg = -1;
    hero_items_frame2(player);
}

// @gow2 00040250  the HUD page stopped; no prompt page
void game_hud_page_stop2() {
    game_level_movie_stop2(u32(g_005761f4), hud_page_name2());
    level_system2()._488 = 0u;
}

// @gow2 000400d8  the shell page stopped; no prompt page
void game_shell_page_stop2() {
    game_level_movie_stop2(u32(g_005761f4), shell_page_name2());
    level_system2()._488 = 0u;
}

// @gow2 00040150  the shell page started; it is the prompt page
void game_shell_page_start2() {
    const char* name = shell_page_name2();
    level_system2()._488 = addr_of(name);
    game_level_movie_start2(u32(g_005761f4), name);
    game_memory_card_buttons_find2(u32(g_005761f4), ptr<const char>(u32(level_system2()._488)));
}

// @gow2 000413cc  the shell entered: the first level slot's level told (its class's slot 0x40), the game's state
// reset, the shell page stopped and started again, the world told (slot 0x44)
void level_shell_enter2() {
    engine::ObjClass* level = level_system2().levels[0]->level.get();
    engine::ObjClass* c = engine::obj_class_of(&level->hdr);
    c->vt->slot_40(c, &level->hdr);
    game_state_reset2(ptr<void>(u32(g_005761f4)));
    game_shell_page_stop2();
    game_shell_page_start2();
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// @gow2 0003f19c  the save point level loaded again: the old one unloaded (when in, flag 2), R_SavePt asked
// for, the slot marked pending
void level_savept_reload2() {
    LevelSystem2& l = level_system2();
    if (u32(l.items[0]->flags) & 2) level_post2(kLvl2UnloadItem, 0, 0, nullptr);
    level_post2(kLvl2LoadSavePt, 0, 0, nullptr);
    l.items[0]->flags = u32(l.items[0]->flags) | 1u;
    l.savept_loaded = 0u;
}

// @gow2 0003f684  (GOW1 level_load_pair 0x362a4) the levels `a` and `b` (either may be null) in the two level
// slots: the loads of other levels dropped, each one not in a slot yet loaded (with `arg`) into a free slot (a started
// level there cleared first). 1: nothing had to be loaded
s32 level_load_pair2(const char* a, const char* b, s32 arg) {
    LevelSystem2& l = level_system2();
    u32 found[2] = {0, 0};
    u32 free = 3;
    for (u32 i = 0; i < 2; ++i) {
        LevelSlot2* sl = l.levels[i].get();
        if (!(u32(sl->flags) & kSlot2Loading)) continue;
        if (a && sdk::stricmp(a, sl->name) == 0) {
            free &= ~(1u << i);
            found[0] = 1;
        }
        if (b && sdk::stricmp(b, sl->name) == 0) {
            free &= ~(1u << i);
            found[1] = 1;
        }
    }
    level_load_cancel_except2(a, b);
    s32 nothing = 1;
    for (u32 k = 0; k < 2; ++k) {
        const char* name = k == 0 ? a : b;
        if (!name || found[k]) continue;
        const u32 slot = (free - 1) & 1;
        if (u32(l.levels[slot]->flags) & kSlot2Started) level_post2(kLvl2Activate, s32(slot), 0, nullptr);
        free &= ~(1u << slot);
        level_post2(kLvl2Load, s32(slot), arg, name);
        nothing = 0;
    }
    return nothing;
}

// @gow2 000401e4  the level `name` loaded with the shell level beside it
void level_load_with_shell2(const char* name) { level_load_pair2(name, shell_level_name2(), 1); }


// @gow2 00040124  (GOW1 level_shell_leave 0xa8560's place) the shell page stopped and the shell no longer loaded
void level_shell_leave2() {
    game_shell_page_stop2();
    level_system2().shell_loaded = 0u;
}

// @gow2 0004029c  the HUD page started; it is the prompt page
void game_hud_page_start2() {
    const char* name = hud_page_name2();
    level_system2()._488 = addr_of(name);
    game_level_movie_start2(u32(g_005761f4), name);
    game_memory_card_buttons_find2(u32(g_005761f4), ptr<const char>(u32(level_system2()._488)));
}

// @gow2 00040d44  (GOW1 level_slot_find 0x35568) the level slot (0 or 1) holding the level `name` (loading or
// loaded), or -1
s32 level_slot_find2(const char* name) {
    for (s32 i = 0; i < 2; ++i) {
        LevelSlot2* s = level_system2().levels[i].get();
        if ((u32(s->flags) & kSlot2Loading) && sdk::stricmp(name, s->name) == 0) return i;
    }
    return -1;
}

// @gow2 00040e88  a level slot's page "go<level name>" stopped (the name from the level's record +0x34, +0x38), and
// the slot's object (+0x18; its header at +4) made inactive if it is active
void level_page_stop2(s32 slot) {
    LevelSlot2* s = level_system2().levels[slot].get();
    char page[0x40];
    page[0] = 'g';
    page[1] = 'o';
    page[2] = 0;
    std::memset(page + 3, 0, 0x3d);
    const u32 rec = *ptr<be<u32>>(addr_of(s->level.get()) + 0x34);
    std::strcpy(page + 2, ptr<const char>(rec + 0x38));
    game_level_movie_stop2(u32(g_005761f4), page);
    if (const u32 o = s->_18) {
        auto* h = ptr<engine::ObjHdr>(o + 4);
        if (u16(h->state) & engine::kObjStateActive) {
            engine::ObjClass* c = engine::obj_class_of(h);
            c->vt->deactivate(c, h);
        }
    }
}

// @gow2 00040f98  (GOW1 level_slot_drop 0x370e8) slot `slot`'s level, when active (state bit 4): its page stopped,
// the level made inactive, the materials told the records are in
void level_slot_page_drop2(s32 slot) {
    engine::ObjClass* l = level_system2().levels[slot]->level.get();
    if (!(u16(l->hdr.state) & 4)) return;
    level_page_stop2(slot);
    level_deactivate(l);
    level_materials_ready();
}

// @gow2 00041b54  level slot `slot` becomes the active one: the other slot's level, when active, has its page stopped
// and is made inactive; the slot's level is made active (when it was not) and entered, or only entered when the other
// one went
void level_slot_switch2(s32 slot) {
    const s32 other = 1 - slot;
    engine::ObjClass* old = level_system2().levels[other]->level.get();
    bool went = false;
    if (u16(old->hdr.state) & engine::kObjStateActive) {
        level_page_stop2(other);
        level_deactivate(old);
        went = true;
    }
    engine::ObjClass* level = level_system2().levels[slot]->level.get();
    if (!(u16(level->hdr.state) & engine::kObjStateActive)) {
        level_activate(level);
        level_slot_enter2(slot);
        return;
    }
    if (went) level_slot_enter2(slot);
}

// @gow2 0003f884  the queued commands' last word on level slot `slot` (GOW1 level_slots_snapshot's queue scan): a
// load (kLvl2Load) gives its name and *keep = its argument is not 1; an activate (kLvl2Activate) clears both. 1 when
// a queued command named the slot
s32 level_slot_queued_name2(s32 slot, char* name, u8* keep) {
    LevelSystem2& l = level_system2();
    s32 found = 0;
    s32 at = l.head;
    for (s32 n = 0; n < s32(l.count); ++n, at = (at + 1) % 32) {
        const LevelCommand& c = l.queue[at];
        const u32 kind = u16(c.kind);
        if (kind == kLvl2Load) {
            if (s32(u16(c.slot)) != slot) continue;
            std::strcpy(name, c.name);   // @lib gow2 00372ad8 strcpy
            *keep = s32(c.arg) != 1 ? 1 : 0;
            found = 1;
        } else if (kind == kLvl2Activate) {
            if (s32(u16(c.slot)) != slot) continue;
            found = 1;
            std::memset(name, 0, 0x14);
            *keep = 0;
        }
    }
    return found;
}

// @gow2 0003fa40  (GOW1 level_slots_snapshot) the two level slots' names (0x14 bytes each) and flags as a save sees
// them: what the queue will leave (0x3f884), else a loading slot's name with, once started, its level's +8 bit 2,
// before that its argument is not 1. "R_" levels are not saved (the name cleared)
void level_slots_snapshot2(char* names, u8* flags) {
    LevelSystem2& l = level_system2();
    for (s32 i = 0; i < 2; ++i) {
        char* name = names + i * 0x14;
        u8* flag = flags + i;
        std::memset(name, 0, 0x14);
        *flag = 0;
        if (!level_slot_queued_name2(i, name, flag)) {
            LevelSlot2* sl = l.levels[i].get();
            if (u32(sl->flags) & kSlot2Loading) {
                std::strncpy(name, sl->name, 0x14);   // @lib gow2 00372eec strncpy
                sl = l.levels[i].get();
                if (u32(sl->flags) & kSlot2Started) {
                    if (engine::ObjClass* lv = sl->level.get())
                        *flag = u8((u32(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(lv) + 8)) >> 2) & 1);
                } else {
                    *flag = s32(sl->arg) != 1 ? 1 : 0;
                }
            }
        }
        if (std::strncmp(name, "R_", 2) == 0) std::memset(name, 0, 0x14);   // @lib gow2 00376f18 strncmp
    }
}

// @gow2 0003ed00  (GOW1 level_zone_snapshot) the zone level's name as a save sees it: the zone slot's, then the queue's
// last word (a zone load, kLvl2LoadZone, gives its name; a zone unload, kLvl2UnloadZone, clears it); 1 when there
// is one
s32 level_zone_snapshot2(char* name) {
    LevelSystem2& l = level_system2();
    std::strcpy(name, l.zone->name);   // @lib gow2 00372ad8 strcpy
    s32 at = l.head;
    for (s32 n = 0; n < s32(l.count); ++n, at = (at + 1) % 32) {
        const LevelCommand& c = l.queue[at];
        const u32 kind = u16(c.kind);
        if (kind == kLvl2LoadZone) std::strcpy(name, c.name);   // @lib gow2 00372ad8 strcpy
        else if (kind == kLvl2UnloadZone) name[0] = 0;
    }
    return name[0] != 0 ? 1 : 0;
}

}  // namespace gowc::game

namespace gowc::game {
void game_front_end_enter2();   // 0xb94b0 (vslots_b173.cpp)

// @gow2 00040a28  (a play blocker: Internal3 function 6; GOW1 level_wait_for 0x36f30) a script
// waits for `level`: when one of the two level slots has it (0x3fa40) and that slot is not loading it, started,
// under that name, the game flow waits at once (0xb94b0) with the name noted (0x543448). Otherwise (no slot has it,
// or that slot is ready) the zone slot (+0x44c) decides: loading it (flag 2), or a queued zone load (kLvl2LoadZone)
// of it, makes the flow wait unless the zone slot is loaded (flag 4). Checked against the asm.
void level_wait_for2(const char* level) {
    char names[2][0x14];
    u8 flags[2];
    level_slots_snapshot2(&names[0][0], flags);
    LevelSystem2& l = level_system2();
    bool ready = true;   // (no slot has it, or that slot is ready: the zone decides)
    for (s32 i = 0; i < 2; ++i) {
        if (sdk::stricmp(level, names[i]) != 0) continue;   // @lib gow2 00373190 stricmp
        LevelSlot2* s = l.levels[i].get();
        const u32 f = s ? u32(s->flags) : 0u;   // (the PS3 reads it before the null check)
        ready = (f & kSlot2Loading) && s && sdk::stricmp(level, s->name) == 0 && (f & kSlot2Started);
        break;
    }
    if (ready) {
        NamedSlot2* z = l.zone.get();
        const u32 zf = z ? u32(z->flags) : 0u;   // (the PS3 reads it before the null check)
        bool named = false;
        if ((zf & kSlot2Loading) && z) {
            if (sdk::stricmp(level, z->name) != 0) return;
            named = true;
        }
        if (!named) {
            s32 at = l.head;
            for (s32 n = s32(l.count); n > 0; --n, at = (at + 1) % 32) {
                const LevelCommand& c = l.queue[at];
                if (u16(c.kind) != kLvl2LoadZone) continue;
                if (sdk::stricmp(level, c.name) != 0) return;
                named = true;
                break;
            }
            if (!named) return;
        }
        if (zf & kSlot2Loaded) return;
    }
    game_front_end_enter2();
    std::strcpy(reinterpret_cast<char*>(g_00543448), level);   // @lib gow2 00372ad8 strcpy
}

}  // namespace gowc::game
