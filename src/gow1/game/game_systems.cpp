// SuperMedo God of War Collection PC - decompiled GOW1: small start-up steps of the game's systems that only
// chain their units' set-up: animation, the camera handler list (0x535510), and a few pairs.
#include "gow1/mem/heap.h"
#include "gow1/game/script_handlers.h"
#include "gow1/game/script_entities.h"
#include "gow1/vfs/vfs.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/chest.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/engine/object.h"

#include <cmath>
#include <cstring>
#include <initializer_list>
// B's functions (relinked from their fn_ bridges)
namespace gowc::game {
void group_merge_into(void* to, void* from);   // 0x2b1cc creature_groups_b.cpp
void game_template_destroy(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_dtor(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_free_instance(gowc::vfs::TweakTemplate* t, gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
}

extern "C" {
// not decompiled yet
// the Push template's table (0x4d1ea0), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a70c;   // the Push template (+4 of 0x53a708)
// the TAndF template's table (0x4d1e28), not decompiled yet
// the CSM template's table (0x4d1d28), not decompiled yet
// the Brkb template's table (0x4d1538), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a09c;   // the Brkb template (+8 of 0x53a094)
extern gowc::be<gowc::s32> g_00504fe0;          // the default's index
extern gowc::bep<void> g_00539640;           // the group list; +4 the groups' pool (0x539644)
}
namespace gowc::game {

void group_list_root_dtor(engine::HeapArray* a);   // 34e990 below
void group_list_root_delete(engine::HeapArray* a);   // 34e960 below
void group_list_dtor(engine::HeapArray* a);   // 34e99c below
void group_list_delete(engine::HeapArray* a);   // 34eaac below
// game_templates.cpp: every template's slot 0x08 (the same code in each)
void template_instance_drop(vfs::TweakTemplate* t, vfs::TemplateInstance* inst);
}


namespace gowc::game {

void push_pull_type_init();   // game_behaviour_types.cpp
void io_tandf_type_init();
void io_csm_type_init();
void breakable_type_init();
vfs::TemplateInstance* csm_make(vfs::TweakTemplate*, const char*, const char*, u32);
void csm_add_dir(vfs::TweakTemplate*, const char*, const char*, vfs::TemplateInstance*);
vfs::TemplateInstance* tandf_make(vfs::TweakTemplate*, const char*, const char*, u32);
void tandf_add_dir(vfs::TweakTemplate*, const char*, const char*, vfs::TemplateInstance*);
vfs::TemplateInstance* push_make(vfs::TweakTemplate*, const char*, const char*, u32);
void push_add_dir(vfs::TweakTemplate*, const char*, const char*, vfs::TemplateInstance*);
vfs::TemplateInstance* brkb_make(vfs::TweakTemplate*, const char*, const char*, u32);
void brkb_add_dir(vfs::TweakTemplate*, const char*, const char*, vfs::TemplateInstance*);
void script_ai_functions_reset();   // ai_scripts.cpp
void script_internal3_reset();
void script_entity_vars_reset();
void script_level_data_reset();
void script_global_data_reset();
void tu_000d906c_reset();           // behaviours.cpp
struct TemplateList;
extern TemplateList g_decision_tree_templates;   // ai_scripts.cpp (0x535138): a template's vt + member list

namespace {

// @gow1 00015aa0
void handler_add(LevelScriptObj* (*h)()) {
    ScriptVariables& v = g_script_variables;
    if (h == level_script_make_d1060) g_00504fe0 = s32(v.handler_count);   // the default: its index is kept
    v.handlers[s32(v.handler_count)] = h;
    v.handler_count = s32(v.handler_count) + 1;
}

}  // namespace

// @gow1 0001ac04
void handler_list_reset() {
    g_script_entity_lists.now = 0;
    g_script_entity_lists.restart_time = 0.0f;
    g_script_entity_lists.time = 0.0f;
    script_ai_functions_reset();
    tu_000d906c_reset();
    script_entity_vars_reset();
    script_internal3_reset();
    script_global_data_reset();
    script_level_data_reset();
}

// @gow1 00011ab8  the animation members of the decision tree template (0x535138): field offsets of a sample
// event; the choices' value lists (0x52be94, 0x52bec4) are not kept
void animation_template_members() {
    auto* t = reinterpret_cast<vfs::TweakTemplate*>(&g_decision_tree_templates);
    static u8 sample[0x20];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    vfs::template_add_choice8(t, h("Type"), b, b + 0x1b, nullptr, nullptr);
    vfs::template_add_s16(t, h("TemplateID"), b, b + 0x18);
    vfs::template_add_unorm16(t, h("On"), b, b + 0x14);
    vfs::template_add_unorm16(t, h("Off"), b, b + 0x16);
    vfs::template_add_string(t, h("String"), b, b + 0x0c, 0x18);
    vfs::template_add_choice8(t, h("Loop Sound Modifier "), b, b + 0x1c, nullptr, nullptr);
    vfs::template_add_f16(t, h("PB TopSpeed"), b, b + 0x12);
    vfs::template_add_f16(t, h("Amount"), b, b + 0x12);
}

static void template_slot_0c(vfs::TweakTemplate*) {}   // (0x34c798: nothing)
static const vfs::TweakTemplateVt k_push_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(push_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(push_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1ea0

// @gow1 00070310  the "Push" tweak template (pushable blocks and cranks), made on the heap at 0x6d0954
void push_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "Push");
    t->vt = &k_push_vt;
    vfs::template_add_instance_name(t);
    g_0053a70c = t;
    static u8 sample[0x110];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    using namespace vfs;
    template_end_group(t);
    template_add_choice(t, h("Type"), b, b + 0x14, nullptr, nullptr);
    template_end_group(t);
    template_add_f32(t, h("Radius"), b, b + 0x18);
    template_add_f32(t, h("Height"), b, b + 0x1c);
    template_add_f32(t, h("Buoyancy"), b, b + 0x20);
    template_add_choice(t, h("Weight"), b, b + 0x16, nullptr, nullptr);
    template_add_f32(t, h("Max Slope Speed"), b, b + 0x24);
    template_end_group(t);
    template_add_f32(t, h("Acc"), b, b + 0x28);
    template_add_f32(t, h("Dec"), b, b + 0x2c);
    template_add_f32(t, h("Unwind Dec"), b, b + 0x30);
    template_end_group(t);
    template_add_f32(t, h("Max Windup Speed"), b, b + 0x34);
    template_add_f32(t, h("Max Unwind Speed"), b, b + 0x38);
    template_end_group(t);
    template_add_bits(t, h("Float"), b, b + 0x50, 1);
    template_end_group(t);
    template_add_string_nf(t, h("Push Sound"), b, b + 0x5c, 0x18);
    template_add_string_nf(t, h("Push Clunk Sound"), b, b + 0x74, 0x18);
    template_add_string_nf(t, h("Push Land Sound"), b, b + 0x8c, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Crank Lock Sound"), b, b + 0xd4, 0x18);
    template_add_string_nf(t, h("CoreCrank Lock Sound"), b, b + 0xec, 0x18);
    template_add_s32(t, h("Crank Click FCount"), b, b + 0x54);
    template_add_string_nf(t, h("Crank Forward Sound"), b, b + 0xa4, 0x18);
    template_add_s32(t, h("Crank Click BCount"), b, b + 0x58);
    template_add_string_nf(t, h("Crank Backward Sound"), b, b + 0xbc, 0x18);
    template_add_bits(t, h("No Lock Crank"), b, b + 0x104, 1);
    template_add_bits(t, h("Instant Reset Crank"), b, b + 0x104, 2);
    template_add_bits(t, h("Bi Dir Crank"), b, b + 0x104, 4);
    template_add_choice(t, h("Default Dir"), b, b + 0x108, nullptr, nullptr);
    template_end_group(t);
    template_add_f32(t, h("Aim Margin"), b, b + 0x3c);
    template_end_group(t);
    template_add_f32(t, h("Handle Y Range"), b, b + 0x40);
    template_add_f32(t, h("Handle XZ Range"), b, b + 0x44);
    template_add_f32(t, h("Handle Angle"), b, b + 0x48);
    template_add_f32(t, h("Handle Behind Range"), b, b + 0x4c);
    template_add_bits(t, h("Show R2"), b, b + 0x104, 8);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_tandf_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(tandf_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(tandf_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1e28

// @gow1 0006e400  the "TAndF" tweak template (turn-and-flourish handles), made on the heap at 0x6d0954
void tandf_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "TAndF");
    t->vt = &k_tandf_vt;
    vfs::template_add_instance_name(t);
    engine::g_tandf_statics.tmpl = t;
    static u8 sample[0x170];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    using namespace vfs;
    template_end_group(t);
    template_add_f32(t, h("Acc"), b, b + 0x14);
    template_add_f32(t, h("Dec"), b, b + 0x18);
    template_end_group(t);
    template_add_f32(t, h("TF Time"), b, b + 0x24);
    template_add_f32(t, h("Max Windup Speed"), b, b + 0x1c);
    template_add_f32(t, h("Max Unwind Speed"), b, b + 0x20);
    template_end_group(t);
    template_add_string_nf(t, h("Pl Grab Anim"), b, b + 0x88, 0x18);
    template_add_string_nf(t, h("Pl TandF Anim"), b, b + 0xa0, 0x18);
    template_add_string_nf(t, h("Pl Flourish Anim"), b, b + 0xb8, 0x18);
    template_add_string_nf(t, h("IO TandF Anim"), b, b + 0xd0, 0x18);
    template_add_string_nf(t, h("IO Flourish Anim"), b, b + 0xe8, 0x18);
    template_add_string_nf(t, h("IO Idle Anim"), b, b + 0x100, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Grab Sound"), b, b + 0x28, 0x18);
    template_add_string_nf(t, h("Reset Sound"), b, b + 0x70, 0x18);
    template_add_string_nf(t, h("Flourish Sound"), b, b + 0x58, 0x18);
    template_add_string_nf(t, h("TandF Loop"), b, b + 0x40, 0x18);
    template_add_f32(t, h("Full Volume Y Vel"), b, b + 0x168);
    template_add_s16(t, h("Max Volume Change"), b, b + 0x16c);
    template_end_group(t);
    template_add_bits(t, h("Use Sync Joint"), b, b + 0x154, 1);
    template_add_f32(t, h("Final Sync Joint Y"), b, b + 0x118);
    template_end_group(t);
    template_add_f32(t, h("Handle Y Range"), b, b + 0x158);
    template_add_f32(t, h("Handle XZ Range"), b, b + 0x15c);
    template_add_f32(t, h("Handle Angle"), b, b + 0x160);
    template_add_f32(t, h("Handle Behind Range"), b, b + 0x164);
    template_add_bits(t, h("Show R2"), b, b + 0x154, 2);
    template_end_group(t);
    template_add_s32(t, h("Ratch Click FCount"), b, b + 0x11c);
    template_add_string_nf(t, h("Ratch Forward Sound"), b, b + 0x124, 0x18);
    template_add_s32(t, h("Ratch Click BCount"), b, b + 0x120);
    template_add_string_nf(t, h("Ratch Backward Sound"), b, b + 0x13c, 0x18);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_csm_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(csm_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(csm_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1d28

// @gow1 0006c7d8  the "CSM" tweak template (chests and their orbs), made on the heap at 0x6d0954
void csm_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "CSM");
    t->vt = &k_csm_vt;
    vfs::template_add_instance_name(t);
    engine::g_chest_statics.tmpl = t;
    static u8 sample[0xb8];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    using namespace vfs;
    template_end_group(t);
    template_add_string_nf(t, h("Pl Anim1"), b, b + 0x14, 0x18);
    template_add_string_nf(t, h("Pl Anim2"), b, b + 0x2c, 0x18);
    template_add_string_nf(t, h("IO Anim1"), b, b + 0x44, 0x18);
    template_add_string_nf(t, h("IO Anim2"), b, b + 0x5c, 0x18);
    template_add_string_nf(t, h("IO Idle Anim"), b, b + 0x74, 0x18);
    template_end_group(t);
    template_add_s32(t, h("Orb Emitter Template"), b, b + 0x8c);
    template_add_s32(t, h("Orb Emitter Template 2"), b, b + 0x90);
    template_add_s32(t, h("Orb Emitter Template 3"), b, b + 0x94);
    template_add_choice(t, h("Pickup"), b, b + 0x98, nullptr, nullptr);
    template_add_f32(t, h("Pickup Delay"), b, b + 0x9c);
    template_add_choice(t, h("Chest Type"), b, b + 0x9a, nullptr, nullptr);
    template_add_f32(t, h("Raiden Cycle Time"), b, b + 0xa0);
    template_end_group(t);
    template_add_f32(t, h("Handle Y Range"), b, b + 0xa4);
    template_add_f32(t, h("Handle XZ Range"), b, b + 0xa8);
    template_add_f32(t, h("Handle Angle"), b, b + 0xac);
    template_add_f32(t, h("Handle Behind Range"), b, b + 0xb0);
    template_add_bits(t, h("Show R2"), b, b + 0xb4, 4);
    template_end_group(t);
    template_add_bits(t, h("Hold Use World"), b, b + 0xb4, 1);
    template_add_bits(t, h("Breakable"), b, b + 0xb4, 2);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_brkb_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(brkb_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(brkb_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1538

// @gow1 00050268  the "Brkb" tweak template (breakables), made on the heap at 0x6d0954
void brkb_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "Brkb");
    t->vt = &k_brkb_vt;
    vfs::template_add_instance_name(t);
    g_0053a09c = t;
    static u8 sample[0x30];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    using namespace vfs;
    template_end_group(t);
    template_add_choice(t, h("Type"), b, b + 0x14, nullptr, nullptr);
    template_add_choice(t, h("Pickup"), b, b + 0x16, nullptr, nullptr);
    template_add_f32(t, h("Hit Points"), b, b + 0x18);
    template_add_f32(t, h("Opaque Time"), b, b + 0x1c);
    template_add_f32(t, h("Fade Time"), b, b + 0x20);
    template_add_s16(t, h("Orb Emitter Template"), b, b + 0x24);
    template_add_s16(t, h("Air Orb Emitter Template"), b, b + 0x26);
    template_add_s16(t, h("Break Bonus Template"), b, b + 0x28);
    template_add_s16(t, h("Air Break Bonus Template"), b, b + 0x2a);
    template_add_bits(t, h("Shard Physics"), b, b + 0x2c, 1);
    template_add_bits(t, h("Force Feedback"), b, b + 0x2c, 2);
    mem::heap_pop();
}

// @gow1 00011ebc
void animation_init() {
    vfs::make_dir("/Animation");
    animation_template_members();
}

// @gow1 000e06c8
void systems_e06c8() {
    push_pull_type_init();
    push_template_init();
}

// @gow1 000e01b0
void systems_e01b0() {
    io_tandf_type_init();
    tandf_template_init();
}

// @gow1 000dfed8
void systems_dfed8() {
    io_csm_type_init();
    csm_template_init();
}

// @gow1 0005056c
void systems_5056c() {
    breakable_type_init();
    brkb_template_init();
}

// @gow1 0001ac58
void handlers_init() {
    handler_list_reset();
    for (auto h : {level_script_make_d1290, level_script_make_d1268, level_script_make_d1240,
                   level_script_make_d1218, level_script_make_d11f0, level_script_make_d11c8,
                   level_script_make_d11a0, level_script_make_d1178, level_script_make_d1150,
                   level_script_make_d1128, level_script_make_d1100, level_script_make_d10d8,
                   level_script_make_d10b0, level_script_make_d1088, level_script_make_d1060,
                   level_script_make_d1038})
        handler_add(h);
}

const engine::HeapArrayVt g_group_list_base_vt = {reinterpret_cast<void (*)()>(group_list_root_dtor), reinterpret_cast<void (*)()>(group_list_root_delete), nullptr};   // @gow1 004d1348
const engine::HeapArrayVt g_group_list_vt = {reinterpret_cast<void (*)()>(group_list_dtor), reinterpret_cast<void (*)()>(group_list_delete),
                                             engine::heap_array_grow_words};   // @gow1 004d1320

// @gow1 0002bae4 @gow1 0002c510  the object at 0x539640: a vector of 4-byte entries at +4 (vt, +8 count, +0xc data,
// +0x10 home heap, +0x14 grow step 16, +0x18 capacity) with room for 16 made on its home heap
static void systems_list_construct(void* self) {
    u8* o = static_cast<u8*>(self) + 4;
    auto w = [&](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(o + off); };
    w(0) = addr_of(&g_group_list_base_vt);
    w(4) = 0;
    w(0xc) = u32(uintptr_t(mem::heap_current()));
    w(8) = 0;
    w(4) = 0;
    w(0) = addr_of(&g_group_list_vt);
    w(0x10) = 0x10;
    mem::Heap* cur = mem::heap_current();
    void* buf;
    if (!cur) {
        buf = mem::alloc(0x40);
    } else {
        mem::Heap* home = reinterpret_cast<mem::Heap*>(uintptr_t(u32(w(0xc))));
        if (!home) home = mem::g_root_heap.get();
        mem::heap_set_current(home);
        buf = mem::alloc(0x40);
        mem::heap_set_current(cur);
    }
    w(8) = u32(uintptr_t(buf));
    w(0x14) = 0x10;
}

// @gow1 0002bbcc
void systems_2bbcc() {
    void* o = mem::alloc(0x1c);
    systems_list_construct(o);
    g_00539640 = o;
}


// the group list (0x539640): a frame counter, then a vector of group pointers (count +8, data +0xc)
struct GroupList {
    be<u32> frame;          // 0x00
    bep<const void> vt;     // 0x04
    be<u32> count;          // 0x08
    bep<bep<be<f32>>> data; // 0x0c each group starts with its centre
};

void group_frame(void* group);   // 0x2bdec below

// @gow1 0002c2ac  every group's frame; every 15th frame the first pair of groups closer than 160 (in
// order) is linked, and the frame ends there
void groups_frame() {
    auto* l = static_cast<GroupList*>(g_00539640.get());
    if (!l) return;
    const u32 frame = l->frame;
    s32 left = s32(u32(l->count));
    bep<be<f32>>* g = l->data.get();
    l->frame = frame + 1;
    if (left <= 0) return;
    const bool check = frame % 15 == 0;
    constexpr f32 kNear2 = 25600.0f;
    for (;;) {
        be<f32>* a = g->get();
        group_frame(a);
        if (check && left > 1) {
            a = g->get();
            const f32 ax = a[0], ay = a[1], az = a[2];
            for (s32 j = 1; j < left; ++j) {
                be<f32>* b = g[j].get();
                const f32 dy = ay - f32(b[1]), dx = ax - f32(b[0]), dz = az - f32(b[2]);
                if (dz * dz + (dx * dx + dy * dy) < kNear2) {
                    group_merge_into(a, b);
                    return;
                }
            }
        }
        if (--left == 0) return;
        ++g;
    }
}


// ---- the creature groups (the list at 0x539640: +4 a HeapArray of group pointers; a group starts with its
// centre)

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

namespace {
// the groups' pool (0x539644, the word after the list pointer)
bep<mem::Pool>& group_pool() { return reinterpret_cast<bep<mem::Pool>*>(&g_00539640)[1]; }
engine::HeapArray* group_array() { return reinterpret_cast<engine::HeapArray*>(static_cast<u8*>(g_00539640.get()) + 4); }
}  // namespace

// @gow1 0002b310  the groups' pool destroyed and forgotten (no caller in GOW1)
void group_pool_destroy() {
    mem::pool_destroy(group_pool().get());
    group_pool() = nullptr;
}

// @gow1 0002b34c  the groups' pool made once on the level's heap (+0x74): 0x1b0-byte groups, 3 at a time
void group_pool_make() {
    if (group_pool()) return;
    u8* l = level_perm_or_innermost();
    group_pool() = mem::pool_create(reinterpret_cast<bep<mem::Heap>*>(l + 0x74)->get(), 0x1b0, 1, 3, 0x10);
}

// @gow1 0002b3ec  a group from the pool (made first if need be; the size argument is not used)
void* group_alloc(u32) {
    if (!group_pool()) group_pool_make();
    return mem::pool_alloc(group_pool().get());
}

// @gow1 0002bc10 @gow1 0002afec  a new group put at the end of the list (the array grown first when full and it may
// grow): its centre 0 (w 1), its two flags at +0x1a0 clear
void group_register(void* group) {
    engine::HeapArray* a = group_array();
    if (u32(a->count) >= u32(a->capacity) && u32(a->grow_by) != 0) a->vt->grow(a, a->grow_by);
    const u32 n = a->count;
    reinterpret_cast<bep<void>*>(a->data.get())[n] = group;
    a->count = n + 1;
    auto* g = static_cast<be<f32>*>(group);
    g[3] = 1.0f;
    g[2] = 0.0f;
    g[0] = 0.0f;
    g[1] = 0.0f;
    static_cast<u8*>(group)[0x1a0] = 0;
    static_cast<u8*>(group)[0x1a1] = 0;
}

// @gow1 0002bce8  the group whose centre is nearest to `p` within 320 (the first of equals), else a new
// group
u8* group_near(engine::Vec4 p) {
    auto* l = static_cast<GroupList*>(g_00539640.get());
    const s32 n = s32(u32(l->count));
    bep<be<f32>>* g = l->data.get();
    s32 best = -1;
    f32 best_d = 1.0e30f;
    for (s32 i = 0; i < n; ++i) {
        const be<f32>* c = g[i].get();
        const f32 dy = f32(c[1]) - f32(p.y), dx = f32(c[0]) - f32(p.x), dz = f32(c[2]) - f32(p.z);
        const f32 d = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (d < 102400.0f && best_d > d) {
            best_d = d;
            best = i;
        }
    }
    if (best != -1) return reinterpret_cast<u8*>(g[best].get());
    void* ng = group_alloc(0x1a4);
    group_register(ng);
    return static_cast<u8*>(ng);
}

// @gow1 0002b630 @gow1 0002b0c4  the group taken out of the list (the later ones moved down); nothing when absent
void group_unregister(void* group) {
    engine::HeapArray* a = group_array();
    const s32 n = s32(u32(a->count));
    auto* d = reinterpret_cast<bep<void>*>(a->data.get());
    for (s32 i = 0; i < n; ++i) {
        if (d[i].get() != group) continue;
        if (i != n - 1) std::memmove(&d[i], &d[i + 1], u32(n - 1 - i) * 4);   // @lib gow1 0031c5ec
        a->count = u32(n - 1);
        return;
    }
}

// @gow1 0002b3bc  the group back to the pool
void group_free(void* group) { mem::pool_free(group_pool().get(), group); }

namespace {
// a group member: +4 its instance; slot 10 its facing (a vec4 it fills), slot 15 an update
struct GroupMember {
    bep<const void> vt;
    bep<engine::Instance> instance;
};
// the instance's place: its world matrix when it follows a joint (brought up to date), else its local one
const engine::Mat4& member_place(GroupMember* m) {
    engine::Instance* in = m->instance.get();
    if (s32(s16(in->joint)) == -1) return in->local;
    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
    return in->world;
}
}  // namespace

// @gow1 0002bdec  a group's frame: its centre (+0) the mean of its members' positions (the +0xd8 list,
// +0x1a0 of them, then the +0x10 list, +0x1a1, which are updated first), each member's facing (slot 10)
// set to its matrix's -z axis (w 0). A group with no members leaves the list and goes back to the pool.
void group_frame(void* group) {
    auto* g = static_cast<u8*>(group);
    auto* c = reinterpret_cast<be<f32>*>(g);
    auto* list_a = reinterpret_cast<bep<GroupMember>*>(g + 0x10);
    auto* list_b = reinterpret_cast<bep<GroupMember>*>(g + 0xd8);
    c[0] = 0.0f;
    c[1] = 0.0f;
    c[2] = 0.0f;
    c[3] = 1.0f;
    if (g[0x1a0] != 0) {
        for (u32 i = 0;;) {
            GroupMember* m = list_b[i].get();
            ++i;
            const engine::Mat4 p = member_place(m);
            c[0] = f32(p.m[12]) + f32(c[0]);
            c[1] = f32(p.m[13]) + f32(c[1]);
            c[2] = f32(p.m[14]) + f32(c[2]);
            c[3] = f32(p.m[15]) + f32(c[3]);
            const f32 fx = -f32(p.m[8]), fy = -f32(p.m[9]), fz = -f32(p.m[10]);
            auto* f = engine::vcall<be<f32>*>(m, 10);
            f[0] = fx;
            f[1] = fy;
            f[2] = fz;
            f[3] = 0.0f;
            if (!(u32(g[0x1a0]) > (i & 0xff))) break;
        }
    }
    if (g[0x1a1] != 0) {
        for (u32 i = 0;;) {
            GroupMember* m = list_a[i].get();
            engine::vcall<void>(m, 15);
            const engine::Mat4 p = member_place(m);
            const f32 ax = p.m[8], ay = p.m[9], az = p.m[10];
            const engine::Mat4& q = member_place(m);
            ++i;
            c[1] = f32(c[1]) + f32(q.m[13]);
            c[0] = f32(c[0]) + f32(q.m[12]);
            c[3] = f32(c[3]) + f32(q.m[15]);
            c[2] = f32(c[2]) + f32(q.m[14]);
            auto* f = engine::vcall<be<f32>*>(m, 10);
            f[3] = 0.0f;
            f[0] = -ax;
            f[1] = -ay;
            f[2] = -az;
            if (!(u32(g[0x1a1]) > (i & 0xff))) break;
        }
    }
    const s32 n = s32(g[0x1a0]) + s32(g[0x1a1]);
    if (n > 0) {
        c[3] = 1.0f;
        const f32 k = 1.0f / f32(n);
        c[2] = k * f32(c[2]);
        c[0] = k * f32(c[0]);
        c[1] = k * f32(c[1]);
        return;
    }
    group_unregister(group);
    group_free(group);
}

}  // namespace gowc::game

// =========================================================================================================
// the group list's destructor family (0x34e960-0x34eaac). Down the chain each class
// writes its own vtable: the list's (0x4d1320), the base's (0x4d1338, which frees the storage), the root's
// (0x4d1348). The deleting ones free the object last. reinterpret_cast<void (*)()>(group_list_root_delete)/990/99c/aaac are bridged in
// libm/lib_bridges.cpp until the vtables above use these names.

namespace gowc::game {

void group_list_root_dtor(engine::HeapArray* a);
void group_list_root_delete(engine::HeapArray* a);
void group_list_base_dtor(engine::HeapArray* a);
void group_list_base_delete(engine::HeapArray* a);
void group_list_dtor(engine::HeapArray* a);
void group_list_delete(engine::HeapArray* a);

const engine::HeapArrayVt g_group_list_mid_vt = {   // @gow1 004d1338
    reinterpret_cast<void (*)()>(group_list_base_dtor), reinterpret_cast<void (*)()>(group_list_base_delete),
    nullptr,
};

namespace {
void group_list_chain(engine::HeapArray* a) {
    a->vt = &g_group_list_mid_vt;
    if (a->data) mem::free_checked(a->data.get());
    a->vt = &g_group_list_base_vt;
}
}  // namespace

// @gow1 0034e990
void group_list_root_dtor(engine::HeapArray* a) { a->vt = &g_group_list_base_vt; }
// @gow1 0034e960
void group_list_root_delete(engine::HeapArray* a) {
    a->vt = &g_group_list_base_vt;
    mem::free_checked(a);
}
// @gow1 0034e9f4
void group_list_base_dtor(engine::HeapArray* a) { group_list_chain(a); }
// @gow1 0034ea44
void group_list_base_delete(engine::HeapArray* a) {
    group_list_chain(a);
    mem::free_checked(a);
}
// @gow1 0034e99c
void group_list_dtor(engine::HeapArray* a) {
    a->vt = &g_group_list_vt;
    group_list_chain(a);
}
// @gow1 0034eaac
void group_list_delete(engine::HeapArray* a) {
    a->vt = &g_group_list_vt;
    group_list_chain(a);
    mem::free_checked(a);
}

}  // namespace gowc::game
