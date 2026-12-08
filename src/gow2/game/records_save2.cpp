// SuperMedo God of War Collection PC - decompiled GOW2: the visited levels' records saved into
// the save stream (GOW1 behaviours.cpp records_save 0xdce5c and its callees). GOW2's records are 0x7c bytes (two at
// 0x58cabc): +0x08 two words written twice, +0x10..+0x1c four words, ten lists from +0x20 (0 the script groups; 1
// the saved instances; 3 the saved timers; 6 push objects, 7 chests, 8 TandF actors, 9 a fourth live kind), +0x70
// the store entry, +0x72 the handler count, +0x74 the handlers, +0x78 the level. The store entries (0x58c6d4,
// count 0x58c6d0) are 0x14 bytes: two name words, then the slot {start, cursor, size} at +8. Before the save, entries
// older than 0x54ed08 that no record holds are dropped and the store compacted (0xf46fc). GOW2 writes the script
// groups once, from the global group list (0x575260), after the script variables.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "engine/mem/heap.h"
#include "gow2/game/saved_objs2.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_00578810[];                  // the save stream (+0x824 the store's use, +0x828 the current slot)
extern gowc::u8 g_0058c6d0[0x4e4];             // the store entries: +0 their count, 0x14 bytes each from +4
extern gowc::u8 g_0058cabc[];   // the two visited records (0x7c bytes each; g_0058c6d0 +0x3ec: not 16-aligned, so no size here)
extern gowc::be<gowc::s32> g_0054ed08;         // the store entries older than this go at the next save (-1: none)
extern gowc::be<gowc::f32> g_00575268;         // the script time
extern gowc::be<gowc::u32> g_005433e8;         // (GOW1 the Pandora word 0x505028, -1)
extern gowc::be<gowc::u32> g_00575190;         // a waiting script call (GOW1 lists._dc)
extern gowc::u8 g_00575260[8];                 // the script groups (a list head)
extern gowc::be<gowc::u32> g_00576644;         // the current save slot record (+0x1c bit 4: in use, +0x14 its level)
extern gowc::u8 g_005706cc[];                  // the script timers (a list head)
extern gowc::be<gowc::u32> g_00575200[15];     // the entity pools: [9] saved timers, [11] saved instances
extern gowc::be<gowc::u32> g_007eec74[];       // the instances' child-list slots by class
extern gowc::be<gowc::s32> g_0057216c;         // GlobalData: the record index's next
extern gowc::be<gowc::s32> g_00572170;         // GlobalData: the entries in use
extern gowc::u8 g_005708f4[];                  // GlobalData: the record index (halfwords)
extern gowc::u8 g_005710f4[];                  // GlobalData: the entries (0x1c bytes)
extern gowc::u8 g_0057215c[0x10];              // GlobalData: the strings
extern gowc::be<gowc::s32> g_00575180;         // LevelData: the entries in use
extern gowc::u8 g_00572180[];                  // LevelData: the entries (8 bytes)
extern gowc::u8 g_005751e8[0x18];              // the screen fade: three colour floats, frame, frames, mode
extern gowc::u8 g_00577520[];                 // push_object_state2's result (+0 made, +8 the 14 bytes)
extern gowc::u8 g_00577570[];                 // tandf_state2's result (+0 made, +8 the float)
extern gowc::u8 g_00577aa8[];                 // live9_state2's result
extern gowc::be<gowc::f32> g_0057526c;         // the restart time (the word after the script time)
extern gowc::be<gowc::u32> g_005752c0;         // the level start flag (GOW1 _d8)
// the script lists script_lists_clear2 empties, and the pools their nodes come from
extern gowc::u8 g_00575274[], g_0057527c[], g_00575284[], g_0057528c[], g_0057524c[], g_00575294[], g_00575258[],
    g_0057529c[];
extern gowc::be<gowc::u32> g_005752b8, g_00575248, g_005752b4, g_00575238, g_00575254;
extern gowc::u8 g_00821fc8[];                  // the frame registry: +4 the level list (slot 20: an object's level)
extern gowc::u8 g_005706cc[];
// not decompiled yet (GOW2)
extern "C++" { namespace gowc::game { void scr_entities_release2(gowc::u8* o); } }   // 0x22ee0 SCR_Entities' release (scr_entities2.cpp)
}

namespace gowc::engine {
f32 anim_player_time2(void* anim);   // 0x20f250 (class3_track2.cpp)
void instance_def_release2(Instance* in);   // 0x24ea98 (instance_put2.cpp)
}

