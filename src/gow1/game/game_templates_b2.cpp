// SuperMedo God of War Collection PC - decompiled GOW1: more tweak template slots.
// - the BalanceMeter template's make (slot 0x10) and add_dir (slot 0x14), its instance and directory tables;
// - slot 0x14 (another directory for an existing instance: one more use, then the defaults set again, the
//   PS3 inlining the type's init) of EyeAttack, PlayFX, RepeatPress, TimedPress, Concussion, SubTrack and
//   GrowChar (the last one keeps its values);
// - PlayFX's instance destructors (they also empty the instance's ring at +0x70) and Cloth's destroy.
// The other kinds' tables and defaults live in game_templates.cpp (template_kinds_b.h).
#include <cstdio>

#include "gow1/foe/foe.h"
#include "gow1/game/template_kinds_b.h"
#include "gow1/magic/play_fx.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"


namespace gowc::game {

void game_instance_destruct(vfs::TemplateInstance* inst);            // 0x36a270 game_templates_b.cpp
void balance_meter_instance_destroy(vfs::TemplateInstance* inst);    // 0x369fd0 game_templates_b.cpp

namespace {

// the shared shape of slot 0x10: a new instance (on the templates' heap), its directory, its defaults
vfs::TemplateInstance* make_with(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num,
                                 void* block, const vfs::TemplateInstanceVt* vt, const vfs::InstanceDirVt* dir_vt,
                                 void (*init)(vfs::TemplateInstance*, const char*)) {
    auto* inst = static_cast<vfs::TemplateInstance*>(block);
    inst->vt = &vfs::g_template_instance_vt;   // the base constructor's table, replaced right away
    inst->ref_num = u16(ref_num);
    inst->vt = vt;
    inst->_04[0] = inst->_04[1] = inst->_04[2] = inst->_04[3] = 0;
    inst->dir_block = nullptr;
    inst->dir_pool = nullptr;
    inst->uses = 0;
    vfs::instance_dir_create(path, name, t, inst, dir_vt);
    char full[0x80];
    std::sprintf(full, "%s/%s", path, name);
    if (init) init(inst, full);
    return inst;
}

// the shared shape of slot 0x14: one more use, another directory, the defaults again (none: values kept; the
// "path/name" is still formatted)
void add_dir_with(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst,
                  const vfs::InstanceDirVt* dir_vt, void (*init)(vfs::TemplateInstance*, const char*)) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, dir_vt);
    char full[0x80];
    std::sprintf(full, "%s/%s", path, name);
    if (init) init(inst, full);
}

void add_dir_kind(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst,
                  const TemplateKindExt& k) {
    add_dir_with(t, path, name, inst, k.dir_vt, k.init);
}

// an instance directory table: the base's slots, the type's destructors and change slot
constexpr vfs::InstanceDirVt dir_vt_of(void (*dtor)(vfs::Object*), void (*destroy)(vfs::Object*),
                                       void (*changed)(vfs::InstanceDir*)) {
    return {{dtor, destroy, vfs::object_set_name, vfs::object_set_hash, vfs::instance_dir_remove_at,
             vfs::instance_dir_remove, vfs::instance_dir_open, vfs::instance_dir_child, vfs::instance_dir_count,
             vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
            changed};
}

// ---- BalanceMeter (0x24-byte instances, foe/balance_meter.cpp)

void balance_meter_init(vfs::TemplateInstance* inst, const char*) {
    foe::balance_meter_defaults(reinterpret_cast<u8*>(inst));
}
// @gow1 00369fcc  nothing to do when a value changes
void balance_meter_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036a488
void balance_meter_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036a534
void balance_meter_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_balance_meter_instance_vt = {game_instance_destruct, balance_meter_instance_destroy,
                                                             vfs::instance_nothing};   // @gow1 004d3410
const vfs::InstanceDirVt k_balance_meter_dir_vt =
    dir_vt_of(balance_meter_dir_destruct, balance_meter_dir_destroy, balance_meter_dir_changed);   // @gow1 004d3450

}  // namespace

// @gow1 0036a09c  slot 0x10
vfs::TemplateInstance* balance_meter_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TemplateInstance* inst = make_with(t, path, name, ref_num, foe::balance_meter_alloc(),
                                            &k_balance_meter_instance_vt, &k_balance_meter_dir_vt, balance_meter_init);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}
// @gow1 0036a2b8  slot 0x14
void balance_meter_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_with(t, path, name, inst, &k_balance_meter_dir_vt, balance_meter_init);
}

// ---- slot 0x14 of the kinds in game_templates.cpp

// @gow1 0036cd48  EyeAttack
void eye_attack_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, eye_attack_kind_ext());
}
// @gow1 0036d594  PlayFX
void play_fx_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, play_fx_kind_ext());
}
// @gow1 0036be04  RepeatPress
void repeat_press_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, repeat_press_kind_ext());
}
// @gow1 0036b630  TimedPress
void timed_press_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, timed_press_kind_ext());
}
// @gow1 0036b0c0  Concussion
void concussion_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, concussion_kind_ext());
}
// @gow1 0036c55c  SubTrack (its init 0xe8b64 called, not inlined)
void sub_track_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_kind(t, path, name, inst, sub_track_kind_ext());
}
// @gow1 0036aa14  GrowChar: the values are kept
void grow_char_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_dir_with(t, path, name, inst, grow_char_kind_ext().dir_vt, nullptr);
}

// ---- PlayFX instances: a ring of 12-byte nodes at +0x70 (sentinel; nodes from the 12-byte pool)

namespace {
void play_fx_ring_clear(vfs::TemplateInstance* inst) {
    auto* head = reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(inst) + 0x70);
    u8* const sentinel = reinterpret_cast<u8*>(head);
    for (u8* n = head[0].get(); n != sentinel;) {
        u8* next = reinterpret_cast<bep<u8>*>(n)->get();
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
    head[1] = sentinel;
    head[0] = sentinel;
}
}  // namespace

// @gow1 0036d19c  slot 0
void play_fx_instance_dtor(vfs::TemplateInstance* inst) {
    inst->vt = play_fx_kind_ext().vt;
    play_fx_ring_clear(inst);
    vfs::instance_destruct(inst);
}
// @gow1 0036d4e0  slot 4: the same, then back to the magic pool
void play_fx_instance_destroy(vfs::TemplateInstance* inst) {
    play_fx_instance_dtor(inst);
    magic::play_fx_free(inst);
}

// @gow1 0037d81c  Cloth's instance destroy (slot 4): the base destructor, then the 0x164-byte block back
void cloth_instance_destroy(vfs::TemplateInstance* inst) {
    inst->vt = cloth_kind_ext().vt;
    vfs::instance_destruct(inst);
    mem::pool_free(vfs::pool_for(0x164), inst);
}

// ---- WadInfo's group extra template (0xc bytes, vt 0x4d2dd8 in game_templates.cpp)

// @gow1 00361470 @gow2 003b48ec  its destructor: the base template's
void wad_info_group_extra_dtor(vfs::TweakTemplate* t) { vfs::template_base_destruct(t); }
// @gow1 00361484  ... and its deleting destructor (back to the 0xc-byte VFS pool)
void wad_info_group_extra_destroy(vfs::TweakTemplate* t) {
    vfs::template_base_destruct(t);
    mem::pool_free(vfs::pool_for(0xc), t);
}

}  // namespace gowc::game
