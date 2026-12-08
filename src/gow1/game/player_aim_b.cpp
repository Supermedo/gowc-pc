// SuperMedo God of War Collection PC - decompiled GOW1: the hero's aim helpers next to
// player_targets.cpp: the re-aim of a combo move (0x770a4, PlayerCtl's target while a move with flags 0x18
// plays), its target report and direction, the "anything around" collect the magic uses, and the
// sphere-in-view test the enemies' brains use.
#include <cmath>

#include "gowc/game.h"
#include "gow1/engine/channel_set.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                     // the object handle table (level_loader.cpp)
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default level
extern gowc::be<gowc::f32> g_0052b750;                 // the frame step
extern gowc::be<gowc::u32> g_hero_cam;                 // hero_camera.cpp 0x53a1ac (+0xc its View)
}

namespace gowc::game {

extern engine::ChannelDesc g_pad_desc_free, g_pad_desc_viewer, g_pad_desc_play, g_pad_desc_play_free;

using engine::Vec4;

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
template <class T>
T& svar(u32 off) { return *reinterpret_cast<T*>(player_block_at(off)); }

// the player block's aim state (0x53a710 + off): the collected handles (count +0x424, handles +0x428), the
// best one (+0x63c index, +0x640 its score), the hero's position (+0x644), the best size (+0x6b0), the up
// axis (+0x6b4) and the side axis (+0x6c4) the report scores with, the frame of the last re-aim (+0x6ec)
// and the re-aim's hold timer (+0x6f0)
be<s32>& found_count() { return svar<be<s32>>(0x424); }
be<u32>* found() { return reinterpret_cast<be<u32>*>(player_block_at(0x428)); }
Vec4 hero_pos() {
    return Vec4{f32(svar<be<f32>>(0x644)), f32(svar<be<f32>>(0x648)), f32(svar<be<f32>>(0x64c)),
                f32(svar<be<f32>>(0x650))};
}

// the object handle table's entry for a handle's index
struct HandleEntry {
    be<u32> handle;
    bep<engine::Instance> instance;
    bep<u8> obj;
};
HandleEntry* handle_entry(u32 h) { return ptr<HandleEntry>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12); }
// the actor behind a live handle (null for a stale one, or one with the top bits)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    HandleEntry* e = handle_entry(h);
    return u32(e->handle) == h ? e->obj.get() : nullptr;
}

// an actor's aim point (slot 29, a hidden-return call: out, actor, which)
Vec4 slot29_point(void* obj, u32 which) {
    Vec4 p;
    void* const* vt = static_cast<bep<void* const>*>(obj)->get();
    reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[GOWC_PICK(29, 32)])(&p, obj, which);   // GOW2: slot 32
    return p;
}

f32 dot3(const Vec4& a, const Vec4& b) { return std::fmaf(a.z, b.z, std::fmaf(a.x, b.x, f32(a.y) * f32(b.y))); }

engine::CollQuery& query() { return engine::g_coll_query; }

}  // namespace

// @gow1 000717f8  (GOW2 0x933b4: aim_dir_across2 in src/gow2/game/player_steps2.cpp) the direction from `from` to a handle's aim point (slot 29, 0) with its part along `up`
// taken out, normalized (left as is when it has no length; w is the plain difference less its part). The
// PS3 calls through a null actor for a stale handle; callers only pass live ones.
Vec4* aim_dir_across(Vec4* out, PlayerCtl*, u32 h, Vec4 from, Vec4 up) {
    u8* o = handle_obj(h);
    const Vec4 a = slot29_point(o, 0);
    f32 dy = f32(a.y) - f32(from.y), dx = f32(a.x) - f32(from.x), dz = f32(a.z) - f32(from.z);
    f32 dw = f32(a.w) - f32(from.w);
    const f32 along = std::fmaf(dz, up.z, std::fmaf(dx, up.x, dy * f32(up.y)));
    dy -= along * f32(up.y);
    dx -= along * f32(up.x);
    const f32 dz2 = dz - along * f32(up.z);
    dw -= along * f32(up.w);
    const f32 len = std::sqrt(std::fmaf(dz2, dz2, std::fmaf(dx, dx, dy * dy)));
    out->w = dw;
    if (len == 0.0f) {
        out->z = dz2, out->y = dy, out->x = dx;
        return out;
    }
    const f32 inv = 1.0f / len;
    out->z = dz2 * inv, out->x = dx * inv, out->y = dy * inv;
    return out;
}