namespace gowc::game {
// (n1 test aid, GOWC_GRPLOG: a script group's key, its owner level's name, active and entity count)
void group_log2(const char* what, u32 g) {
    static const bool on = std::getenv("GOWC_GRPLOG") != nullptr;
    if (!on || !g) return;
    auto rd = [](u32 a) { return u32(*ptr<be<u32>>(a)); };
    const u32 ow = rd(g + 8);
    const u32 ld = ow ? rd(ow + 0x7c) : 0u;
    s32 n = 0;
    for (u32 e = rd(g + 0x14); e != g + 0x14 && n < 999; e = rd(e)) ++n;
    std::fprintf(stderr, "[grp] %s %08x key %08x owner %08x [%.24s] active %u ents %d\n", what, g, rd(g + 0xc), ow,
                 ld ? ptr<const char>(ld + 0x34) : "-", rd(g + 0x10), n);
}
void script_groups_destroy2(u32 head, u32 level);   // 0x19a08 (below)
void stream_write2(const void* src, u32 n);                     // 0xca964 (save_stream2.cpp)
void instance_set_save_mode2(engine::Instance* in, s32 mode);   // 0x17a94 (script_handlers2.cpp)
s32 anim_player_clip2(engine::Obj* anim);                       // 0x183bc (script_handlers2.cpp)
u32 script_entity_saved_obj2(u32 level, ScriptEntity* e);       // 0x27ed4 (saved_obj2.cpp)
u8* chest_open_flag2(u8* chest);                                // 0x77724 (saved_obj2.cpp)
void saved_obj_save2(SavedObj* o);                              // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);                              // 0x39ba8c (save_stream2.cpp)
void stream_read2(void* dst, u32 n);                            // 0xca72c (save_stream2.cpp)
void script_group_init(ScriptGroup* g, u32 key);                // 0x1a5e8 (gow1/game/behaviours.cpp)
ScriptGroup* script_group_alloc2(u32);                          // 0x19644 (script_spawn2.cpp)
ScriptEntity* script_entity_alloc2(u32);                        // 0x19674 (script_spawn2.cpp)
void* entity_pool12_alloc2(u32);                                // 0x199a8 (saved_obj2.cpp)
void* entity_pool13_alloc2(u32);                                // 0x199d8 (saved_obj2.cpp)
void* saved_broken_alloc2(u32);                                 // 0x19764 (breakable2.cpp)
void* saved_chest_alloc2(u32);                                  // 0x19704 (chest2.cpp)
void* saved_tandf_alloc2(u32);                                  // 0x196d4 (io_tandf2.cpp)
void* saved_reactive_alloc2(u32);                               // 0x196a4 (reactive2.cpp)

namespace {
template <class T> T& at(void* p, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + off); }
be<u32>& w(void* p, u32 off) { return at<be<u32>>(p, off); }
f32 f(void* p, u32 off) { return at<be<f32>>(p, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

u8* stream() { return g_00578810; }
u32 store_base() { return addr_of(g_00578810 + 0x830); }
be<u32>& store_used() { return w(g_00578810, 0x824); }
be<u32>& stream_current() { return w(g_00578810, 0x828); }
s32 entry_count() { return s32(w(g_0058c6d0, 0)); }
u8* entry(s32 i) { return g_0058c6d0 + 4 + 0x14 * u32(i); }   // +0 / +4 the name words, +8 the slot
u8* record(s32 i) { return g_0058cabc + 0x7c * u32(i); }

void write_word(u32 v) {
    const be<u32> b = v;
    stream_write2(&b, 4);
}
void write_byte(u8 v) { stream_write2(&v, 1); }

// GOW1 list_length 0xdb76c (GOW2 0xf403c): the nodes of a list
s32 list_length2(u8* head) {
    s32 n = 0;
    for (u32 l = w(head, 0); l != addr_of(head); l = w(p8(l), 0)) ++n;
    return n;
}
// a saved object of a list node (the link sits at +4)
SavedObj* saved_of(u32 node) { return node ? ptr<SavedObj>(node - 4) : nullptr; }
// at the tail of a list
void push_back2(u8* head, u8* o) {
    u8* link = o ? o + 4 : nullptr;
    const u32 tail = w(head, 4);
    w(head, 4) = addr_of(link);
    w(link, 0) = addr_of(head);
    w(link, 4) = tail;
    w(p8(tail), 0) = addr_of(link);
}
// an instance's first child of class `cls` (the object, its list node at +0x14), and the next one
u8* first_child2(engine::Instance* in, u32 cls) {
    const u32 n = w(in, 0xb8 + 4 * u32(g_007eec74[cls]));
    return n ? p8(n - 0x14) : nullptr;
}
u8* next_child2(u8* o) {
    const u32 n = w(o, 0x14);
    return n ? p8(n - 0x14) : nullptr;
}
bool obj_active(u8* o) { return (at<be<u16>>(o, 4) & 4) != 0; }
u16 node_id2(engine::Instance* in) { return at<be<u16>>(p8(w(in, 0x1c)), 0x20); }
}  // namespace

// ---- the store's slots

// @gow2 000f3f84  (GOW1 inline in stream_slot_begin 0xb6168) the slots after `gone` (start above its start) moved
// down by its size, their cursors back at their starts
void store_slots_shift2(u8* gone) {
    const s32 n = entry_count();
    for (s32 i = 0; i < n; ++i) {
        u8* sl = entry(i) + 8;
        if (u32(w(gone, 0)) < u32(w(sl, 0))) {
            const u32 moved = u32(w(sl, 0)) - u32(w(gone, 8));
            w(sl, 4) = moved;
            w(sl, 0) = moved;
        }
    }
}

// @gow2 000f3fd0  (a branch to 0xf3f84)
void store_slots_shift_b2(u8* gone) { store_slots_shift2(gone); }

// @gow2 000ca4d8  (GOW1 inline in stream_slot_begin) a slot's bytes taken out of the store: the bytes after it moved
// down (and the later slots with them), the store's use less its size
void store_slot_drop2(u8* sl) {
    const u32 start = w(sl, 0);
    const u32 tail = start + u32(w(sl, 8));
    const u32 rest = u32(store_used()) - tail + store_base();
    if (rest != 0) {
        std::memmove(p8(start), p8(tail), rest);   // @lib gow2 0036b3a4 memmove
        store_slots_shift_b2(sl);
    }
    store_used() = u32(store_used()) - u32(w(sl, 8));
}

// @gow2 000ca568  (GOW1 stream_slot_begin 0xb6168) a slot (re)written from now on: its old bytes dropped, it starts
// again (empty) at the store's end and is the stream's current slot
void store_slot_begin2(u8* sl) {
    if (u32(w(sl, 8)) != 0) store_slot_drop2(sl);
    const u32 end = u32(store_used()) + store_base();
    stream_current() = addr_of(sl);
    w(sl, 8) = 0u;
    w(sl, 4) = end;
    w(sl, 0) = end;
}

// @gow2 000ca49c  (GOW1 stream_slot_end 0xb60f0) writing a slot ends: its cursor back at its start, no current slot
void store_slot_end2(u8* sl) {
    w(sl, 4) = u32(w(sl, 0));
    stream_current() = 0u;
}

// @gow2 000caab8  (GOW1 stream_write_slot 0xb680c) a whole slot written to the stream
void store_slot_write2(u8* sl) { stream_write2(p8(w(sl, 0)), u32(s32(w(sl, 8)))); }

// @gow2 000f46fc  (GOW2 only) the store's old entries dropped: with 0x54ed08 set, each entry no record holds whose
// second word lies in 0 .. 0x54ed08 - 1 is marked gone (0, -1); then the entries left are packed down (the gone ones'
// slots taken out of the store), the records' entry numbers following them. 0x54ed08 back to -1.
void store_drop_old2() {
    const s32 limit = g_0054ed08;
    if (limit < 0) return;
    const s32 count = entry_count();
    if (count <= 0) {
        g_0054ed08 = -1;
        return;
    }
    auto rec_entry = [](s32 r) -> be<s16>& { return at<be<s16>>(record(r), 0x70); };
    s32 left = count;
    for (s32 i = 0; i < count; ++i) {
        if (rec_entry(0) == i || rec_entry(1) == i) continue;
        const s32 age = s32(w(entry(i), 4));
        if (age < 0 || limit <= age) continue;
        --left;
        w(entry(i), 4) = 0xffffffffu;
        w(entry(i), 0) = 0u;
    }
    if (count == left) {
        g_0054ed08 = -1;
        return;
    }
    s32 to = 0;
    for (s32 i = 0; i < count; ++i) {
        u8* e = entry(i);
        u8* sl = e + 8;
        const u32 name = w(e, 0);
        if (name == 0) {
            store_slot_drop2(sl);
            w(sl, 8) = 0u;
            w(sl, 4) = 0u;
            w(sl, 0) = 0u;
            continue;
        }
        if (i != to) {
            u8* d = entry(to);
            std::memcpy(d + 8, sl, 0xc);
            w(d, 0) = name;
            w(d, 4) = u32(w(e, 4));
            w(e, 0) = 0u;
            w(e, 4) = 0xffffffffu;
            w(sl, 8) = 0u;
            w(sl, 4) = 0u;
            w(sl, 0) = 0u;
            if (rec_entry(0) == i) rec_entry(0) = s16(to);
            else if (rec_entry(1) == i) rec_entry(1) = s16(to);
        }
        ++to;
    }
    w(g_0058c6d0, 0) = u32(left);
    g_0054ed08 = -1;
}

// ---- the saved objects the records keep

// @gow2 0039b55c  (GOW1 saved_obj_slot_14 shape) a saved object's slot 5: none
void* saved_obj_none_a2(void*) { return nullptr; }
// @gow2 0039b564  (GOW1 saved_obj_slot_18) a saved object's slot 6: none
void* saved_obj_none_b2(void*) { return nullptr; }

// The base table 0x5112f0 (GOW1 g_saved_obj_vt 0x4d12f0 in behaviours.cpp, not built for gow2; earlier the
// gow2 link had a zeroed stub for it, and the GOW2 code wrote the PS3 address 0x5112f0 itself). Its slots: the
// base destructor 0x39ba80 and destroy 0x39ba50 (the same code as GOW1's 0x34ddf8 / 0x34ddc8), three pure slots
// (0x390828), none / none (0x39b55c / 0x39b564), save 0x39bb30, load 0x39ba8c, three nulls.
void saved_obj_save2(SavedObj* o);   // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);   // 0x39ba8c
namespace {
void saved_obj_base_dtor2(SavedObj* o) { o->vt = &g_saved_obj_vt; }   // (0x39ba80)
void saved_obj_base_destroy2(SavedObj* o) {                           // (0x39ba50)
    o->vt = &g_saved_obj_vt;
    mem::free_checked(o);
}
u32 saved_obj_pure2(SavedObj*) { sdk::pure_virtual_called(); }       // (0x390828)
void* saved_obj_base_none_a2(SavedObj*, void*) { return nullptr; }   // (0x39b55c)
engine::Instance* saved_obj_base_none_b2(SavedObj*, void*, be<u16>*, be<u16>*) { return nullptr; }   // (0x39b564)
}  // namespace
extern const SavedObjVt g_saved_obj_vt = {
    saved_obj_base_dtor2, saved_obj_base_destroy2, saved_obj_pure2, saved_obj_pure2, saved_obj_pure2,
    saved_obj_base_none_a2, saved_obj_base_none_b2, saved_obj_save2, saved_obj_load2, nullptr, nullptr, nullptr,
};

// the other kinds' small slots (their tables in breakable2 / chest2 / io_tandf2 / reactive2)
// @gow2 003a7260 @gow2 003a729c @gow2 003a72d8 @gow2 003a7314 @gow2 0039ba80 @gow2 003a70f8 @gow2 003a7224  back to the base table
void saved_obj_dtor2(void* o) { *static_cast<be<u32>*>(o) = addr_of(&g_saved_obj_vt); }
// @gow2 000f4144  the data's offset
u32 saved_data_offset_c2(void*) { return 0xc; }
// @gow2 000f4154 @gow2 000f415c @gow2 000f4164  the data's offset (past the live object and its taken word)
u32 saved_data_offset_14_2(void*) { return 0x14; }
namespace {
void destroy_into(void* o, u32 pool) {
    saved_obj_dtor2(o);
    mem::pool_free(ptr<mem::Pool>(u32(g_00575200[pool])), o);
}
}  // namespace
// @gow2 003a72e4  a saved broken entry destroyed (entity pool 7, 0x18744)
void saved_broken_destroy2(void* o) { destroy_into(o, 7); }
// @gow2 003a7230  a saved chest destroyed (entity pool 5, 0x186e4)
void saved_chest_destroy2(void* o) { destroy_into(o, 5); }
// @gow2 003a726c  a saved TandF entry destroyed (entity pool 4, 0x186b4)
void saved_tandf_destroy2(void* o) { destroy_into(o, 4); }
// @gow2 003a72a8  a saved reactive entry destroyed (entity pool 3, 0x18684)
void saved_reactive_destroy2(void* o) { destroy_into(o, 3); }
// @gow2 003a706c  kinds
u32 saved_broken_kind2(void*) { return 0x1b; }
// @gow2 003a708c
u32 saved_chest_kind2(void*) { return 0x23; }
// @gow2 003a709c
u32 saved_tandf_kind2(void*) { return 0x27; }
// @gow2 003a70ac
u32 saved_reactive_kind2(void*) { return 0x2b; }
// @gow2 003a7074  data sizes
u32 saved_broken_data_size2(void*) { return 2; }
// @gow2 003a7094
u32 saved_chest_data_size2(void*) { return 9; }
// @gow2 003a70a4
u32 saved_tandf_data_size2(void*) { return 6; }
// @gow2 003a70b4
u32 saved_reactive_data_size2(void*) { return 0x16; }

// the spawn and level object records' small slots (GOW1 script_spawn.cpp's; that file is not built for gow2)
// @gow2 003a70bc @gow2 003a7134  back to the base table
void saved_spawn_dtor(SavedObj* o) { *reinterpret_cast<be<u32>*>(o) = addr_of(&g_saved_obj_vt); }
// @gow2 003a6fcc @gow2 0048e260  a spawn record's kind (0x48e260: the same code)
u32 saved_spawn_kind(SavedObj*) { return 3; }
// @gow2 000f4114 @gow2 000f411c  its data's offset
u32 saved_spawn_data_offset(SavedObj*) { return 0xc; }
// @gow2 003a701c  a level object record's kind
u32 saved_level_obj_kind(SavedObj*) { return 7; }
// @gow2 003a7024  its data's size
u32 saved_level_obj_data_size(SavedObj*) { return 0x32; }

namespace {
using VFn = void (*)();
const u32 kSavedObjBaseVt = addr_of(&g_saved_obj_vt);   // the base table 0x5112f0, put back by the destructors as the PS3 does

void saved_instance_dtor2(SavedObj* o) { w(o, 0) = kSavedObjBaseVt; }   // @gow2 003a7170
void saved_instance_destroy2(SavedObj* o) {                              // @gow2 003a7140
    w(o, 0) = kSavedObjBaseVt;
    mem::pool_free(ptr<mem::Pool>(u32(g_00575200[11])), o);   // (0x18804)
}
u32 saved_instance_kind2(SavedObj*) { return 0xb; }        // @gow2 003a702c
u32 saved_data_offset_c2b(SavedObj*) { return 0xc; }       // @gow2 000f4124 @gow2 000f4134 @gow2 000f412c
u32 saved_instance_data_size2(SavedObj*) { return 0x1c; }  // @gow2 003a7034 @gow2 003a8d28 @gow2 003aed60
void saved_timer_dtor2(SavedObj* o) { w(o, 0) = kSavedObjBaseVt; }      // @gow2 003a71e8
void saved_timer_destroy2(SavedObj* o) {                                 // @gow2 003a71b8
    w(o, 0) = kSavedObjBaseVt;
    mem::pool_free(ptr<mem::Pool>(u32(g_00575200[9])), o);    // (0x187a4)
}
u32 saved_timer_kind2(SavedObj*) { return 0x13; }          // @gow2 003a704c
u32 saved_timer_data_size2(SavedObj*) { return 0xa; }      // @gow2 003a7054

#define R(f) reinterpret_cast<VFn>(f)
const VFn k_saved_instance_vt2[] = {
    R(saved_instance_dtor2), R(saved_instance_destroy2), R(saved_instance_kind2), R(saved_data_offset_c2b),
    R(saved_instance_data_size2), R(saved_obj_none_a2), R(saved_obj_none_b2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};   // 0x512200
const VFn k_saved_timer_vt2[] = {
    R(saved_timer_dtor2), R(saved_timer_destroy2), R(saved_timer_kind2), R(saved_data_offset_c2b),
    R(saved_timer_data_size2), R(saved_obj_none_a2), R(saved_obj_none_b2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};   // 0x5121a0
void saved_delay_dtor2(SavedObj* o) { w(o, 0) = kSavedObjBaseVt; }      // @gow2 003a71ac
void saved_delay_destroy2(SavedObj* o) {                                 // @gow2 003a717c
    w(o, 0) = kSavedObjBaseVt;
    mem::pool_free(ptr<mem::Pool>(u32(g_00575200[10])), o);   // (0x187d4)
}
u32 saved_delay_kind2(SavedObj*) { return 0xf; }           // @gow2 003a703c
u32 saved_delay_data_size2(SavedObj*) { return 0xa; }      // @gow2 003a7044 (and the offset 0xc: 0xf412c)
const VFn k_saved_delay_vt2[] = {
    R(saved_delay_dtor2), R(saved_delay_destroy2), R(saved_delay_kind2), R(saved_data_offset_c2b),
    R(saved_delay_data_size2), R(saved_obj_none_a2), R(saved_obj_none_b2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};   // 0x5121d0
#undef R
}  // namespace

// @gow2 000197f4  (GOW1 saved_delay_alloc 0x19ff0) a saved delay from entity pool 10 (the size argument is not used)
u8* saved_delay_alloc2(u32) { return static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[10])))); }

// @gow2 000149c8 @gow2 0001ac64  (GOW1 saved_delay_construct) a saved delay (0x18 bytes): +0xc time, +0x10 handler id, +0x12 / +0x14
void saved_delay_construct2(u8* s, u16 handler_id, f32 time, u16 a, u16 b) {
    w(s, 4) = 0u;
    w(s, 8) = 0u;
    w(s, 0) = kSavedObjBaseVt;
    at<be<u16>>(s, 0x14) = b;
    w(s, 0) = addr_of(k_saved_delay_vt2);
    at<be<u16>>(s, 0x10) = handler_id;
    at<be<f32>>(s, 0xc) = time;
    at<be<u16>>(s, 0x12) = a;
}

// @gow2 00019824  (GOW1 saved_delay_keep 0x1a020) a handler's time kept in its record's list 2 (the one kept for it
// updated, else a new one at the end)
void saved_delay_keep2(f32 time, LevelScriptObj* h, u32 a, u32 b) {
    u8* hb = reinterpret_cast<u8*>(h);
    u8* list = g_0058cabc + 0x7c * s32(at<be<s16>>(hb, 0x4e)) + 0x30;
    const u16 id = at<be<u16>>(hb, 0x46);
    for (u32 n = w(list, 0); n != addr_of(list); n = w(p8(n), 0)) {
        u8* s = reinterpret_cast<u8*>(saved_of(n));
        if (at<be<u16>>(s, 0x10) != id) continue;
        at<be<f32>>(s, 0xc) = time;
        at<be<u16>>(s, 0x12) = u16(a);
        at<be<u16>>(s, 0x14) = u16(b);
        return;
    }
    u8* s = saved_delay_alloc2(0x18);
    saved_delay_construct2(s, id, time, u16(a), u16(b));
    push_back2(list, s);
}

// @gow2 0001495c @gow2 0001ac98  (GOW1 saved_instance_construct 0x15574) a saved instance (0x28 bytes): +0xc node id, +0xe stopped
// bits, +0x10 joints, +0x14 scale * 255, +0x15 paused, +0x16 clip, +0x18 time, +0x1c rate, +0x20 flags, +0x24 sounds
void saved_instance_construct2(u8* s, u16 node_id, u16 stopped, u32 joints, u8 paused, s16 clip, f32 scale,
                               f32 anim_time, f32 anim_rate, u32 anim_flags, u32 sounds) {
    w(s, 4) = 0u;
    w(s, 8) = 0u;
    w(s, 0) = kSavedObjBaseVt;
    at<be<s16>>(s, 0x16) = clip;
    w(s, 0x24) = sounds;
    w(s, 0) = addr_of(k_saved_instance_vt2);
    w(s, 0x20) = anim_flags;
    at<be<u16>>(s, 0xc) = node_id;
    at<be<u16>>(s, 0xe) = stopped;
    w(s, 0x10) = joints;
    s[0x15] = paused;
    at<be<f32>>(s, 0x18) = anim_time;
    at<be<f32>>(s, 0x1c) = anim_rate;
    s[0x14] = u8(s32(scale * 255.0f));   // (fctiwz: truncated, the low byte kept)
}

// @gow2 000149fc @gow2 0001ac30  (GOW1 saved_timer_construct 0x15614) a saved timer (0x18 bytes): +0xc time, +0x10 handler id,
// +0x12 entity id, +0x14 node id
void saved_timer_construct2(u8* s, f32 time, u16 handler_id, u16 entity_id, u16 node_id) {
    w(s, 4) = 0u;
    w(s, 8) = 0u;
    w(s, 0) = kSavedObjBaseVt;
    at<be<f32>>(s, 0xc) = time;
    w(s, 0) = addr_of(k_saved_timer_vt2);
    at<be<u16>>(s, 0x10) = handler_id;
    at<be<u16>>(s, 0x12) = entity_id;
    at<be<u16>>(s, 0x14) = node_id;
}

// @gow2 00019978  a saved instance from entity pool 11 (the size argument is not used)
u8* saved_instance_alloc2(u32) { return static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[11])))); }
// @gow2 000197c4  a saved timer from entity pool 9 (the size argument is not used)
u8* saved_timer_alloc2(u32) { return static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[9])))); }

