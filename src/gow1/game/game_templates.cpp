// SuperMedo God of War Collection PC - decompiled GOW1: the tweak templates game_init() makes on the game heap
// (0x6d0954): camera effects, orbs, arrows, attachments, ropes, ... Each lists the tweakable fields of its
// object as {name, kind, offset}; the PS3 builds a sample object on the stack only to take the offsets.
#include "gow1/foe/combat_ctl.h"
#include "gow1/fx/thing_on_a_spring.h"
#include "gow1/magic/medusa_head.h"
#include "gow1/orb/health_orb.h"
#include "gow1/foe/foe.h"
#include <cstdio>
#include "gow1/orb/arrow.h"
#include "gow1/render/video.h"
#include <cstring>
#include <utility>

#include "gow1/engine/instance.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/weapon_attachment.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"
#include "gow1/game/cloth.h"
#include "gow1/game/chest.h"
#include "gow1/game/template_kinds_b.h"
// B's functions (relinked from their fn_ bridges)
namespace gowc::vfs { void template_instance_drop_ref(TweakTemplate* t, u16 ref); }   // 0x1ca738 vfs_b.cpp
namespace gowc::game {
void cloth_instance_destroy(vfs::TemplateInstance* inst);    // 0x37d81c game_templates_b2.cpp
void wad_info_group_extra_dtor(vfs::TweakTemplate* t);        // 0x361470 game_templates_b2.cpp
void wad_info_group_extra_destroy(vfs::TweakTemplate* t);     // 0x361484
extern const vfs::TemplateInstanceVt k_wad_info_sample_vt;   // 0x4d2d68 game_templates_b.cpp
void wad_info_group_instance_dtor(vfs::TemplateInstance* inst);     // 0xde678 game_templates_b.cpp
void wad_info_group_instance_destroy(vfs::TemplateInstance* inst);  // 0xde5bc
void wad_info_instance_dtor(vfs::TemplateInstance* inst);           // 0xde884
void wad_info_instance_destroy(vfs::TemplateInstance* inst);        // 0xde1b4
void attachment_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void bonus_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void brkb_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void camera_dof_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void camera_filter_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void camera_shake_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void csm_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void fog_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void force_feedback_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void game_instance_destruct(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void game_template_destroy(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_dtor(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_free_instance(gowc::vfs::TweakTemplate* t, gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void push_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void sky_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void tandf_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void time_warp_blur_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
}

extern gowc::bep<gowc::vfs::TweakTemplate> g_balance_meter_template;   // the BalanceMeter template (foe/balance_meter.cpp)

namespace gowc::rope { vfs::TemplateInstance* rope_template_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num); }   // rope.cpp
namespace gowc::rope { void rope_template_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* i); }   // rope.cpp
namespace gowc::game { void balance_meter_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36a2b8 (B)
namespace gowc::game { void play_fx_instance_dtor(gowc::vfs::TemplateInstance* i); }   // 0x36d19c (B)
namespace gowc::game { void play_fx_instance_destroy(gowc::vfs::TemplateInstance* i); }   // 0x36d4e0 (B)
namespace gowc::game { vfs::TemplateInstance* balance_meter_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num); }   // 0x36a09c (B)
extern "C" {
// the templates' tables, not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b658;   // the ForceFeedback template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00560a18;   // the CombatFileSet template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561e58;   // the WadInfoGroup template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561e5c;   // the WadInfo template
extern gowc::be<gowc::u32> g_00563760;   // set when a Cloth instance is made
extern gowc::bep<gowc::vfs::TweakTemplate> g_00563764;   // the Cloth template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053afa0;
extern gowc::bep<void> g_0053533c;      // the DTre template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00535134;   // the AI1 template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b638;   // the Translate template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053ad48;   // the Bonus template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6a4;   // the CameraShake template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6b0;   // the Fog template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a690;   // the CameraFilter template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6a0;   // the TimeWarpBlur template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a698;   // the CameraDOF template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b634;   // the Orb template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b63c;   // the OrbEmitter template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b618;   // the Arrow template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b614;   // the ArrowEmitter template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0056096c;   // the Attachment template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053ae18;   // the Rope template
}

namespace gowc::game {
extern mem::Pool* g_soldier_template_pool;   // ai_scripts.cpp 0x535130

extern bep<mem::Pool> g_aim_joint_pools[4];   // effects_misc.cpp (also the template instances' pools)
extern mem::Pool* g_sky_pool;                 // effects_misc.cpp 0x53b17c, MFX instances too
extern mem::Pool* g_windup_pool;              // effects_misc.cpp 0x53a708, Push instances
extern mem::Pool* g_tu_00046d6c_pool;         // hero_viewport.cpp 0x53a094, Brkb instances
extern mem::Pool* g_music_playlist_pool;      // behaviours.cpp 0x560964, Attachment instances too
extern mem::Pool* g_magic_pool;               // behaviours.cpp 0x562260, PlayFX instances too
extern mem::Pool* g_grow_adult_pool;          // behaviours.cpp 0x561eb4, Concussion instances too
extern mem::Pool* g_balance_meter_pool;       // behaviours.cpp 0x561ea8, GrowChar instances too
extern mem::Pool* g_timed_press_pool;         // behaviours.cpp 0x561f20, SubTrack instances too
extern mem::Pool* g_player_stats_pool;        // effects_misc.cpp 0x53ad64, Bonus instances too
extern mem::Pool* g_tu_00092efc_pool;         // effects_misc.cpp 0x53af9c, Sold instances too
extern mem::Pool* g_fog_pool;                 // effects_misc.cpp 0x53a6a8, Fog instances too
extern bep<mem::Pool> g_tu_000a9104_pools[2]; // effects_misc.cpp 0x53b608, Arrow [0] / ArrowEmitter [1]
extern bep<mem::Pool> g_arrow_pools[3];       // effects_misc.cpp 0x53b620: [0] Translate, [1] OrbEmitter, [2] Orb
extern bep<mem::Pool> g_pandora_pools[3];     // behaviours.cpp 0x561e48, WadInfo [0] / WadInfoGroup [1]
extern be<u32> g_wad_info_prefilling;         // behaviours.cpp 0x561e54

struct ConcussionStatics {
    bep<mem::Pool> pool_b;
    bep<mem::Pool> pool_a;
    u8 sequences[6][5];
    u8 _unk_26[0x36];
};
extern ConcussionStatics g_concussion;   // behaviours.cpp 0x561ec4

struct GazePools {
    bep<mem::Pool> pool_b;
    bep<mem::Pool> pool_a;
};
extern GazePools g_gaze_pools;           // behaviours.cpp 0x5620f4

// ---- template instances: every template's slot 0x10 has this shape, with its own allocator, tables and
// defaults; instances keep a change stamp (render::g_video.frame when one of their variables changes)
namespace {

struct InstanceKind {
    void* (*alloc)();
    const vfs::TemplateInstanceVt* vt;
    const vfs::InstanceDirVt* dir_vt;
    void (*init)(vfs::TemplateInstance* inst, const char* path);
};

vfs::TemplateInstance* make_instance(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num,
                                     const InstanceKind& k) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(k.alloc());
    inst->ref_num = u16(ref_num);
    inst->vt = k.vt;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // (the base instance's +8 / +0xc cleared too: a pool block holds old data,
    inst->dir_pool = nullptr;    //  and the destructor frees +8 into +0xc's pool when set; e.g. 0xdde08)
    inst->uses = 0;
    vfs::instance_dir_create(path, name, t, inst, k.dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    k.init(inst, full);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// slot 0x14 of every game template (the same shape in each): another directory for an instance (one more
// use), then its defaults set again
void add_instance_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst,
                      const InstanceKind& k) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, k.dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    k.init(inst, full);
}

// slot 0x14 of the templates whose instances keep their values (CameraDOF, CameraFilter, TimeWarpBlur, Sold):
// the same, but nothing is set again (the "path/name" is still formatted, then unused)
void add_instance_dir_only(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst,
                           const vfs::InstanceDirVt* dir_vt) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
}

void* pool_alloc_for(bep<mem::Pool>& pool, u32 size) {
    if (!pool) pool = vfs::pool_for(size);
    return mem::pool_alloc(pool.get());
}

void stamp(vfs::TemplateInstance* inst, u32 offset) {
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(inst) + offset) = u32(render::g_video.frame);
}

// an instance directory table: the base's slots, the type's destructors and change slot
constexpr vfs::InstanceDirVt instance_dir_vt(void (*dtor)(vfs::Object*), void (*destroy)(vfs::Object*),
                                             void (*changed)(vfs::InstanceDir*)) {
    return {{dtor, destroy, vfs::object_set_name, vfs::object_set_hash, vfs::instance_dir_remove_at,
             vfs::instance_dir_remove, vfs::instance_dir_open, vfs::instance_dir_child, vfs::instance_dir_count,
             vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
            changed};
}

}  // namespace

namespace {

vfs::TweakTemplate* new_template(const char* name, const vfs::TweakTemplateVt* vt) {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, name);
    t->vt = vt;
    vfs::template_add_instance_name(t);
    return t;
}
u32 h(const char* n) { return engine::name_hash_cased(n, 0); }
void template_slot_0c(vfs::TweakTemplate*) {}   // (0x34c798: nothing)

}  // namespace

// slot 0x08 of every game template (the same code in each): an instance's use dropped; the last one drops
// the instance from the template
// @gow1 0035f998 @gow1 0037d2f4 @gow1 003527d4 @gow1 003546c4 @gow1 00352818 @gow1 00352790 @gow1 0035285c
// @gow1 0035cba4 @gow1 0035cb60 @gow1 0035b738 @gow1 0035b77c @gow1 0035f490 @gow1 0036a028 @gow1 0035afa4
// @gow1 0035771c @gow1 0035cbe8 @gow1 00356e70 @gow1 0034c908 @gow1 003595e8 @gow1 00360eb8 @gow1 00360e74 @gow1 0036e418 @gow1 0036e3d4 @gow1 0036e390 @gow1 0036dc74 @gow1 0036d46c @gow1 0036cc28 @gow1 0036c490 @gow1 0036b5ec @gow1 0036b548 @gow1 0036ade0 @gow1 0036a948 @gow1 0036995c @gow1 0035e778 @gow1 0035e6d4 @gow1 0035a674 @gow1 003565f8 @gow1 00355f68 @gow1 00355880 @gow1 0034f864
// @gow1 0035fa3c @gow1 0035df20
void template_instance_drop(vfs::TweakTemplate* t, vfs::TemplateInstance* inst) {
    const s16 uses = s16(u16(inst->uses) - 1);
    inst->uses = u16(uses);
    if (uses == 0) vfs::template_instance_drop_ref(t, u16(inst->ref_num));
}
#define TEMPLATE_DROP reinterpret_cast<void (*)(vfs::TweakTemplate*)>(template_instance_drop)

namespace {

}  // namespace

// ---- CameraShake instances (0x28 bytes): 4 fields from 0x14, a change stamp at 0x24
namespace {

// @gow1 0005ec40
void* camera_shake_alloc() { return pool_alloc_for(g_aim_joint_pools[0], 0x28); }

// @gow1 0005e89c
void camera_shake_init(vfs::TemplateInstance* inst, const char*) {
    auto* f = reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(inst) + 0x14);
    f[3] = 10.0f;
    f[0] = 0.5f;
    f[1] = 2.0f;
    f[2] = 0.0f;
}

// @gow1 00352664  @gow1-inline 0005e8c0
void camera_shake_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x24); }
// @gow1 00353a40
void camera_shake_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00353448
void camera_shake_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_camera_shake_instance_vt = {gowc::game::game_instance_destruct, gowc::game::camera_shake_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d19f8
const vfs::InstanceDirVt k_camera_shake_dir_vt =
    instance_dir_vt(camera_shake_dir_destruct, camera_shake_dir_destroy, camera_shake_dir_changed);   // @gow1 004d1a38

const InstanceKind k_camera_shake_kind = {camera_shake_alloc, &k_camera_shake_instance_vt, &k_camera_shake_dir_vt,
                                   camera_shake_init};
// @gow1 00352d94  slot 0x10
vfs::TemplateInstance* camera_shake_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_camera_shake_kind);
}
// @gow1 003528a0  slot 0x14
void camera_shake_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_camera_shake_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_camera_shake_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_shake_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_shake_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1a10
// @gow1 0005f6b4  the "CameraShake" tweak template, made on the heap at 0x6d0954
void camera_shake_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("CameraShake", &k_camera_shake_vt);
    g_0053a6a4 = t;
    static u8 sample[0x48];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Duration"), b, b + 0x14);
    template_add_f32(t, h("Angle Amplitude"), b, b + 0x18);
    template_add_f32(t, h("Pos Amplitude"), b, b + 0x1c);
    template_add_f32(t, h("Frequency"), b, b + 0x20);
    mem::heap_pop();
}

namespace {

// @gow1 0006397c
void* fog_alloc() {
    if (!g_fog_pool) g_fog_pool = vfs::pool_for(0x50);
    return mem::pool_alloc(g_fog_pool);
}
// @gow1 00063828
void fog_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    std::memset(p + 0x14, 0, 0x30);
    *reinterpret_cast<be<s32>*>(p + 0x4c) = -1;
    *reinterpret_cast<be<u32>*>(p + 0x44) = 0x10000;
    *reinterpret_cast<be<u16>*>(p + 0x48) = 0;
}
// @gow1 003545d8 @gow2-twin 003a0d98 @gow2-twin 003a0d9c @gow2-twin 003a0da0 @gow2-twin 003a0da4 @gow2-twin 003a0da8
void fog_dir_changed(vfs::InstanceDir*) {}
// @gow1 00354e0c
void fog_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00354eb8
void fog_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_fog_instance_vt = {gowc::game::game_instance_destruct, gowc::game::fog_instance_destroy, vfs::instance_nothing};   // @gow1 004d1b60
const vfs::InstanceDirVt k_fog_dir_vt =
    instance_dir_vt(fog_dir_destruct, fog_dir_destroy, fog_dir_changed);   // @gow1 004d1ba0