// @gow1 000719e4  report: the hit instance's first listed handle (+0xf4 ring; 0 without one) is collected
s32 found_collect_any() {
    auto* in = static_cast<u8*>(engine::g_coll_hit.instance.get());
    const u32 ring = u32(at<be<u32>>(in, 0xf4));
    u32 h = 0;
    if (ring != 0) {
        const u32 first = u32(*ptr<be<u32>>(ring));
        if (first != ring) h = u32(*ptr<be<u32>>(first + 8));
    }
    const s32 n = found_count();
    found_count() = n + 1;
    found()[n] = h;
    return 0;
}

// @gow1 00071a64  the i-th collected handle
be<u32>* player_found(be<u32>* out, PlayerCtl*, s32 i) {
    *out = u32(found()[i]);
    return out;
}

// @gow1 00073308  a sphere (radius .w) is inside the hero camera's view: in front of the near plane and
// past the far one (camera space looks down -z), and inside the left/right and top/bottom planes
s32 sphere_in_view(Vec4 s) {
    auto view = [] { return g_hero_cam ? ptr<render::View>(u32(*ptr<be<u32>>(u32(g_hero_cam) + 0xc))) : nullptr; };
    const f32 r = s.w;
    Vec4 c;
    render::view_to_camera(&c, view(), Vec4{f32(s.x), f32(s.y), f32(s.z), 1.0f});
    render::View* v = view();
    const f32 x = c.x, y = c.y, z = c.z;
    if (z - r >= f32(v->near_plane)) return 0;
    if (r + z <= f32(v->far_plane)) return 0;
    if (z * f32(v->planes[0].z) <= std::fabs(x * f32(v->planes[0].x)) - r) return 0;
    return z * f32(v->planes[1].z) <= std::fabs(y * f32(v->planes[1].y)) - r ? 0 : 1;
}

// @gow1 000755c4  report for the combo re-aim: the hit instance's first listed handle, when it is a live
// actor (+0x164 above 0) that can be targeted, is not the combat control's own (+0x84, query +0x24), has
// not been out of sight more than 2 s (+0x184) and whose sphere (slot 29's point 1; radius the marker
// size's +0x14 * 0.77 or half of slot 23, x16) is in view, is collected. The biggest (marker size +0x1c)
// wins, the best score (distance / cos^2 of the angle to the side axis, across the up axis) among equals.
s32 combo_target_collect() {
    auto* in = static_cast<u8*>(engine::g_coll_hit.instance.get());
    const u32 ring = u32(at<be<u32>>(in, 0xf4));
    if (ring == 0) return engine::kCollContinue;
    const u32 first = u32(*ptr<be<u32>>(ring));
    if (first == ring) return engine::kCollContinue;
    const u32 h = u32(*ptr<be<u32>>(first + 8));
    if (h == 0 || (h & 0xe0000000u)) return engine::kCollContinue;
    HandleEntry* e = handle_entry(h);
    if (u32(e->handle) != h || !e->obj) return engine::kCollContinue;
    u8* o = e->obj.get();
    if (f32(at<be<f32>>(o, 0x164)) <= 0.0f) return engine::kCollContinue;
    if (engine::actor_targetable(o) != 0) return engine::kCollContinue;
    if (u32(query()._10[5]) == h) return engine::kCollContinue;
    if (f32(at<be<f32>>(o, 0x184)) > 2.0f) return engine::kCollContinue;
    const Vec4 a = slot29_point(o, 1);
    f32 radius;
    if (engine::vcall<u8*>(o, 12) != nullptr) {
        u8* info = ptr<u8>(u32(at<be<u32>>(engine::vcall<u8*>(o, 12), 0x3c)));
        radius = f32(at<be<f32>>(info, 0x14)) * 0.77f * 16.0f;
    } else {
        radius = engine::vcall<f32>(o, 23) * 0.5f * 16.0f;
    }
    if (sphere_in_view(Vec4{f32(a.x), f32(a.y), f32(a.z), radius}) == 0) return engine::kCollContinue;

    u8* info = ptr<u8>(u32(at<be<u32>>(engine::vcall<u8*>(o, 12), 0x3c)));
    const f32 size = at<be<f32>>(info, 0x1c);
    const f32 best = svar<be<f32>>(0x6b0);
    if (size >= best) {
        const Vec4 pos = hero_pos();
        f32 dy = f32(a.y) - f32(pos.y), dx = f32(a.x) - f32(pos.x), dz = f32(a.z) - f32(pos.z);
        const f32 uy = svar<be<f32>>(0x6b8), ux = svar<be<f32>>(0x6b4), uz = svar<be<f32>>(0x6bc);
        const f32 along = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        dy -= along * uy;
        dx -= along * ux;
        dz -= along * uz;
        f32 c = std::fmaf(dz, svar<be<f32>>(0x6cc), std::fmaf(dx, svar<be<f32>>(0x6c4), dy * f32(svar<be<f32>>(0x6c8)))) / dist;
        c = c * c;
        const f32 score = dist / c;
        if (size != best || !(score >= f32(svar<be<f32>>(0x640)))) {
            svar<be<f32>>(0x6b0) = size;
            svar<be<s32>>(0x63c) = found_count();
            svar<be<f32>>(0x640) = score;
        }
    }
    const s32 n = found_count();
    found_count() = n + 1;
    found()[n] = h;
    return 0;
}