// @gow2 00017a68  (GOW1 instance_save_mode 0x187dc) an instance's save mode (+0xf0): 1 with flag 0x400, 2 with
// 0x800, else 0
s32 instance_save_mode2(engine::Instance* in) {
    const u16 fl = at<be<u16>>(in, 0xf0);
    if (fl & 0x400) return 1;
    return (fl & 0x800) ? 2 : 0;
}

// @gow2 0001c418  (GOW1 instance_state_save 0x1a19c) an instance's state kept in the record (list 1, replacing what
// was kept for it), when anything about it is not as the level starts it. GOW2's classes: stopped bits 0..6 for the
// children of classes 0x17 0xf 0x19 0x20 0x15 0x14 4 (SCR_Entities' own class 4 object skipped) not active; each class
// 16 child not active by its +0x44 object's state (slot 2): 0 0x100, 1 0x800, 2 0x200, 3 0x400, 5 0x1000; the model's
// joint flags (+0x58, count +0x60, up to 32); the scale of the first class 0x17 / 0xf / 0x20 child (+0xbc); the
// animation player (class 3): paused bit, time, rate (+0x2c), flags, clip; the sounds (class 21, up to 13): their
// modes (+0x94; 0 when the mode's sound +0x80 + 4 * mode does not loop), base 5.
void instance_state_save2(u8* rec, engine::Instance* in) {
    u8* list = rec + 0x28;
    const u16 node = node_id2(in);
    for (u32 n = w(list, 0); n != addr_of(list); n = w(p8(n), 0)) {
        SavedObj* s = saved_of(n);
        if (at<be<u16>>(s, 0xc) != node) continue;
        u8* l = reinterpret_cast<u8*>(s) + 4;
        const u32 next = w(l, 0), prev = w(l, 4);
        w(p8(prev), 0) = next;
        w(l, 0) = 0u;
        w(p8(next), 4) = prev;
        w(l, 4) = 0u;
        s->vt->destroy(s);
        break;
    }

    static constexpr u32 k_stopped[] = {0x17, 0xf, 0x19, 0x20, 0x15, 0x14, 4};   // 0x4b9890
    u32 stopped = 0;
    for (u32 i = 0; i < 7; ++i) {
        const u32 cls = k_stopped[i];
        for (u8* o = first_child2(in, cls); o; o = next_child2(o)) {
            if (cls == 4 && u32(w(o, 0x48)) == bfn<void(u8*)>::to_addr(scr_entities_release2)) continue;
            if (!obj_active(o)) {
                stopped |= 1u << i;
                break;
            }
        }
    }
    for (u8* o = first_child2(in, 16); o; o = next_child2(o)) {
        if (obj_active(o)) continue;
        switch (engine::vcall<u32>(p8(w(o, 0x44)), 2)) {
        case 0: stopped |= 0x100; break;
        case 1: stopped |= 0x800; break;
        case 2: stopped |= 0x200; break;
        case 3: stopped |= 0x400; break;
        case 5: stopped |= 0x1000; break;
        default: break;
        }
    }

    u32 joints = 0xffffffffu;
    u8* model = p8(w(in, 0xfc));
    if (const u32 flags = w(model, 0x58)) {
        s32 n = at<be<u16>>(model, 0x60);
        if (n > 0x20) n = 0x20;
        for (s32 j = 0; j < n; ++j)
            if (u32(*ptr<be<u32>>(flags + 4 * u32(j))) == 0) joints &= ~(1u << j);
    }

    static constexpr u32 k_scale[] = {0x17, 0xf, 0x20};   // 0x4b98b0
    f32 scale = 1.0f;
    for (u32 cls : k_scale) {
        if (u8* o = first_child2(in, cls)) {
            scale = f(o, 0xbc);
            break;
        }
    }

    u8* anim = first_child2(in, 3);
    u32 paused = 0;
    s32 clip = -1;
    f32 anim_time = 0.0f, anim_rate = 0.0f;
    u32 anim_flags = 0;
    if (anim) {
        paused = (at<be<u16>>(anim, 4) >> 2) & 1;   // state bit 4 (asm 0x1c77c)
        anim_time = engine::anim_player_time2(anim);
        anim_rate = f(anim, 0x2c);
        anim_flags = engine::anim_player_flags(reinterpret_cast<engine::Obj*>(anim));
        clip = anim_player_clip2(reinterpret_cast<engine::Obj*>(anim));
    }

    u32 sounds = 0;
    s32 count = 0;
    for (u8* o = first_child2(in, 0x15); o;) {
        u32 mode = w(o, 0x94);
        if (mode - 1 <= 3) {
            if (const u32 snd = w(o, 0x80 + 4 * mode))
                if (!engine::sound_loops(ptr<engine::ObjDef>(snd))) mode = 0;
        }
        sounds = sounds * 5 + mode;
        const bool last = count == 0xc;
        ++count;
        if (last) break;
        o = next_child2(o);
    }

    if (u16(stopped) == 0 && joints == 0xffffffffu && scale == 1.0f && !anim && count == 0) return;
    u8* s = saved_instance_alloc2(0x28);
    saved_instance_construct2(s, node, u16(stopped), joints, u8(paused), s16(clip), scale, anim_time, anim_rate,
                              anim_flags, sounds);
    push_back2(list, s);
}