const InstanceKind k_fog_kind = {fog_alloc, &k_fog_instance_vt, &k_fog_dir_vt, fog_init};
// @gow1 00354800  slot 0x10
vfs::TemplateInstance* fog_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_fog_kind);
}
// @gow1 00354a44  slot 0x14
void fog_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_fog_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_fog_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(fog_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(fog_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1b78
// @gow1 000646f4  the "Fog" tweak template, made on the heap at 0x6d0954
void fog_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Fog", &k_fog_vt);
    g_0053a6b0 = t;
    static u8 sample[0x70];
    const u8* b = sample;
    using namespace vfs;
    template_end_group(t);
    template_add_f32(t, h("Fog_R"), b, b + 0x14);
    template_add_f32(t, h("Fog_G"), b, b + 0x18);
    template_add_f32(t, h("Fog_B"), b, b + 0x1c);
    template_add_f32(t, h("Fog_A"), b, b + 0x20);
    template_end_group(t);
    template_add_u32(t, h("CentreZ"), b, b + 0x44);
    template_end_group(t);
    template_add_choice(t, h("Blend Mode"), b, b + 0x48, nullptr, nullptr);
    template_end_group(t);
    template_add_s32(t, h("BackPlane_A"), b, b + 0x4c);
    mem::heap_pop();
}

namespace {

// @gow1 0005ebc4
void* camera_filter_alloc() { return pool_alloc_for(g_aim_joint_pools[1], 0x54); }
// @gow1 0005e8d0 @gow1 0005edc8
void camera_filter_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    std::memset(p + 0x14, 0, 0x30);
    *reinterpret_cast<be<u16>*>(p + 0x50) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x44) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x48) = 0.5f;
    *reinterpret_cast<be<f32>*>(p + 0x4c) = 1.0f;
}
// @gow1 0035266c
void camera_filter_dir_changed(vfs::InstanceDir*) {}
// @gow1 00353c74
void camera_filter_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00353b98
void camera_filter_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_camera_filter_instance_vt = {gowc::game::game_instance_destruct, gowc::game::camera_filter_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d19e0
const vfs::InstanceDirVt k_camera_filter_dir_vt =
    instance_dir_vt(camera_filter_dir_destruct, camera_filter_dir_destroy, camera_filter_dir_changed);   // @gow1 004d19a8

// @gow1 00352f68  slot 0x10
vfs::TemplateInstance* camera_filter_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {camera_filter_alloc, &k_camera_filter_instance_vt, &k_camera_filter_dir_vt,
                                   camera_filter_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 00353680  slot 0x14
void camera_filter_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir_only(t, path, name, inst, &k_camera_filter_dir_vt);
}

// @gow1 0005eacc
void* time_warp_blur_alloc() { return pool_alloc_for(g_aim_joint_pools[3], 0x70); }
// @gow1 0005e990 @gow1 0005ee3c
void time_warp_blur_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto* f = reinterpret_cast<be<f32>*>(p + 0x14);
    f[0] = 0.52f;
    f[1] = 0.4f;
    f[2] = 0.3f;
    f[3] = 1.0f;
    f[4] = 0.52f;
    f[5] = 0.4f;
    f[6] = 0.3f;
    f[7] = 0.05f;
    f[8] = 0.52f;
    f[9] = 0.4f;
    f[10] = 0.3f;
    f[11] = 0.05f;
    f[12] = 0.0f;
    f[13] = 0.0f;
    f[14] = 0.0f;
    f[15] = 1.0f;
    f[16] = 1.0f;
    f[17] = 2.0f;
    f[18] = 1.0f;
    *reinterpret_cast<be<s32>*>(p + 0x60) = 0x40;
    *reinterpret_cast<be<s32>*>(p + 0x64) = 0x80;
    *reinterpret_cast<be<s32>*>(p + 0x68) = 0x80;
    *reinterpret_cast<be<s32>*>(p + 0x6c) = 0x40;
}
// @gow1 00352674
void time_warp_blur_dir_changed(vfs::InstanceDir*) {}
// @gow1 003537dc
void time_warp_blur_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00353964
void time_warp_blur_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_time_warp_blur_instance_vt = {gowc::game::game_instance_destruct, gowc::game::time_warp_blur_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d18f0
const vfs::InstanceDirVt k_time_warp_blur_dir_vt =
    instance_dir_vt(time_warp_blur_dir_destruct, time_warp_blur_dir_destroy, time_warp_blur_dir_changed);   // @gow1 004d18b8

// @gow1 003532a8  slot 0x10
vfs::TemplateInstance* time_warp_blur_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {time_warp_blur_alloc, &k_time_warp_blur_instance_vt, &k_time_warp_blur_dir_vt,
                                   time_warp_blur_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 00353524  slot 0x14
void time_warp_blur_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir_only(t, path, name, inst, &k_time_warp_blur_dir_vt);
}

// @gow1 0005eb48
void* camera_dof_alloc() { return pool_alloc_for(g_aim_joint_pools[2], 0x28); }
// @gow1 0005e944 @gow1 0005ed7c
void camera_dof_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.6f;
    *reinterpret_cast<be<u32>*>(p + 0x14) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x18) = 1;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = -4.0f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 4.0f;
}
// @gow1 00352670
void camera_dof_dir_changed(vfs::InstanceDir*) {}
// @gow1 00353aec
void camera_dof_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00353888
void camera_dof_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_camera_dof_instance_vt = {gowc::game::game_instance_destruct, gowc::game::camera_dof_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d1968
const vfs::InstanceDirVt k_camera_dof_dir_vt =
    instance_dir_vt(camera_dof_dir_destruct, camera_dof_dir_destroy, camera_dof_dir_changed);   // @gow1 004d1930

// @gow1 00353108  slot 0x10
vfs::TemplateInstance* camera_dof_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {camera_dof_alloc, &k_camera_dof_instance_vt, &k_camera_dof_dir_vt, camera_dof_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 00353d20  slot 0x14
void camera_dof_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir_only(t, path, name, inst, &k_camera_dof_dir_vt);
}

}  // namespace

static const vfs::TweakTemplateVt k_camera_filter_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_filter_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_filter_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1980
// @gow1 0005eef4  the "CameraFilter" tweak template, made on the heap at 0x6d0954
void camera_filter_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("CameraFilter", &k_camera_filter_vt);
    g_0053a690 = t;
    static u8 sample[0x78];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32_vec(t, h("Top"), b, b + 0x14, 0xf, "RGBA");
    template_add_f32_vec(t, h("Middle"), b, b + 0x24, 0xf, "RGBA");
    template_add_f32_vec(t, h("Bottom"), b, b + 0x34, 0xf, "RGBA");
    template_add_f32(t, h("Toppoint"), b, b + 0x44);
    template_add_f32(t, h("Midpoint"), b, b + 0x48);
    template_add_f32(t, h("BottomPoint"), b, b + 0x4c);
    template_add_choice(t, h("Blend Mode"), b, b + 0x50, nullptr, nullptr);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_time_warp_blur_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(time_warp_blur_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(time_warp_blur_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1890
// @gow1 0005f35c  the "TimeWarpBlur" tweak template, made on the heap at 0x6d0954
void time_warp_blur_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("TimeWarpBlur", &k_time_warp_blur_vt);
    g_0053a6a0 = t;
    static u8 sample[0x90];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32_vec(t, h("Start"), b, b + 0x14, 0xf, "RGBA");
    template_add_f32_vec(t, h("Middle1"), b, b + 0x24, 0xf, "RGBA");
    template_add_f32_vec(t, h("Middle2"), b, b + 0x34, 0xf, "RGBA");
    template_add_f32_vec(t, h("End"), b, b + 0x44, 0xf, "RGBA");
    template_add_f32(t, h("Fade In Time"), b, b + 0x54);
    template_add_f32(t, h("Hold Time"), b, b + 0x58);
    template_add_f32(t, h("Fade Out Time"), b, b + 0x5c);
    template_add_s32(t, h("Zoom Start"), b, b + 0x60);
    template_add_s32(t, h("Zoom Middle1"), b, b + 0x64);
    template_add_s32(t, h("Zoom Middle2"), b, b + 0x68);
    template_add_s32(t, h("Zoom End"), b, b + 0x6c);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_camera_dof_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_dof_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(camera_dof_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1908
// @gow1 0005f190  the "CameraDOF" tweak template, made on the heap at 0x6d0954
void camera_dof_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("CameraDOF", &k_camera_dof_vt);
    g_0053a698 = t;
    static u8 sample[0x48];
    const u8* b = sample;
    using namespace vfs;
    template_add_flag(t, h("Active"), b, b + 0x14);
    template_add_choice(t, h("Focus Zone"), b, b + 0x18, nullptr, nullptr);
    template_add_f32(t, h("Depth1"), b, b + 0x1c);
    template_add_f32(t, h("Depth2"), b, b + 0x20);
    template_add_f32(t, h("Alpha"), b, b + 0x24);
    mem::heap_pop();
}

namespace {

// @gow1 000afa74
void* orb_alloc() { return pool_alloc_for(g_arrow_pools[2], 0x70); }

// @gow1 000af834
void orb_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x14) = 0.5f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 0.15f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 0.4f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 10.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x28) = 5.0f;
    *reinterpret_cast<be<f32>*>(p + 0x2c) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x30) = 9.82f;
    *reinterpret_cast<be<u16>*>(p + 0x34) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x38) = 1.0f;
    std::strncpy(reinterpret_cast<char*>(p + 0x3c), "goHealthOrb", 0x18);
    std::strncpy(reinterpret_cast<char*>(p + 0x54), "SND_ORBPICKUP", 0x18);
}

// @gow1 000af704 @gow1 0035ca70
void orb_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x6c); }
// @gow1 0035db80
void orb_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035daa4
void orb_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

extern const vfs::TemplateInstanceVt k_orb_instance_vt;
// @gow1 0035cea4
void orb_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_orb_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0035ca78
void orb_inst_destroy(vfs::TemplateInstance* i) {
    orb_inst_destruct(i);
    orb::orb_free(i);
}
const vfs::TemplateInstanceVt k_orb_instance_vt = {orb_inst_destruct, orb_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d2550
const vfs::InstanceDirVt k_orb_dir_vt =
    instance_dir_vt(orb_dir_destruct, orb_dir_destroy, orb_dir_changed);   // @gow1 004d2590

const InstanceKind k_orb_kind = {orb_alloc, &k_orb_instance_vt, &k_orb_dir_vt, orb_init};
// @gow1 0035d450  slot 0x10
vfs::TemplateInstance* orb_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_orb_kind);
}
// @gow1 0035d700  slot 0x14
void orb_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_orb_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_orb_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(orb_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(orb_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2568
// @gow1 000b1e9c  the "Orb" tweak template, made on the heap at 0x6d0954
void orb_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Orb", &k_orb_vt);
    g_0053b634 = t;
    static u8 sample[0x90];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Oscillate Freq"), b, b + 0x14);
    template_add_f32(t, h("Oscillate Ampl"), b, b + 0x18);
    template_add_f32(t, h("Oscillate Y Offset"), b, b + 0x1c);
    template_end_group(t);
    template_add_f32(t, h("Life Span"), b, b + 0x20);
    template_add_f32(t, h("Spawn Time"), b, b + 0x24);
    template_add_f32(t, h("Attract Time"), b, b + 0x2c);
    template_add_f32(t, h("Attract Radius"), b, b + 0x28);
    template_add_f32(t, h("Gravity"), b, b + 0x30);
    template_add_choice(t, h("Type"), b, b + 0x34, nullptr, nullptr);
    template_add_f32(t, h("Points"), b, b + 0x38);
    template_add_string_nf(t, h("Pickup Sound"), b, b + 0x54, 0x18);
    template_add_string_nf(t, h("GO Name"), b, b + 0x3c, 0x18);
    mem::heap_pop();
}

namespace {

// @gow1 000afaf0
void* orb_emitter_alloc() { return pool_alloc_for(g_arrow_pools[1], 0xac); }

// @gow1 000af600
void orb_emitter_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    std::memset(p + 0x14, 0, 0xac - 0x14);
    *reinterpret_cast<be<s32>*>(p + 0x14) = 0;
    *reinterpret_cast<be<s32>*>(p + 0x18) = 1;
    *reinterpret_cast<be<s32>*>(p + 0x1c) = 2;
    *reinterpret_cast<be<f32>*>(p + 0x50) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x54) = 5.0f;
    *reinterpret_cast<be<f32>*>(p + 0x68) = 1.0f;
    *reinterpret_cast<be<s16>*>(p + 0x6c) = 2;
    *reinterpret_cast<be<s16>*>(p + 0x6e) = 10;
    *reinterpret_cast<be<s32>*>(p + 0x70) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x74) = 1.0f;
    *reinterpret_cast<be<s16>*>(p + 0x78) = 2;
    *reinterpret_cast<be<s16>*>(p + 0x7a) = 10;
    *reinterpret_cast<be<s32>*>(p + 0x8c) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x98) = 1.0f;
    *reinterpret_cast<be<s16>*>(p + 0x9c) = 2;
    *reinterpret_cast<be<s16>*>(p + 0x9e) = 10;
}

// @gow1 000af668 @gow1 0035ca68
void orb_emitter_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0xa8); }
// @gow1 0035dd08
void orb_emitter_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035dc2c
void orb_emitter_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

extern const vfs::TemplateInstanceVt k_orb_emitter_instance_vt;
// @gow1 0035cf44
void orb_emitter_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_orb_emitter_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0035ceec
void orb_emitter_inst_destroy(vfs::TemplateInstance* i) {
    orb_emitter_inst_destruct(i);
    orb::orb_emitter_free(i);
}
const vfs::TemplateInstanceVt k_orb_emitter_instance_vt = {orb_emitter_inst_destruct, orb_emitter_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d25c8
const vfs::InstanceDirVt k_orb_emitter_dir_vt =
    instance_dir_vt(orb_emitter_dir_destruct, orb_emitter_dir_destroy, orb_emitter_dir_changed);   // @gow1 004d2608

const InstanceKind k_orb_emitter_kind = {orb_emitter_alloc, &k_orb_emitter_instance_vt, &k_orb_emitter_dir_vt,
                                   orb_emitter_init};
// @gow1 0035d200  slot 0x10
vfs::TemplateInstance* orb_emitter_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_orb_emitter_kind);
}
// @gow1 0035d87c  slot 0x14
void orb_emitter_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_orb_emitter_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_orb_emitter_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(orb_emitter_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(orb_emitter_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d25e0
// @gow1 000b18c4  the "OrbEmitter" tweak template, made on the heap at 0x6d0954
void orb_emitter_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("OrbEmitter", &k_orb_emitter_vt);
    g_0053b63c = t;
    static u8 sample[0xc8];
    const u8* b = sample;
    using namespace vfs;
    template_add_s32(t, h("Health Template"), b, b + 0x14);
    template_add_s32(t, h("Magic Template"), b, b + 0x18);
    template_add_s32(t, h("Weapon Template"), b, b + 0x1c);
    template_end_group(t);
    template_add_string_nf(t, h("Emitter Joint"), b, b + 0x20, 0x18);
    template_add_f32(t, h("Emitter Radius"), b, b + 0x50);
    template_add_string_nf(t, h("Target Joint"), b, b + 0x38, 0x18);
    template_add_f32(t, h("Target Radius"), b, b + 0x54);
    template_end_group(t);
    template_add_f32(t, h("Normal Health Prob"), b, b + 0x58);
    template_add_s16(t, h("Normal Health Min"), b, b + 0x5c);
    template_add_s16(t, h("Normal Health Max"), b, b + 0x5e);
    template_add_f32(t, h("Normal Magic Prob"), b, b + 0x60);
    template_add_s16(t, h("Normal Magic Min"), b, b + 0x64);
    template_add_s16(t, h("Normal Magic Max"), b, b + 0x66);
    template_add_f32(t, h("Normal Weapon Prob"), b, b + 0x68);
    template_add_s16(t, h("Normal Weapon Min"), b, b + 0x6c);
    template_add_s16(t, h("Normal Weapon Max"), b, b + 0x6e);
    template_end_group(t);
    template_add_s32(t, h("Health Threshold"), b, b + 0x70);
    template_end_group(t);
    template_add_f32(t, h("Low Health Prob"), b, b + 0x74);
    template_add_s16(t, h("Low Health Min"), b, b + 0x78);
    template_add_s16(t, h("Low Health Max"), b, b + 0x7a);
    template_end_group(t);
    template_add_s32(t, h("Magic Threshold"), b, b + 0x8c);
    template_end_group(t);
    template_add_f32(t, h("Low Magic Prob"), b, b + 0x98);
    template_add_s16(t, h("Low Magic Min"), b, b + 0x9c);
    template_add_s16(t, h("Low Magic Max"), b, b + 0x9e);
    mem::heap_pop();
}

namespace {

// @gow1 000aa340
void* arrow_alloc() { return pool_alloc_for(g_tu_000a9104_pools[0], 0x190); }
// @gow1 000aa0b0
void arrow_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<u32>*>(p + 0x30) = 0x21;
    *reinterpret_cast<be<f32>*>(p + 0x14) = 10.0f;
    *reinterpret_cast<be<u32>*>(p + 0x168) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 100.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 30.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 0.5f;
    *reinterpret_cast<be<u32>*>(p + 0x2c) = 0x411d1eb8;
    *reinterpret_cast<be<u16>*>(p + 0x36) = 1;
    p[0x128] = 0;
    *reinterpret_cast<be<s32>*>(p + 0x160) = -1;
    *reinterpret_cast<be<s32>*>(p + 0x164) = 4;
    *reinterpret_cast<be<s32>*>(p + 0x20) = -1;
    *reinterpret_cast<be<f32>*>(p + 0x28) = 0.0f;
    *reinterpret_cast<be<u16>*>(p + 0x34) = 0xffff;
    p[0x38] = 0;
    p[0x50] = 0;
    p[0x68] = 0;
    p[0x110] = 0;
    p[0xf8] = 0;
    p[0xe0] = 0;
    p[0xc8] = 0;
    p[0xb0] = 0;
    p[0x98] = 0;
    p[0x80] = 0;
    p[0x140] = 0;
    *reinterpret_cast<be<s32>*>(p + 0x158) = -1;
    *reinterpret_cast<be<s32>*>(p + 0x15c) = -1;
}
// @gow1 0035b63c  @gow1-inline 000aa14c
void arrow_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x18c); }
// @gow1 0035bec4
void arrow_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035c274
void arrow_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

