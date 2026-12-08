// SuperMedo God of War Collection PC - decompiled GOW2: small functions below 0x80000 that were
// still open: the hero swap that keeps the hero's frame, the game object's three flash objects shown / hidden, the
// follow camera's kept volumes, the follow list's find / attach and a straight-segment search. All checked against
// the asm.
#include <cstring>

#include "engine/game/obj_handles.h"
#include "gow1/engine/object.h"
#include "gow2/game/follow_cam2.h"
#include "gow2/game/level_system2.h"
#include "gowc/types.h"

extern "C" {
extern gowc::u8 g_00543448[0x58];        // +0x48 the hero number asked for last (level_queue2.cpp)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
}

namespace gowc::engine {
void sprite_hidden2(u32 s);   // 0x269388 (flash_actions2.cpp)
}

namespace gowc::game {

void* cam_def_find2(const char* name);           // 0x57028 (follow_cam2.cpp)
void follow_entry_position2(engine::Vec4* out, u8* e);   // 0x61444 (follow_list2.cpp)
void player_state_snapshot2(u8* dst);             // 0x94f34 (save_snapshot2.cpp)
engine::Vec4* curve_near_segment_c16(engine::Vec4* out, const u8* seg, f32 t0, f32 total, f32 v, f32 eps,
                                     u32 looped);   // 0x3a0ad8 (follow_cam2.cpp)

namespace {
be<u32>& w32(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
be<f32>& f32_at(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }
// a volume of the follow camera's list by index, as the PS3 addresses it (+8 + i * 0x1c; no bound)
CamVol2* vol_at(FollowVols2& g, s32 i) { return reinterpret_cast<CamVol2*>(reinterpret_cast<u8*>(&g) + 8 + i * 0x1c); }
}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the hero

// @gow2 000406f8  hero `n` swapped in (R_Hero<n>) with the hero kept where he is: unless it is the one asked for
// last, the player's creature (+4) gets its instance's world matrix (the local one when it follows no joint) in its
// rows +0x10..+0x4c, the hero state is saved (+0x498), the hero unloaded, `n` loaded and 0x40548 queued with 1
// (the saved state put back)
void hero_swap_keep_c17(s32 n) {
    be<s32>& last = *reinterpret_cast<be<s32>*>(g_00543448 + 0x48);
    if (s32(last) == n) return;
    if (const u32 pl = g_00577968) {
        u8* c = ptr<u8>(u32(*ptr<be<u32>>(pl + 4)));
        auto* in = ptr<engine::WorldNode>(u32(w32(c, 4)));
        const engine::Mat4* m = &in->local;
        if (s16(in->joint) != -1) {
            if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
            m = &in->world;
        }
        engine::Mat4 copy;
        std::memcpy(&copy, m, sizeof copy);
        std::memcpy(c + 0x10, &copy, sizeof copy);
    }
    player_state_snapshot2(level_system2().hero_saved);
    level_post2(kLvl2UnloadHero, 0, 0, nullptr);
    level_post2(kLvl2LoadHero, 0, n, nullptr);
    level_post2(kLvl2Call, 1, s32(u32(bfn<void(u32)>(hero_level_ready2).addr)), nullptr);
    last = n;
}

// ---------------------------------------------------------------------------------------------------------
// the game object's three flash objects (+0x1fcc)

// @gow2 00038200  the game object's three flash objects shown (each inactive one activated by its class) or hidden
// (each active one deactivated, then its movie's (+0xdc) root sprite (+0xc54) told it is hidden)
void game_flash_objects_show_c17(u8* game, s32 show) {
    for (u32 i = 0; i < 3; ++i) {
        const u32 x = w32(game, 0x1fcc + 4 * i);
        if (!x) continue;
        auto* o = ptr<engine::ObjHdr>(x);
        const bool active = (u16(o->state) & engine::kObjStateActive) != 0;
        if (show) {
            if (!active) {
                engine::ObjClass* c = engine::obj_class_of(o);
                c->vt->activate(c, o);
            }
        } else if (active) {
            engine::ObjClass* c = engine::obj_class_of(o);
            c->vt->deactivate(c, o);
            const u32 movie = w32(ptr<u8>(u32(w32(game, 0x1fcc + 4 * i))), 0xdc);
            engine::sprite_hidden2(w32(ptr<u8>(movie), 0xc54));
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// the follow camera's kept volumes (the first next_count entries stay from frame to frame)

// @gow2 000570c4  the kept volume of the definition `name` (0x57028) given weight w
void follow_volume_kept_weight_c17(const char* name, f32 w) {
    const u32 def = addr_of(cam_def_find2(name));
    FollowVols2& g = g_follow_vols2;
    const s32 n = g.next_count;
    for (s32 i = 0; i < n; ++i) {
        if (u32(vol_at(g, i)->obj) == def) {
            vol_at(g, i)->weight = w;
            return;
        }
    }
}

// @gow2 00057168  the kept volume of the definition `name` dropped: both counts one less, the volumes after it
// moved down
void follow_volume_kept_drop_c17(const char* name) {
    const u32 def = addr_of(cam_def_find2(name));
    FollowVols2& g = g_follow_vols2;
    const s32 n = g.next_count;
    for (s32 i = 0; i < n; ++i) {
        if (u32(vol_at(g, i)->obj) != def) continue;
        g.next_count = n - 1;
        const s32 c = s32(g.count) - 1;
        g.count = c;
        for (s32 j = i; j < c; ++j) std::memcpy(vol_at(g, j), vol_at(g, j + 1), sizeof(CamVol2));
        return;
    }
}

// @gow2 00057274  the definition `name` kept as a volume (unless it is already): the volumes asked for this frame
// moved up one, the new one (no mode, weight 0) put at the end of the kept ones, both counts one more
void follow_volume_keep_c17(const char* name) {
    const u32 def = addr_of(cam_def_find2(name));
    FollowVols2& g = g_follow_vols2;
    const s32 n = g.next_count;
    for (s32 i = 0; i < n; ++i)
        if (u32(vol_at(g, i)->obj) == def) return;
    const s32 c = g.count;
    for (s32 j = c; j > n; --j) std::memcpy(vol_at(g, j), vol_at(g, j - 1), sizeof(CamVol2));
    g.next_count = n + 1;
    g.count = c + 1;
    CamVol2* v = vol_at(g, n);
    v->mode = 0u;
    v->obj = def;
    v->weight = 0.0f;
}

// ---------------------------------------------------------------------------------------------------------
// the follow list (0x5774f0)

// @gow2 00061224  the list's entry (from its first, +0) that follows `obj` at `joint`: one that is not gone or
// fading out (+0x48 not 0 / 3), not from a template (+0x44 0), whose handle (+0x18) names `obj` in the handle
// table (a stale handle names 0) and whose joint (+0x1c) is `joint`; null when none
u8* follow_list_find_c17(u8* list, u32 obj, s32 joint) {
    const u32 table = g_00577518;
    for (u32 n = w32(list, 0); n; n = w32(ptr<u8>(n), 0)) {
        u8* e = ptr<u8>(n);
        const u32 st = w32(e, 0x48);
        if (st == 3 || st == 0) continue;
        if (w32(e, 0x44)) continue;
        const u32 h = w32(e, 0x18);
        u8* rec = ptr<u8>(table + 8 + (h & 0x1ff) * 12);
        const u32 o = u32(w32(rec, 0)) == h ? u32(w32(rec, 4)) : 0u;
        if (o != obj) continue;
        if (s32(u32(w32(e, 0x1c))) == joint) return e;
    }
    return nullptr;
}

// @gow2 00061b40  an entry tied to an instance: a new handle (kind 3) for the entry on `in` (+0x18), the offset
// (+8..+0x14), the joint (+0x1c), +0x20 t, +0x24's top bit (the handle is let go with the entry), then its
// position now (+0x64..+0x70)
void follow_entry_attach_c17(u8* e, engine::Instance* in, s32 joint, f32 t, engine::Vec4 off) {
    be<u32> h;
    engine::obj_handle_create(&h, ptr<engine::HandleTable>(u32(g_00577518)), in, e, 3);
    w32(e, 0x18) = u32(h);
    f32_at(e, 8) = f32(off.x);
    f32_at(e, 0x14) = f32(off.w);
    f32_at(e, 0xc) = f32(off.y);
    f32_at(e, 0x10) = f32(off.z);
    w32(e, 0x1c) = u32(joint);
    f32_at(e, 0x20) = t;
    w32(e, 0x24) = u32(w32(e, 0x24)) | 0x80000000u;
    engine::Vec4 at;
    follow_entry_position2(&at, e);
    f32_at(e, 0x64) = f32(at.x);
    f32_at(e, 0x6c) = f32(at.z);
    f32_at(e, 0x68) = f32(at.y);
    f32_at(e, 0x70) = f32(at.w);
}

// ---------------------------------------------------------------------------------------------------------
// curves

// @gow2 0005e0e8  the nearest point's parameter on the straight segment a -> b (the local search 0x3a0ad8 from 0 over
// 1, step 0.05, to 0.0015, not looped); its result's w. The first argument is not used.
f32 segment_near_t_c17(u8* /*unused*/, engine::Vec4 a, engine::Vec4 b) {
    u8 seg[0x20];
    std::memcpy(seg, &a, 0x10);
    std::memcpy(seg + 0x10, &b, 0x10);
    engine::Vec4 out;
    curve_near_segment_c16(&out, seg, 0.0f, 1.0f, 0.05f, 0.0015f, 0u);   // TOC 0x53a06c / 0x53a084 / 0x53a08c / 0x53a0bc
    return f32(out.w);
}

}  // namespace gowc::game