// @gow2 0001c9a0  (GOW1 level_handlers_keep_instances 0x1b018) the handlers' instances in save mode 2 kept again
// (mode 1, their state saved; once each)
void level_handlers_keep_instances2(u8* rec) {
    u32 last = 0;
    for (s32 i = 0; i < s32(at<be<u16>>(rec, 0x72)); ++i) {
        const u32 o = *ptr<be<u32>>(u32(w(rec, 0x74)) + 4 * u32(i));
        if (!o) continue;
        const u32 in = w(p8(o), 0x5c);
        if (!in || in == last) continue;
        last = in;
        if (instance_save_mode2(ptr<engine::Instance>(in)) == 2) {
            instance_set_save_mode2(ptr<engine::Instance>(in), 1);
            instance_state_save2(rec, ptr<engine::Instance>(in));
        }
    }
}

// @gow2 0001ca88  (GOW1 level_handlers_save 0x1b69c) a level's handlers told it goes (message 7) and their instances'
// state kept (once each, those in save mode 1, which become mode 2); the record's saved timers (list 3) replaced by
// the script timers of its handlers
void level_handlers_save2(u8* rec) {
    u32 last = 0;
    for (s32 i = 0; i < s32(at<be<u16>>(rec, 0x72)); ++i) {
        const u32 o = *ptr<be<u32>>(u32(w(rec, 0x74)) + 4 * u32(i));
        if (!o) continue;
        auto* h = ptr<LevelScriptObj>(o);
        if (static const char* kl = std::getenv("GOWC_KEEPLOG"); kl && std::strstr(h->name.get(), kl))   // (PC test aid, b185)
            std::fprintf(stderr, "[keep] save rec %d %s fired %.2f\n", s32(s16(at<be<s16>>(rec, 0x70))), h->name.get(), f32(h->fired_at));
        h->vt->message(h, nullptr, 7);
        const u32 in = w(p8(o), 0x5c);
        if (!in || in == last) continue;
        last = in;
        if (instance_save_mode2(ptr<engine::Instance>(in)) == 1) {
            instance_set_save_mode2(ptr<engine::Instance>(in), 2);
            instance_state_save2(rec, ptr<engine::Instance>(in));
        }
    }
    u8* timers_kept = rec + 0x38;
    for (u32 n = w(timers_kept, 0); n != addr_of(timers_kept);) {
        SavedObj* s = saved_of(n);
        n = w(p8(n), 0);
        if (s) s->vt->destroy(s);
    }
    w(timers_kept, 0) = addr_of(timers_kept);
    w(timers_kept, 4) = addr_of(timers_kept);
    u8* timers = g_005706cc;
    for (u32 n = w(timers, 0); n != addr_of(timers); n = w(p8(n), 0)) {
        u8* t = p8(n);
        u8* h = p8(w(t, 8));
        if (g_0058cabc + 0x7c * s32(at<be<s16>>(h, 0x4e)) != rec) continue;
        const u16 id = at<be<u16>>(h, 0x46);
        u8* s;
        if (u8* e = p8(w(t, 0xc))) {
            u16 node = 0xffff;
            if (const u32 ein = w(e, 0x18)) node = node_id2(ptr<engine::Instance>(ein));
            s = saved_timer_alloc2(0x18);
            saved_timer_construct2(s, f(t, 0x10), id, at<be<u16>>(e, 0x22), node);
        } else {
            s = saved_timer_alloc2(0x18);
            saved_timer_construct2(s, f(t, 0x10), id, 0xffff, 0xffff);
        }
        push_back2(timers_kept, s);
    }
}

// ---- the live objects' state

// @gow2 00073818  (GOW1 push_object_state 0x67050) a goIO's state for its level's record (14 bytes at 0x577528): by
// its kind (+0x2bc): 0 its position (+0x110) and heading; 1 / 2 its animation time with +0x2a4 and -1 while its
// trigger (+0x290) runs (byte 3 bit 2, or a count in +0x3c), else (+0x2c1 bit 2, or its instance's kind bit 0x1000)
// the time just short of the end and -1; 3 / 4 1 when +0x2a0 is negative or its instance's kind has 0x10000 / 0x20000
const u8* push_object_state2(u8* o) {
    u8* s = g_00577520;
    if (s[0] == 0) s[0] = 1;
    at<be<f32>>(s, 8) = 0.0f;
    at<be<s16>>(s, 0x14) = 0;
    at<be<f32>>(s, 0x10) = 0.0f;
    at<be<f32>>(s, 0xc) = 0.0f;
    u8* in = p8(w(o, 4));
    auto anim_end = [&]() {
        f32 t = engine::anim_player_time2(p8(w(o, 0x294))) - 1.0e-6f;   // (0x53a394)
        if (t < 0.0f) t = 0.0f;
        at<be<f32>>(s, 8) = t;
        at<be<f32>>(s, 0xc) = -1.0f;
    };
    switch (at<be<u16>>(o, 0x2bc)) {
    case 0: {
        at<be<f32>>(s, 8) = f(o, 0x110);
        at<be<f32>>(s, 0xc) = f(o, 0x114);
        at<be<f32>>(s, 0x10) = f(o, 0x118);
        auto* n = reinterpret_cast<engine::WorldNode*>(in);
        const engine::Mat4* m = &n->local;
        if (s16(n->joint) != -1) {
            if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
            m = &n->world;
        }
        const f32 a = math::atan2_xy(-f32(m->m[2]), m->m[0]);
        at<be<s16>>(s, 0x14) = s16(s32((a * 32767.0f) / 3.14159274f));
        break;
    }
    case 1:
    case 2: {
        u8* trig = p8(w(o, 0x290));
        if ((trig[3] & 4) || s32(u32(w(trig, 0x3c)) & 0xfff) > 0) {
            at<be<f32>>(s, 8) = engine::anim_player_time2(p8(w(o, 0x294)));
            at<be<f32>>(s, 0xc) = f(o, 0x2a4);
            at<be<f32>>(s, 0x10) = -1.0f;
        } else if ((o[0x2c1] & 4) || (u32(w(in, 0xec)) & 0x1000)) {
            anim_end();
        }
        break;
    }
    case 3:
        if (f(o, 0x2a0) < 0.0f || (u32(w(in, 0xec)) & 0x10000)) at<be<f32>>(s, 8) = 1.0f;
        break;
    case 4:
        if (f(o, 0x2a0) < 0.0f || (u32(w(in, 0xec)) & 0x20000)) at<be<f32>>(s, 8) = 1.0f;
        break;
    default:
        break;
    }
    return s + 8;
}