// @gow1 0035ba2c  (the base destructor inlined)
void arrow_instance_dtor(vfs::TemplateInstance* inst) { vfs::instance_destruct(inst); }
// @gow1 0035b9d4  then the Arrow pool element freed
void arrow_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    orb::arrow_free(inst);
}
const vfs::TemplateInstanceVt k_arrow_instance_vt = {arrow_instance_dtor, arrow_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d2440
const vfs::InstanceDirVt k_arrow_dir_vt =
    instance_dir_vt(arrow_dir_destruct, arrow_dir_destroy, arrow_dir_changed);   // @gow1 004d2480

const InstanceKind k_arrow_kind = {arrow_alloc, &k_arrow_instance_vt, &k_arrow_dir_vt, arrow_init};
// @gow1 0035bcf0  slot 0x10
vfs::TemplateInstance* arrow_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_arrow_kind);
}
// @gow1 0035b858  slot 0x14
void arrow_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_arrow_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_arrow_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(arrow_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(arrow_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2458
// @gow1 000aaa14  the "Arrow" tweak template, made on the heap at 0x6d0954
void arrow_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Arrow", &k_arrow_vt);
    g_0053b618 = t;
    static u8 sample[0x1a8];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Life Span"), b, b + 0x14);
    template_add_f32(t, h("Stuck Time"), b, b + 0x18);
    template_add_f32(t, h("Impulse"), b, b + 0x1c);
    template_add_f32(t, h("Velocity"), b, b + 0x24);
    template_add_f32(t, h("Homing"), b, b + 0x28);
    template_add_f32(t, h("Gravity"), b, b + 0x2c);
    template_add_bits(t, h("Gravity Flag"), b, b + 0x30, 0x1);
    template_add_bits(t, h("Block Down"), b, b + 0x30, 0x4);
    template_add_bits(t, h("Deflect"), b, b + 0x30, 0x2);
    template_add_bits(t, h("DeflectStraightBack"), b, b + 0x30, 0x8);
    template_add_bits(t, h("Ignore Invulnerable"), b, b + 0x30, 0x10);
    template_add_string_nf(t, h("GO Name"), b, b + 0x38, 0x18);
    template_add_string_nf(t, h("Trail Name"), b, b + 0x50, 0x18);
    template_add_string_nf(t, h("UW Trail Name"), b, b + 0x68, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Hit Effect"), b, b + 0x128, 0x18);
    template_add_bits(t, h("Attach Hit Effect"), b, b + 0x30, 0x20);
    template_add_string_nf(t, h("Block Sound"), b, b + 0x140, 0x18);
    template_add_string_nf(t, h("Generic Hit Sound"), b, b + 0x80, 0x18);
    template_add_string_nf(t, h("Hit Sound 1"), b, b + 0x98, 0x18);
    template_add_string_nf(t, h("Hit Sound 2"), b, b + 0xb0, 0x18);
    template_add_string_nf(t, h("Hit Sound 3"), b, b + 0xc8, 0x18);
    template_add_string_nf(t, h("Hit Sound 4"), b, b + 0xe0, 0x18);
    template_add_string_nf(t, h("Hit Sound 5"), b, b + 0xf8, 0x18);
    template_add_string_nf(t, h("Hit Sound 6"), b, b + 0x110, 0x18);
    template_add_s32(t, h("Bright Camera Filter"), b, b + 0x158);
    template_add_s32(t, h("Dark Camera Filter"), b, b + 0x15c);
    template_add_s32(t, h("Fog Template"), b, b + 0x160);
    template_add_s32(t, h("Flash Freq"), b, b + 0x164);
    template_add_f32(t, h("Fog And Flash Duration"), b, b + 0x168);
    template_end_group(t);
    template_add_s32(t, h("Context"), b, b + 0x20);
    template_add_s16(t, h("Concussion"), b, b + 0x34);
    template_end_group(t);
    template_add_s16(t, h("Damage"), b, b + 0x36);
    template_add_s16(t, h("MFX Template"), b, b + 0x182);
    template_add_f16(t, h("Ground Impulse Away"), b, b + 0x170);
    template_add_f16(t, h("Ground Impulse Up"), b, b + 0x16e);
    template_add_f16(t, h("Ground Impulse Right"), b, b + 0x16c);
    template_add_f16(t, h("Air Impulse Away"), b, b + 0x176);
    template_add_f16(t, h("Air Impulse Up"), b, b + 0x174);
    template_add_f16(t, h("Air Impulse Right"), b, b + 0x172);
    mem::heap_pop();
}

namespace {

// @gow1 000aa2c4
void* arrow_emitter_alloc() { return pool_alloc_for(g_tu_000a9104_pools[1], 0x44); }
// @gow1 000aa070
void arrow_emitter_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    p[0x2c] = 0;
    *reinterpret_cast<be<s32>*>(p + 0x18) = 1;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 0.5f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 20.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.1f;
    *reinterpret_cast<be<s32>*>(p + 0x14) = 0;
}
// @gow1 0035b634  (0xaa0a0)
void arrow_emitter_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x28); }
// @gow1 0035c1c8
void arrow_emitter_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035c0ec
void arrow_emitter_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

// @gow1 0035b810  (the base destructor inlined)
void arrow_emitter_instance_dtor(vfs::TemplateInstance* inst) { vfs::instance_destruct(inst); }
// @gow1 0035b680  then the ArrowEmitter pool element freed
void arrow_emitter_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    orb::arrow_emitter_free(inst);
}
const vfs::TemplateInstanceVt k_arrow_emitter_instance_vt = {arrow_emitter_instance_dtor, arrow_emitter_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d24b8
const vfs::InstanceDirVt k_arrow_emitter_dir_vt =
    instance_dir_vt(arrow_emitter_dir_destruct, arrow_emitter_dir_destroy, arrow_emitter_dir_changed);   // @gow1 004d24f8

const InstanceKind k_arrow_emitter_kind = {arrow_emitter_alloc, &k_arrow_emitter_instance_vt, &k_arrow_emitter_dir_vt,
                                   arrow_emitter_init};
// @gow1 0035bb1c  slot 0x10
vfs::TemplateInstance* arrow_emitter_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_arrow_emitter_kind);
}
// @gow1 0035bf70  slot 0x14
void arrow_emitter_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_arrow_emitter_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_arrow_emitter_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(arrow_emitter_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(arrow_emitter_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d24d0
// @gow1 000aa810  the "ArrowEmitter" tweak template, made on the heap at 0x6d0954
void arrow_emitter_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("ArrowEmitter", &k_arrow_emitter_vt);
    g_0053b614 = t;
    static u8 sample[0x68];
    const u8* b = sample;
    using namespace vfs;
    template_add_s32(t, h("Arrow Template"), b, b + 0x14);
    template_add_s32(t, h("Count"), b, b + 0x18);
    template_add_f32(t, h("Accuracy Radius"), b, b + 0x1c);
    template_add_f32(t, h("Spread Angle"), b, b + 0x20);
    template_add_f32(t, h("Muzzle Radius"), b, b + 0x24);
    template_add_string_nf(t, h("Aim Joint"), b, b + 0x2c, 0x18);
    mem::heap_pop();
}

namespace {

// @gow1 000bdc9c
void* attachment_alloc() {
    if (!g_music_playlist_pool) g_music_playlist_pool = vfs::pool_for(0x13c);
    return mem::pool_alloc(g_music_playlist_pool);
}

// @gow1 000bdb38
void attachment_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<char*>(inst);
    for (u32 off = 0x14; off <= 0x11c; off += 0x18) std::strncpy(p + off, "", 0x18);
    *reinterpret_cast<be<u32>*>(p + 0x134) = 0u;
}

// @gow1 0035f2b4 @gow1-inline 000bd158
void attachment_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x138); }
// @gow1 0035f774
void attachment_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035f820
void attachment_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_attachment_instance_vt = {gowc::game::game_instance_destruct, gowc::game::attachment_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d28f0
const vfs::InstanceDirVt k_attachment_dir_vt =
    instance_dir_vt(attachment_dir_destruct, attachment_dir_destroy, attachment_dir_changed);   // @gow1 004d2930

const InstanceKind k_attachment_kind = {attachment_alloc, &k_attachment_instance_vt, &k_attachment_dir_vt,
                                   attachment_init};
// @gow1 0035f570  slot 0x10
vfs::TemplateInstance* attachment_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_attachment_kind);
}
// @gow1 0035f314  slot 0x14
void attachment_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_attachment_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_attachment_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(attachment_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(attachment_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2908
// @gow1 000bf28c  the "Attachment" tweak template, made on the heap at 0x6d0954
void attachment_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Attachment", &k_attachment_vt);
    g_0056096c = t;
    static u8 sample[0x158];
    const u8* b = sample;
    using namespace vfs;
    template_end_group(t);
    template_add_string_nf(t, h("In Left Hand GO Name"), b, b + 0x14, 0x18);
    template_add_string_nf(t, h("In Right Hand GO Name"), b, b + 0x2c, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Left In Hand Joint"), b, b + 0x44, 0x18);
    template_add_string_nf(t, h("Right In Hand Joint"), b, b + 0x5c, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Left Out Hand Joint"), b, b + 0x74, 0x18);
    template_add_string_nf(t, h("Right Out Hand Joint"), b, b + 0x8c, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Left Hand Chain Joint"), b, b + 0xa4, 0x18);
    template_add_string_nf(t, h("Right Hand Chain Joint"), b, b + 0xbc, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Left Blade Chain Joint"), b, b + 0xd4, 0x18);
    template_add_string_nf(t, h("Right Blade Chain Joint"), b, b + 0xec, 0x18);
    template_end_group(t);
    template_add_string_nf(t, h("Left Back Joint"), b, b + 0x104, 0x18);
    template_add_string_nf(t, h("Right Back Joint"), b, b + 0x11c, 0x18);
    template_end_group(t);
    template_add_flag(t, h("Has Chains"), b, b + 0x134);
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_balance_meter_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::balance_meter_make), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::balance_meter_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3428
// @gow1 000e2e24  the "BalanceMeter" tweak template, made on the heap at 0x6d0954
void balance_meter_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("BalanceMeter", &k_balance_meter_vt);
    g_balance_meter_template = t;
    static u8 sample[0x48];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Input Sensitivity"), b, b + 0x14);
    template_add_f32(t, h("Meter Fall Rate"), b, b + 0x18);
    template_add_f32(t, h("Dead Zone"), b, b + 0x1c);
    template_add_f32(t, h("Threshold"), b, b + 0x20);
    mem::heap_pop();
}

// ---- MFX instances (0x44 bytes): flags at 0x18, strings from 0x24, a stamp at 0x14
namespace {

// @gow1 000a6dfc
void* mfx_alloc() {
    if (!g_sky_pool) g_sky_pool = vfs::pool_for(0x44);
    return mem::pool_alloc(g_sky_pool);
}

// @gow1 000a6c38
void mfx_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<u32>*>(p + 0x14) = u32(render::g_video.frame);
    *reinterpret_cast<be<u32>*>(p + 0x18) = 0xc;
    *reinterpret_cast<be<u16>*>(p + 0x1c) = 0xffff;
    *reinterpret_cast<be<u16>*>(p + 0x1e) = 0xffff;
    p[0x20] = 0;
    p[0x21] = 0;
    for (u32 off = 0x24; off < 0x44; off += 4) *reinterpret_cast<be<u32>*>(p + off) = 0;
}

// @gow1 0035af48
void mfx_dir_changed(vfs::InstanceDir*) {}
// @gow1 0035b404
void mfx_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035b4b0
void mfx_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_mfx_instance_vt = {gowc::game::game_instance_destruct, gowc::game::sky_instance_destroy, vfs::instance_nothing};   // @gow1 004d2388
const vfs::InstanceDirVt k_mfx_dir_vt =
    instance_dir_vt(mfx_dir_destruct, mfx_dir_destroy, mfx_dir_changed);   // @gow1 004d23c8

const InstanceKind k_mfx_kind = {mfx_alloc, &k_mfx_instance_vt, &k_mfx_dir_vt, mfx_init};
// @gow1 0035b018  slot 0x10
vfs::TemplateInstance* mfx_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_mfx_kind);
}
// @gow1 0035b234  slot 0x14
void mfx_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_mfx_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_mfx_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(mfx_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(mfx_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d23a0
// @gow1 000a8098  the "MFX" tweak template, made on the heap at 0x6d0954
void mfx_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("MFX", &k_mfx_vt);
    g_0053b180 = t;
    static u8 sample[0x70];
    const u8* b = sample;
    using namespace vfs;
    template_add_s16(t, h("Underwater Alternate"), b, b + 0x1c);
    template_add_string(t, h("Hit Particle System"), b, b + 0x24, 0x18);
    template_add_bits(t, h("Deflect Arrows"), b, b + 0x18, 0x1);
    template_add_bits(t, h("Drop Blood"), b, b + 0x18, 0x2);
    template_add_bits(t, h("Ignore Invulnerable"), b, b + 0x18, 0x10);
    template_add_u8(t, h("Drop Blood Idx"), b, b + 0x20);
    template_add_string(t, h("Foot Sound"), b, b + 0x34, 0x18);
    template_add_string(t, h("Jump Land Effect"), b, b + 0x28, 0x18);
    template_add_string(t, h("Slice Hit Name"), b, b + 0x2c, 0x18);
    template_add_string(t, h("Slice Hit Sound"), b, b + 0x38, 0x18);
    template_end_group(t);
    template_add_string(t, h("Run Dust Name"), b, b + 0x30, 0x18);
    template_add_bits(t, h("Run Dust Attach"), b, b + 0x18, 0x8);
    template_add_bits(t, h("Run Dust Orient"), b, b + 0x18, 0x4);
    template_end_group(t);
    template_add_u8(t, h("Arrow Sound Index"), b, b + 0x21);
    template_add_s16(t, h("Hit Camera Shake"), b, b + 0x1e);
    template_end_group(t);
    template_add_f32(t, h("Movement X"), b, b + 0x3c);
    template_add_f32(t, h("Movement Z"), b, b + 0x40);
    mem::heap_pop();
}

// ---- CSM / TAndF / Push / Brkb instances: slot 0x10 of the templates in game_systems.cpp
namespace {


// @gow1 0006c4fc
void* csm_alloc() { return pool_alloc_for(engine::g_chest_statics.tmpl_pool, 0xb8); }
// @gow1 0006e084
void* tandf_alloc() { return pool_alloc_for(engine::g_tandf_statics.tmpl_pool, 0x170); }
// @gow1 00070294
void* push_alloc() {
    if (!g_windup_pool) g_windup_pool = vfs::pool_for(0x110);
    return mem::pool_alloc(g_windup_pool);
}
// @gow1 0004eda0
void* brkb_alloc() {
    if (!g_tu_00046d6c_pool) g_tu_00046d6c_pool = vfs::pool_for(0x34);
    return mem::pool_alloc(g_tu_00046d6c_pool);
}

// @gow1 0006bc90
void csm_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0xa0) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0xa4) = 1.0f;
    p[0x14] = 0;
    *reinterpret_cast<be<f32>*>(p + 0xa8) = 1.75f;
    *reinterpret_cast<be<f32>*>(p + 0xac) = 72.5f;
    *reinterpret_cast<be<s32>*>(p + 0x8c) = -1;
    *reinterpret_cast<be<f32>*>(p + 0x9c) = 0.5f;
    *reinterpret_cast<be<u32>*>(p + 0xb4) = 1;
    *reinterpret_cast<be<u16>*>(p + 0x9a) = 0;
    p[0x74] = 0;
    p[0x5c] = 0;
    p[0x44] = 0;
    p[0x2c] = 0;
    *reinterpret_cast<be<f32>*>(p + 0xb0) = 0.5f;
    *reinterpret_cast<be<s32>*>(p + 0x94) = -1;
    *reinterpret_cast<be<s32>*>(p + 0x90) = -1;
    *reinterpret_cast<be<u16>*>(p + 0x98) = 0;
}

// @gow1 0006db64
void tandf_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    p[0x88] = 0;
    p[0x13c] = 0;
    p[0x124] = 0;
    p[0x58] = 0;
    p[0x70] = 0;
    p[0x40] = 0;
    p[0x28] = 0;
    p[0x100] = 0;
    p[0xe8] = 0;
    p[0xd0] = 0;
    p[0xb8] = 0;
    p[0xa0] = 0;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 2.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.3f;
    *reinterpret_cast<be<f32>*>(p + 0x118) = 3.0f;
    *reinterpret_cast<be<f32>*>(p + 0x15c) = 1.75f;
    *reinterpret_cast<be<f32>*>(p + 0x160) = 72.5f;
    *reinterpret_cast<be<f32>*>(p + 0x164) = 0.5f;
    *reinterpret_cast<be<s32>*>(p + 0x120) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x168) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x14) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x158) = 1.0f;
    *reinterpret_cast<be<u32>*>(p + 0x154) = 0;
    *reinterpret_cast<be<s32>*>(p + 0x11c) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x16c) = 0x1000;
}

