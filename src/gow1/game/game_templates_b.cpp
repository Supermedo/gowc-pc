// SuperMedo God of War Collection PC - decompiled GOW1: the game tweak templates' destructors. Every template type (game_templates.cpp) has the same three: the template's deleting destructor
// (the base destructor, then the 0x3c-byte block back to its VFS pool), its instances' destructor (the
// instance base's) and their deleting destructor, which hands the instance to the type's own free function.
// The copies differ only in the table address they store first (overwritten by the base destructor).
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"
#include "gow1/mem/heap.h"
#include "gow1/foe/foe.h"
#include "gow1/magic/sonic_scream.h"

namespace gowc::game { void sky_instance_free(void* p); }   // 0xa6dcc (effects_misc.cpp)

namespace gowc::vfs { void tweak_template_destruct(TweakTemplate* t); }   // 0x1caba4 (tweak_template_b.cpp)
namespace gowc::engine {
void csm_entry_free(void* p);     // 0x6c4cc chest.cpp
void tandf_entry_free(void* p);   // 0x6e054 tandf.cpp
}
namespace gowc::rope { void rope_tweaks_free(void* p); }   // 0x7ccb4 rope.cpp

namespace gowc::game {

extern bep<mem::Pool> g_aim_joint_pools[4];   // effects_misc.cpp 0x53a680
extern mem::Pool* g_fog_pool;                 // effects_misc.cpp 0x53a6a8
extern mem::Pool* g_windup_pool;              // effects_misc.cpp 0x53a708 (Push instances)
extern mem::Pool* g_player_stats_pool;        // effects_misc.cpp 0x53ad64 (Bonus instances)
extern mem::Pool* g_tu_00046d6c_pool;         // hero_viewport.cpp 0x53a094 (Brkb instances)
extern mem::Pool* g_music_playlist_pool;      // behaviours.cpp 0x560964 (Attachment instances)
extern bep<mem::Pool> g_force_feedback_pool;  // game_templates.cpp 0x53b648
struct Tu000b71f8Statics;
extern Tu000b71f8Statics g_tu_000b71f8;       // behaviours.cpp 0x56085c: +4 / +8 the Mix / PlayList pools

namespace {
mem::Pool* music_pool(u32 off) {
    return (*reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(&g_tu_000b71f8) + off)).get();
}
}  // namespace

// ---- the types' instance free functions (each instance came from the type's pool)

// @gow1 0005ed4c
void camera_shake_free(void* p) { mem::pool_free(g_aim_joint_pools[0].get(), p); }
// @gow1 0005ed1c
void camera_filter_free(void* p) { mem::pool_free(g_aim_joint_pools[1].get(), p); }
// @gow1 0005ecec
void camera_dof_free(void* p) { mem::pool_free(g_aim_joint_pools[2].get(), p); }
// @gow1 0005ecbc
void time_warp_blur_free(void* p) { mem::pool_free(g_aim_joint_pools[3].get(), p); }
// @gow1 0006394c
void fog_free(void* p) { mem::pool_free(g_fog_pool, p); }
// @gow1 00070264
void push_free(void* p) { mem::pool_free(g_windup_pool, p); }
// @gow1 00073a5c
void bonus_free(void* p) { mem::pool_free(g_player_stats_pool, p); }
// @gow1 0004ed40
void brkb_free(void* p) { mem::pool_free(g_tu_00046d6c_pool, p); }
// @gow1 000bd8bc
void attachment_free(void* p) { mem::pool_free(g_music_playlist_pool, p); }
// @gow1 000b88c4
void mix_free(void* p) { mem::pool_free(music_pool(4), p); }
// @gow1 000b8894
void playlist_free(void* p) { mem::pool_free(music_pool(8), p); }
// @gow1 000b5654
void force_feedback_free(void* p) { mem::pool_free(g_force_feedback_pool.get(), p); }

// ---- template destructors (slot 0 of every game template table): the base's

// @gow1 0034c94c @gow1 0034f8a8 @gow1 003526d0 @gow1 00352700 @gow1 00352730 @gow1 00352760 @gow1 00354708
// @gow1 00355cc0 @gow1 003563a8 @gow1 00356a38 @gow1 00356eb4 @gow1 00357bc0 @gow2-open 003a1ab4 @gow1 0035962c @gow1 0035a6b8
// @gow1 0035afe8 @gow1 0035b6d8 @gow1 0035b708 @gow1 0035cad0 @gow1 0035cb00 @gow1 0035cb30 @gow1 0035e35c
// @gow1 0035e718 @gow1 0035e748 @gow1 0035f744 @gow1 0035f9dc @gow1 0035fa0c @gow1 003610b0 @gow1 003610e0
// @gow1 00369dcc @gow1 0036a06c @gow1 0036a98c @gow1 0036ae24 @gow1 0036b58c @gow1 0036b5bc @gow1 0036c4d4
// @gow1 0036cc6c @gow1 0036d4b0 @gow1 0036dcb8 @gow1 0036e30c @gow1 0036e5b8 @gow1 0036e5e8 @gow1 0037d338
void game_template_dtor(vfs::TweakTemplate* t) { vfs::tweak_template_destruct(t); }