// @gow2 00078fd4  (GOW1 tandf_state 0x6dc2c) a TandF actor's state for its level's record (its +0x204, 4 bytes)
const u8* tandf_state2(u8* t) {
    u8* s = g_00577570;
    if (s[0] == 0) s[0] = 1;
    at<be<f32>>(s, 8) = f(t, 0x204);
    return s + 8;
}

// @gow2 00098584  the fourth live kind's state (20 bytes): its creature's (+4) instance's position, its own +0x18
// word, the instance's heading (atan2_xy(-local m[2], m[0]) * 32767 / pi) and the creature's +0x170 rounded
void live9_state_fill2(u8* out, u8* o) {
    u8* c = p8(w(o, 4));
    u8* in = p8(w(c, 4));
    const f32 x = f(in, 0x50), z = f(in, 0x58);
    at<be<f32>>(out, 4) = f(in, 0x54);
    at<be<f32>>(out, 0) = x;
    at<be<f32>>(out, 8) = z;
    w(out, 0xc) = u32(w(o, 0x18));
    in = p8(w(c, 4));
    const f32 a = math::atan2_xy(-f(in, 0x28), f(in, 0x20));
    at<be<s16>>(out, 0x10) = s16(s32((a * 32767.0f) / 3.14159274f));
    at<be<s16>>(out, 0x12) = s16(s32(f(c, 0x170) + 0.5f));
}

// @gow2 00098634  ... into 0x577aa8
const u8* live9_state2(u8* o) {
    live9_state_fill2(g_00577aa8, o);
    return g_00577aa8;
}

// @gow2 000f4e7c  (GOW1 record_take_live_state 0xdb9a4) the record's saved push objects (list 6, 14 bytes at +0x16),
// chests (list 7, the open byte at +0x1c), TandF actors (list 8, 4 bytes at +0x16) and the fourth kind (list 9, 20
// bytes at +0x16) take their live objects' (+0xc) state; +0x10 set
void record_take_live_state2(u8* rec) {
    struct Kind {
        u32 list;
        const u8* (*state)(u8*);
        u32 at, n;
    };
    static const Kind k[] = {{0x50, push_object_state2, 0x16, 0xe},
                             {0x58, [](u8* c) -> const u8* { return chest_open_flag2(c); }, 0x1c, 1},
                             {0x60, tandf_state2, 0x16, 4},
                             {0x68, live9_state2, 0x16, 0x14}};
    for (const Kind& kd : k) {
        u8* head = rec + kd.list;
        for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
            u8* s = reinterpret_cast<u8*>(saved_of(n));
            const u32 live = w(s, 0xc);
            if (!live) continue;
            const u8* st = kd.state(p8(live));
            std::memcpy(s + kd.at, st, kd.n);
            w(s, 0x10) = 1u;
        }
    }
}

// ---- written

// @gow2 000f5c20  (GOW1 saved_list_write 0xdc9e0) a record list into the save stream: its count, then each object's
// data; with `destroy` the objects are destroyed and the list emptied
void saved_list_write2(u8* head, s32 destroy) {
    write_word(u32(list_length2(head)));
    for (u32 n = w(head, 0); n != addr_of(head);) {
        SavedObj* o = saved_of(n);
        o->vt->save(o);
        n = w(p8(n), 0);
        if (destroy) o->vt->destroy(o);
    }
    if (destroy) {
        w(head, 4) = addr_of(head);
        w(head, 0) = addr_of(head);
    }
}

namespace {
// a script group's entities: each one's object kind (a byte) and data (a level entity with no object gets its saved
// object made, written and released), then a 0 byte
void group_entities_write(u8* g) {
    u8* head = g + 0x14;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        auto* e = ptr<ScriptEntity>(n);
        if (std::getenv("GOWC_GRPLOG")) {   // (n1 test aid: each entity written)
            const u32 in = w(e, 0x18), d = in ? u32(w(p8(in), 0x1c)) : 0u;
            std::fprintf(stderr, "[grp]   ent %08x obj %08x inst %08x [%s] level %08x\n", n, u32(w(e, 0x1c)), in, d ? ptr<const char>(d + 8) : "-",
                         u32(w(e, 0x24)));
        }
        if (const u32 ob = w(e, 0x1c)) {
            auto* o = ptr<ScriptObj>(ob);
            write_byte(u8(o->vt->kind(o)));
            o->vt->save(o);
        } else if (w(e, 0x18)) {
            const u32 m = script_entity_saved_obj2(w(e, 0x24), e);
            if (!m) continue;
            auto* o = ptr<ScriptObj>(m);
            write_byte(u8(o->vt->kind(o)));
            o->vt->save(o);
            o->vt->release(o);
        }
    }
    write_byte(0);
}
}  // namespace

// @gow2 000f5d28  (GOW1 record_write 0xdcae8) a record into its store slot: +0x08 (8 bytes) twice, the words +0x10 ..
// +0x1c, lists 1..9, then its script groups (list 0: each one's key +0xc and entities); with `destroy` the saved
// state and the groups go
void record_write2(u8* rec, u8* slot, s32 destroy) {
    store_slot_begin2(slot);
    stream_write2(rec + 8, 8);
    stream_write2(rec + 8, 8);   // (the same 8 bytes twice, as on the PS3)
    for (u32 off = 0x10; off < 0x20; off += 4) write_word(w(rec, off));
    for (u32 k = 1; k < 10; ++k) saved_list_write2(rec + 0x20 + 8 * k, destroy);
    u8* groups = rec + 0x20;
    write_word(u32(list_length2(groups)));
    for (u32 n = w(groups, 0); n != addr_of(groups); n = w(p8(n), 0)) {
        group_log2("recsave", n);
        write_word(w(p8(n), 0xc));
        group_entities_write(p8(n));
    }
    if (destroy) script_groups_destroy2(addr_of(groups), 0);
    store_slot_end2(slot);
}

// @gow2 000f599c  (GOW2 only) the global script groups (0x575260) written: their count less one, then each group of
// no level or of the current save slot's level (its +0x88): its key and entities; with `destroy` all are destroyed
void script_groups_write2(s32 destroy) {
    u8* head = g_00575260;
    if (std::getenv("GOWC_GRPLOG")) std::fprintf(stderr, "[grp] write count %d (list %d)\n", list_length2(head) - 1, list_length2(head));
    write_word(u32(list_length2(head) - 1));
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* g = p8(n);
        if (const u32 lv = w(g, 8)) {
            u8* slot = p8(u32(g_00576644));
            const u32 zone = (u32(w(slot, 0x1c)) & 4) ? u32(w(slot, 0x14)) : 0u;
            if (zone != u32(w(p8(lv), 0x88))) {
                group_log2("skip", n);
                continue;
            }
        }
        group_log2("save", n);
        write_word(w(g, 0xc));
        group_entities_write(g);
    }
    if (destroy) script_groups_destroy2(addr_of(head), 0);
}

// @gow2 0001cdd0  (GOW1 global_vars_save 0x1ce5c) the GlobalData variables: the counts, the index, the entries, the
// strings (0x10 bytes in GOW2)
void global_vars_save2() {
    write_word(u32(g_0057216c));
    write_word(u32(g_00572170));
    stream_write2(g_005708f4, u32(s32(g_0057216c) * 2));
    stream_write2(g_005710f4, u32(s32(g_00572170) * 0x1c));
    stream_write2(g_0057215c, 0x10);
}

// @gow2 0001d0fc  (GOW1 level_vars_save 0x1ce04) the LevelData variables
void level_vars_save2() {
    write_word(u32(g_00575180));
    stream_write2(g_00572180, u32(s32(g_00575180) * 8));
}

// @gow2 0001d034  (GOW1 fade_save 0x1cd3c) the screen fade
void fade_save2() {
    for (u32 off = 0; off < 0x18; off += 4) stream_write2(g_005751e8 + off, 4);
}