// @gow1 00070154
void push_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    p[0x5c] = 0;
    *reinterpret_cast<be<u16>*>(p + 0x14) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x16) = 0;
    p[0xec] = 0;
    p[0xd4] = 0;
    p[0xbc] = 0;
    p[0xa4] = 0;
    p[0x8c] = 0;
    p[0x74] = 0;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 5.0f;
    *reinterpret_cast<be<f32>*>(p + 0x38) = 2.0f;
    *reinterpret_cast<be<s32>*>(p + 0x58) = 10;
    *reinterpret_cast<be<u32>*>(p + 0x104) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x3c) = 0.03f;
    *reinterpret_cast<be<f32>*>(p + 0x40) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x44) = 1.75f;
    *reinterpret_cast<be<f32>*>(p + 0x48) = 72.5f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 2.0f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 0.5f;
    *reinterpret_cast<be<f32>*>(p + 0x28) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x2c) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x30) = 2.0f;
    *reinterpret_cast<be<f32>*>(p + 0x34) = 1.0f;
    *reinterpret_cast<be<u32>*>(p + 0x50) = 0;
    *reinterpret_cast<be<s32>*>(p + 0x54) = 10;
    *reinterpret_cast<be<f32>*>(p + 0x4c) = 0.5f;
    *reinterpret_cast<be<u16>*>(p + 0x108) = 1;
}

// @gow1 0004e600
void brkb_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 3.0f;
    *reinterpret_cast<be<u16>*>(p + 0x16) = 0;
    *reinterpret_cast<be<u32>*>(p + 0x2c) = 3;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 1.0f;
    *reinterpret_cast<be<u16>*>(p + 0x2a) = 0xffff;
    *reinterpret_cast<be<u16>*>(p + 0x14) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 1.0f;
    *reinterpret_cast<be<u16>*>(p + 0x24) = 0xffff;
    *reinterpret_cast<be<u16>*>(p + 0x26) = 0xffff;
    *reinterpret_cast<be<u16>*>(p + 0x28) = 0xffff;
}

// @gow1 00355834
void csm_dir_changed(vfs::InstanceDir*) {}
// @gow1 00355f1c
void tandf_dir_changed(vfs::InstanceDir*) {}
// @gow1 003565a8  @gow1-inline 000701f4
void push_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x10c); }
// @gow1 0034f640  @gow1-inline 0004e640
void brkb_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x30); }

// @gow1 00355cf0
void csm_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00355d9c
void csm_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
// @gow1 003563d8
void tandf_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00356484
void tandf_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
// @gow1 00356b44
void push_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00356a68
void push_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
// @gow1 0034fbdc
void brkb_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0034fb00
void brkb_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_csm_instance_vt = {gowc::game::game_instance_destruct, gowc::game::csm_instance_destroy, vfs::instance_nothing};   // @gow1 004d1d10
const vfs::InstanceDirVt k_csm_dir_vt =
    instance_dir_vt(csm_dir_destruct, csm_dir_destroy, csm_dir_changed);   // @gow1 004d1d50
const vfs::TemplateInstanceVt k_tandf_instance_vt = {gowc::game::game_instance_destruct, gowc::game::tandf_instance_destroy, vfs::instance_nothing};   // @gow1 004d1e10
const vfs::InstanceDirVt k_tandf_dir_vt =
    instance_dir_vt(tandf_dir_destruct, tandf_dir_destroy, tandf_dir_changed);   // @gow1 004d1e50
const vfs::TemplateInstanceVt k_push_instance_vt = {gowc::game::game_instance_destruct, gowc::game::push_instance_destroy, vfs::instance_nothing};   // @gow1 004d1e88
const vfs::InstanceDirVt k_push_dir_vt =
    instance_dir_vt(push_dir_destruct, push_dir_destroy, push_dir_changed);   // @gow1 004d1ec8
const vfs::TemplateInstanceVt k_brkb_instance_vt = {gowc::game::game_instance_destruct, gowc::game::brkb_instance_destroy, vfs::instance_nothing};   // @gow1 004d1520
const vfs::InstanceDirVt k_brkb_dir_vt =
    instance_dir_vt(brkb_dir_destruct, brkb_dir_destroy, brkb_dir_changed);   // @gow1 004d1560

}  // namespace

const InstanceKind k_csm_kind = {csm_alloc, &k_csm_instance_vt, &k_csm_dir_vt, csm_init};
// @gow1 00355918  slot 0x10
vfs::TemplateInstance* csm_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_csm_kind);
}
// @gow1 00355b44  slot 0x14
void csm_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_csm_kind);
}
const InstanceKind k_tandf_kind = {tandf_alloc, &k_tandf_instance_vt, &k_tandf_dir_vt, tandf_init};
// @gow1 00356000  slot 0x10
vfs::TemplateInstance* tandf_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_tandf_kind);
}
// @gow1 0035622c  slot 0x14
void tandf_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_tandf_kind);
}
const InstanceKind k_push_kind = {push_alloc, &k_push_instance_vt, &k_push_dir_vt, push_init};
// @gow1 00356864  slot 0x10
vfs::TemplateInstance* push_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_push_kind);
}
// @gow1 00356690  slot 0x14
void push_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_push_kind);
}
const InstanceKind k_brkb_kind = {brkb_alloc, &k_brkb_instance_vt, &k_brkb_dir_vt, brkb_init};
// @gow1 0034f690  slot 0x10
vfs::TemplateInstance* brkb_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_brkb_kind);
}
// @gow1 0034f930  slot 0x14
void brkb_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_brkb_kind);
}

namespace {

void* lazy_pool(mem::Pool*& pool, u32 size) {
    if (!pool) pool = vfs::pool_for(size);
    return mem::pool_alloc(pool);
}

// @gow1 000f240c
void* play_fx_alloc() {
    auto* p = static_cast<u8*>(lazy_pool(g_magic_pool, 0x78));
    auto* ring = reinterpret_cast<bep<u8>*>(p + 0x70);
    ring[0] = p + 0x70;
    ring[1] = p + 0x70;
    return p;
}
void play_fx_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x14) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x28) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x2c) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x30) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x34) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x38) = 1.0f;
    *reinterpret_cast<be<u16>*>(p + 0x3c) = 1;
    p[0x3e] = 0;
    p[0x56] = 0;
}
// @gow1 0036d198
void play_fx_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036d87c
void play_fx_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036d7a0
void play_fx_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
const vfs::TemplateInstanceVt k_play_fx_instance_vt = {gowc::game::play_fx_instance_dtor, gowc::game::play_fx_instance_destroy, vfs::instance_nothing};   // @gow1 004d3758
const vfs::InstanceDirVt k_play_fx_dir_vt =
    instance_dir_vt(play_fx_dir_destruct, play_fx_dir_destroy, play_fx_dir_changed);   // @gow1 004d3798

// @gow1 000e4b24
void* concussion_alloc() { return lazy_pool(g_grow_adult_pool, 0x60); }
void concussion_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x34) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x38) = 3.0f;
    *reinterpret_cast<be<f32>*>(p + 0x3c) = 3.0f;
    *reinterpret_cast<be<f32>*>(p + 0x40) = 45.0f;
    *reinterpret_cast<be<f32>*>(p + 0x44) = 0.0f;
    *reinterpret_cast<be<s32>*>(p + 0x48) = -1;
    *reinterpret_cast<be<s32>*>(p + 0x4c) = -1;
    *reinterpret_cast<be<u32>*>(p + 0x50) = 0x57;
    *reinterpret_cast<be<u16>*>(p + 0x54) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x56) = 10000;
    *reinterpret_cast<be<u32>*>(p + 0x58) = 0;
    *reinterpret_cast<be<u32>*>(p + 0x5c) = 0;
}
// @gow1 0036ad94
void concussion_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036b2d0
void concussion_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036b37c
void concussion_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_concussion_instance_vt;
// @gow1 0036ad98
void concussion_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_concussion_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036b068
void concussion_inst_destroy(vfs::TemplateInstance* i) {
    concussion_inst_destruct(i);
    foe::concussion_tmpl_free(i);
}
const vfs::TemplateInstanceVt k_concussion_instance_vt = {concussion_inst_destruct, concussion_inst_destroy, vfs::instance_nothing};   // @gow1 004d3500
const vfs::InstanceDirVt k_concussion_dir_vt =
    instance_dir_vt(concussion_dir_destruct, concussion_dir_destroy, concussion_dir_changed);   // @gow1 004d3540

// @gow1 000e7348
void* repeat_press_alloc() { return pool_alloc_for(g_concussion.pool_a, 0x50); }
void repeat_press_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x14) = 0.1f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 0.01f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 0.2f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 10000.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.1f;
    *reinterpret_cast<be<f32>*>(p + 0x28) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x2c) = 0.09f;
    *reinterpret_cast<be<u16>*>(p + 0x30) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x32) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x34) = 6;
    p[0x36] = 0;
}
// @gow1 0036b4e8
void repeat_press_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036bd58
void repeat_press_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036c14c
void repeat_press_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_repeat_press_instance_vt;
// @gow1 0036b860
void repeat_press_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_repeat_press_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036b808
void repeat_press_inst_destroy(vfs::TemplateInstance* i) {
    repeat_press_inst_destruct(i);
    foe::repeat_press_tmpl_free(i);
}
const vfs::TemplateInstanceVt k_repeat_press_instance_vt = {repeat_press_inst_destruct, repeat_press_inst_destroy, vfs::instance_nothing};   // @gow1 004d35f0
const vfs::InstanceDirVt k_repeat_press_dir_vt =
    instance_dir_vt(repeat_press_dir_destruct, repeat_press_dir_destroy, repeat_press_dir_changed);   // @gow1 004d3630

// @gow1 000e72cc
void* timed_press_alloc() { return pool_alloc_for(g_concussion.pool_b, 0x48); }
void timed_press_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<u16>*>(p + 0x14) = 0xff;
    p[0x16] = 2;
    p[0x17] = 0;
    p[0x2f] = 0;
}
// @gow1 0036b4ec
void timed_press_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036c0a0
void timed_press_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036bfc4
void timed_press_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_timed_press_instance_vt;
// @gow1 0036b7c0
void timed_press_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_timed_press_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036b4f0
void timed_press_inst_destroy(vfs::TemplateInstance* i) {
    timed_press_inst_destruct(i);
    foe::timed_press_tmpl_free(i);
}
const vfs::TemplateInstanceVt k_timed_press_instance_vt = {timed_press_inst_destruct, timed_press_inst_destroy, vfs::instance_nothing};   // @gow1 004d3578
const vfs::InstanceDirVt k_timed_press_dir_vt =
    instance_dir_vt(timed_press_dir_destruct, timed_press_dir_destroy, timed_press_dir_changed);   // @gow1 004d35b8