// @gow1 000770a4  the re-aim of a combo move (range: the stats' +0x30). The candidates around the hero
// (range * 16) are collected; the forward axis is the hero's facing (its local x row) or, with a target,
// the direction across the up axis toward it; the side axis is up x forward. A fresh re-aim (not the next
// frame) keeps a live, untouched (+0x188 <= 2 s, alive, slot 26 0) target, else takes the collect's best.
// On consecutive frames with the stick pushed less than 0.8 a dead or slot-26 target is replaced by the
// candidate furthest along the side axis. With the stick pushed past 0.8 and the hold timer (+0x6f0, 0.25 s)
// run out, the target moves to the candidate on the stick's side (the one most along the stick, its sign
// across the forward axis) furthest along the side axis, or stays when the current one lines up better
// with the stick.
be<u32>* player_combo_reaim(be<u32>* out, PlayerCtl* p, u32 cur, f32 range) {
    found_count() = 0;
    svar<be<f32>>(0x640) = 3.40282347e38f;
    svar<be<s32>>(0x63c) = -1;
    svar<be<f32>>(0x6b0) = 0.0f;
    u8* obj = nullptr;
    if (!(cur & 0xe0000000u)) {
        HandleEntry* e = handle_entry(cur);
        if (u32(e->handle) == cur) obj = e->obj.get();
    }
    if (!obj) cur = 0;

    auto* js = static_cast<u8*>(p->joints.get());
    const Vec4 up{f32(at<be<f32>>(js, 0xa0)), f32(at<be<f32>>(js, 0xa4)), f32(at<be<f32>>(js, 0xa8)),
                  f32(at<be<f32>>(js, 0xac))};
    const Vec4 stick{f32(at<be<f32>>(js, 0xf0)), f32(at<be<f32>>(js, 0xf4)), f32(at<be<f32>>(js, 0xf8)), 0.0f};
    const f32 strength = at<be<f32>>(js, 0xfc);

    // the forward axis
    Vec4 fwd;
    if (cur == 0) {
        auto* ci = reinterpret_cast<u8*>(p->creature->instance.get());
        fwd = Vec4{f32(at<be<f32>>(ci, 0x20)), f32(at<be<f32>>(ci, 0x24)), f32(at<be<f32>>(ci, 0x28)), 0.0f};
    } else {
        Vec4 v;
        aim_dir_across(&v, p, cur, hero_pos(), up);
        const f32 cy = std::fmaf(up.x, v.z, -(f32(up.z) * f32(v.x)));
        const f32 cx = std::fmaf(up.z, v.y, -(f32(up.y) * f32(v.z)));
        const f32 cz = std::fmaf(up.y, v.x, -(f32(up.x) * f32(v.y)));
        const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
        if (len == 0.0f) {
            fwd = Vec4{cx, cy, cz, 0.0f};
        } else {
            const f32 inv = 1.0f / len;
            fwd = Vec4{cx * inv, cy * inv, cz * inv, 0.0f};
        }
    }
    // the side axis: up x forward
    Vec4 side;
    {
        const f32 sy = std::fmaf(fwd.x, up.z, -(f32(fwd.z) * f32(up.x)));
        const f32 sx = std::fmaf(fwd.z, up.y, -(f32(fwd.y) * f32(up.z)));
        const f32 sz = std::fmaf(fwd.y, up.x, -(f32(fwd.x) * f32(up.y)));
        const f32 len = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
        side = Vec4{sx, sy, sz, 0.0f};
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            side = Vec4{sx * inv, sy * inv, sz * inv, 0.0f};
        }
    }

    // collect the candidates
    u8* cc = engine::vcall<u8*>(p->creature.get(), 12);
    auto* hin = reinterpret_cast<u8*>(p->creature->instance.get());
    const Vec4 pos{f32(at<be<f32>>(hin, 0x50)), f32(at<be<f32>>(hin, 0x54)), f32(at<be<f32>>(hin, 0x58)),
                   f32(at<be<f32>>(hin, 0x5c))};
    svar<be<f32>>(0x650) = pos.w;
    svar<be<f32>>(0x644) = pos.x;
    svar<be<f32>>(0x648) = pos.y;
    svar<be<f32>>(0x64c) = pos.z;
    svar<be<f32>>(0x6c4) = side.x;
    svar<be<f32>>(0x6c8) = side.y;
    svar<be<f32>>(0x6cc) = side.z;
    svar<be<u32>>(0x6d0) = 0u;
    svar<be<f32>>(0x6b4) = up.x;
    svar<be<f32>>(0x6b8) = up.y;
    svar<be<f32>>(0x6bc) = up.z;
    svar<be<f32>>(0x6c0) = up.w;
    engine::CollQuery& q = query();
    q._00 = 3u;
    q.report = combo_target_collect;
    q._10[5] = u32(at<be<u32>>(cc, 0x84));   // +0x24 the combat control's own handle, skipped
    q._10[1] = addr_of(p->creature->instance.get());   // +0x14 the instance skipped
    q._10[3] = 0u;
    q._10[4] = addr_of(p);   // +0x20
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    engine::level_touch_bounds(g_00563984.get(), pos, range * 16.0f);

    const s32 frame = render::g_video.frame;
    auto alive_untouched = [](u8* o) {
        return !(f32(at<be<f32>>(o, 0x164)) <= 0.0f) && engine::vcall<s32>(o, 26) == 0;
    };
    u32 pick = cur;
    if (frame - 1 != s32(svar<be<s32>>(0x6ec))) {
        // a fresh re-aim
        svar<be<f32>>(0x6f0) = 0.25f;
        const bool keep = obj && f32(at<be<f32>>(obj, 0x188)) <= 2.0f && alive_untouched(obj);
        if (!keep) {
            const s32 bi = svar<be<s32>>(0x63c);
            pick = bi == -1 ? 0u : u32(found()[bi]);
        }
    } else if (!(strength >= 0.8f)) {
        // the next frame, the stick nearly still: a dead or touched target is replaced by the candidate
        // furthest along the side axis
        if (!(obj && alive_untouched(obj))) {
            pick = 0;
            f32 best = -1.0f;
            for (s32 i = 0; s32(found_count()) > i; ++i) {
                Vec4 v;
                aim_dir_across(&v, p, found()[i], hero_pos(), up);
                const f32 d = dot3(side, v);
                if (!(best >= d)) {
                    best = d;
                    pick = found()[i];
                }
            }
        }
    }

    // the hold timer runs down (0 at the least); the stick held under 0.8 clears it
    const f32 t = f32(svar<be<f32>>(0x6f0)) - f32(g_0052b750);
    svar<be<s32>>(0x6ec) = render::g_video.frame;
    svar<be<f32>>(0x6f0) = t;
    if (t < 0.0f) svar<be<f32>>(0x6f0) = 0.0f;
    if (!(strength >= 0.8f)) svar<be<f32>>(0x6f0) = 0.0f;
    if (strength <= 0.8f || f32(svar<be<f32>>(0x6f0)) != 0.0f) {
        *out = pick;
        return out;
    }

    // the stick pushed past 0.8: the candidate most along it gives the side to look at (its sign across the
    // forward axis)
    Vec4 aim = stick;
    f32 sign = 0.0f;
    u32 next = 0;
    if (s32(found_count()) > 0) {
        f32 best = -1.0f;
        for (s32 i = 0; s32(found_count()) > i; ++i) {
            Vec4 v;
            aim_dir_across(&v, p, found()[i], hero_pos(), up);
            const f32 d = dot3(stick, v);
            if (!(best >= d)) {
                best = d;
                aim = Vec4{f32(v.x), f32(v.y), f32(v.z), 0.0f};
                sign = dot3(fwd, v);
            }
        }
        // the furthest along the side axis of the others on that side
        best = -1.0f;
        for (s32 i = 0; s32(found_count()) > i; ++i) {
            const u32 h = found()[i];
            if (h == pick) continue;
            Vec4 v;
            aim_dir_across(&v, p, h, hero_pos(), up);
            if (!(sign * dot3(fwd, v) >= 0.0f)) continue;
            const f32 d = dot3(side, v);
            if (d > best) {
                best = d;
                next = h;
            }
        }
    }
    if (next == 0) {
        if (pick == 0) {
            svar<be<f32>>(0x6f0) = 0.25f;
            *out = 0u;
            return out;
        }
        // (the PS3 computes the current target's direction once more here and drops it)
        next = pick;
        Vec4 unused;
        aim_dir_across(&unused, p, pick, hero_pos(), up);
    }
    if (pick != 0) {
        // the current target stays when it lines up with the stick's pick better
        Vec4 v;
        aim_dir_across(&v, p, pick, hero_pos(), up);
        const f32 cur_d = dot3(aim, v);
        Vec4 w;
        aim_dir_across(&w, p, next, hero_pos(), up);
        if (!(dot3(aim, w) >= cur_d)) next = pick;
    }
    svar<be<f32>>(0x6f0) = 0.25f;
    *out = next;
    return out;
}