// @gow2 0001d154  (GOW1 script_vars_save 0x1cf0c) the script variables saved
void script_vars_save2() {
    global_vars_save2();
    level_vars_save2();
    fade_save2();
}

// @gow2 000f6314  (GOW1 records_save 0xdce5c) the visited levels saved: the store's old entries dropped; the script
// time, 0x5433e8, 0x575190, the entry count; each record in use keeps its handlers' and live objects' state and is
// written to its entry's slot; the script variables; the script groups; then each entry: its two name words, its
// slot's size and the slot
void records_save2() {
    store_drop_old2();
    stream_write2(&g_00575268, 4);
    write_word(u32(g_005433e8));
    write_word(u32(g_00575190));
    write_word(u32(entry_count()));
    for (s32 r = 0; r < 2; ++r) {
        u8* rec = record(r);
        if (!w(rec, 0x78)) continue;
        level_handlers_save2(rec);
        level_handlers_keep_instances2(rec);
        record_take_live_state2(rec);
        record_write2(rec, entry(s16(at<be<s16>>(rec, 0x70))) + 8, 0);
    }
    script_vars_save2();
    script_groups_write2(0);
    for (s32 i = 0; i < entry_count(); ++i) {
        u8* e = entry(i);
        write_word(w(e, 0));
        write_word(w(e, 4));
        write_word(w(e, 0x10));
        if (u32(w(e, 0x10)) != 0) store_slot_write2(e + 8);
    }
}

// =========================================================================================================
// the read side (a checkpoint read back)

namespace {
// a saved object of the push kind (list 6, table 0x512110) and of kind 0x17 (list 4, table 0x512170)
void saved_push_destroy2(void* o) { destroy_into(o, 6); }      // @gow2 003a71f4  (entity pool 6, 0x18714)
u32 saved_push_kind2(void*) { return 0x1f; }                   // @gow2 003a707c
u32 saved_push_data_size2(void*) { return 0x10; }              // @gow2 003a7084
void saved_k17_destroy2(void* o) { destroy_into(o, 8); }       // @gow2 003a7320  (entity pool 8, 0x18774)
u32 saved_k17_kind2(void*) { return 0x17; }                    // @gow2 003a705c
u32 saved_k17_data_size2(void*) { return 2; }                  // @gow2 003a7064
#define R(f) reinterpret_cast<VFn>(f)
const VFn k_saved_push_vt2[] = {
    R(saved_obj_dtor2), R(saved_push_destroy2), R(saved_push_kind2), R(saved_data_offset_14_2),
    R(saved_push_data_size2), R(saved_obj_none_a2), R(saved_obj_none_b2), R(saved_obj_save2),
    R(saved_live_load2), nullptr, nullptr, nullptr};   // 0x512110
const VFn k_saved_k17_vt2[] = {
    R(saved_obj_dtor2), R(saved_k17_destroy2), R(saved_k17_kind2), R(saved_data_offset_c2),
    R(saved_k17_data_size2), R(saved_obj_none_a2), R(saved_obj_none_b2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};   // 0x512170
#undef R
}  // namespace

// @gow2 00026054 @gow2 00026100 @gow2 000261ac @gow2 00026258  (GOW1 the live kinds' load) a live kind's data read
// back from the save stream; its taken word (+0x10) set
void saved_live_load2(void* o) {
    auto* s = static_cast<SavedObj*>(o);
    const u32 off = s->vt->data_offset(s);
    const u32 n = s->vt->data_size(s);
    stream_read2(static_cast<u8*>(o) + off, n);
    w(o, 0x10) = 1u;
}

// @gow2 00019734  a saved push object from entity pool 6 (the size argument is not used)
void* saved_push_alloc2(u32) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[6]))); }
u8* visited_record_of2(u32 level);   // 0xf4648 (script_spawn2.cpp)

// @gow2 000f53e8  (GOW1 saved_push_find 0xdc6f4: the same code; GOW2's record list at +0x50, the node id at the
// definition's +0x20, its own tables; checked against the asm) the push object's entry in its level's record (found
// by node id, or added at the end) points at the object; 1 and the saved 14 state bytes when that entry was saved
s32 saved_push_find2(engine::Instance* in, u8* state, void* push) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* r = visited_record_of2(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88)));
    if (!r) return 0;
    u8* head = r + 0x50;
    const u16 id = *reinterpret_cast<be<u16>*>(ptr<u8>(u32(w(in, 0x1c))) + 0x20);
    for (u32 n = w(head, 0); n != addr_of(head); n = w(ptr<u8>(n), 0)) {
        u8* o = n ? ptr<u8>(n - 4) : nullptr;
        if (u16(*reinterpret_cast<be<u16>*>(o + 0x14)) != id) continue;
        w(o, 0xc) = addr_of(push);
        if (u32(w(o, 0x10)) == 0) return 0;
        for (int i = 0; i < 0x0e; ++i) state[i] = o[0x16 + i];
        return 1;
    }
    auto* o = static_cast<u8*>(saved_push_alloc2(0x24));
    w(o, 4) = 0u;
    w(o, 8) = 0u;
    saved_obj_dtor2(o);   // (the base table 0x5112f0 first, as the PS3 does; replaced at once)
    w(o, 0xc) = addr_of(push);
    w(o, 0) = addr_of(k_saved_push_vt2);
    w(o, 0x10) = 0u;
    *reinterpret_cast<be<u16>*>(o + 0x14) = id;
    const u32 tail = w(head, 4);
    w(o, 4) = addr_of(head);
    w(head, 4) = addr_of(o + 4);
    w(o, 8) = tail;
    w(ptr<u8>(tail), 0) = addr_of(o + 4);
    return 0;
}

// (port accessor) the kind 0x17 table 0x512170, for entries made elsewhere (game_systems2.cpp's grapple points)
u32 saved_k17_table2() { return addr_of(k_saved_k17_vt2); }

// @gow2 00019794  a saved kind 0x17 entry from entity pool 8 (the size argument is not used)
void* saved_k17_alloc2(u32) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[8]))); }

// @gow2 0001b800 @gow2 0001b888  (GOW1 script_entity_init_obj 0x1c084) a script entity (0xa8 bytes) made for a saved object read
// back: no links, no instance, offset (0, 0, 0, 1), its object; +0x28 set (GOW1: 0); the 12 words at +0x30 and at
// +0x78 cleared and the 12 halfwords at +0x60 set to -1
void script_entity_init_obj2(u8* e, u32 obj) {
    w(e, 0) = 0u;
    w(e, 4) = 0u;
    w(e, 0x18) = 0u;
    at<be<f32>>(e, 8) = 0.0f;
    at<be<f32>>(e, 0x14) = 1.0f;
    at<be<f32>>(e, 0x10) = 0.0f;
    at<be<f32>>(e, 0xc) = 0.0f;
    w(e, 0x2c) = 0u;
    w(e, 0x1c) = obj;
    w(e, 0x28) = 1u;
    at<be<u16>>(e, 0x20) = 0;
    at<be<u16>>(e, 0x22) = 0;
    w(e, 0x24) = 0u;
    for (u32 i = 0; i < 12; ++i) {
        w(e, 0x30 + 4 * i) = 0u;
        w(e, 0x78 + 4 * i) = 0u;
        at<be<u16>>(e, 0x60 + 2 * i) = 0xffff;
    }
}

// @gow2 000ca48c  the store emptied
void store_reset2() { store_used() = 0u; }

// @gow2 000f4a70  (Internal3 0x67) only the levels in use kept: each visited record in use (+0x78) gets its entry
// (+0x70) moved to the front (record 0 to entry 0, record 1 to the next), the kept entries' +8..+0x10 cleared and
// the rest emptied (+4 -1); then the store emptied
void visited_levels_keep_current2() {
    s32 k = 0;
    for (u32 r = 0; r < 2; ++r) {
        u8* rec = g_0058cabc + r * 0x7c;
        if (w(rec, 0x78) == 0) continue;
        const s32 i = s16(at<be<u16>>(rec, 0x70));
        if (i != k) {
            u8* from = entry(i);
            u8* to = entry(k);
            for (u32 o = 0; o < 0x14; o += 4) w(to, o) = u32(w(from, o));
            at<be<u16>>(rec, 0x70) = u16(k);
        }
        u8* e = entry(k);
        w(e, 0x10) = 0u;
        w(e, 0xc) = 0u;
        w(e, 8) = 0u;
        ++k;
    }
    for (s32 i = k; i < entry_count(); ++i) {
        u8* e = entry(i);
        w(e, 4) = 0xffffffffu;
        w(e, 0) = 0u;
        w(e, 0x10) = 0u;
        w(e, 0xc) = 0u;
        w(e, 8) = 0u;
    }
    w(g_0058c6d0, 0) = u32(k);
    store_reset2();
}

// @gow2 000ca4b4  (GOW1 stream_set_current) slot `sl` read from now on
void store_slot_read_begin2(u8* sl) { stream_current() = addr_of(sl); }

// @gow2 000ca4c0  (GOW1 stream_slot_end_read) reading a slot ends: its cursor back at its start, no current slot
void store_slot_read_end2(u8* sl) {
    w(sl, 4) = u32(w(sl, 0));
    stream_current() = 0u;
}