// @gow1 000e3158
void* grow_char_alloc() { return lazy_pool(g_balance_meter_pool, 0x5c); }
void grow_char_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x14) = 10.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 5.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 0.25f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 2.0f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 3.0f;
    p[0x28] = 0;
    std::strcpy(reinterpret_cast<char*>(p + 0x29), "GrowAdult");
    std::strcpy(reinterpret_cast<char*>(p + 0x41), "goCerGrow");
}
// @gow1 0036a658
void grow_char_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036abc4
void grow_char_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036ac70
void grow_char_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_grow_char_instance_vt;
// @gow1 0036a65c
void grow_char_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_grow_char_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036a9bc
void grow_char_inst_destroy(vfs::TemplateInstance* i) {
    grow_char_inst_destruct(i);
    foe::grow_char_free(i);
}
const vfs::TemplateInstanceVt k_grow_char_instance_vt = {grow_char_inst_destruct, grow_char_inst_destroy, vfs::instance_nothing};   // @gow1 004d3488
const vfs::InstanceDirVt k_grow_char_dir_vt =
    instance_dir_vt(grow_char_dir_destruct, grow_char_dir_destroy, grow_char_dir_changed);   // @gow1 004d34c8

// @gow1 000e8c0c
void* sub_track_alloc() { return lazy_pool(g_timed_press_pool, 0x44); }
// @gow1 000e8b64
void sub_track_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<f32>*>(p + 0x14) = 2.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 16.0f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 0.2f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 0.15f;
    *reinterpret_cast<be<u32>*>(p + 0x28) = 0;
    std::strcpy(reinterpret_cast<char*>(p + 0x2c), "godust1");
}
// @gow1 0036c270
void sub_track_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036c72c
void sub_track_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036c7d8
void sub_track_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_sub_track_instance_vt;
// @gow1 0036c274
void sub_track_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_sub_track_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036c504
void sub_track_inst_destroy(vfs::TemplateInstance* i) {
    sub_track_inst_destruct(i);
    foe::sub_track_tmpl_free(i);
}
const vfs::TemplateInstanceVt k_sub_track_instance_vt = {sub_track_inst_destruct, sub_track_inst_destroy, vfs::instance_nothing};   // @gow1 004d3668
const vfs::InstanceDirVt k_sub_track_dir_vt =
    instance_dir_vt(sub_track_dir_destruct, sub_track_dir_destroy, sub_track_dir_changed);   // @gow1 004d36a8

// @gow1 000ecad4
void* eye_attack_alloc() { return pool_alloc_for(g_gaze_pools.pool_a, 0x60); }
void eye_attack_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    std::strcpy(reinterpret_cast<char*>(p + 0x46), "MEW01JOCHEA1");
    std::strcpy(reinterpret_cast<char*>(p + 0x2e), "GOEYEPOWER");
    *reinterpret_cast<be<s16>*>(p + 0x2c) = -1;
    *reinterpret_cast<be<u16>*>(p + 0x28) = 1;
    *reinterpret_cast<be<u16>*>(p + 0x2a) = 0xa0;
    *reinterpret_cast<be<f32>*>(p + 0x14) = 15.0f;
    *reinterpret_cast<be<f32>*>(p + 0x18) = 8.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 3.0f;
    *reinterpret_cast<be<f32>*>(p + 0x20) = 0.095f;
    *reinterpret_cast<be<f32>*>(p + 0x24) = 30.0f;
}
// @gow1 0036c8fc
void eye_attack_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036d0a4
void eye_attack_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036cfc8
void eye_attack_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
extern const vfs::TemplateInstanceVt k_eye_attack_instance_vt;
// @gow1 0036c900
void eye_attack_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_eye_attack_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036cc9c
void eye_attack_inst_destroy(vfs::TemplateInstance* i) {
    eye_attack_inst_destruct(i);
    magic::gaze_pool_a_free(i);
}
const vfs::TemplateInstanceVt k_eye_attack_instance_vt = {eye_attack_inst_destruct, eye_attack_inst_destroy, vfs::instance_nothing};   // @gow1 004d36e0
const vfs::InstanceDirVt k_eye_attack_dir_vt =
    instance_dir_vt(eye_attack_dir_destruct, eye_attack_dir_destroy, eye_attack_dir_changed);   // @gow1 004d3720

}  // namespace

// @gow1 0036d248  slot 0x10
vfs::TemplateInstance* play_fx_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {play_fx_alloc, &k_play_fx_instance_vt, &k_play_fx_dir_vt, play_fx_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036ae54  slot 0x10
vfs::TemplateInstance* concussion_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {concussion_alloc, &k_concussion_instance_vt, &k_concussion_dir_vt, concussion_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036b950  slot 0x10
vfs::TemplateInstance* repeat_press_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {repeat_press_alloc, &k_repeat_press_instance_vt, &k_repeat_press_dir_vt,
                                   repeat_press_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036bb68  slot 0x10
vfs::TemplateInstance* timed_press_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {timed_press_alloc, &k_timed_press_instance_vt, &k_timed_press_dir_vt,
                                   timed_press_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036a6a4  slot 0x10
vfs::TemplateInstance* grow_char_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {grow_char_alloc, &k_grow_char_instance_vt, &k_grow_char_dir_vt, grow_char_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036c2bc  slot 0x10
vfs::TemplateInstance* sub_track_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {sub_track_alloc, &k_sub_track_instance_vt, &k_sub_track_dir_vt, sub_track_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0036c948  slot 0x10
vfs::TemplateInstance* eye_attack_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {eye_attack_alloc, &k_eye_attack_instance_vt, &k_eye_attack_dir_vt, eye_attack_init};
    return make_instance(t, path, name, ref_num, k);
}

static const vfs::TweakTemplateVt k_rope_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::rope::rope_template_make), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::rope::rope_template_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2028
// @gow1 0007d338  the "Rope" tweak template, made on the heap at 0x6d0954
void rope_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Rope", &k_rope_vt);
    g_0053ae18 = t;
    static u8 sample[0xd8];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Segment Mass"), b, b + 0x14);
    template_add_f32(t, h("Spring Constant"), b, b + 0x18);
    template_add_f32(t, h("Spring Damping"), b, b + 0x1c);
    template_add_f32(t, h("Spring Constant2"), b, b + 0x20);
    template_add_f32(t, h("Spring Damping2"), b, b + 0x24);
    template_add_f32(t, h("Brace Spring Constant"), b, b + 0x28);
    template_add_f32(t, h("Brace Spring Damping"), b, b + 0x2c);
    template_add_f32(t, h("Global Damping"), b, b + 0x30);
    template_add_f32(t, h("Gravity"), b, b + 0x34);
    template_add_s32(t, h("Over Sample"), b, b + 0x38);
    template_end_group(t);
    template_add_string_nf(t, h("Slide Sound"), b, b + 0x3c, 0x18);
    template_add_string_nf(t, h("Grab Sound"), b, b + 0x54, 0x18);
    template_add_string_nf(t, h("Grab Effect"), b, b + 0x84, 0x18);
    template_add_string_nf(t, h("Initial Grab Sound"), b, b + 0x6c, 0x18);
    template_add_string_nf(t, h("Swing Sound"), b, b + 0x9c, 0x18);
    template_end_group(t);
    template_add_choice(t, h("Rope Dir Type"), b, b + 0xb4, nullptr, nullptr);
    mem::heap_pop();
}

// ---- Translate instances (0x2c bytes): ten template ids from 0x14
namespace {
extern const vfs::TemplateInstanceVt k_translate_instance_vt;
// @gow1 0035cfe4
void translate_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_translate_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0035cf8c
void translate_inst_destroy(vfs::TemplateInstance* i) {
    translate_inst_destruct(i);
    orb::translate_free(i);
}
// @gow1 0035ca60
void translate_dir_changed(vfs::InstanceDir* d) { orb::translate_stamp(d->instance); }
// @gow1 0035d9f8
void translate_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035d624
void translate_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_translate_instance_vt = {translate_inst_destruct, translate_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d2640
const vfs::InstanceDirVt k_translate_dir_vt =
    instance_dir_vt(translate_dir_destruct, translate_dir_destroy, translate_dir_changed);   // @gow1 004d2680

// @gow1 0035d02c  slot 0x10
vfs::TemplateInstance* translate_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {orb::translate_alloc, &k_translate_instance_vt, &k_translate_dir_vt,
                                   orb::translate_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 0035cc2c  slot 0x14
void translate_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, {orb::translate_alloc, &k_translate_instance_vt, &k_translate_dir_vt, orb::translate_init});
}
}  // namespace

static const vfs::TweakTemplateVt k_translate_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(translate_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(translate_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2658
// @gow1 000b1730  the "Translate" tweak template: ten template ids, "Template 0".."Template 9"
void translate_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Translate", &k_translate_vt);
    g_0053b638 = t;
    static u8 sample[0x30];
    const u8* b = sample;
    char name[32];
    for (int i = 0; i < 10; ++i) {
        vfs::template_end_group(t);
        std::sprintf(name, "Template %d", i);
        vfs::template_add_s16(t, h(name), b, b + 0x14 + 2 * i);
    }
    mem::heap_pop();
}

namespace {

// @gow1 000746f8
void* bonus_alloc() { return lazy_pool(g_player_stats_pool, 0x1c); }
// @gow1 00071488
void bonus_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    *reinterpret_cast<be<u32>*>(p + 0x18) = 0;
    *reinterpret_cast<be<f32>*>(p + 0x14) = 0.0f;
}
// @gow1 00356e24
void bonus_dir_changed(vfs::InstanceDir*) {}
// @gow1 003572e0
void bonus_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035738c
void bonus_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_bonus_instance_vt = {gowc::game::game_instance_destruct, gowc::game::bonus_instance_destroy, vfs::instance_nothing};   // @gow1 004d1f60
const vfs::InstanceDirVt k_bonus_dir_vt =
    instance_dir_vt(bonus_dir_destruct, bonus_dir_destroy, bonus_dir_changed);   // @gow1 004d1fa0

const InstanceKind k_bonus_kind = {bonus_alloc, &k_bonus_instance_vt, &k_bonus_dir_vt, bonus_init};
// @gow1 00356ee4  slot 0x10
vfs::TemplateInstance* bonus_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_bonus_kind);
}
// @gow1 00357110  slot 0x14
void bonus_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_bonus_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_bonus_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(bonus_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(bonus_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d1f78
// @gow1 000779b4  the "Bonus" tweak template
void bonus_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Bonus", &k_bonus_vt);
    g_0053ad48 = t;
    static u8 sample[0x20];
    const u8* b = sample;
    vfs::template_add_f32(t, h("Exp Points"), b, b + 0x14);
    vfs::template_add_u32(t, h("Message Index"), b, b + 0x18);
    mem::heap_pop();
}

// ---- AI1 instances (0xb8 bytes, the soldier template pool 0x535130)
namespace {
// @gow1 00010838
void* ai1_alloc() {
    if (!g_soldier_template_pool) g_soldier_template_pool = vfs::pool_for(0xb8);
    return mem::pool_alloc(g_soldier_template_pool);
}
// @gow1 00010808  (GOW2 has twelve copies, 0x18654..0x18864, each freeing into its own entity pool:
// src/gow2/game/entity_pools2.cpp)
void ai1_free(void* p) { mem::pool_free(g_soldier_template_pool, p); }

// @gow1 000108b4  the defaults (the instance's own number kept at +0x98)
void ai1_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto w = [p](u32 o) -> be<u32>& { return *reinterpret_cast<be<u32>*>(p + o); };
    auto f = [p](u32 o) -> be<f32>& { return *reinterpret_cast<be<f32>*>(p + o); };
    auto h = [p](u32 o) -> be<u16>& { return *reinterpret_cast<be<u16>*>(p + o); };
    w(0x80) = 0x180;
    w(0x7c) = u32(render::g_video.frame);
    w(0x2c) = 0x14;
    h(0x40) = 0;
    w(0x28) = 0x14;
    f(0x54) = 60.0f;
    f(0x48) = 10.0f;
    f(0x4c) = 90.0f;
    f(0x60) = 50.0f;
    f(0x64) = 100.0f;
    f(0x70) = -1.0f;
    f(0x50) = 1.25f;
    f(0x74) = 4.0f;
    w(0x24) = 0xffffffffu;
    f(0x30) = 1.0f;
    f(0x78) = 0.5f;
    f(0x5c) = 100.0f;
    w(0x58) = 0;
    f(0x44) = 10.0f;
    f(0x6c) = 2.0f;
    h(0x84) = 8000;
    h(0x92) = 10;
    h(0x90) = 4;
    f(0x68) = 2.0f;
    f(0xa8) = 1.0f;
    p[0x95] = 0x4b;
    p[0x94] = 100;
    f(0xb0) = 0.5f;
    p[0x97] = 0;
    h(0x20) = 3000;
    h(0x86) = 1000;
    h(0x8c) = 0xffff;
    p[0x96] = 0x1e;
    w(0x3c) = 5000;
    h(0x98) = u16(inst->ref_num);
    h(0x9a) = 0;
    h(0xa6) = 0xffff;
    h(0x1e) = 3000;
    h(0x1c) = 1000;
    h(0x22) = 0xffff;
    w(0x34) = 0;
    w(0x38) = 0xffffffffu;
    h(0x88) = 0xffff;
    h(0x8a) = 0xffff;
    h(0x8e) = 0xffff;
    w(0x14) = 0;
    w(0x18) = 0;
    for (u32 o = 0x9c; o <= 0xa4; o += 2) h(o) = 0xffff;
    w(0xac) = 0;
    w(0xb4) = 0;
}

// @gow1 00010758  (via 0x34c838, the directory's change slot) the soldier template (+0x24) and decision
// tree (+0x38, its tree at +0x14) instances looked up again, the stamp taken
void ai1_changed(u8* p) {
    auto w = [p](u32 o) -> be<u32>& { return *reinterpret_cast<be<u32>*>(p + o); };
    if (s32(u32(w(0x24))) != -1) w(0x14) = addr_of(vfs::template_instance(g_0053afa0.get(), u16(u32(w(0x24))), true));
    if (s32(u32(w(0x38))) != -1) {
        auto* dt = vfs::template_instance(static_cast<vfs::TweakTemplate*>(g_0053533c.get()), u16(u32(w(0x38))), true);
        w(0x18) = addr_of(dt) + 0x14;
    } else {
        w(0x18) = 0;
    }
    w(0x7c) = u32(render::g_video.frame);
}
// @gow1 0034c838
void ai1_dir_changed(vfs::InstanceDir* d) { ai1_changed(reinterpret_cast<u8*>(d->instance.get())); }
// @gow1 0034cdc0
void ai1_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0034ce6c
void ai1_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

extern const vfs::TemplateInstanceVt k_ai1_instance_vt;
// @gow1 0034cba8
void ai1_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_ai1_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0034c880
void ai1_inst_destroy(vfs::TemplateInstance* i) {
    ai1_inst_destruct(i);
    ai1_free(i);
}
const vfs::TemplateInstanceVt k_ai1_instance_vt = {ai1_inst_destruct, ai1_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d0db0
const vfs::InstanceDirVt k_ai1_dir_vt =
    instance_dir_vt(ai1_dir_destruct, ai1_dir_destroy, ai1_dir_changed);   // @gow1 004d0e08

const InstanceKind k_ai1_kind = {ai1_alloc, &k_ai1_instance_vt, &k_ai1_dir_vt, ai1_init};
// @gow1 0034c9bc  slot 0x10
vfs::TemplateInstance* ai1_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_ai1_kind);
}
// @gow1 0034cbf0  slot 0x14
void ai1_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_ai1_kind);
}
}  // namespace