// ---- template deleting destructors (slot 4 of every game template table)

// @gow1 0034cd6c @gow1 0034faac @gow1 00352a1c @gow1 00352a70 @gow1 00352ac4 @gow1 00352b18 @gow1 00354db8
// @gow1 003558c4 @gow1 00355fac @gow1 0035663c @gow1 0035728c @gow1 00357760 @gow1 003599c0 @gow1 0035aa5c
// @gow1 0035b3b0 @gow1 0035ba74 @gow1 0035bac8 @gow1 0035cda8 @gow1 0035cdfc @gow1 0035ce50 @gow1 0035df64
// @gow1 0035ea10 @gow1 0035ea64 @gow1 0035f4d4 @gow1 0035fbfc @gow1 0035fc50 @gow1 00360dcc @gow1 00360e20
// @gow1 003699a0 @gow1 0036a434 @gow1 0036ab70 @gow1 0036b27c @gow1 0036b8a8 @gow1 0036b8fc @gow1 0036c6d8
// @gow1 0036ccf4 @gow1 0036d74c @gow1 0036dd40 @gow1 0036e2b8 @gow1 0036e33c @gow1 0036e618 @gow1 0037d7c8
void game_template_destroy(vfs::TweakTemplate* t) {
    vfs::tweak_template_destruct(t);
    mem::pool_free(vfs::pool_for(0x3c), t);
}

// ---- slot 0x18 of every game template table: an instance let go (its own destroy, when there is one)

// @gow1 0034c7f0 @gow1 0034f5f8 @gow1 00352544 @gow1 0035258c @gow1 003525d4 @gow1 0035261c @gow1 00354590
// @gow1 003557ec @gow1 00355ed4 @gow1 00356560 @gow1 00356ddc @gow1 00357684 @gow1 00359540 @gow1 0035a5a8
// @gow1 0035af00 @gow1 0035b5a4 @gow1 0035b5ec @gow1 0035c988 @gow1 0035c9d0 @gow1 0035ca18 @gow1 0035de1c
// @gow1 0035e5f4 @gow1 0035e63c @gow1 0035f26c @gow1 0035f8fc @gow1 0035f944 @gow1 00360cd8 @gow1 00360d20
// @gow1 003698b8 @gow1 00369f84 @gow1 0036a610 @gow1 0036ad4c @gow1 0036b458 @gow1 0036b4a0 @gow1 0036c228
// @gow1 0036c8b4 @gow1 0036d150 @gow1 0036d928 @gow1 0036e17c @gow1 0036e1c4 @gow1 0036e20c @gow1 0037d080
void game_template_free_instance(vfs::TweakTemplate*, vfs::TemplateInstance* inst) {
    if (inst) inst->vt->destroy(inst);
}

// ---- instance destructors (slot 0 of every instance table): the base's (the directory block freed)

// @gow1 0034f648 @gow1 00352bc4 @gow1 00352c0c @gow1 00352cac @gow1 00352d4c @gow1 0035467c @gow1 00355838
// @gow1 00355f20 @gow1 003565b0 @gow1 00356e28 @gow1 003576d4 @gow1 0035b1ec @gow1 0035e18c @gow1 0035e68c
// @gow1 0035e814 @gow1 0035f528 @gow1 0036a270 @gow1 0036e6c4 @gow1 0036e70c @gow1 0037d0c8
void game_instance_destruct(vfs::TemplateInstance* inst) { vfs::instance_destruct(inst); }

// ---- instance deleting destructors (slot 4): the base destructor, then the type's free