// @gow2 000ca924  (GOW1 stream_slot_read_new 0xb6634) a new slot at the store's end, filled with the next n bytes read
void store_slot_read_new2(u8* sl, u32 n) {
    w(sl, 0) = store_base() + u32(store_used());
    store_used() = u32(store_used()) + n;
    w(sl, 8) = n;
    w(sl, 4) = u32(w(sl, 0));
    stream_read2(p8(u32(w(sl, 0))), n);
}

namespace {
s32 read_count() {
    be<s32> n;
    stream_read2(&n, 4);
    return s32(n);
}

// a saved object made for reading back (links cleared, the base table then its own; with `live` its live object
// +0xc and taken word +0x10 cleared), appended to the list at `head` and read (its slot 0x20)
void saved_read_one(u8* head, u8* o, u32 vt, bool live) {
    w(o, 8) = 0u;
    w(o, 0) = kSavedObjBaseVt;
    if (live) w(o, 0x10) = 0u;
    w(o, 0) = vt;
    if (live) w(o, 0xc) = 0u;
    const u32 tail = w(head, 4);
    w(o, 4) = addr_of(head);
    w(head, 4) = addr_of(o + 4);
    w(o, 8) = tail;
    w(p8(tail), 0) = addr_of(o + 4);
    auto* s = reinterpret_cast<SavedObj*>(o);
    s->vt->load(s);
}

// `n` script groups read back into the list at `head` (each: its key, then its entities' saved objects by kind
// byte: 3 a spawn record, 7 a level object record, 0 ends the group; any other kind is a null object, which the PS3
// calls through as it is)
void groups_read(u8* head, s32 n) {
    while (n-- > 0) {
        be<u32> key;
        stream_read2(&key, 4);
        auto* g = reinterpret_cast<u8*>(script_group_alloc2(0x1c));
        script_group_init(reinterpret_cast<ScriptGroup*>(g), u32(key));
        const u32 tail = w(head, 4);
        w(g, 0) = addr_of(head);
        w(head, 4) = addr_of(g);
        w(p8(tail), 0) = addr_of(g);
        w(g, 4) = tail;
        u8* ents = g + 0x14;
        for (;;) {
            u8 kind;
            stream_read2(&kind, 1);
            if (kind == 0) break;
            u8* o = nullptr;
            if (kind == 3) {
                o = static_cast<u8*>(entity_pool13_alloc2(0x40));
                w(o, 8) = 0u;
                w(o, 4) = 0u;
                w(o, 0) = kSavedObjBaseVt;
                w(o, 0) = saved_spawn_vt_addr2();
            } else if (kind == 7) {
                o = static_cast<u8*>(entity_pool12_alloc2(0x40));
                w(o, 8) = 0u;
                w(o, 4) = 0u;
                w(o, 0) = kSavedObjBaseVt;
                w(o, 0) = saved_level_obj_vt_addr2();
            }
            auto* s = reinterpret_cast<SavedObj*>(o);
            s->vt->load(s);
            auto* e = reinterpret_cast<u8*>(script_entity_alloc2(0xa8));
            script_entity_init_obj2(e, addr_of(o));
            const u32 etail = w(ents, 4);
            w(e, 0) = addr_of(ents);
            w(ents, 4) = addr_of(e);
            w(e, 4) = etail;
            w(p8(etail), 0) = addr_of(e);
        }
        group_log2("read", addr_of(g));
    }
}
}  // namespace

// @gow2 000f6c88  (GOW1 record_read 0xdd378) a visited level's record read back from its store slot (record_write2's
// mirror; nothing when the slot is empty): +0x00 and +0x08 (8 bytes each), the words +0x10..+0x1c, lists 1..9 of
// saved state, then the script groups (list 0)
void record_read2(u8* rec, u8* slot) {
    if (u32(w(slot, 8)) == 0) return;
    store_slot_read_begin2(slot);
    stream_read2(rec, 8);
    stream_read2(rec + 8, 8);
    for (u32 off = 0x10; off < 0x20; off += 4) stream_read2(rec + off, 4);
    struct Kind {
        void* (*alloc)(u32);
        u32 size;
        u32 vt;
        bool live;
    };
    const Kind k[9] = {
        {reinterpret_cast<void* (*)(u32)>(saved_instance_alloc2), 0x28, addr_of(k_saved_instance_vt2), false},
        {reinterpret_cast<void* (*)(u32)>(saved_delay_alloc2), 0x18, addr_of(k_saved_delay_vt2), false},
        {reinterpret_cast<void* (*)(u32)>(saved_timer_alloc2), 0x18, addr_of(k_saved_timer_vt2), false},
        {saved_k17_alloc2, 0x10, addr_of(k_saved_k17_vt2), false},
        {saved_broken_alloc2, 0x10, saved_broken_vt_addr2(), false},
        {saved_push_alloc2, 0x24, addr_of(k_saved_push_vt2), true},
        {saved_chest_alloc2, 0x20, saved_chest_vt_addr2(), true},
        {saved_tandf_alloc2, 0x1c, saved_tandf_vt_addr2(), true},
        {saved_reactive_alloc2, 0x2c, saved_reactive_vt_addr2(), true},
    };
    for (u32 i = 0; i < 9; ++i) {
        s32 n = read_count();
        while (n-- > 0) saved_read_one(rec + 0x28 + 8 * i, static_cast<u8*>(k[i].alloc(k[i].size)), k[i].vt, k[i].live);
    }
    groups_read(rec + 0x20, read_count());
    store_slot_read_end2(slot);
}

// @gow2 000f696c  (GOW2 only; script_groups_write2's mirror) the global script groups read back into 0x575260
void script_groups_read2() {
    const s32 n = read_count();
    if (std::getenv("GOWC_GRPLOG")) std::fprintf(stderr, "[grp] read count %d\n", n);
    groups_read(g_00575260, n);
}

namespace {
// a list of pool nodes freed (each node's next at +0) back to the pool `pool` points at, and the list emptied
void free_nodes(u8* head, be<u32>& pool) {
    for (u32 n = w(head, 0); n != addr_of(head);) {
        const u32 next = w(p8(n), 0);
        mem::pool_free(ptr<mem::Pool>(u32(pool)), p8(n));
        n = next;
    }
    w(head, 4) = addr_of(head);
    w(head, 0) = addr_of(head);
}
}  // namespace

// @gow2 0001d2d0  (GOW1 script_lists_clear) the script lists emptied, their nodes back to their pools: four lists of
// pool 46, one each of pools 18, 45, 14 (the timers 0x5706cc) and 21; then the instance list 0x57529c (each node's
// instance (+8) handed back first; pool 45)
void script_lists_clear2() {
    free_nodes(g_00575274, g_005752b8);
    free_nodes(g_0057527c, g_005752b8);
    free_nodes(g_00575284, g_005752b8);
    free_nodes(g_0057528c, g_005752b8);
    free_nodes(g_0057524c, g_00575248);
    free_nodes(g_00575294, g_005752b4);
    free_nodes(g_005706cc, g_00575238);
    free_nodes(g_00575258, g_00575254);
    u8* head = g_0057529c;
    for (u32 n = w(head, 0); n != addr_of(head);) {
        const u32 next = w(p8(n), 0);
        engine::instance_def_release2(ptr<engine::Instance>(u32(w(p8(n), 8))));
        mem::pool_free(ptr<mem::Pool>(u32(g_005752b4)), p8(n));
        n = next;
    }
    w(head, 4) = addr_of(head);
    w(head, 0) = addr_of(head);
}

// @gow2 000f4410  (GOW1 visited_levels_reset 0xdbce4) (when any level was visited) the script lists, the store, the
// entries and both records reset: each record's handlers freed, its object lists and script groups destroyed
void visited_levels_reset2() {
    if (entry_count() == 0) return;
    script_lists_clear2();
    g_00575190 = 0u;
    g_005752c0 = 0u;
    g_005433e8 = 0xffffffffu;
    store_reset2();
    w(g_0058c6d0, 0) = 0u;
    for (s32 i = 0; i < 0x32; ++i) {
        u8* e = entry(i);
        w(e, 4) = 0xffffffffu;
        w(e, 0) = 0u;
        w(e, 0x10) = 0u;
        w(e, 0xc) = 0u;
        w(e, 8) = 0u;
    }
    for (s32 r = 0; r < 2; ++r) {
        u8* rec = record(r);
        for (u32 off = 0; off < 0x20; off += 4) w(rec, off) = 0u;
        at<be<s16>>(rec, 0x70) = -1;
        at<be<u16>>(rec, 0x72) = 0;
        if (const u32 h = w(rec, 0x74)) mem::free_checked(p8(h));
        w(rec, 0x78) = 0u;
        w(rec, 0x74) = 0u;
        for (u32 k = 1; k < 10; ++k) object_list_destroy(reinterpret_cast<ListHead*>(rec + 0x20 + 8 * k));
        script_groups_destroy2(addr_of(rec + 0x20), 0);
    }
}

// @gow2 0001ce80  (GOW1 global_vars_load) the GlobalData variables read back: the index (0x400 halfwords) set to
// -1 and the 0x96 entries cleared first
void global_vars_load2() {
    for (u32 i = 0; i < 0x400; ++i) at<be<s16>>(g_005708f4, 2 * i) = -1;
    for (u32 i = 0; i < 0x96; ++i) {
        u8* e = g_005710f4 + 0x1c * i;
        e[8] = 0;
        e[0x19] = 0;
        w(e, 0) = 0u;
        w(e, 4) = 0u;
        e[0x18] = 0;
    }
    stream_read2(&g_0057216c, 4);
    stream_read2(&g_00572170, 4);
    stream_read2(g_005708f4, u32(s32(g_0057216c) * 2));
    stream_read2(g_005710f4, u32(s32(g_00572170) * 0x1c));
    stream_read2(g_0057215c, 0x10);
}