static const vfs::TweakTemplateVt k_ai1_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(ai1_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(ai1_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d0de0

// @gow1 00010a10 @gow1-inline 00010c14  the "AI1" tweak template (the PS3's stack sample also frees its pool list at the end; the static one has none), made on the heap at 0x6d0954
void ai1_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("AI1", &k_ai1_vt);
    g_00535134 = t;
    static u8 sample[0x160];
    const u8* b = sample;
    using namespace vfs;
    template_add_s32(t, h("SoldierTemplate"), b, b + 0x24);
    template_add_s32(t, h("DecisionTreeTemplate"), b, b + 0x38);
    template_add_s16(t, h("Block Modifier Tweaks"), b, b + 0x22);
    template_end_group(t);
    template_add_s32(t, h("HitPoints"), b, b + 0x28);
    template_add_s32(t, h("MaxHitPoints"), b, b + 0x2c);
    template_add_f32(t, h("Damage Multiplier"), b, b + 0x30);
    template_end_group(t);
    template_add_choice(t, h("AI Mode"), b, b + 0x40, nullptr, nullptr);
    template_end_group(t);
    template_add_u16(t, h("Fight Radius"), b, b + 0x90);
    template_add_u16(t, h("Second Fight Radius"), b, b + 0x92);
    template_end_group(t);
    template_add_bits(t, h("GoodGuy"), b, b + 0x80, 0x1);
    template_add_bits(t, h("SwitchView"), b, b + 0x80, 0x4);
    template_add_bits(t, h("Don't Reaquire"), b, b + 0x80, 0x8);
    template_add_bits(t, h("Ignore AI Block"), b, b + 0x80, 0x2);
    template_add_bits(t, h("Show Health Meter"), b, b + 0x80, 0x40);
    template_add_s8(t, h("Health Meter Idx"), b, b + 0x97);
    template_add_bits(t, h("Has Second Radius"), b, b + 0x80, 0x100);
    template_add_bits(t, h("Get Stuck"), b, b + 0x80, 0x80);
    template_add_bits(t, h("Ignore Hits"), b, b + 0x80, 0x200);
    template_add_bits(t, h("Has Grid"), b, b + 0x80, 0x400);
    template_add_bits(t, h("Initial Underwater"), b, b + 0x80, 0x10);
    template_add_bits(t, h("Omnipotent"), b, b + 0x80, 0x800);
    template_add_bits(t, h("No Turn Damp Cancel"), b, b + 0x80, 0x1000);
    template_end_group(t);
    template_add_f32(t, h("ScaleCenter"), b, b + 0x5c);
    template_add_f32(t, h("ScaleRange"), b, b + 0x58);
    template_end_group(t);
    template_add_s16(t, h("First Contact Move"), b, b + 0x88);
    template_add_s16(t, h("Search Move"), b, b + 0x8a);
    template_add_s16(t, h("World Idle Move"), b, b + 0x8e);
    template_add_s16(t, h("Timed Retaliate Move"), b, b + 0x8c);
    template_end_group(t);
    template_add_f32(t, h("Block"), b, b + 0x6c);
    template_add_f32(t, h("Projectile Block"), b, b + 0x68);
    template_end_group(t);
    template_add_f32(t, h("CullRadius"), b, b + 0x54);
    template_add_f32(t, h("AlertRadius"), b, b + 0x44);
    template_add_f32(t, h("VisualRadius"), b, b + 0x48);
    template_add_f32(t, h("VisualDegree"), b, b + 0x4c);
    template_end_group(t);
    template_add_f32(t, h("Prox Radius"), b, b + 0x70);
    template_add_f32(t, h("Safe Zone Radius"), b, b + 0x74);
    template_end_group(t);
    template_add_f32(t, h("WanderSpeed"), b, b + 0x60);
    template_add_f32(t, h("ChaseSpeed"), b, b + 0x64);
    template_add_u8(t, h("Toward Mult"), b, b + 0x94);
    template_add_u8(t, h("Away Mult"), b, b + 0x95);
    template_add_f32(t, h("Flight Height"), b, b + 0x50);
    template_add_u16(t, h("PauseTime"), b, b + 0x84);
    template_add_u16(t, h("Anticipate Jump Time"), b, b + 0x86);
    template_add_u8(t, h("Frames Till Lost"), b, b + 0x96);
    template_add_f32(t, h("Family Distract Time"), b, b + 0x78);
    template_add_u32(t, h("Auto Smash Time"), b, b + 0x3c);
    template_end_group(t);
    template_add_u16(t, h("Inside Square Time"), b, b + 0x1c);
    template_add_u16(t, h("Force Action Time"), b, b + 0x1e);
    template_add_u16(t, h("Pass Frc Act Time"), b, b + 0x20);
    template_end_group(t);
    template_add_bits(t, h("Climb"), b, b + 0x34, 0x1);
    template_add_bits(t, h("Balance"), b, b + 0x34, 0x2);
    template_add_bits(t, h("Fly"), b, b + 0x34, 0x8);
    template_add_bits(t, h("Swim"), b, b + 0x34, 0x10);
    template_add_bits(t, h("Dive"), b, b + 0x34, 0x20);
    template_add_bits(t, h("DiveDash"), b, b + 0x34, 0x20);
    template_add_bits(t, h("Jump"), b, b + 0x34, 0x100000);
    template_add_bits(t, h("DblJmp"), b, b + 0x34, 0x40);
    template_add_bits(t, h("Rope"), b, b + 0x34, 0x100);
    template_add_bits(t, h("Pole"), b, b + 0x34, 0x200);
    template_add_bits(t, h("Zipline"), b, b + 0x34, 0x400);
    template_add_bits(t, h("BiPinnedRope"), b, b + 0x34, 0x800);
    template_add_bits(t, h("LadderSlide"), b, b + 0x34, 0x4000);
    template_add_bits(t, h("RopeSlide"), b, b + 0x34, 0x8000);
    template_add_bits(t, h("InteractiveObjects"), b, b + 0x34, 0x10000);
    template_add_bits(t, h("WallPullup"), b, b + 0x34, 0x20000);
    template_add_bits(t, h("DiveIntoWater"), b, b + 0x34, 0x40000);
    template_add_bits(t, h("Lean Turns"), b, b + 0x34, 0x400000);
    template_end_group(t);
    template_add_s16(t, h("ID"), b, b + 0x98);
    template_add_s16(t, h("Level"), b, b + 0x9a);
    template_end_group(t);
    template_add_s16(t, h("Circle Health Threshold"), b, b + 0x9c);
    char name[32];
    for (int i = 1; i <= 5; ++i) {
        std::sprintf(name, "Circle Health Threshold %d", i);
        template_add_s16(t, h(name), b, b + 0x9c + 2 * i);
    }
    template_add_f32(t, h("Circle Scale"), b, b + 0xa8);
    template_add_f32(t, h("Circle X Offset"), b, b + 0xac);
    template_add_f32(t, h("Circle Y Offset"), b, b + 0xb0);
    template_add_f32(t, h("Circle Z Offset"), b, b + 0xb4);
    template_end_group(t);
    mem::heap_pop();
}

namespace {

void sold_swap16(u8* p) { std::swap(p[0], p[1]); }
void sold_swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}

// @gow1 00358444
void sold_swap(u8* p) {
    sold_swap16(p + 0x18);
    sold_swap16(p + 0x80);
    sold_swap16(p + 0x82);
    sold_swap32(p + 0x1c);
    sold_swap32(p + 0x84);
    sold_swap32(p + 0x88);
    for (u32 o = 0xbc; o <= 0x1ac; o += 4) sold_swap32(p + o);
    sold_swap16(p + 0x1b0);
    sold_swap16(p + 0x1b2);
    for (u32 o = 0x1b4; o <= 0x240; o += 4) sold_swap32(p + o);
    sold_swap16(p + 0x244);
    sold_swap16(p + 0x246);
    sold_swap16(p + 0x248);
    sold_swap16(p + 0x24a);
    sold_swap32(p + 0x24c);
    sold_swap32(p + 0x250);
    sold_swap16(p + 0x26c);
    sold_swap16(p + 0x26e);
    sold_swap16(p + 0x270);
}

// @gow1 00099c30
void sold_apply(vfs::TemplateInstance* inst, void* blob, s32 n) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto* pool = vfs::pool_for(u32(n));
    *reinterpret_cast<bep<mem::Pool>*>(p + 0xc) = pool;
    auto* data = static_cast<u8*>(mem::pool_alloc(pool));
    *reinterpret_cast<bep<u8>*>(p + 8) = data;
    std::memcpy(data, blob, u32(n));
    if (u32(*reinterpret_cast<be<u32>*>(data + 0x1c)) & 0x80) return;
    sold_swap(data);
}

// @gow1 00099bb4
void* sold_alloc() { return lazy_pool(g_tu_00092efc_pool, 0x18); }
void sold_init(vfs::TemplateInstance*, const char*) {}
// @gow1 00359588  @gow1-inline 00099b14 (0x99b14: the stamp at 0x14)
void sold_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0x14); }
// @gow1 00359af0
void sold_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00359a14
void sold_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

// @gow1 0035981c  the "Sold" instance's destructor: the base one (table 0x4d2250, then 0x4d0dc8)
void sold_instance_destruct(vfs::TemplateInstance* inst) { vfs::instance_destruct(inst); }
// @gow1 00359590  ... and the instance given back to the unit's pool (fx::sold_instance_delete)
void sold_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    fx::sold_instance_delete(inst);
}

const vfs::TemplateInstanceVt k_sold_instance_vt = {sold_instance_destruct, sold_instance_destroy, vfs::instance_nothing,
    sold_apply};   // @gow1 004d2250
const vfs::InstanceDirVt k_sold_dir_vt =
    instance_dir_vt(sold_dir_destruct, sold_dir_destroy, sold_dir_changed);   // @gow1 004d2290

// @gow1 0035965c  slot 0x10
vfs::TemplateInstance* sold_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {sold_alloc, &k_sold_instance_vt, &k_sold_dir_vt, sold_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 00359864  slot 0x14
void sold_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir_only(t, path, name, inst, &k_sold_dir_vt);
}

}  // namespace

static const vfs::TweakTemplateVt k_sold_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(sold_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(sold_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2268

// @gow1 00099cd4  the "Sold" tweak template, made on the heap at 0x6d0954
void sold_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Sold", &k_sold_vt);
    g_0053afa0 = t;
    static u8 sample[0x20];
    const u8* b = sample;
    using namespace vfs;
    mem::heap_pop();
}

// ---- Cloth instances (0x164 bytes): the simulation's tweaks from 0x14, 0x30 point weights at 0x30, the
// debug flags at 0x150, the cloth told of changes at 0x160
namespace {

// @gow1 0011912c
void cloth_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto f = [p](u32 o) -> be<f32>& { return *reinterpret_cast<be<f32>*>(p + o); };
    f(0x14) = 2.6f;    // ClothMassMin
    f(0x18) = 4.5f;    // ClothMassMax
    f(0x20) = 0.45f;   // CollisionBounce
    f(0x28) = 0.5f;    // MotionResponceGround
    f(0x2c) = 0.33f;   // MotionResponceAir
    f(0x24) = 1.25f;   // CollisionSphereScale
    f(0x1c) = 1.0f;    // DampGravity
    for (u32 i = 0; i < 0x30; ++i) f(0x30 + 4 * i) = 1.0f;
    for (u32 o = 0x150; o <= 0x160; o += 4) *reinterpret_cast<be<u32>*>(p + o) = 0;
    g_00563760 = 1;
}
void* cloth_alloc() { return mem::pool_alloc(vfs::pool_for(0x164)); }
// @gow1 0037da14  the tweaks changed: the instance's cloth (if any) told
void cloth_dir_changed(vfs::InstanceDir* d) {
    vfs::TemplateInstance* inst = d->instance.get();
    const u32 cloth = *reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(inst) + 0x160);
    if (cloth) cloth_tweaks_changed(ptr<Cloth>(cloth), inst);
}
// @gow1 0037d968
void cloth_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0037d88c
void cloth_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_cloth_instance_vt = {gowc::game::game_instance_destruct, cloth_instance_destroy, vfs::instance_nothing};   // @gow1 004d40a8
const vfs::InstanceDirVt k_cloth_dir_vt =
    instance_dir_vt(cloth_dir_destruct, cloth_dir_destroy, cloth_dir_changed);   // @gow1 004d40e8