// @gow1 0034f8d8
void brkb_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    brkb_free(inst);
}
// @gow1 00352678
void camera_shake_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    camera_shake_free(inst);
}
// @gow1 00352b6c
void time_warp_blur_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    time_warp_blur_free(inst);
}
// @gow1 00352c54
void camera_dof_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    camera_dof_free(inst);
}
// @gow1 00352cf4
void camera_filter_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    camera_filter_free(inst);
}
// @gow1 003549ec
void fog_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    fog_free(inst);
}
// @gow1 00355aec
void csm_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    engine::csm_entry_free(inst);
}
// @gow1 003561d4
void tandf_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    engine::tandf_entry_free(inst);
}
// @gow1 0035680c
void push_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    push_free(inst);
}
// @gow1 003570b8
void bonus_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    bonus_free(inst);
}
// @gow1 00357994
void rope_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    rope::rope_tweaks_free(inst);
}
// @gow1 0035af4c
void sky_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    game::sky_instance_free(inst);
}
// @gow1 0035dec8
void force_feedback_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    force_feedback_free(inst);
}
// @gow1 0035e7bc
void playlist_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    playlist_free(inst);
}
// @gow1 0035e85c
void mix_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    mix_free(inst);
}
// @gow1 0035f2bc
void attachment_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    attachment_free(inst);
}
// @gow1 00369fd0
void balance_meter_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    foe::balance_meter_free(inst);
}
// @gow1 0036e260
void scream50_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    magic::scream_free_50(inst);
}
// @gow1 0036e66c
void scream48_instance_destroy(vfs::TemplateInstance* inst) {
    vfs::instance_destruct(inst);
    magic::scream_free_48(inst);
}

// ---- WadInfo / WadInfoGroup: the instances' destructors and the group sample's table

extern bep<mem::Pool> g_pandora_pools[3];   // behaviours.cpp 0x561e48: WadInfo [0], WadInfoGroup [1], samples [2]

// @gow1 000de184
void wad_info_free(void* p) { mem::pool_free(g_pandora_pools[0].get(), p); }
// @gow1 000de154
void wad_info_group_free(void* p) { mem::pool_free(g_pandora_pools[1].get(), p); }
// @gow1 000de124
void wad_info_sample_free(void* p) { mem::pool_free(g_pandora_pools[2].get(), p); }

// a WadInfoGroup's per-group sample (0x50 bytes; A's wad_info_group_sample): only a destructor of its own
void wad_info_sample_dtor(vfs::TemplateInstance* s);
void wad_info_sample_destroy(vfs::TemplateInstance* s);
extern const vfs::TemplateInstanceVt k_wad_info_sample_vt = {wad_info_sample_dtor, wad_info_sample_destroy, nullptr,
                                                       nullptr};   // @gow1 004d2d68
// @gow1 00360dc0
void wad_info_sample_dtor(vfs::TemplateInstance* s) { s->vt = &k_wad_info_sample_vt; }
// @gow1 00360db0 @gow2-open 003a6b4c
void wad_info_sample_destroy(vfs::TemplateInstance* s) {
    s->vt = &k_wad_info_sample_vt;
    wad_info_sample_free(s);
}
// @gow1 00360dac @gow2-twin 003b4580 @gow2-twin 003b4594  slot 0x08 of the group template list's table 0x4d2df0: nothing
void wad_info_group_list_slot_08(vfs::TweakTemplate*) {}

// A WadInfoGroup instance (0x140 bytes): its extra template (+0x13c, the per-group variables) emptied and
// destroyed, then the instance base's destructor.
// @gow1 000de678 @gow1 000de510
void wad_info_group_instance_dtor(vfs::TemplateInstance* inst) {
    auto* extra = reinterpret_cast<bep<vfs::TweakTemplate>*>(reinterpret_cast<u8*>(inst) + 0x13c);
    if (extra->get()) {
        vfs::template_members_clear(extra->get());
        if (vfs::TweakTemplate* t = extra->get()) t->vt->destroy(t);
    }
    vfs::instance_destruct(inst);
}
// @gow1 000de5bc
void wad_info_group_instance_destroy(vfs::TemplateInstance* inst) {
    wad_info_group_instance_dtor(inst);
    wad_info_group_free(inst);
}

// A WadInfo instance (0x6c bytes): its five group samples (+0x34..) destroyed, then the base destructor.
// @gow1 000de884 @gow1 000deb4c
void wad_info_instance_dtor(vfs::TemplateInstance* inst) {
    for (u32 i = 0; i < 5; ++i) {
        auto* s = reinterpret_cast<bep<vfs::TemplateInstance>*>(reinterpret_cast<u8*>(inst) + 0x34 + 4 * i)->get();
        if (s) s->vt->destroy(s);
    }
    vfs::instance_destruct(inst);
}
// @gow1 000de1b4
void wad_info_instance_destroy(vfs::TemplateInstance* inst) {
    wad_info_instance_dtor(inst);
    wad_info_free(inst);
}

}  // namespace gowc::game