// @gow2 0001cf7c  (GOW1 level_vars_load) the LevelData variables read back (the 0x600 entries cleared first)
void level_vars_load2() {
    for (u32 i = 0; i < 0x600; ++i) {
        w(g_00572180, 8 * i) = 0u;
        w(g_00572180, 8 * i + 4) = 0u;
    }
    stream_read2(&g_00575180, 4);
    stream_read2(g_00572180, u32(s32(g_00575180) * 8));
}

// @gow2 0001cd40  (GOW1 fade_load) the screen fade read back
void fade_load2() {
    for (u32 off = 0; off < 0x14; off += 4) stream_read2(g_005751e8 + off, 4);
    be<u32> v;
    stream_read2(&v, 4);
    w(g_005751e8, 0x14) = u32(v);
}

// @gow2 0001d008  (GOW1 script_vars_load 0x1cd10) the script variables read back
void script_vars_load2() {
    global_vars_load2();
    level_vars_load2();
    fade_load2();
}

// @gow2 000f6b84  (GOW1 records_load 0xdd28c) the visited levels read back (records_save2's mirror): the table reset,
// the restart time (written from the script time, read into the word after it), 0x5433e8, 0x575190, the entry count,
// the script variables, the global script groups; then each entry's two name words and its store slot (its size,
// then the bytes)
void records_load2() {
    visited_levels_reset2();
    stream_read2(&g_0057526c, 4);
    stream_read2(&g_005433e8, 4);
    stream_read2(&g_00575190, 4);
    stream_read2(g_0058c6d0, 4);
    script_vars_load2();
    script_groups_read2();
    for (s32 i = 0; entry_count() > i; ++i) {
        u8* e = entry(i);
        stream_read2(e, 4);
        stream_read2(e + 4, 4);
        be<u32> size;
        stream_read2(&size, 4);
        store_slot_read_new2(e + 8, u32(size));
    }
}

namespace {
// unlinked from its list (next +0, prev +4; both cleared)
void node_unlink(u8* n) {
    u8* prev = p8(w(n, 4));
    w(prev, 0) = u32(w(n, 0));
    u8* next = p8(w(n, 0));
    w(n, 0) = 0u;
    w(next, 4) = addr_of(prev);
    w(n, 4) = 0u;
}
}  // namespace

u32 script_group_list2(s32 i);   // 0xf3fd4 (script_vars.cpp)

void entity_release2(u32 e);                      // 0x14c04 (script_frame2.cpp)
void entity_pool_free2(u32 i, void* p);           // (entity_pools2.cpp)
void script_instance_callback2(engine::Instance* in, u32 event, u32 arg);   // 0x205dc (script_spawn2.cpp)

// @gow2 00019a08  (GOW1 script_groups_destroy 0x1ba34; GOW2 can keep to one level: `level` nonzero skips groups
// whose owner (+8) is of another level) every group of the list destroyed: each entity's instance (+0x18) gets the
// script callback back while the entity holds a record handler (+0x24) or flag 0x20 (+0x28), else none; the entity
// released and given back (pool 2); the owner's level callback cleared; the group unlinked and given back (pool 1)
void script_groups_destroy2(u32 head, u32 level) {
    for (u32 n = w(p8(head), 0); n != head;) {
        u8* g = p8(n);
        n = w(g, 0);
        if (level != 0) {
            if (const u32 o = w(g, 8); o != 0 && w(p8(o), 0x88) != level) continue;
        }
        const u32 sub = addr_of(g) + 0x14;
        for (u32 m = w(p8(sub), 0); m != sub;) {
            u8* e = p8(m);
            m = w(e, 0);
            if (const u32 in = w(e, 0x18)) {
                const bool keep = w(e, 0x24) != 0 || (w(e, 0x28) & 0x20);
                engine::instance_set_callback(ptr<engine::Instance>(in), keep ? script_instance_callback2 : nullptr, 0);
            }
            entity_release2(addr_of(e));
            entity_pool_free2(2, e);
        }
        w(p8(sub), 4) = sub;
        w(p8(sub), 0) = sub;
        if (const u32 o = w(g, 8)) engine::instance_level_set_callback(ptr<engine::InstanceLevel>(o), 0, 0);
        node_unlink(g);
        entity_pool_free2(1, g);
    }
}

// the level an object (by its handle-table object) lives in, as the level list (registry +4, slot 20) says (+0x88)
u32 object_level2(u32 obj) {
    u8* levels = p8(w(g_00821fc8, 4));
    return w(engine::vcall<u8*>(levels, 20, obj), 0x88);
}

// @gow2 0001c2b0  (GOW1 script_handler_forget 0x1c994) a handler dropped (message 6): its pending-object node
// (0x57524c, pool 0x575248) and its timers (0x5706cc, pool 0x575238; their entity's +0x2c count down) go
void script_handler_forget2(u8* o) {
    engine::vcall<void>(o, 4, 0u, 6u);
    for (u32 n = w(g_0057524c, 0); n != addr_of(g_0057524c); n = w(p8(n), 0)) {
        if (w(p8(n), 8) != addr_of(o)) continue;
        node_unlink(p8(n));
        mem::pool_free(ptr<mem::Pool>(u32(g_00575248)), p8(n));
        break;
    }
    for (u32 n = w(g_005706cc, 0); n != addr_of(g_005706cc);) {
        u8* t = p8(n);
        n = w(t, 0);
        if (w(t, 8) != addr_of(o)) continue;
        if (const u32 e = w(t, 0xc)) w(p8(e), 0x2c) = u32(w(p8(e), 0x2c)) - 1;
        node_unlink(t);
        mem::pool_free(ptr<mem::Pool>(u32(g_00575238)), t);
    }
}

// @gow2 000f60b4  (GOW1 level_records_release 0xdd034) a level that goes: its record keeps its handlers' state and is
// written to the level's store slot (the saved state and groups destroyed), its handlers dropped and destroyed (their
// slot 2), the record emptied
void level_records_release2(u32 level) {
    for (s32 i = 0; i < 2; ++i) {
        u8* rec = record(i);
        if (w(rec, 0x78) != level) continue;
        level_handlers_save2(rec);
        record_take_live_state2(rec);
        record_write2(rec, entry(s16(at<be<s16>>(rec, 0x70))) + 8, 1);
        for (s32 k = 0; k < s32(u16(at<be<u16>>(rec, 0x72))); ++k) {
            be<u32>& h = w(p8(w(rec, 0x74)), u32(k) * 4);
            u8* o = p8(h);
            if (!o) continue;
            script_handler_forget2(o);
            engine::vcall<void>(o, 2);
            w(p8(w(rec, 0x74)), u32(k) * 4) = 0u;
        }
        const u32 handlers = w(rec, 0x74);
        w(rec, 0) = 0u;
        w(rec, 8) = 0u;
        at<be<u16>>(rec, 0x70) = 0xffff;
        w(rec, 4) = 0u;
        w(rec, 0x10) = 0u;
        w(rec, 0x18) = 0u;
        at<be<u16>>(rec, 0x72) = 0;
        w(rec, 0xc) = 0u;
        w(rec, 0x14) = 0u;
        w(rec, 0x1c) = 0u;
        if (handlers) mem::free_checked(p8(handlers));
        w(rec, 0x78) = 0u;
        w(rec, 0x74) = 0u;
    }
}

// @gow2 00021b60  (GOW1 script_entity_forget_level 0x20dbc; GOW2 also drops a record handler of the level's at +0x24,
// flag 0x20 at +0x28) an entity's twelve instance slots (+0x30) that live in the level emptied (+0x60: 0xffff)
void script_entity_forget_level2(u8* e, u32 level) {
    if (const u32 x = w(e, 0x24)) {
        u8* rec = record(s16(at<be<s16>>(p8(x), 0x4e)));
        if (w(rec, 0x78) == level) {
            w(e, 0x24) = 0u;
            w(e, 0x28) = u32(w(e, 0x28)) | 0x20;
        }
    }
    for (u32 i = 0; i < 12; ++i) {
        const u32 in = w(e, 0x30 + i * 4);
        if (!in || object_level2(in) != level) continue;
        w(e, 0x30 + i * 4) = 0u;
        at<be<u16>>(e, 0x60 + i * 2) = 0xffff;
    }
}

// @gow2 00021ca0  (GOW1 script_groups_forget_level 0x20ea8) every entity (+0x14 list) of every group in use forgets
// the level
void script_groups_forget_level2(u32 level) {
    for (s32 i = 0;; ++i) {
        const u32 list = script_group_list2(i);
        if (!list) return;
        for (u32 g = w(p8(list), 0); g != list; g = w(p8(g), 0)) {
            const u32 ents = g + 0x14;
            for (u32 n = w(p8(ents), 0); n != ents; n = w(p8(n), 0)) script_entity_forget_level2(p8(n), level);
        }
    }
}

}  // namespace gowc::game