const InstanceKind k_cloth_kind = {cloth_alloc, &k_cloth_instance_vt, &k_cloth_dir_vt, cloth_init};
// @gow1 0037d110  slot 0x10
vfs::TemplateInstance* cloth_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_cloth_kind);
}
// @gow1 0037d64c  slot 0x14
void cloth_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_cloth_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_cloth_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(cloth_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(cloth_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d40c0

// @gow1 0011a490  the "Cloth" tweak template, made on the heap at 0x6d0954
void cloth_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Cloth", &k_cloth_vt);
    g_00563764 = t;
    static u8 sample[0x180];
    const u8* b = sample;
    using namespace vfs;
    template_add_flag(t, h("Reset"), b, b + 0x150);
    template_add_flag(t, h("RenderGrid"), b, b + 0x154);
    template_add_flag(t, h("RenderCollSpheres"), b, b + 0x158);
    template_add_flag(t, h("ShowCollisions"), b, b + 0x15c);
    template_end_group(t);
    template_add_f32(t, h("ClothMassMin"), b, b + 0x14);
    template_add_f32(t, h("ClothMassMax"), b, b + 0x18);
    template_add_f32(t, h("DampGravity"), b, b + 0x1c);
    template_end_group(t);
    template_add_f32(t, h("CollisionBounce"), b, b + 0x20);
    template_add_f32(t, h("CollisionSphereScale"), b, b + 0x24);
    template_end_group(t);
    template_add_f32(t, h("MotionResponceGround"), b, b + 0x28);
    template_add_f32(t, h("MotionResponceAir"), b, b + 0x2c);
    template_end_group(t);
    char name[32];
    for (int i = 0; i < 48; ++i) {   // "Strand 00 Motion".."Strand 47 Motion"
        std::sprintf(name, "Strand %c%c Motion", '0' + i / 10, '0' + i % 10);
        template_add_f32(t, h(name), b, b + 0x30 + 4 * i);
    }
    template_end_group(t);
    for (int i = 0; i < 24; ++i) {   // "Sphere 00".."Sphere 23"
        std::sprintf(name, "Sphere %c%c", '0' + i / 10, '0' + i % 10);
        template_add_f32(t, h(name), b, b + 0xf0 + 4 * i);
    }
    mem::heap_pop();
}

namespace {

struct WadInfoGroupExtra {
    bep<const vfs::TweakTemplateVt> vt;
    vfs::MemberList members;
};
GOWC_SIZE(WadInfoGroupExtra, 0xc);

// @gow1 00360cd0 @gow2-twin 003aed68 @gow2-twin 003b4054
void wad_info_group_extra_slot_08(vfs::TweakTemplate*) {}
// @gow1 00360d68  (called as (self, InstanceDir*): vcall slot_08(self, dir->instance))
void wad_info_group_extra_slot_0c(vfs::TweakTemplate* t, vfs::InstanceDir* d) {
    reinterpret_cast<void (*)(vfs::TweakTemplate*, vfs::TemplateInstance*)>(t->vt->slot_08)(t, d->instance.get());
}

const vfs::TweakTemplateVt k_wad_info_group_extra_vt = {
    wad_info_group_extra_dtor, wad_info_group_extra_destroy, wad_info_group_extra_slot_08,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(wad_info_group_extra_slot_0c)};   // @gow1 004d2dd8 @gow2-twin 00512a58

// @gow1 000de02c
void* wad_info_group_alloc() { return pool_alloc_for(g_pandora_pools[1], 0x140); }

// @gow1 000ddf20
void wad_info_group_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    for (int i = 0; i < 74; ++i) *reinterpret_cast<bep<char>*>(p + 0x14 + 4 * i) = nullptr;
    auto* extra = static_cast<WadInfoGroupExtra*>(mem::pool_alloc(vfs::pool_for(sizeof(WadInfoGroupExtra))));
    extra->vt = &k_wad_info_group_extra_vt;
    auto* head = reinterpret_cast<vfs::TemplateMember*>(&extra->members);
    extra->members.next = head;
    extra->members.prev = head;
    *reinterpret_cast<bep<WadInfoGroupExtra>*>(p + 0x13c) = extra;
}

// @gow1 000ddd30 @gow1 000ddcfc
void wad_info_group_sample(u8* sample) {
    *reinterpret_cast<bep<const vfs::TemplateInstanceVt>*>(sample) = &k_wad_info_sample_vt;   // 0x4d2d68
    std::memset(sample + 4, 0, 74);
}

// @gow1 000de414 @gow1 00361110
void wad_info_group_dir_changed(vfs::InstanceDir* d) {
    auto* p = reinterpret_cast<u8*>(d->instance.get());
    u8 sample[0x50];
    wad_info_group_sample(sample);
    auto* extra = reinterpret_cast<bep<WadInfoGroupExtra>*>(p + 0x13c)->get();
    vfs::template_members_clear(reinterpret_cast<vfs::TweakTemplate*>(extra));
    auto* names = reinterpret_cast<bep<char>*>(p + 0x14);
    for (u32 i = 0; i < 74; ++i) {
        char* s = names[i].get();
        if (!s) continue;
        bool unique = true;
        if (i > 0) {
            for (u32 j = 0; j < i; ++j) {
                if (names[j].get() == s) {
                    unique = false;
                    break;
                }
            }
        }
        if (unique) {
            vfs::template_add_s8(reinterpret_cast<vfs::TweakTemplate*>(extra), addr_of(s), sample, sample + 4 + i);
        }
    }
}
// @gow1 003619c4
void wad_info_group_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 003618e8
void wad_info_group_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_wad_info_group_instance_vt = {wad_info_group_instance_dtor, wad_info_group_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d2cb8
const vfs::InstanceDirVt k_wad_info_group_dir_vt =
    instance_dir_vt(wad_info_group_dir_destruct, wad_info_group_dir_destroy,
                    wad_info_group_dir_changed);   // @gow1 004d2da0

const InstanceKind k_wad_info_group_kind = {wad_info_group_alloc, &k_wad_info_group_instance_vt, &k_wad_info_group_dir_vt,
                                   wad_info_group_init};
// @gow1 00361588  slot 0x10
vfs::TemplateInstance* wad_info_group_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_wad_info_group_kind);
}
// @gow1 0036129c  slot 0x14
void wad_info_group_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_wad_info_group_kind);
}

// @gow1 000de0a8
void* wad_info_alloc() { return pool_alloc_for(g_pandora_pools[0], 0x6c); }

// @gow1 00360cd4
void wad_info_group_n_dir_changed(vfs::InstanceDir*) {}
// @gow1 003614dc
void wad_info_group_n_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00361a70
void wad_info_group_n_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::InstanceDirVt k_wad_info_group_n_dir_vt =
    instance_dir_vt(wad_info_group_n_dir_destruct, wad_info_group_n_dir_destroy,
                    wad_info_group_n_dir_changed);   // @gow1 004d2cd0

// @gow1 000ddfb0
void* wad_info_group_sample_alloc() { return pool_alloc_for(g_pandora_pools[2], 0x50); }

// @gow1 000debf4
void wad_info_bind_group(vfs::TemplateInstance* inst, u32 i) {
    auto* p = reinterpret_cast<u8*>(inst);
    s16 idx = s16(*reinterpret_cast<be<s16>*>(p + 0x14 + 2 * i));
    if (idx < 0) {
        *reinterpret_cast<bep<vfs::TemplateInstance>*>(p + 0x20 + 4 * i) = nullptr;
        return;
    }
    auto* group = vfs::template_instance(g_00561e58.get(), u16(idx), true);
    *reinterpret_cast<bep<vfs::TemplateInstance>*>(p + 0x20 + 4 * i) = group;
    if (!group) return;
    auto* sample_slot = reinterpret_cast<bep<u8>*>(p + 0x34 + 4 * i);
    if (!sample_slot->get()) {
        auto* sample = static_cast<u8*>(wad_info_group_sample_alloc());
        wad_info_group_sample(sample);
        *sample_slot = sample;
    }
    char name[64];
    std::sprintf(name, "Group %d", i);
    vfs::Dir* parent = *reinterpret_cast<bep<vfs::Dir>*>(p + 0x48);
    auto* extra = reinterpret_cast<bep<WadInfoGroupExtra>*>(reinterpret_cast<u8*>(group) + 0x13c)->get();
    vfs::instance_dir_create(parent, name, reinterpret_cast<vfs::TweakTemplate*>(extra),
                             reinterpret_cast<vfs::TemplateInstance*>(sample_slot->get()),
                             &k_wad_info_group_n_dir_vt);
}

// @gow1 000dde08 @gow1 000ddd6c @gow1 000de3a4
void wad_info_init(vfs::TemplateInstance* inst, const char* path) {
    auto* p = reinterpret_cast<u8*>(inst);
    for (int i = 0; i < 6; ++i) {
        *reinterpret_cast<bep<char>*>(p + 0x4c + 4 * i) = nullptr;
        p[0x64 + i] = 0;
    }
    for (int i = 0; i < 5; ++i) {
        *reinterpret_cast<be<s16>*>(p + 0x14 + 2 * i) = s16(0xffff);
        *reinterpret_cast<be<u32>*>(p + 0x20 + 4 * i) = 0;
        *reinterpret_cast<be<u32>*>(p + 0x34 + 4 * i) = 0;
    }
    *reinterpret_cast<be<s16>*>(p + 0x1c) = 0x12;
    *reinterpret_cast<bep<vfs::Dir>*>(p + 0x48) = static_cast<vfs::Dir*>(vfs::find(path));
}

// @gow1 000dedf0 @gow1 00361294
void wad_info_dir_changed(vfs::InstanceDir* d) {
    auto* inst = d->instance.get();
    auto* p = reinterpret_cast<u8*>(inst);
    for (u32 i = 0; i < 5; ++i) {
        if (*reinterpret_cast<be<u32>*>(p + 0x20 + 4 * i) == 0) {
            if (*reinterpret_cast<be<s16>*>(p + 0x14 + 2 * i) >= 0) wad_info_bind_group(inst, i);
        }
    }
}
// @gow1 0036183c
void wad_info_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00361760
void wad_info_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_wad_info_instance_vt = {wad_info_instance_dtor, wad_info_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d2ca0
const vfs::InstanceDirVt k_wad_info_dir_vt =
    instance_dir_vt(wad_info_dir_destruct, wad_info_dir_destroy, wad_info_dir_changed);   // @gow1 004d2d30

// @gow1 00360efc  slot 0x10
vfs::TemplateInstance* wad_info_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    static const InstanceKind k = {wad_info_alloc, &k_wad_info_instance_vt, &k_wad_info_dir_vt, wad_info_init};
    return make_instance(t, path, name, ref_num, k);
}
// @gow1 00361118  slot 0x14
void wad_info_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, {wad_info_alloc, &k_wad_info_instance_vt, &k_wad_info_dir_vt, wad_info_init});
}

}  // namespace

// @gow1 000de264  Extra GO hashes + 5 groups × 74 GO hashes into the world's instance cache
void wad_info_prefill(vfs::TemplateInstance* wad) {
    g_wad_info_prefilling = 1;
    auto* p = reinterpret_cast<u8*>(wad);
    for (int i = 0; i < 6; ++i) {
        u32 hash = *reinterpret_cast<be<u32>*>(p + 0x4c + 4 * i);
        if (hash) engine::instance_cache_prefill_hash(hash, s8(p[0x64 + i]));
    }
    for (int g = 0; g < 5; ++g) {
        auto* group = reinterpret_cast<bep<u8>*>(p + 0x20 + 4 * g)->get();
        auto* sample = reinterpret_cast<bep<u8>*>(p + 0x34 + 4 * g)->get();
        if (!group) continue;
        for (int i = 0; i < 74; ++i) {
            u32 hash = *reinterpret_cast<be<u32>*>(group + 0x14 + 4 * i);
            if (hash) engine::instance_cache_prefill_hash(hash, s8(sample[4 + i]));
        }
    }
    g_wad_info_prefilling = 0;
}

static const vfs::TweakTemplateVt k_wad_info_group_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(wad_info_group_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(wad_info_group_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2d78
// @gow1 000de724  the "WadInfoGroup" tweak template: 74 names "GO 0 Name".."GO 73 Name"
void wad_info_group_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("WadInfoGroup", &k_wad_info_group_vt);
    g_00561e58 = t;
    vfs::template_end_group(t);
    static u8 sample[0x160];
    const u8* b = sample;
    char name[32];
    for (int i = 0; i < 74; ++i) {
        std::sprintf(name, "GO %d Name", i);
        vfs::template_add_string(g_00561e58.get(), h(name), b, b + 0x14 + 4 * i, 0x18);
    }
    mem::heap_pop();
}

static const vfs::TweakTemplateVt k_wad_info_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(wad_info_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(wad_info_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2d08
// @gow1 000de92c  the "WadInfo" tweak template: six extra game objects (name, cap) and five group indices
void wad_info_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("WadInfo", &k_wad_info_vt);
    g_00561e5c = t;
    vfs::template_end_group(t);
    static u8 sample[0x80];
    const u8* b = sample;
    char name[32];
    for (int i = 0; i < 6; ++i) {
        std::sprintf(name, "Extra GO %d Name", i);
        vfs::template_add_string(g_00561e5c.get(), h(name), b, b + 0x4c + 4 * i, 0x18);
        std::sprintf(name, "Extra GO %d Cap", i);
        vfs::template_add_s8(g_00561e5c.get(), h(name), b, b + 0x64 + i);
        vfs::template_end_group(g_00561e5c.get());
    }
    for (int i = 0; i < 5; ++i) {
        std::sprintf(name, "Group %d Idx", i);
        vfs::template_add_s16(g_00561e5c.get(), h(name), b, b + 0x14 + 2 * i);
    }
    vfs::template_end_group(g_00561e5c.get());
    mem::heap_pop();
}

namespace {

void combat_file_set_release(vfs::TemplateInstance* inst);
extern const vfs::TemplateInstanceVt k_combat_file_set_instance_vt;

// @gow1 000cd6cc @gow1 000ca2c4  (two identical copies) its CombatFiles dropped, then the base destructor
void combat_file_set_dtor(vfs::TemplateInstance* inst) {
    inst->vt = &k_combat_file_set_instance_vt;
    combat_file_set_release(inst);
    vfs::instance_destruct(inst);
}

// @gow1 000cd660  and back to its pool
void combat_file_set_destroy(vfs::TemplateInstance* inst) {
    combat_file_set_dtor(inst);
    foe::combat_file_set_free(inst);
}

const vfs::TemplateInstanceVt k_combat_file_set_instance_vt = {combat_file_set_dtor, combat_file_set_destroy,
    vfs::instance_nothing};   // @gow1 004d2978

// @gow1 000c98ac @gow1 000c984c
void combat_file_set_construct(vfs::TemplateInstance* inst) {
    auto* p = reinterpret_cast<u8*>(inst);
    inst->vt = &k_combat_file_set_instance_vt;
    inst->uses = 0;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // the base instance's +8 / +0xc cleared too (PS3 zeroes +4..+0xc)
    inst->dir_pool = nullptr;
    for (int i = 0; i < 8; ++i) {
        *reinterpret_cast<be<u32>*>(p + 0x44 + 4 * i) = 0;
        *reinterpret_cast<be<s16>*>(p + 0x20 + 2 * i) = s16(-1);
    }
}

// @gow1 000ca760
void* combat_file_set_alloc() {
    auto* inst = static_cast<vfs::TemplateInstance*>(pool_alloc_for(g_weapon_attachments.pool_b, 0x64));
    combat_file_set_construct(inst);
    return inst;
}

// @gow1 000c990c
void combat_file_set_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    for (int i = 0; i < 8; ++i) {
        *reinterpret_cast<be<u32>*>(p + 0x44 + 4 * i) = 0;
        *reinterpret_cast<be<s16>*>(p + 0x20 + 2 * i) = s16(-1);
    }
    *reinterpret_cast<be<f32>*>(p + 0x18) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x38) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x1c) = 0.5f;
    *reinterpret_cast<be<u32>*>(p + 0x30) = 0;
    *reinterpret_cast<be<u16>*>(p + 0x34) = 0x1f;
    *reinterpret_cast<be<f32>*>(p + 0x14) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x40) = 1.0f;
    *reinterpret_cast<be<f32>*>(p + 0x3c) = 1.0f;
}

// @gow1 000c99f4  drop CombatFile instances held at +0x44
void combat_file_set_release(vfs::TemplateInstance* inst) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto* tmpl = g_weapon_attachments.combat_file.get();
    for (int i = 0; i < 8; ++i) {
        auto* slot = reinterpret_cast<bep<vfs::TemplateInstance>*>(p + 0x44 + 4 * i);
        if (auto* held = slot->get()) {
            using Drop = void (*)(vfs::TweakTemplate*, vfs::TemplateInstance*);
            reinterpret_cast<Drop>(tmpl->vt->slot_08)(tmpl, held);
            *slot = nullptr;
        }
    }
}