// @gow1 00076664  the handles around the hero (radius * 16; `except`: the creature whose instance is
// skipped, the hero's by default) whose shapes match `kind`, collected for player_found; their count
s32 player_find_around(PlayerCtl* p, f32 radius, u32 kind, rope::Creature* except) {
    svar<be<f32>>(0x640) = 3.40282347e38f;
    svar<be<s32>>(0x63c) = -1;
    found_count() = 0;
    if (!except) except = p->creature.get();
    engine::CollQuery& q = query();
    q.report = found_collect_any;
    q._10[5] = 0u;
    q._00 = kind;
    q._10[1] = addr_of(except->instance.get());
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q._10[3] = 0u;
    q._10[4] = 0u;
    auto* in = reinterpret_cast<u8*>(p->creature->instance.get());
    const Vec4 pos{f32(at<be<f32>>(in, 0x50)), f32(at<be<f32>>(in, 0x54)), f32(at<be<f32>>(in, 0x58)),
                   f32(at<be<f32>>(in, 0x5c))};
    svar<be<f32>>(0x644) = pos.x;
    svar<be<f32>>(0x648) = pos.y;
    svar<be<f32>>(0x64c) = pos.z;
    svar<be<f32>>(0x650) = pos.w;
    engine::level_touch_bounds(g_00563984.get(), pos, radius * 16.0f);
    return found_count();
}

// @gow1 00073a24  the hero's pads put on control description i (0 free, 1 viewer, 2 play, 3 play + free:
// the four 0x20-byte descriptions at 0x52bf0c in a row on the PS3); nothing calls it
void player_pad_desc_set(PlayerCtl* p, u32 i) {
    static engine::ChannelDesc* const descs[4] = {&g_pad_desc_free, &g_pad_desc_viewer, &g_pad_desc_play,
                                                   &g_pad_desc_play_free};
    engine::channel_set_set_desc(static_cast<engine::ChannelSet*>(p->joints.get()), descs[i]);
}

}  // namespace gowc::game

