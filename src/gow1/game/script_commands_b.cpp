// SuperMedo God of War Collection PC - decompiled GOW1: the instances of the "Spawn"
// (template table 0x4d3860, script_commands.cpp) and "FollowPlayer" (0x4d3950) tweak templates: their
// instance and directory tables, slot 0x10 (a new instance in its directory) and slot 0x14 (another
// directory for an instance).
#include <cstdio>
#include <cstring>

#include "gow1/magic/sonic_scream.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"

extern "C" {
}

namespace gowc::game {

// game_templates_b.cpp
void game_instance_destruct(vfs::TemplateInstance* inst);       // 0x36e70c / 0x36e6c4 (copies)
void scream48_instance_destroy(vfs::TemplateInstance* inst);    // 0x36e66c
void scream50_instance_destroy(vfs::TemplateInstance* inst);    // 0x36e260

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

void base_fields_clear(vfs::TemplateInstance* inst) {
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;
    inst->dir_pool = nullptr;
    inst->uses = 0;
}

}  // namespace

const vfs::TemplateInstanceVt k_spawn_instance_vt = {game_instance_destruct, scream48_instance_destroy,
                                                     vfs::instance_nothing};   // @gow1 004d3848
const vfs::TemplateInstanceVt k_follow_player_instance_vt = {game_instance_destruct, scream50_instance_destroy,
                                                             vfs::instance_nothing};   // @gow1 004d3938
extern const vfs::InstanceDirVt k_spawn_dir_vt;
extern const vfs::InstanceDirVt k_follow_player_dir_vt;

// ---- Spawn (0x48-byte instances from the scream's pools)

// @gow1 0036f128  the directory's destructor (instance_dir_destruct under its own table)
void spawn_dir_destruct(vfs::Object* o) {
    *reinterpret_cast<bep<const void>*>(o) = &k_spawn_dir_vt;
    vfs::instance_dir_destruct(o);
}
// @gow1 0036f438  destructed, back to the vfs pool of its size
void spawn_dir_destroy(vfs::Object* o) {
    *reinterpret_cast<bep<const void>*>(o) = &k_spawn_dir_vt;
    vfs::instance_dir_destroy(o);
}
// @gow1 0036e25c  a member changed: nothing
void spawn_dir_changed(vfs::InstanceDir*) {}

const vfs::InstanceDirVt k_spawn_dir_vt = {{spawn_dir_destruct, spawn_dir_destroy, vfs::object_set_name,
    vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove, vfs::instance_dir_open,
    vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    spawn_dir_changed};   // @gow1 004d3888

// @gow1 0036eb44  slot 0x10: a new instance on the templates' heap, in its directory, with the scream
// tweak defaults (+0x14 3, +0x18 0, +0x30 0)
vfs::TemplateInstance* spawn_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(magic::scream_alloc_48());
    inst->vt = &vfs::g_template_instance_vt;
    inst->ref_num = u16(ref_num);
    inst->vt = &k_spawn_instance_vt;
    base_fields_clear(inst);
    vfs::instance_dir_create(path, name, t, inst, &k_spawn_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);   // @lib gow1 00324880 sprintf
    magic::scream_tweak_48_init(reinterpret_cast<u8*>(inst));
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 0036efac  slot 0x14: another directory for the instance (one more use); its defaults set again
void spawn_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_spawn_dir_vt);
    char full[0x88];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    magic::scream_tweak_48_init(reinterpret_cast<u8*>(inst));
}

// ---- FollowPlayer (0x50-byte instances from the scream's pools)

// @gow1 0036ed18
void follow_player_dir_destruct(vfs::Object* o) {
    *reinterpret_cast<bep<const void>*>(o) = &k_follow_player_dir_vt;
    vfs::instance_dir_destruct(o);
}
// @gow1 0036f35c
void follow_player_dir_destroy(vfs::Object* o) {
    *reinterpret_cast<bep<const void>*>(o) = &k_follow_player_dir_vt;
    vfs::instance_dir_destroy(o);
}
// @gow1 0036e254
void follow_player_dir_changed(vfs::InstanceDir*) {}

const vfs::InstanceDirVt k_follow_player_dir_vt = {{follow_player_dir_destruct, follow_player_dir_destroy,
    vfs::object_set_name, vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove,
    vfs::instance_dir_open, vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at,
    vfs::dir_erase_quiet},
    follow_player_dir_changed};   // @gow1 004d3978

// @gow1 0036edc4  slot 0x10: a new instance with its defaults: "Indicator Time" (+0x14) 0.25, "Track Target"
// (+0x18) 1, "Concussion Index" (+0x1c) -1, both names (+0x1e, +0x36) empty
vfs::TemplateInstance* follow_player_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(magic::scream_alloc_50());
    inst->vt = &vfs::g_template_instance_vt;
    inst->vt = &k_follow_player_instance_vt;
    base_fields_clear(inst);
    at<u8>(inst, 0x36) = 0;
    at<be<f32>>(inst, 0x14) = 0.25f;
    at<be<u32>>(inst, 0x18) = 1;
    at<u8>(inst, 0x1e) = 0;
    at<be<s16>>(inst, 0x1c) = -1;
    inst->ref_num = u16(ref_num);
    vfs::instance_dir_create(path, name, t, inst, &k_follow_player_dir_vt);
    char full[0x88];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 0036e7f4  slot 0x14: another directory for the instance (one more use)
void follow_player_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_follow_player_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
}

}  // namespace gowc::game