// @gow1 000ca3fc
void combat_file_set_bind_files(vfs::TemplateInstance* inst) {
    combat_file_set_release(inst);
    auto* p = reinterpret_cast<u8*>(inst);
    auto* tmpl = g_weapon_attachments.combat_file.get();
    for (int i = 0; i < 8; ++i) {
        const s16 ref = s16(*reinterpret_cast<be<s16>*>(p + 0x20 + 2 * i));
        if (ref == -1) continue;
        auto* cf = vfs::template_instance(tmpl, u16(ref), true);
        cf->uses = u16(u16(cf->uses) + 1);
        *reinterpret_cast<bep<vfs::TemplateInstance>*>(p + 0x44 + 4 * i) = cf;
    }
}

// @gow1 0035f990
void combat_file_set_dir_changed(vfs::InstanceDir* d) { combat_file_set_bind_files(d->instance.get()); }
// @gow1 003603d0
void combat_file_set_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 003602f4
void combat_file_set_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::InstanceDirVt k_combat_file_set_dir_vt =
    instance_dir_vt(combat_file_set_dir_destruct, combat_file_set_dir_destroy, combat_file_set_dir_changed);   // @gow1 004d29d0

const InstanceKind k_combat_file_set_kind = {combat_file_set_alloc, &k_combat_file_set_instance_vt, &k_combat_file_set_dir_vt,
                                   combat_file_set_init};
// @gow1 0035ff18  slot 0x10
vfs::TemplateInstance* combat_file_set_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_combat_file_set_kind);
}
// @gow1 00360178  slot 0x14
void combat_file_set_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_combat_file_set_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_combat_file_set_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(combat_file_set_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(combat_file_set_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d29a8

// @gow1 000cd72c  the "CombatFileSet" tweak template (its sample object is built by 0xc98ac), made on the heap at 0x6d0954
static void combat_file_set_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("CombatFileSet", &k_combat_file_set_vt);
    g_00560a18 = t;
    static u8 sample[0x68];
    const u8* b = sample;
    using namespace vfs;
    template_end_group(t);
    template_add_f32(t, h("Reticle Scale"), b, b + 0x14);
    template_add_f32(t, h("Reticle Y Offset"), b, b + 0x18);
    template_end_group(t);
    template_add_f32(t, h("Target Weight"), b, b + 0x1c);
    template_end_group(t);
    template_add_f32(t, h("Impulse Away Scale"), b, b + 0x40);
    template_add_f32(t, h("Impulse Up Scale"), b, b + 0x3c);
    template_add_f32(t, h("Impulse Right Scale"), b, b + 0x38);
    template_end_group(t);
    template_add_bits(t, h("No Aiming"), b, b + 0x30, 0x1);
    template_add_bits(t, h("Invulnerable"), b, b + 0x30, 0x2);
    template_add_bits(t, h("Trail Left"), b, b + 0x30, 0x8);
    template_add_bits(t, h("Trail Right"), b, b + 0x30, 0x10);
    template_add_bits(t, h("Friendly Fire"), b, b + 0x30, 0x2000);
    template_end_group(t);
    template_add_choice(t, h("Physics"), b, b + 0x34, nullptr, nullptr);
    template_end_group(t);
    char name[16];
    for (int i = 0; i < 8; ++i) {
        std::sprintf(name, "File %d", i);
        template_add_s16(g_00560a18.get(), h(name), b, b + 0x20 + 2 * i);
    }
    mem::heap_pop();
}

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
u16 rd16(u8* p) { return u16(*reinterpret_cast<be<u16>*>(p)); }

void swap_off_pairs(u8* t, u32 n) {
    for (u32 i = 0; i < n; ++i) {
        swap16(t + 4 * i);
        swap16(t + 4 * i + 2);
    }
}
u8* follow_off(u8* t, u32 i) {
    u8* e = t + 4 * i;
    return e + rd16(e);
}

// @gow1 000c952c  already-swapped flag at +0x12
void cf_swap_hit(u8* p) {
    if (p[0x12] & 0x80) return;
    p[0x12] = u8(p[0x12] | 0x80);
    swap32(p);
    swap16(p + 4);
    swap16(p + 6);
    swap16(p + 8);
    swap16(p + 0xa);
    swap16(p + 0xc);
}

// @gow1 000c95e0  already-swapped marker 0xFEEF at +0x22
void cf_swap_move_data(u8* p) {
    if (rd16(p + 0x22) == 0xfeef) return;
    swap32(p);
    for (u32 off = 4; off <= 0x1a; off += 2) swap16(p + off);
    p[0x22] = 0xfe;
    p[0x23] = 0xef;
}

// @gow1 000cc828  one 0x18-byte move and the tables it points at
void cf_swap_move(u8* rec) {
    swap32(rec);
    swap16(rec + 4);
    swap16(rec + 6);
    swap16(rec + 8);
    swap16(rec + 0xa);
    swap16(rec + 0xc);
    swap16(rec + 0xe);
    swap16(rec + 0x10);
    const u32 n_hit = rec[0x16];
    const u32 n_data = rec[0x14];
    const u32 n_extra = rec[0x15];
    if (n_hit) {
        u8* t = rec + rd16(rec + 0xa);
        swap_off_pairs(t, n_hit);
        for (u32 i = 0; i < n_hit; ++i) cf_swap_hit(follow_off(t, i));
    }
    if (n_data) {
        u8* t = rec + rd16(rec + 6);
        swap_off_pairs(t, n_data);
        for (u32 i = 0; i < n_data; ++i) cf_swap_move_data(follow_off(t, i));
    }
    if (n_extra) {
        u8* t = rec + rd16(rec + 8);
        swap_off_pairs(t, n_extra);
        for (u32 i = 0; i < n_extra; ++i) {
            u8* p = follow_off(t, i);
            if (p[0x1a] & 0x80) continue;
            p[0x1a] = u8(p[0x1a] | 0x80);
            for (u32 off = 0; off <= 0x16; off += 2) swap16(p + off);
        }
    }
}

struct CfTable {
    u32 n;
    u8* base;
};
// @gow1 000ca004
u8* cf_at(CfTable* t, u32 i) { return t->base + i * 0x18; }

// @gow1 000cd46c
void combat_file_apply(vfs::TemplateInstance* inst, void* blob, s32 n) {
    auto* p = reinterpret_cast<u8*>(inst);
    auto* pool = vfs::pool_for(u32(n));
    *reinterpret_cast<bep<mem::Pool>*>(p + 0xc) = pool;
    auto* data = static_cast<u8*>(mem::pool_alloc(pool));
    *reinterpret_cast<bep<u8>*>(p + 8) = data;
    std::memcpy(data, blob, u32(n));
    if (rd16(data + 4) != rd16(data + 6)) return;
    swap16(data);
    swap16(data + 2);
    swap16(data + 4);
    const u32 n_move = rd16(data);
    CfTable tab{n_move, data + 8};
    for (u32 i = 0; i < n_move; ++i) cf_swap_move(cf_at(&tab, i));
    const u32 n_rel = rd16(data + 2);
    u8* rel = data + rd16(data + 4) + 4;
    if (!n_rel) return;
    swap_off_pairs(rel, n_rel);
    for (u32 i = 0; i < n_rel; ++i) cf_swap_move_data(follow_off(rel, i));
}

// @gow1 000ca7dc
void* combat_file_alloc() { return pool_alloc_for(g_weapon_attachments.pool_a, 0x14); }
// @gow1 000ca8f0
void combat_file_init(vfs::TemplateInstance*, const char* path) { vfs::find(path); }
// @gow1 0035f98c @gow2-twin 003a7380 @gow2-twin 003a75d0 @gow2-twin 003a8d30 @gow2-twin 003b2980 @gow2-twin 003b31a8
void combat_file_dir_changed(vfs::InstanceDir*) {}
// @gow1 003600cc
void combat_file_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036047c
void combat_file_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

// @gow1 0035fcfc  the base destructor (nothing of its own)
void combat_file_dtor(vfs::TemplateInstance* inst) { vfs::instance_destruct(inst); }

// @gow1 0035fca4  and back to its pool
void combat_file_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    foe::combat_file_free(inst);
}

const vfs::TemplateInstanceVt k_combat_file_instance_vt = {combat_file_dtor, combat_file_destroy,
    vfs::instance_nothing, combat_file_apply};   // @gow1 004d2990
const vfs::InstanceDirVt k_combat_file_dir_vt =
    instance_dir_vt(combat_file_dir_destruct, combat_file_dir_destroy, combat_file_dir_changed);   // @gow1 004d2a30

const InstanceKind k_combat_file_kind = {combat_file_alloc, &k_combat_file_instance_vt, &k_combat_file_dir_vt,
                                   combat_file_init};
// @gow1 0035fd44  slot 0x10
vfs::TemplateInstance* combat_file_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_combat_file_kind);
}
// @gow1 0035fa80  slot 0x14
void combat_file_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_combat_file_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_combat_file_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy,
    TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(combat_file_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(combat_file_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2a08

// @gow1 000ca858  the "CombatFile" tweak template, made on the heap at 0x6d0954
static void combat_file_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("CombatFile", &k_combat_file_vt);
    g_weapon_attachments.combat_file = t;
    static u8 sample[0x20];
    const u8* b = sample;
    using namespace vfs;
    mem::heap_pop();
}

// @gow1 000cdaf0  the combat file templates
void combat_templates_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    combat_file_set_template_init();
    combat_file_template_init();
    mem::heap_pop();
}

// ---- ForceFeedback instances (0xa4 bytes): its fields from 0x14, a change stamp at 0xa0
// the instances' pool (0 = the general heap); 0xb53a4 (effects_misc.cpp) sets it at static init
bep<mem::Pool> g_force_feedback_pool;   // @gow1 0053b648

namespace {

// @gow1 000b5684
void* force_feedback_alloc() { return pool_alloc_for(g_force_feedback_pool, 0xa4); }

// the defaults (0x4745f0), as stored big-endian
const u8 kForceFeedbackDefaults[0x88] = {
    0x42, 0x70, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x3f, 0x80, 0x00, 0x00, 0x43, 0x56, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x3c, 0xf5, 0xc2, 0x8f, 0x3c, 0x23, 0xd7, 0x0a,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// @gow1 000b5320  the defaults; Duration 0.5
void force_feedback_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    std::memcpy(p + 0x14, kForceFeedbackDefaults, sizeof kForceFeedbackDefaults);
    *reinterpret_cast<be<f32>*>(p + 0x9c) = 0.5f;
}

// @gow1 0035de64  (0xb5394)
void force_feedback_dir_changed(vfs::InstanceDir* d) { stamp(d->instance, 0xa0); }
// @gow1 0035e548
void force_feedback_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035e46c
void force_feedback_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_force_feedback_instance_vt = {gowc::game::game_instance_destruct, gowc::game::force_feedback_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d2730 (then 0x34c7e8)
const vfs::InstanceDirVt k_force_feedback_dir_vt =
    instance_dir_vt(force_feedback_dir_destruct, force_feedback_dir_destroy, force_feedback_dir_changed);   // @gow1 004d2770

const InstanceKind k_force_feedback_kind = {force_feedback_alloc, &k_force_feedback_instance_vt, &k_force_feedback_dir_vt,
                                   force_feedback_init};
// @gow1 0035dfb8  slot 0x10
vfs::TemplateInstance* force_feedback_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    return make_instance(t, path, name, ref_num, k_force_feedback_kind);
}
// @gow1 0035e1e0  slot 0x14
void force_feedback_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    add_instance_dir(t, path, name, inst, k_force_feedback_kind);
}

}  // namespace

static const vfs::TweakTemplateVt k_force_feedback_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, TEMPLATE_DROP, template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(force_feedback_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(force_feedback_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2748

// @gow1 000b5b70 @gow1 000b605c  the "ForceFeedback" tweak template, made on the heap at 0x6d0954 (0xb605c: a thunk)
void force_feedback_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("ForceFeedback", &k_force_feedback_vt);
    g_0053b658 = t;
    static u8 sample[0xc0];
    const u8* b = sample;
    using namespace vfs;
    template_add_f32(t, h("Duration"), b, b + 0x9c);
    template_end_group(t);
    template_add_f32(t, h("SM frequency"), b, b + 0x14);
    template_add_f32(t, h("SM amplitude"), b, b + 0x18);
    template_add_f32(t, h("SM phase"), b, b + 0x1c);
    template_add_f32(t, h("SM bias"), b, b + 0x20);
    template_add_choice(t, h("SM Waveform"), b, b + 0x24, nullptr, nullptr);
    template_add_f32(t, h("LM frequency"), b, b + 0x28);
    template_add_f32(t, h("LM amplitude"), b, b + 0x2c);
    template_add_f32(t, h("LM phase"), b, b + 0x30);
    template_add_f32(t, h("LM bias"), b, b + 0x34);
    template_add_choice(t, h("LM Waveform"), b, b + 0x38, nullptr, nullptr);
    template_add_f32(t, h("Attack"), b, b + 0x3c);
    template_add_f32(t, h("Decay"), b, b + 0x40);
    template_add_f32(t, h("Sustain"), b, b + 0x44);
    template_add_f32(t, h("Release"), b, b + 0x48);
    char name[32];
    for (int i = 0; i < 4; ++i) {
        const u8* in = b + 0x54 + 0x14 * i;
        std::sprintf(name, "Input %d Bias", i);
        template_add_f32(t, h(name), b, in);
        std::sprintf(name, "Input %d Scale", i);
        template_add_f32(t, h(name), b, in + 4);
        std::sprintf(name, "Input %d Operator", i);
        template_add_choice(t, h(name), b, in + 8, nullptr, nullptr);
    }
    mem::heap_pop();
}

// Accessors for game_templates_b2.cpp (template_kinds_b.h)
TemplateKindExt eye_attack_kind_ext() { return {&k_eye_attack_instance_vt, &k_eye_attack_dir_vt, eye_attack_init}; }
TemplateKindExt play_fx_kind_ext() { return {&k_play_fx_instance_vt, &k_play_fx_dir_vt, play_fx_init}; }
TemplateKindExt repeat_press_kind_ext() { return {&k_repeat_press_instance_vt, &k_repeat_press_dir_vt, repeat_press_init}; }
TemplateKindExt timed_press_kind_ext() { return {&k_timed_press_instance_vt, &k_timed_press_dir_vt, timed_press_init}; }
TemplateKindExt concussion_kind_ext() { return {&k_concussion_instance_vt, &k_concussion_dir_vt, concussion_init}; }
TemplateKindExt sub_track_kind_ext() { return {&k_sub_track_instance_vt, &k_sub_track_dir_vt, sub_track_init}; }
TemplateKindExt grow_char_kind_ext() { return {&k_grow_char_instance_vt, &k_grow_char_dir_vt, nullptr}; }
TemplateKindExt cloth_kind_ext() { return {&k_cloth_instance_vt, &k_cloth_dir_vt, nullptr}; }

}  // namespace gowc::game
