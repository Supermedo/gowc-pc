// SuperMedo God of War Collection PC - decompiled GOW2: the steps of the hero's frame (player_frame2, player2.cpp)
// after the magic select: the hero's targets (line-of-sight timers of the two actor lists, the auto-aim pick into
// the hit volumes' target +0x48 and the lock-on marker). GOW1's are src/gow1/game/player_targets.cpp and
// player_frame.cpp; GOW2's target lives in the creature's hit volumes (+0x1c0), not the combat control.
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <climits>
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;      // the player (its listener; +4 the hero creature)
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (GOW1 0x53a6b4)
extern gowc::be<gowc::u32> g_00577658;      // the game's mode bits (8: no player steps)
extern gowc::be<gowc::u32> g_00576758;      // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block (+0xc / +0x10 the aim ranges)
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::be<gowc::u32> g_006b9ce8;      // the default collision level
extern gowc::be<gowc::u32> g_007eec74[];    // the child-list slot of each class
extern gowc::u8 g_0058d7ec[];               // every grapple point (ListHead)
extern gowc::be<gowc::u32> g_0058dc30;      // a held target (fn_0011ffbc)
extern gowc::u8 g_00576ae8[];               // the hero's actor list (ListHead; nodes {next, prev, actor holder})
extern gowc::u8 g_00577abc[];               // the second actor list
// not decompiled yet (GOW2)
extern gowc::be<gowc::f32> g_0056baec;      // the frame's step in seconds
}
namespace gowc::game { gowc::u32 held_target_in_reach_b177(gowc::u32 o); }   // 0x85308 (screen_hold_b177.cpp)
namespace gowc::game { void player_combo_reward2(gowc::u8* p, gowc::u8* reward); }   // 0x8fc8c (hero_stats2.cpp)
extern "C" {
extern gowc::u8 g_005775b8[0x3b4];          // the hero state (hero_stats2.cpp)
extern gowc::u8 g_00577a24[0x98];           // +4 the auto-aim target count (0x577a28), +8 the nearest, +0xc its distance, +0x10.. the hero point
extern gowc::be<gowc::u32> g_00576784;      // set: the hit counter's timeout scaled by GBL +0xd0
extern gowc::be<gowc::u32> g_005761f4;      // the game object (game_init.cpp)
extern gowc::u8 g_0058b934[];               // the statistics (words; chest2.cpp)
}
namespace gowc::platform { void trophy_unlock(s32 id); }   // 0x148340

namespace gowc::game { gowc::u32 held_target2(); }   // 0x11f430 (camera_object2.cpp)
namespace gowc::game {
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);  // 0xec504 (hit_volume2.cpp)
}  // namespace gowc::game

namespace gowc::game {
void move_events2(u8* m);   // 0xea0ec (move_events2.cpp)
void fates_bar_frame2();     // 0x1136d8 (fates_bar2.cpp)
u8* screen_obj2();          // 0x11f528 (camera_object2.cpp)
s32 sphere_in_view2(engine::Vec4 s);   // 0x8a670 (follow_cam2.cpp)
void script_entities_in_sphere2(engine::Vec4 sphere, void (*fn)(u8* instance, void* arg), void* arg);   // 0x1bba8

s32 coll_report_not_target2();   // 0x8cdb4 (below)
void game_hit_counter2(u8* g, u32 mode, s32 value, s32 amount, s32 msg);   // 0x31c20 (game_object2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// an actor's aim point (slot 32, a hidden-return call: out, actor, which; GOW1 slot 29)
engine::Vec4 aim_point(u8* o, u32 which) {
    engine::Vec4 v;
    void* const* vt = reinterpret_cast<bep<void* const>*>(o)->get();
    reinterpret_cast<void (*)(engine::Vec4*, u8*, u32)>(vt[32])(&v, o, which);
    return v;
}

// the handle table's live object for h (0: stale or none)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return nullptr;
    return p8(u32(w(e, 8)));
}

// the hit volumes' moves (list +0xa8) brought to this frame: each one's events run once a frame (+0x50 the frame)
void moves_catch_up(u8* hv) {
    if (u32(w(p8(u32(w(hv, 0x30))), 0x168)) & 0x2000) return;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
        u8* m = p8(u32(w(n, 8)));
        const u32 frame = u32(render::g_video.frame);   // (0x822664)
        if (u32(w(m, 0x50)) != frame) {
            w(m, 0x50) = frame;
            move_events2(m);
        }
    }
}
// the or of the hit volumes' move flags (+0x44's +0x5c and each move's +0x2b0) for `bit`
u32 moves_flag(u8* hv, u32 bit) {
    u32 f = u32(w(p8(u32(w(hv, 0x44))), 0x5c)) & bit;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) f |= u32(w(p8(u32(w(n, 8))), 0x2b0)) & bit;
    return f;
}
// the target's aim point kept in the hit volumes (+0x20..+0x2c, +0x5c = -1)
void target_aim_set(u8* hv, u8* o) {
    const engine::Vec4 v = aim_point(o, 0);
    w(hv, 0x2c) = std::bit_cast<u32>(f32(v.w));
    at<be<f32>>(hv, 0x20) = v.x;
    at<be<f32>>(hv, 0x24) = v.y;
    at<be<f32>>(hv, 0x28) = v.z;
    at<be<f32>>(hv, 0x5c) = -1.0f;
}

// one actor list's line-of-sight timers (+0x194; `both`: +0x198 counts too): a second after the last look, the
// first actor due is looked at from the hero's eyes; a clear look resets its timer, a blocked one goes to the
// end of the list (a fresh node from pool_12). `owner_skip`: the query skips the actor's own instance.
void list_looks(u8* head, engine::Vec4 eye, bool both, bool owner_skip) {
    if (p8(u32(w(head, 0))) == head) return;
    bool looked = false;
    for (u8* n = p8(u32(w(head, 0))); n != head;) {
        u8* holder = p8(u32(w(n, 8)));
        u8* next = p8(u32(w(n, 0)));
        u8* o = p8(u32(w(holder, 4)));
        const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
        f32 since = f32(at<be<f32>>(o, 0x194)) + step;
        if (both) at<be<f32>>(o, 0x198) = step + f32(at<be<f32>>(o, 0x198));
        if (!looked && 1.0f <= since) {
            const engine::Vec4 to = aim_point(o, 1);
            CollQuery2& q = coll_query2();
            q._00 = 0xfe14e008u;
            q.mask = 0x4d330040u;
            q.report = coll_report_not_target2;   // (OPD 0x51cd70 = 0x8cdb4)
            q.flags = 2u;
            q._10[0] = 0u;
            q._10[1] = owner_skip ? u32(w(o, 4)) : 0u;
            q._10[2] = 0u;
            q.data = 0u;
            q._20 = addr_of(o);
            if (level_hit_segment2(u32(g_006b9ce8), eye, to) == 0) {
                since = 0.0f;
            } else {
                u8* prev = p8(u32(w(n, 4)));
                w(prev, 0) = u32(w(n, 0));
                w(p8(u32(w(n, 0))), 4) = addr_of(prev);
                w(n, 0) = 0u;
                w(n, 4) = 0u;
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
                u8* m = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
                w(m, 4) = 0u;
                w(m, 8) = addr_of(holder);
                u8* tail = p8(u32(w(head, 4)));
                w(m, 0) = addr_of(head);
                w(head, 4) = addr_of(m);
                w(m, 4) = addr_of(tail);
                w(tail, 0) = addr_of(m);
            }
            looked = true;
        }
        at<be<f32>>(o, 0x194) = since;
        n = next;
    }
}
}  // namespace

// @gow2 00062fbc  an actor's hit volumes (+0x1c0) hold a move with bit 0x8000 (+0x44's +0x5c, or a listed move's
// +0x2b0); 0 without hit volumes
s32 actor_moves_8000_2(u8* a) {
    u8* hv = p8(u32(w(a, 0x1c0)));
    if (!hv) return 0;
    return s32(moves_flag(hv, 0x8000));
}

// @gow2 0008cdb4  the targets' look report: a hit on a shape whose owner (+0x18) is the looking actor's own (its
// instance by handle +0x3cc when its instance has kind bit 0x80000, else its +0x2d4) passes (0xb); any other owner
// stops the look unless the actor's data (+8, self-relative at +4) has a kind byte up to 4 (passes)
s32 coll_report_not_target2() {
    const u32 shape = u32(coll_hit2().shape);
    if (!shape) return 0;
    const u32 owner = u32(*ptr<be<u32>>(shape + 0x18));
    if (!owner) return 0;
    u8* a = p8(u32(coll_query2()._20));
    u32 own = 0;
    bool known = true;
    if (u32(w(p8(u32(w(a, 4))), 0xec)) & 0x80000) {
        const u32 h = w(a, 0x3cc);
        u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w(e, 0)) == h) own = w(e, 4);
        else known = false;
    } else {
        own = w(a, 0x2d4);
    }
    if (known && own == owner) return 0xb;
    const u32 at4 = u32(w(a, 8)) + 4;
    const u32 off = *ptr<be<u32>>(at4);
    const u8* kind = p8(off ? u32(at4 + off) : 0u);
    return *kind > 4 ? 0 : 0xb;
}

// @gow2 0011ffbc  the target while the hero is held by the screen object: none held: `cur`; the screen object's
// 0x11f430 object passes 0x85308: the held target 0x58dc30; else its +0x1f8 block's +0x48
be<u32>* screen_target2(be<u32>* out, u32 cur) {
    u8* s = screen_obj2();
    if (!s) {
        *out = cur;
        return out;
    }
    if (const u32 x = held_target2(); x && held_target_in_reach_b177(x)) {
        *out = u32(g_0058dc30);
        return out;
    }
    *out = u32(w(p8(u32(w(s, 0x1f8))), 0x48));
    return out;
}

namespace {
// the targets the level reported (the PS3 code reaches them from the hero state 0x5775b8): the handles at +0xa4
// (0x57765c), the count at 0x577a28 (+0x470), the nearest +0x474 (its distance +0x478), the hero's position +0x47c..
u8* hs8() { return g_00577a24 - 0x46c; }   // (offsets >= 0x46c only: g_00577a24 is separate storage)
be<s32>& target_count2() { return at<be<s32>>(hs8(), 0x470); }
be<u32>* targets2() { return reinterpret_cast<be<u32>*>(g_005775b8 + 0xa4); }
f32 hsf(u32 off) { return at<be<f32>>(hs8(), off); }

// an instance's world matrix (brought up to date when it hangs from a parent)
u8* instance_world(u8* in) {
    auto* node = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(at<be<u16>>(in, 0x60)) == -1) return in + 0x20;
    if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
    return in + 0x70;
}
}  // namespace

// @gow2 0008c16c  (GOW1 handle_aim_point 0x72e5c) the point to aim at for handle `h`: a live object's aim point
// (slot 32, 0), else a live instance's model matrix row 3; 0 when the handle is stale
u32 handle_aim_point2(u32 h, engine::Vec4* out) {
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (!(h & 0xe0000000u) && u32(w(e, 0)) == h) {
        if (u8* o = p8(u32(w(e, 8)))) {
            *out = aim_point(o, 0);
            return 1;
        }
    }
    if (u32(w(e, 0)) != h) return 0;
    const u32 in = w(e, 4);
    if (!in) return 0;
    engine::Mat4 m;
    engine::instance_model_matrix(&m, ptr<engine::Instance>(in));
    out->x = m.m[12], out->y = m.m[13], out->z = m.m[14], out->w = m.m[15];
    return 1;
}

// @gow2 0008f784  (GOW1 target_collect 0x75210) the level's report for each shape whose bounds touch the hero's
// sphere: its owner instance's (+0x18) handle list (+0xf4) gives the first object handle (else the first 0x40000000
// one); a live object that has a 0x8000 move, +0x16c bit 0x8000 or its listener's (+0x1b0) slot 3 is passed (0xb),
// as is the screen object while the hero is held by it (hero +0x168 0x4000). With an aim point the handle is kept
// (the nearest remembered)
s32 target_collect2() {
    const u32 shape = u32(coll_hit2().shape);
    u8* in = p8(shape ? u32(*ptr<be<u32>>(shape + 0x18)) : 0u);
    const u32 ring = w(in, 0xf4);
    u32 h = 0;
    if (ring) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) {
                h = *ptr<be<u32>>(n + 8);
                break;
            }
        if (h == 0) {
            for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
                if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0x40000000u) {
                    h = *ptr<be<u32>>(n + 8);
                    break;
                }
        }
    }
    if (h == 0) return 0xb;
    u8* obj = nullptr;
    if (!(h & 0xe0000000u)) {
        u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w(e, 0)) == h && (obj = p8(u32(w(e, 8)))) != nullptr) {
            if (actor_moves_8000_2(obj) != 0) return 0xb;
            if (u32(w(obj, 0x16c)) & 0x8000) return 0xb;
            if (u8* l = p8(u32(w(obj, 0x1b0))); l && engine::vcall<u32>(l, 3) != 0) return 0xb;
        }
    }
    u8* hero = p8(u32(w(p8(u32(g_00577968)), 4)));
    if (u32(w(hero, 0x168)) & 0x4000) {
        if (u8* s = screen_obj2(); s && u32(w(s, 4)) == addr_of(obj)) return 0xb;
    }
    engine::Vec4 pt;
    if (handle_aim_point2(h, &pt) == 0) return 0xb;
    const f32 dy = f32(pt.y) - hsf(0x480), dx = f32(pt.x) - hsf(0x47c), dz = f32(pt.z) - hsf(0x484);
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    const s32 n = target_count2();
    if (d < hsf(0x478)) {
        at<be<f32>>(hs8(), 0x478) = d;
        at<be<s32>>(hs8(), 0x474) = n;
    }
    targets2()[n] = h;
    target_count2() = n + 1;
    return 0;
}

// @gow2 00091fbc  (GOW1 target_pick 0x72ff4) the auto-aim pick: the actors within range * 16 of the hero are
// collected (with_ground: the query also takes the 0x100000 shapes); while the stick (joints +0xd8.., strength +0xe4;
// none: the hero's -z axis) is pushed no more than 0.8 the current target is kept when still found, else the actor
// ahead in the stick's direction (more than 0.5 of it, measured across the up axis +0xb8..) scoring the least
// distance / cos^2 is taken (0: none)
be<u32>* target_pick2(f32 range, be<u32>* out, u8* p, u32 cur, s32 with_ground) {
    target_count2() = 0;
    at<be<s32>>(hs8(), 0x474) = -1;
    at<be<f32>>(hs8(), 0x478) = 3.40282347e38f;
    u8* in = p8(u32(w(p8(u32(w(p, 4))), 4)));
    const u8* m = instance_world(in);
    const f32 px = at<be<f32>>(const_cast<u8*>(m), 0x30), py = at<be<f32>>(const_cast<u8*>(m), 0x34),
              pz = at<be<f32>>(const_cast<u8*>(m), 0x38), pw = at<be<f32>>(const_cast<u8*>(m), 0x3c);
    CollQuery2& q = coll_query2();
    q._20 = 0u;
    q._00 = with_ground != 0 ? 0x100003u : 3u;
    q.report = target_collect2;
    q._10[1] = addr_of(in);   // the instance skipped
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = addr_of(p);
    at<be<f32>>(hs8(), 0x47c) = px;
    at<be<f32>>(hs8(), 0x480) = py;
    at<be<f32>>(hs8(), 0x484) = pz;
    at<be<f32>>(hs8(), 0x488) = pw;
    level_touch_bounds2(range * 16.0f, u32(g_006b9ce8), engine::Vec4{px, py, pz, pw});

    u8* js = p8(u32(w(p, 8)));
    u8* hin = p8(u32(w(p8(u32(w(p, 4))), 4)));
    const u8* hm = instance_world(hin);
    const f32 hx = at<be<f32>>(const_cast<u8*>(hm), 0x30), hy = at<be<f32>>(const_cast<u8*>(hm), 0x34),
              hz = at<be<f32>>(const_cast<u8*>(hm), 0x38);
    f32 my = at<be<f32>>(js, 0xdc), mx = at<be<f32>>(js, 0xd8), mz = at<be<f32>>(js, 0xe0);
    const f32 ux = at<be<f32>>(js, 0xb8), uy = at<be<f32>>(js, 0xbc), uz = at<be<f32>>(js, 0xc0);
    f32 strength = at<be<f32>>(js, 0xe4);
    if (std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)) < 1e-12f) {
        const u8* am = instance_world(p8(u32(w(p8(u32(w(p, 4))), 4))));
        strength = -f32(at<be<f32>>(const_cast<u8*>(am), 0x2c));
        mx = -f32(at<be<f32>>(const_cast<u8*>(am), 0x20));
        my = -f32(at<be<f32>>(const_cast<u8*>(am), 0x24));
        mz = -f32(at<be<f32>>(const_cast<u8*>(am), 0x28));
    }
    const s32 count = target_count2();
    s32 found = -1;
    for (s32 i = 0; i < count; ++i)
        if (u32(targets2()[i]) == cur) found = i;
    if (!(strength > 0.8f) && found != -1) {
        *out = u32(targets2()[found]);
        return out;
    }
    f32 best = 3.40282347e38f;
    s32 pick = -1;
    for (s32 i = 0; s32(target_count2()) > i; ++i) {
        engine::Vec4 pt;
        if (handle_aim_point2(targets2()[i], &pt) == 0) continue;
        f32 dy = f32(pt.y) - hy, dx = f32(pt.x) - hx, dz = f32(pt.z) - hz;
        const f32 along = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        dy -= uy * along;
        dx -= ux * along;
        dz -= uz * along;
        const f32 c = std::fmaf(mz, dz, std::fmaf(mx, dx, my * dy)) / dist;
        if (!(c > 0.5f)) continue;
        const f32 score = dist / (c * c);
        if (score < best) {
            best = score;
            pick = i;
        }
    }
    *out = pick != -1 ? u32(targets2()[pick]) : 0u;
    return out;
}

// @gow2 000933b4  (GOW1 aim_dir_across 0x717f8; its file is not in the gow2 build) the direction from `from` to a
// handle's aim point (slot 32, 0) with its part along `up` taken out, normalized (left as is when it has no length;
// w is the plain difference less its part). The PS3 calls through a null actor for a stale handle; callers only pass
// live ones. Checked against the asm (work/gow2/pairs_manual.tsv: the GOW1 body, slot 32).
engine::Vec4* aim_dir_across2(engine::Vec4* out, u8*, u32 h, engine::Vec4 from, engine::Vec4 up) {
    const engine::Vec4 a = aim_point(handle_obj(h), 0);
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

// @gow2 00063da8  an actor's hit volumes (+0x1c0) hold a move with bit 0x10000 (+0x44's +0x5c, or a listed move's
// +0x2b0); 0 without hit volumes. Checked against the asm.
s32 actor_moves_10000_2(u8* a) {
    u8* hv = p8(u32(w(a, 0x1c0)));
    if (!hv) return 0;
    return s32(moves_flag(hv, 0x10000));
}

namespace {
// the first plain handle (top bits clear) on an instance's handle list (+0xf4); 0: none
u32 instance_first_handle(u8* in) {
    const u32 ring = w(in, 0xf4);
    if (!ring) return 0;
    for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
        if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) return *ptr<be<u32>>(n + 8);
    return 0;
}
// the re-aim's state in the hero state block (0x5775b8 + off, off >= 0x46c: hs8): +0x490 the best size, +0x494.. the
// up axis, +0x4a4.. the side axis, +0x4dc the frame of the last re-aim, +0x4e0 its hold timer
be<f32>& hsv(u32 off) { return at<be<f32>>(hs8(), off); }
// a target still worth keeping: alive (+0x170 above 0) and, while the hero state's +0x93 (the last item) is 0x10, its slot 28 0
bool reaim_keepable(u8* o) {
    if (f32(at<be<f32>>(o, 0x170)) <= 0.0f) return false;
    return g_005775b8[0x93] != 0x10 || engine::vcall<s32>(o, 28) == 0;
}
}  // namespace

// @gow2 0008f2f4  (GOW1 combo_target_collect 0x755c4) the combo re-aim's report for each entity in the sphere
// (script_entities_in_sphere2; arg: the handle to leave out): the instance's first plain handle names a live object
// (else the parents' (+0x18) in turn; a parent with no handle ends it). Not the hero, alive (+0x170), its listener's
// (+0x1b0) slot 3 0, no 0x8000 / 0x10000 move, not the screen object while the hero is held by it, with +0x93 0x10 its
// slot 28 0, not `*arg`, out of sight no more than 2 s (+0x194) and its sphere (slot 32's point 1; radius its hit
// volumes' move +0x20 * 0.77, or half of slot 24, x16) in view: it is collected. The biggest (move +0x18) wins, the
// best score (distance / cos^2 of the angle to the side axis, across the up axis) among equals. Checked against the asm.
void combo_target_collect2(u8* instance, void* arg) {
    u32 h = instance_first_handle(instance);
    u8* obj = nullptr;
    if (h != 0 && !(h & 0xe0000000u)) obj = handle_obj(h);
    for (u8* in = p8(u32(w(instance, 0x18))); !obj && in; in = p8(u32(w(in, 0x18)))) {
        h = instance_first_handle(in);
        if (h == 0) return;
        if (!(h & 0xe0000000u)) obj = handle_obj(h);
    }
    if (!obj) return;
    u8* player = p8(u32(w(g_005775b8, 0x3b0)));
    if (u32(w(player, 4)) == addr_of(obj)) return;
    if (f32(at<be<f32>>(obj, 0x170)) <= 0.0f) return;
    if (engine::vcall<s32>(p8(u32(w(obj, 0x1b0))), 3) != 0) return;   // (no null test on the PS3)
    if (actor_moves_8000_2(obj) != 0) return;
    if (actor_moves_10000_2(obj) != 0) return;
    if (u32(w(p8(u32(w(player, 4))), 0x168)) & 0x4000) {
        if (u8* s = screen_obj2(); s && u32(w(s, 4)) == addr_of(obj)) return;
    }
    if (g_005775b8[0x93] == 0x10 && engine::vcall<s32>(obj, 28) != 0) return;
    if (u32(*static_cast<be<u32>*>(arg)) == h) return;
    if (f32(at<be<f32>>(obj, 0x194)) > 2.0f) return;
    const engine::Vec4 a = aim_point(obj, 1);
    u8* hv = p8(u32(w(obj, 0x1c0)));
    const f32 radius = hv ? f32(at<be<f32>>(p8(u32(w(hv, 0x44))), 0x20)) * 0.77f * 16.0f
                          : engine::vcall<f32>(obj, 24) * 0.5f * 16.0f;
    if (sphere_in_view2(engine::Vec4{f32(a.x), f32(a.y), f32(a.z), radius}) == 0) return;
    if (!hv) return;   // (the PS3 reads the size through the null hit volumes here)
    const f32 size = at<be<f32>>(p8(u32(w(hv, 0x44))), 0x18);
    const f32 best = hsv(0x490);
    if (size >= best) {
        f32 dy = f32(a.y) - hsf(0x480), dx = f32(a.x) - hsf(0x47c), dz = f32(a.z) - hsf(0x484);
        const f32 uy = hsf(0x498), ux = hsf(0x494), uz = hsf(0x49c);
        const f32 along = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        dy -= along * uy;
        dx -= along * ux;
        dz -= along * uz;
        f32 c = std::fmaf(dz, hsf(0x4ac), std::fmaf(dx, hsf(0x4a4), dy * hsf(0x4a8))) / dist;
        c = c * c;
        const f32 score = dist / c;
        if (size != best || !(score >= hsf(0x478))) {
            hsv(0x490) = size;
            at<be<s32>>(hs8(), 0x474) = target_count2();
            hsv(0x478) = score;
        }
    }
    const s32 n = target_count2();
    target_count2() = n + 1;
    targets2()[n] = h;
}

// @gow2 00093ac4  (GOW1 player_combo_reaim 0x770a4) the re-aim of a move with flag 0x40000 (range: GBL +0x10). The
// entities within range * 16 of the hero are collected (combo_target_collect2; left out: the hit volumes' +0x4c
// while a move has 0x600000); the forward axis is the hero's facing (its x row) or, with a target, the direction
// across the up axis (joints +0xb8..) toward it; the side axis is up x forward. A fresh re-aim (not the next frame)
// keeps a live target that has not been out of sight more than 2 s (+0x198), is keepable and is not the left-out
// handle, else takes the collect's best. On consecutive frames with the stick (joints +0xe8.., strength +0xf4) under
// 0.8 a target no longer keepable is replaced by the candidate furthest along the side axis. With the stick past
// 0.8 and the hold timer (+0x4e0, 0.25 s) run out, the target moves to the candidate on the stick's side (the one
// most along the stick, its sign across the forward axis) furthest along the side axis, or stays when the current
// one lines up better with the stick. Checked against the asm.
be<u32>* combo_reaim2(f32 range, be<u32>* out, u8* p, u32 cur) {
    target_count2() = 0;
    hsv(0x478) = 3.40282347e38f;
    at<be<s32>>(hs8(), 0x474) = -1;
    hsv(0x490) = 0.0f;
    u8* obj = nullptr;
    if (!(cur & 0xe0000000u)) obj = handle_obj(cur);
    if (!obj) cur = 0;

    u8* js = p8(u32(w(p, 8)));
    const engine::Vec4 up{f32(at<be<f32>>(js, 0xb8)), f32(at<be<f32>>(js, 0xbc)), f32(at<be<f32>>(js, 0xc0)),
                          f32(at<be<f32>>(js, 0xc4))};
    const engine::Vec4 stick{f32(at<be<f32>>(js, 0xe8)), f32(at<be<f32>>(js, 0xec)), f32(at<be<f32>>(js, 0xf0)), 0.0f};
    const f32 strength = at<be<f32>>(js, 0xf4);
    auto dot3 = [](const engine::Vec4& a, const engine::Vec4& b) {
        return std::fmaf(f32(a.z), f32(b.z), std::fmaf(f32(a.x), f32(b.x), f32(a.y) * f32(b.y)));
    };
    auto hero_pos = [] { return engine::Vec4{hsf(0x47c), hsf(0x480), hsf(0x484), hsf(0x488)}; };
    auto dir = [&](u32 h) {
        engine::Vec4 v;
        aim_dir_across2(&v, p, h, hero_pos(), up);
        return v;
    };

    // the forward axis
    f32 fx, fy, fz;
    if (cur == 0) {
        const u8* m = instance_world(p8(u32(w(p8(u32(w(p, 4))), 4))));
        fx = at<be<f32>>(const_cast<u8*>(m), 0), fy = at<be<f32>>(const_cast<u8*>(m), 4),
        fz = at<be<f32>>(const_cast<u8*>(m), 8);
    } else {
        const engine::Vec4 v = dir(cur);
        const f32 cy = std::fmaf(f32(up.x), f32(v.z), -(f32(up.z) * f32(v.x)));
        const f32 cx = std::fmaf(f32(up.z), f32(v.y), -(f32(up.y) * f32(v.z)));
        const f32 cz = std::fmaf(f32(up.y), f32(v.x), -(f32(up.x) * f32(v.y)));
        const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
        fx = cx, fy = cy, fz = cz;
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            fx = cx * inv, fy = cy * inv, fz = cz * inv;
        }
    }
    const engine::Vec4 fwd{fx, fy, fz, 0.0f};
    // the side axis: up x forward
    engine::Vec4 side;
    {
        const f32 sy = std::fmaf(fx, f32(up.z), -(fz * f32(up.x)));
        const f32 sx = std::fmaf(fz, f32(up.y), -(fy * f32(up.z)));
        const f32 sz = std::fmaf(fy, f32(up.x), -(fx * f32(up.y)));
        const f32 len = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
        side = engine::Vec4{sx, sy, sz, 0.0f};
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            side = engine::Vec4{sx * inv, sy * inv, sz * inv, 0.0f};
        }
    }

    // the handle left out: the hit volumes' +0x4c while one of their moves has 0x600000
    u8* hv = p8(u32(w(p8(u32(w(p, 4))), 0x1c0)));
    moves_catch_up(hv);
    be<u32> skip = moves_flag(hv, 0x600000u) != 0 ? u32(w(hv, 0x4c)) : 0u;

    // collect the candidates
    const u8* m = instance_world(p8(u32(w(p8(u32(w(p, 4))), 4))));
    const engine::Vec4 pos{f32(at<be<f32>>(const_cast<u8*>(m), 0x30)), f32(at<be<f32>>(const_cast<u8*>(m), 0x34)),
                           f32(at<be<f32>>(const_cast<u8*>(m), 0x38)), f32(at<be<f32>>(const_cast<u8*>(m), 0x3c))};
    hsv(0x488) = pos.w;
    hsv(0x47c) = pos.x;
    hsv(0x480) = pos.y;
    hsv(0x484) = pos.z;
    hsv(0x4a4) = side.x;
    hsv(0x4a8) = side.y;
    hsv(0x4ac) = side.z;
    w(hs8(), 0x4b0) = 0u;
    hsv(0x494) = up.x;
    hsv(0x498) = up.y;
    hsv(0x49c) = up.z;
    hsv(0x4a0) = up.w;
    script_entities_in_sphere2(engine::Vec4{pos.x, pos.y, pos.z, range * 16.0f}, combo_target_collect2, &skip);

    const u32 frame = u32(render::g_video.frame);
    u32 pick = cur;
    if (frame - 1 != u32(w(hs8(), 0x4dc))) {
        // a fresh re-aim
        hsv(0x4e0) = 0.25f;
        const bool keep = obj && !(f32(at<be<f32>>(obj, 0x198)) > 2.0f) && reaim_keepable(obj) && u32(skip) != cur;
        if (!keep) {
            const s32 bi = at<be<s32>>(hs8(), 0x474);
            pick = bi == -1 ? 0u : u32(targets2()[bi]);
        }
    } else if (!(strength >= 0.8f)) {
        // the next frame, the stick nearly still: a target no longer keepable is replaced by the candidate
        // furthest along the side axis
        if (!(obj && reaim_keepable(obj))) {
            pick = 0;
            f32 best = -1.0f;
            for (s32 i = 0; s32(target_count2()) > i; ++i) {
                const f32 d = dot3(side, dir(targets2()[i]));
                if (d > best) {
                    best = d;
                    pick = targets2()[i];
                }
            }
        }
    }

    // the hold timer runs down (0 at the least); the stick held under 0.8 clears it
    const f32 t = f32(hsv(0x4e0)) - f32(g_0056baec);
    w(hs8(), 0x4dc) = u32(render::g_video.frame);
    hsv(0x4e0) = t;
    if (t < 0.0f) hsv(0x4e0) = 0.0f;
    if (!(strength >= 0.8f)) hsv(0x4e0) = 0.0f;
    if (strength <= 0.8f || f32(hsv(0x4e0)) != 0.0f) {
        *out = pick;
        return out;
    }

    // the stick pushed past 0.8: the candidate most along it gives the side to look at (its sign across the
    // forward axis)
    engine::Vec4 aim = stick;
    f32 sign = 0.0f;
    u32 next = 0;
    if (s32(target_count2()) > 0) {
        f32 best = -1.0f;
        for (s32 i = 0; s32(target_count2()) > i; ++i) {
            const engine::Vec4 v = dir(targets2()[i]);
            const f32 d = dot3(stick, v);
            if (d > best) {
                best = d;
                aim = engine::Vec4{f32(v.x), f32(v.y), f32(v.z), 0.0f};
                sign = dot3(fwd, v);
            }
        }
        // the furthest along the side axis of the others on that side
        best = -1.0f;
        for (s32 i = 0; s32(target_count2()) > i; ++i) {
            const u32 h = targets2()[i];
            if (h == pick) continue;
            const engine::Vec4 v = dir(h);
            if (!(dot3(fwd, v) * sign >= 0.0f)) continue;
            const f32 d = dot3(side, v);
            if (!(best >= d)) {
                best = d;
                next = h;
            }
        }
    }
    if (next == 0) {
        if (pick == 0) {
            hsv(0x4e0) = 0.25f;
            *out = 0u;
            return out;
        }
        // (the PS3 computes the current target's direction once more here and drops it)
        next = pick;
        (void)dir(pick);
    }
    if (pick != 0) {
        // the current target stays when it lines up with the stick's pick better
        const f32 cur_d = dot3(aim, dir(pick));
        if (!(dot3(aim, dir(next)) >= cur_d)) next = pick;
    }
    hsv(0x4e0) = 0.25f;
    *out = next;
    return out;
}

s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
u32 grapple_point_active2(u32 pt);   // 0x10f5c0 (game_systems2.cpp)
void grapple_marker_off2(u32 pt);    // 0x10fcf4
void grapple_marker_on2(u32 pt);     // 0x10faa8

// @gow2 0009575c  (GOW1 player_targets' tail) the lock-on marker (+0x44) for the hit volumes' target (+0x48): the
// moves caught up first; with a live target, a move flag 0x40000 and the hero not held by the screen object, the
// marker is put on the target (its instance's place, x / z from the joint its current move names at +0x1c of the
// target's +0x44, when there is one), scaled and lifted by that move's +0x20 / +0x24 (* 16 along the target's up),
// its model part (child slot 15) drawn and tinted (GBL +0x80 the first time, then +0x70; +0x48 set) and shown
// (slot 6); otherwise a shown marker is hidden (slot 8)
void player_lock_marker2(u8* p) {
    u8* hv = p8(u32(w(p8(u32(w(p, 4))), 0x1c0)));
    u8* target = handle_obj(w(hv, 0x48));
    moves_catch_up(hv);
    u8* mk = p8(u32(w(p, 0x44)));
    auto* mhdr = reinterpret_cast<engine::ObjHdr*>(mk);
    if (moves_flag(hv, 0x40000) == 0 || !target || (u32(w(p8(u32(w(p, 4))), 0x168)) & 0x4000)) {
        if (!(u32(at<be<u16>>(mk, 4)) & 4)) return;
        engine::vcall<void>(engine::obj_class_of(mhdr), 8, mk);
        return;
    }
    u8* tin = p8(u32(w(target, 4)));
    u8* m = tin + 0x20;
    if (s16(at<be<u16>>(tin, 0x60)) != -1) {
        if (u64(at<be<u64>>(tin, 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(tin), engine::g_xform_stamp);
        m = tin + 0x70;
    }
    const f32 tx = at<be<f32>>(m, 0x30), ty = at<be<f32>>(m, 0x34), tz = at<be<f32>>(m, 0x38), tw = at<be<f32>>(m, 0x3c);
    f32 s, o, x, y, z, wv;
    if (u8* thv = p8(u32(w(target, 0x1c0)))) {
        u8* mv = p8(u32(w(thv, 0x44)));
        f32 px = tx, pz = tz;
        const u32 rel = w(mv, 0x1c);
        const char* name = rel ? ptr<const char>(addr_of(mv) + 0x1c + rel) : nullptr;   // (self-relative)
        if (name && name[0] != 0) {
            auto* model = ptr<engine::Model>(u32(w(tin, 0xfc)));
            const s32 j = model_find_joint2(model, engine::name_hash(name, 0));
            if (j != -1) {
                u8* md = reinterpret_cast<u8*>(model);
                if (u64(at<be<u64>>(md, 0x40)) == u64(engine::g_xform_stamp)) {
                    u8* jm = p8(u32(w(md, 0x54)) + u32(j) * 0x40);
                    px = at<be<f32>>(jm, 0x30);
                    pz = at<be<f32>>(jm, 0x38);
                } else {
                    engine::Mat4 jw;
                    engine::model_joint_world(&jw, model, j);
                    px = f32(jw.m[12]);
                    pz = f32(jw.m[14]);
                }
            }
        }
        s = at<be<f32>>(mv, 0x20);
        const f32 lift = f32(at<be<f32>>(mv, 0x24)) * 16.0f;
        o = s * 0.0f;
        wv = std::fmaf(lift, at<be<f32>>(m, 0x1c), tw);
        y = std::fmaf(lift, at<be<f32>>(m, 0x14), ty);
        x = std::fmaf(lift, at<be<f32>>(m, 0x10), px);
        z = std::fmaf(lift, at<be<f32>>(m, 0x18), pz);
    } else {
        s = 1.0f, o = 0.0f, x = tx, y = ty, z = tz, wv = tw;
    }
    auto* lm = reinterpret_cast<be<f32>*>(mk + 0x20);
    lm[0] = s, lm[1] = o, lm[2] = o, lm[3] = 0.0f;
    lm[4] = o, lm[5] = s, lm[6] = o, lm[7] = 0.0f;
    lm[8] = o, lm[9] = o, lm[10] = s, lm[11] = 0.0f;
    lm[12] = x, lm[13] = y, lm[14] = z, lm[15] = wv;
    engine::node_touch(reinterpret_cast<engine::Node*>(mk));
    // the marker's model part (its class 15 child; the part's node sits at +0x14): drawn, tinted
    const u32 e = w(mk, 0xb8 + u32(g_007eec74[15]) * 4);
    u8* r = p8(e ? e - 0x14 : 0u);
    at<be<u64>>(r, 0xc0) = u64(at<be<u64>>(r, 0xc0)) | 0x1000u;
    at<be<u64>>(r, 0xc8) = u64(at<be<u64>>(r, 0xc8)) & ~u64(0x1000);
    const u8* col = p8(u32(g_00576790) + (u32(w(p, 0x48)) != 0 ? 0x70u : 0x80u));
    at<be<f32>>(r, 0xb0) = f32(*reinterpret_cast<const be<f32>*>(col));
    at<be<f32>>(r, 0xb4) = f32(*reinterpret_cast<const be<f32>*>(col + 4));
    at<be<f32>>(r, 0xb8) = f32(*reinterpret_cast<const be<f32>*>(col + 8));
    w(p, 0x48) = 1u;
    if (u32(at<be<u16>>(mk, 4)) & 4) return;
    engine::vcall<void>(engine::obj_class_of(mhdr), 6, mk);
}

engine::Mat4* grapple_point_matrix2(engine::Mat4* out, u32 pt);   // 0x10f45c (game_systems2.cpp)

// @gow2 000935a0  the grapple point the hero would take: of every point (list 0x58d7ec) that is on (+0x10 bit 1),
// the spot reach (hero +0x3ac's +0x20c, * 16) up its joint from it, within the point's reach (+8's +0x24 * 16) of
// the hero's eyes (height * 0.7 * 16 up) and inside its view cone (+8's +0x28 degrees, facing its -z): the one most
// along the stick (or, pushed no more than 0.8, the hero's facing: up x side) across the up axis, with a clear line
// (level_hit_segment2). 0: none
u32 grapple_point_pick2(u8* p) {
    u8* cr = p8(u32(w(p, 4)));
    u8* js = p8(u32(w(p, 8)));
    const f32 ux = at<be<f32>>(js, 0xb8), uy = at<be<f32>>(js, 0xbc), uz = at<be<f32>>(js, 0xc0);
    const f32 mx = at<be<f32>>(js, 0xd8), my = at<be<f32>>(js, 0xdc), mz = at<be<f32>>(js, 0xe0);
    const f32 strength = at<be<f32>>(js, 0xe4);
    auto world = [](u8* in) -> u8* {
        if (s16(at<be<u16>>(in, 0x60)) == -1) return in + 0x20;
        if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
        return in + 0x70;
    };
    u8* m0 = world(p8(u32(w(cr, 4))));
    const f32 r0x = at<be<f32>>(m0, 0), r0z = at<be<f32>>(m0, 8), r0y = at<be<f32>>(m0, 4);
    u8* m = world(p8(u32(w(cr, 4))));
    const f32 hx = at<be<f32>>(m, 0x30), hw = at<be<f32>>(m, 0x3c), hz = at<be<f32>>(m, 0x38), hy = at<be<f32>>(m, 0x34);
    const f32 height = engine::vcall<f32>(cr, 24) * 0.7f;
    const f32 ew = hw + 0.0f, ex = hx + 0.0f, ez = hz + 0.0f;
    const f32 ey = std::fmaf(height, 16.0f, hy);
    // the facing: up x the hero's side axis, unit
    f32 fx = std::fmaf(uy, r0z, -(uz * r0y)), fy = std::fmaf(uz, r0x, -(ux * r0z)), fz = std::fmaf(ux, r0y, -(uy * r0x));
    const f32 fl = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
    if (fl != 0.0f) {
        const f32 k = 1.0f / fl;
        fz *= k, fx *= k, fy *= k;
    }
    if (strength > 0.8f) fz = mz, fy = my, fx = mx;
    f32 best = -3.40282347e38f;
    u32 pick = 0;
    const u32 head = addr_of(g_0058d7ec);
    for (u32 n = w(p8(head), 0); n != head;) {
        const f32 reach = f32(at<be<f32>>(p8(u32(w(cr, 0x3ac))), 0x20c)) * 16.0f;
        const u32 pt = w(p8(n), 8);
        const u32 next = w(p8(n), 0);
        engine::Mat4 a, b;
        grapple_point_matrix2(&a, pt);
        grapple_point_matrix2(&b, pt);
        const f32 py = std::fmaf(reach, f32(b.m[5]), f32(a.m[13]));
        const f32 px = std::fmaf(reach, f32(b.m[4]), f32(a.m[12]));
        const f32 pz = std::fmaf(reach, f32(b.m[6]), f32(a.m[14]));
        const f32 pw = std::fmaf(reach, f32(b.m[7]), f32(a.m[15]));
        const f32 dy = py - ey, dx = px - ex, dz = pz - ez;
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        n = next;
        if (!(w(p8(pt), 0x10) & 1u)) continue;
        u8* def = p8(u32(w(p8(pt), 8)));
        if (!(f32(at<be<f32>>(def, 0x24)) * 16.0f > dist)) continue;
        const f32 cone = math::sin_cos(f32(at<be<f32>>(def, 0x28)) * 0.5f / 180.0f * 3.14159274f, 1);
        engine::Mat4 c;
        grapple_point_matrix2(&c, pt);
        const f32 facing = std::fmaf(dz / dist, -f32(c.m[10]), std::fmaf(dy / dist, -f32(c.m[9]), -(f32(c.m[8]) * (dx / dist))));
        if (!(facing > cone)) continue;
        const f32 along = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
        f32 qy = dy - along * uy, qx = dx - along * ux, qz = dz - along * uz;
        const f32 ql = std::sqrt(std::fmaf(qz, qz, std::fmaf(qx, qx, qy * qy)));
        if (ql != 0.0f) {
            const f32 k = 1.0f / ql;
            qy *= k, qz *= k, qx *= k;
        }
        const f32 score = std::fmaf(fz, qz, std::fmaf(fx, qx, fy * qy));
        if (!(best <= score)) continue;
        CollQuery2& q = coll_query2();
        q._00 = 0xfe14e008u;
        q.mask = 0x4d330040u;
        q.flags = 2u;
        q.report = nullptr;
        q._10[0] = 0u;
        q._10[1] = 0u;
        q._10[2] = 0u;
        q.data = 0u;
        q._20 = 0u;
        if (level_hit_segment2(u32(g_006b9ce8), engine::Vec4{ex, ey, ez, ew}, engine::Vec4{px, py, pz, pw}) != 0) continue;
        pick = pt;
        best = score;
    }
    return pick;
}

// @gow2 00095d44  (GOW1 player_targets 0x797cc) the hero's targets: not while the camera turn is held or mode bit 8.
// The hero's eyes (instance position, height (slot 24) * 0.7 * 16 up) look at the actors of the two lists
// (0x576ae8 with both timers, 0x577abc skipping the actor's instance). Then the hit volumes' target (+0x48): lost
// when its actor has a 0x8000 move (only out of mode 0x20000), its +0x16c has 0x8000 or its +0x1b0 slot 3 says so.
// With a move of flag 0x20000 a live target is kept; else (lost: cleared, aim from handle 0) it is picked again:
// held by the screen object (hero +0x168 0x4000) 0x11ffbc, else the auto-aim (0x91fbc with GBL +0xc, or 0x93ac4
// with GBL +0x10 when a move has 0x40000); the screen object itself (+0x38) is never a target. Then 0x9575c, and
// the lock-on marker (0x935a0's object, hero +0x3bc's +4) moved unless the hero's +0x168 has 0x8000.
void player_targets2(u8* p) {
    if (u32(g_00576758) != 0) return;
    if (u32(g_00577658) & 8) return;
    u8* hero = p8(u32(w(p8(u32(g_00577968)), 4)));
    auto* node = ptr<engine::WorldNode>(u32(w(hero, 4)));
    u8* m = reinterpret_cast<u8*>(node) + 0x20;
    if (s16(at<be<u16>>(node, 0x60)) != -1) {
        if (u64(at<be<u64>>(node, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
        m = reinterpret_cast<u8*>(node) + 0x70;
    }
    const f32 ew = at<be<f32>>(m, 0x3c), ex = at<be<f32>>(m, 0x30), ez = at<be<f32>>(m, 0x38), ey = at<be<f32>>(m, 0x34);
    const f32 height = engine::vcall<f32>(hero, 24);
    const engine::Vec4 eye{ex + 0.0f, height * 0.7f * 16.0f + ey, ez + 0.0f, ew + 0.0f};
    list_looks(g_00576ae8, eye, true, false);
    list_looks(g_00577abc, eye, false, true);

    u8* hv = p8(u32(w(p8(u32(w(p, 4))), 0x1c0)));
    u32 lost = 0;
    if (u8* o = handle_obj(w(hv, 0x48))) {
        if (actor_moves_8000_2(o) != 0) lost = ((u32(g_00577658) ^ 0x20000u) >> 17) & 1u;
        lost |= u32(w(o, 0x16c)) & 0x8000u;
        if (u8* b = p8(u32(w(o, 0x1b0)))) lost |= engine::vcall<u32>(b, 3);
    }
    moves_catch_up(hv);
    const u32 keep = moves_flag(hv, 0x20000);
    if (!(keep != 0 && lost == 0)) {
        if (lost != 0) {
            w(hv, 0x48) = 0u;
            u8* t = p8(u32(g_00577518));
            if (u32(w(t, 8)) == 0 && u32(w(t, 0x10)) != 0) target_aim_set(hv, p8(u32(w(t, 0x10))));
        }
        be<u32> cur;
        if (u32(w(hero, 0x168)) & 0x4000) {
            screen_target2(&cur, w(hv, 0x48));
        } else {
            moves_catch_up(hv);
            u8* glob = p8(u32(g_00576790));
            if (moves_flag(hv, 0x40000) == 0) target_pick2(at<be<f32>>(glob, 0xc), &cur, p, w(hv, 0x48), 1);
            else combo_reaim2(at<be<f32>>(glob, 0x10), &cur, p, w(hv, 0x48));
        }
        u32 h = cur;
        u8* s = screen_obj2();
        const u32 self = s ? addr_of(s) + 0x38 : 0u;
        u32 found = 0;
        if (!(h & 0xe0000000u)) {
            u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
            if (u32(w(e, 0)) == h) found = w(e, 8);
        }
        if (found == self) h = 0;
        w(hv, 0x48) = h;
        if (u8* o = handle_obj(h)) target_aim_set(hv, o);
    }
    player_lock_marker2(p);
    const u32 mark = grapple_point_pick2(p);
    u8* mk = p8(u32(w(hero, 0x3bc)));
    const u32 old = w(mk, 4);
    if (!(u32(w(hero, 0x168)) & 0x8000) && mark != old) {
        // (b199 test aid GOWC_GRAPLOG=1: the grapple point the marker moves to)
        if (static const bool graplog = std::getenv("GOWC_GRAPLOG") != nullptr; graplog)
            std::fprintf(stderr, "[grap] mark %08x old %08x\n", mark, old);
        if (old && grapple_point_active2(old)) grapple_marker_off2(old);
        if (mark) grapple_marker_on2(mark);
        w(mk, 4) = mark;
    }
}

}  // namespace gowc::game

// ---- the hero's commands

extern "C" {
extern gowc::be<gowc::s32> g_00577de8;     // the game flow's state (GOW1 0x53b080)
extern gowc::u8 g_005775b8[0x3b4];          // the hero state (hero_stats2.cpp)
extern gowc::be<gowc::u32> g_00576730;     // a tweak block (+4: hint 2 off)
extern gowc::be<gowc::u32> g_005761f4;     // the game object (+0x1f9c the prompt shown)
extern gowc::be<gowc::u32> g_00576768;
extern gowc::be<gowc::u32> g_00577cd4;
extern gowc::u8 g_0058d7ec[];              // a list head (non-empty: the 0x4000 command can start)
}

namespace gowc::game {
void prompt_queue_add2(const void* req);           // 0xb3f0c (game_flow2.cpp)
u32 story_flag_test2(void*, u32 bit);              // 0x89e88 (trophy_watch2.cpp)
void story_flag_set2(void*, u32 bit);              // 0x89e9c (trophy_watch2.cpp)
s32 game_msg_lookup2(s32 id, be<u32>* first, be<u32>* kind);   // 0x30274 (game_object2.cpp)

namespace {
u8* hs() { return g_005775b8; }
// the hit volumes' moves (+0xa8) all lack bit 8 of their data's (+0x6c) byte 4: the repeat count is set to 2
void repeat_when_free(u8* hv, be<u32>& count) {
    u8* head = hv + 0xa8;
    u8* n = p8(u32(w(head, 0)));
    if (n == head) return;
    u32 b = 8;
    for (; n != head; n = p8(u32(w(n, 0)))) b &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
    if (b == 0) count = 2u;
}
}  // namespace

// @gow2 000b40a4  (GOW1 prompt_queue_show) message `id` queued as a prompt unless it is the one shown (game
// +0x1f9c); kind 7 is shown as kind 0 with 0x577cd4 taken from 0x576768
void prompt_queue_show2(s32 id, f32 t, u32, s32 kind) {
    if (s32(w(p8(u32(g_005761f4)), 0x1f9c)) == id) return;
    if (kind == 7) {
        g_00577cd4 = u32(g_00576768);
        kind = 0;
    }
    u8 q[0x20] = {};
    w(q, 0) = u32(id);
    w(q, 4) = 0xffffffffu;
    w(q, 0xc) = u32(kind);
    w(q, 8) = 0xffffffffu;
    at<be<f32>>(q, 0x18) = t;
    prompt_queue_add2(q);
}

// @gow2 0008a91c  (GOW1 player_hint 0x72670) tutorial hint `n` (message 500 + n) once: GOW2 keeps the shown hints
// in the story flags; hint 1 waits for its third call (hero state +0x98), hint 19 for its eighth (+0x99), hint 2
// is off while the tweak block's +4 is set
void player_hint2(void* p, u32 n) {
    if (story_flag_test2(p, n)) return;
    if (n == 1) {
        hs()[0x98] = u8(hs()[0x98] + 1);
        if (hs()[0x98] <= 2) return;
    } else if (n == 0x13) {
        hs()[0x99] = u8(hs()[0x99] + 1);
        if (hs()[0x99] <= 7) return;
    } else if (n == 2) {
        if (u32(w(p8(u32(g_00576730)), 4)) != 0) return;
    }
    story_flag_set2(p, n);
    const s32 id = s32(n + 500);
    if (game_msg_lookup2(id, nullptr, nullptr) > 0) prompt_queue_show2(id, 0.0f, 0, 0);
}

// @gow2 0008aa10  (GOW1 player_commands 0x73a8c) the pad's buttons (+8: held +0x18, last +0x20) into the hero's
// commands (the creature's slot 12 block +0x38, kept masked to 0xfffe1200), only in play (flow 0xb) and without
// hero state bit 8. With the camera turn held only the 0x1000 press counts (0x80). Hanging/climbing (+0x168
// 0x380): hint 6 and the climb bits. 0x1000: 0x100 held, 0x80 pressed (repeat in hero state +0x3a8 while the moves
// are busy); 0x8 press: 0x4000 (repeat +0x34) when the list 0x58d7ec has something and the hero can (+0x168 1 /
// 0x104c, no +0x3ac, 0x40 not held); in a swim (+0x16c 4) hints 0 / 3 and the dive bit (4 -> 0x400); else the
// light attack (1, or 0x4000 while +0x168 has 0x800 / 0x400 without +0x16c 0x10; repeat +0x30), 2: 0x2000 / 0x10000
void player_commands2(u8* p) {
    if (s32(g_00577de8) != 0xb) return;
    if (u32(w(hs(), 0xa0)) & 8) return;
    u8* c = p8(u32(w(p, 4)));
    u8* mi = engine::vcall<u8*>(c, 12);
    be<u32>& cmd = w(mi, 0x38);
    cmd = u32(cmd) & 0xfffe1200u;
    u8* pad = p8(u32(w(p, 8)));
    auto held = [pad] { return u64(at<be<u64>>(pad, 0x18)); };
    auto pressed = [pad] { return u64(at<be<u64>>(pad, 0x18)) & ~u64(at<be<u64>>(pad, 0x20)); };
    auto set = [&cmd](u32 b) { cmd = u32(cmd) | b; };
    if (u32(g_00576758) != 0) {
        if (pressed() & 0x1000) set(0x80);
        return;
    }
    const f32 f = at<be<f32>>(c, 0x328);
    if (f > 0.0f && f < 8.0f && f > 0.7f && f < 0.8f) player_hint2(p, 10);
    if (u32(w(c, 0x168)) & 0x380) {
        player_hint2(p, 6);
        if (held() & 0x100) set(0x40);
        if ((held() & 0x200) || (held() & 0x400)) set(0x20);
        if ((u32(w(c, 0x168)) & 0x200) && (held() & 0x80)) set(0x800);
    }
    if (held() & 0x1000) set(0x100);
    u8* hv = p8(u32(w(c, 0x1c0)));
    if (pressed() & 0x1000) {
        repeat_when_free(hv, w(hs(), 0x3a8));
        set(0x80);
    } else if (const u32 n = w(hs(), 0x3a8); n != 0) {
        if (!(u32(w(c, 0x16c)) & 4)) set(0x80);
        w(hs(), 0x3a8) = n - 1;
    }
    const u32 st = w(c, 0x168);
    if (u32(w(hs(), 0x3ac)) == 0 && !(held() & 0x40) && (pressed() & 8) && ((st & 1) || (st & 0x104c)) &&
        u32(w(g_0058d7ec, 0)) != addr_of(g_0058d7ec)) {
        w(mi, 0x34) = 2u;
        set(0x4000);
    } else if (const u32 n = w(mi, 0x34); n != 0) {
        if (!(u32(w(c, 0x168)) & 0x8000)) set(0x4000);
        w(mi, 0x34) = n - 1;
    }
    if ((u32(w(c, 0x168)) & 0x8000) && (held() & 8)) set(0x10);
    if (pressed() & 0x4000) set(0x8000);
    const u32 st2 = w(c, 0x16c);
    if (st2 & 4) {
        const u32 sw = w(c, 0x190);
        if (sw & 2) player_hint2(p, 0);
        else if (sw == 1) player_hint2(p, 3);
        if (held() & 4) set(0x400);
        return;
    }
    const u32 st3 = w(c, 0x168);
    const bool alt = (st3 & 0x800) || ((st3 & 0x400) && !(st2 & 0x10));
    if (pressed() & (alt ? 0x4000u : 1u)) {
        repeat_when_free(hv, w(mi, 0x30));
        set(1);
    } else if (const u32 n = w(mi, 0x30); n != 0) {
        if (!(st3 & 4)) set(1);
        w(mi, 0x30) = n - 1;
    }
    if (pressed() & 2) set(0x2000);
    if (held() & 2) set(0x10000);
}

}  // namespace gowc::game

// ---- stick shake, low health

extern "C" {
extern gowc::be<gowc::u16> g_005434a0;     // the difficulty (an index into its rows)
extern gowc::be<gowc::f32> g_0056baec;     // the frame's step in seconds
}
namespace gowc::engine {
void* find_named(const char* name);                // 0x2b27b4 (class_loader.cpp)
void c26_obj_play2(void* emitter, u32 sound);      // 0x2a3f68 (c26_server2.cpp)
void emitter_set_98(u8* e, s32 v);                 // 0x2a3674 (sound_set.cpp)
}  // namespace gowc::engine

namespace gowc::game {

// @gow2 00089644  (GOW1 player_stick_shake 0x7222c) the stick-shake meter (+0x18): the left stick's (pad +4: +0x38
// / +0x3c, last kept at +0x1c / +0x20) travel, weighted ((1 - |s|) * 0.6 + 1) * 0.2; it drains by GBL +0x30 times
// the difficulty row's (GBL +0xc4, 0x38 a row) +0x20 a second, and stays at 0 or above
void player_stick_shake2(u8* p) {
    if (u32(g_00576758) != 0) return;
    if (u32(w(hs(), 0xa0)) & 8) return;
    u8* pad = p8(u32(w(p8(u32(w(p, 8))), 4)));
    const f32 sx = at<be<f32>>(pad, 0x38), sy = at<be<f32>>(pad, 0x3c);
    const f32 dx = sx - f32(at<be<f32>>(p, 0x1c)), dy = sy - f32(at<be<f32>>(p, 0x20));
    at<be<f32>>(p, 0x1c) = sx;
    at<be<f32>>(p, 0x20) = sy;
    const f32 r = std::sqrt(std::fmaf(sx, sx, sy * sy));
    const f32 k = std::fmaf(1.0f - r, 0.6f, 1.0f) * 0.2f;
    f32 m = std::fmaf(k, std::sqrt(std::fmaf(dx, dx, dy * dy)), f32(at<be<f32>>(p, 0x18)));
    at<be<f32>>(p, 0x18) = m;
    u8* glob = p8(u32(g_00576790));
    const u32 tab_at = addr_of(glob) + 0xc4;
    const u32 off = *ptr<be<u32>>(tab_at);
    const u32 tab = off ? u32(s32(off) >> 12) + tab_at : 0u;
    u8* row = p8(tab + u32(s32(s16(u16(g_005434a0))) * 0x38));
    m = m - f32(at<be<f32>>(glob, 0x30)) * f32(at<be<f32>>(row, 0x20)) * f32(g_0056baec);
    at<be<f32>>(p, 0x18) = m;
    if (m < 0.0f) at<be<f32>>(p, 0x18) = 0.0f;
}

// @gow2 0008b31c  (GOW1 player_low_health 0x72a74) the low-health heartbeat (in flow 0xe, or without the camera turn
// held and hero state bit 8): the dead time (+0x40) counts while the health (creature +0x170) is 0 (else it is 0);
// below GBL +0x54 the beat's wait (+0x3c) runs down, then "SND_LOWHEALTH" plays on the sound node (+0x38): the
// period from GBL +0x60 towards +0x58 and the volume from 1024 towards +0x5c as health falls; once dead the beat
// slows from +0x60 to +0x64 over GBL +0x68 seconds and then stops
void player_low_health2(u8* p) {
    if (s32(g_00577de8) != 0xe) {
        if (u32(g_00576758) != 0) return;
        if (u32(w(hs(), 0xa0)) & 8) return;
    }
    const f32 hp = at<be<f32>>(p8(u32(w(p, 4))), 0x170);
    const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
    at<be<f32>>(p, 0x40) = hp == 0.0f ? step + f32(at<be<f32>>(p, 0x40)) : 0.0f;
    u8* glob = p8(u32(g_00576790));
    const f32 thr = at<be<f32>>(glob, 0x54);
    if (!(hp < thr)) {
        w(p, 0x3c) = 0u;
        return;
    }
    const f32 wait = f32(at<be<f32>>(p, 0x3c)) - step;
    at<be<f32>>(p, 0x3c) = wait;
    if (!(wait <= 0.0f)) return;
    f32 period, volume;
    const f32 slow = at<be<f32>>(glob, 0x60);
    if (hp == 0.0f) {
        const f32 r = f32(at<be<f32>>(p, 0x40)) / f32(at<be<f32>>(glob, 0x68));
        if (r > 1.0f) return;
        period = slow - r * (slow - f32(at<be<f32>>(glob, 0x64)));
        volume = 1024.0f;
    } else {
        f32 r = hp / thr;
        if (r < 0.0f) r = 0.0f;
        period = slow - r * (slow - f32(at<be<f32>>(glob, 0x58)));
        volume = 1024.0f - r * (1024.0f - f32(at<be<f32>>(glob, 0x5c)));
    }
    at<be<f32>>(p, 0x3c) = 1.0f / period;
    void* snd = engine::find_named("SND_LOWHEALTH");
    if (!snd) return;
    engine::c26_obj_play2(p8(u32(w(p, 0x38))), addr_of(snd));
    engine::emitter_set_98(p8(u32(w(p, 0x38))), s32(volume));
}

// @gow2 0008bcb8  the player's time bar step (r3 passed on, unused)
void player_step_1136d8_2(u8*) { fates_bar_frame2(); }

// @gow2 000ce16c  statistic `which` (0x58b934, words) raised to `v` (unsigned) when that is more
void stat_raise2(u32 which, u32 v) {
    auto& s = *reinterpret_cast<be<u32>*>(g_0058b934 + 4 * which);
    if (u32(s) >= v) return;
    s = v;
}

// @gow2 0008fd58  (GOW1 player_hit_counter 0x72c20) the hit counter: not while the control turn is held (0x576758),
// with the hero state's bit 8 or while the hero is dead (+0x170). The hits (+0x28, a float) go to statistic 0xb; the
// time since the last (+0x30) runs unless a hit came (hero state bit 2, cleared); past GBL +0x1c (times +0xd0 with
// 0x576784) the run ends. Every threshold of GBL's table (+0xdc: count in the low 12 bits, the hit counts (ints) at
// its self-relative list; +0xd8 the rewards, self-relative entries) passed gives its reward; the HUD shows the count
// (or the orbs given, +0x184 / +0x188) from 2 hits on or when it went down; 500 hits unlock trophy 0x11
void player_hit_counter2(u8* p) {
    if (u32(g_00576758) != 0) return;
    u8* hs = g_005775b8;
    if (u32(w(hs, 0xa0)) & 8) return;
    if (f32(at<be<f32>>(p8(u32(w(p, 4))), 0x170)) <= 0.0f) return;
    {
        const f32 h = at<be<f32>>(p, 0x28);
        stat_raise2(0xb, u32(s32(h)));
    }
    if (!(u32(w(hs, 0xa0)) & 2)) at<be<f32>>(p, 0x30) = f32(at<be<f32>>(p, 0x30)) + f32(g_0056bafc[0]) * f32(g_0056baf0);
    w(hs, 0xa0) = u32(w(hs, 0xa0)) & ~2u;
    u8* glob = p8(u32(g_00576790));
    f32 timeout = at<be<f32>>(glob, 0x1c);
    if (u32(g_00576784) != 0) timeout = timeout * f32(at<be<f32>>(glob, 0xd0));
    f32 n;
    if (f32(at<be<f32>>(p, 0x30)) >= timeout) {
        n = 0.0f;
        at<be<f32>>(p, 0x28) = 0.0f;
    } else {
        n = at<be<f32>>(p, 0x28);
        const f32 last = at<be<f32>>(p, 0x2c);
        const u32 count = u32(w(glob, 0xdc)) & 0xfff;
        if (n > last && s32(count) > 0) {
            u8* reward = nullptr;
            for (u32 i = 0; i < count; ++i) {
                const u32 lw = w(glob, 0xdc);
                const u32 list = lw ? u32(s32(lw) >> 12) + addr_of(glob) + 0xdc : 0u;
                const f32 at_hits = f32(s32(u32(w(p8(list + 4 * i), 0))));
                if (n < at_hits) break;
                if (last >= at_hits) continue;
                const u32 rw = w(glob, 0xd8);
                const u32 rl = rw ? u32(s32(rw) >> 12) + addr_of(glob) + 0xd8 : 0u;
                const u32 e = rl + 4 * i;
                const u32 v = w(p8(e), 0);
                reward = v ? p8(v + e) : nullptr;
            }
            if (reward) {
                gowc::game::player_combo_reward2(p8(u32(w(hs, 0x3b0))), reward);
                n = at<be<f32>>(p, 0x28);
            }
        }
    }
    const s32 given = s32(u32(w(p, 0x184)));
    const u32 mode = given != 0 ? 2u : 1u;
    const bool show = n >= 2.0f || n < f32(at<be<f32>>(p, 0x2c));
    if (mode != 1 || show) {
        game_hit_counter2(p8(u32(g_005761f4)), mode, s32(n), given, s32(u32(w(p, 0x188))));
        n = at<be<f32>>(p, 0x28);
        if (n >= 500.0f) platform::trophy_unlock(0x11);
    }
    at<be<f32>>(p, 0x2c) = n;
    w(p, 0x184) = 0u;
    w(p, 0x188) = 0u;
}

}  // namespace gowc::game

// ---- the context button (R1)

extern "C" {
extern gowc::be<gowc::u32> g_00576658[4];   // the item slots (+0x1c flags: 8 active; creature_aura2.cpp)
extern gowc::u8 g_0056bc90[0x30];           // the player vars (+0x28 the far distance)
extern gowc::be<gowc::u32> g_00575314;      // set: HUD slot 1 is cleared by the context button
// not decompiled yet (GOW2)
}
namespace gowc::engine { u32 name_hash(const char* name, u32 seed); }   // 0x2aa6b4
namespace gowc::game { void combat_pair_link2(gowc::u8* A, gowc::u8* V); }   // 0xecdb4 (combat_contact2.cpp)
namespace gowc::game { void checkpoint_reach2(gowc::s32 id); }   // 0xcb508 (save_stream2.cpp)

namespace gowc::game {
void hud_slot_set2(u32 slot, s32 v);                                       // 0xb3e38 (player_hud2.cpp)
void prompts_reset2();                                                     // 0xb62b4 (game_init.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
void fates_mode_set2(s32 on, s32 drain, s32 follow, s32 restart);          // 0x112968 (fates_bar2.cpp)
u8* creature_grab_search2(u8* c);   // 0xa97d4 (creature_grab2.cpp)
s32 obj_def_class2(u8* o);                                                 // 0x63e08 (hit_volume2.cpp)

namespace {
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
s32 trunc_s32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
// an object's definition block flags (+8: a pointer to a self-relative word, a plain offset; +0xe a half)
u32 obj_def_flags(u8* o) {
    const u32 d = w(o, 8);
    const u32 r = w(p8(d), 0);
    return *ptr<be<u16>>((r ? r + d : 0u) + 0xe);
}
// a hit volume set's move number: its first move with one (+0xc), else its data's (+0x44) +0xd byte
s32 hv_move_number(u8* hv) {
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
        if (const s32 v = s32(u32(w(p8(u32(w(n, 8))), 0xc)))) return v;
    return s8(p8(u32(w(hv, 0x44)))[0xd]);
}
// the hit volumes' moves caught up; a move holds the target (flags 0x600000)
bool move_holds(u8* c) {
    u8* hv = p8(u32(w(c, 0x1c0)));
    moves_catch_up(hv);
    return moves_flag(hv, 0x600000u) != 0;
}
}  // namespace

namespace {
// the search 0x63574 runs (on its stack; the report gets it as the query's data)
struct NearSearch2 {
    engine::Vec4 at;       // 0x00 the sphere's centre
    engine::Vec4 facing;   // 0x10 the searcher's forward (-row 2 of its +0x70)
    be<f32> r2;            // 0x20 radius squared
    be<u32> _24;
    be<u32> mask;          // 0x28 the instance kinds (+0xec) taken
    be<u32> need;          // 0x2c the actor +0x16c bits it must have (0: any)
    be<u32> refuse;        // 0x30 the +0x16c bits it must not have
    be<u32> need_data;     // 0x34 its data's (+8, self-relative) +0xe bits it must have (0: any)
    be<u32> refuse_data;   // 0x38 and must not have
    u8 _3c[0x30];          // 0x3c the grab's point, local point and normal (0xe2ae0)
    be<u32> found;         // 0x6c the instance found
    be<f32> best;          // 0x70 its distance squared
};
static_assert(sizeof(NearSearch2) == 0x74);
// an actor's data (+8, self-relative word at its +0)
u8* actor_data2(u8* o) {
    const u32 d = w(o, 8);
    const u32 off = *ptr<be<u32>>(d);
    return p8(off ? u32(off + d) : 0u);
}
}  // namespace

s32 grab_fit2(u8* obj, engine::Vec4 center, engine::Vec4 facing, engine::Vec4* point, engine::Vec4* normal,
              engine::Vec4* local, be<s32>* joint);   // 0xe2ae0 (creature_grab2.cpp)

// @gow2 00063800  the near search's report (GOW1 creature_grab_report's frame): the shape's owner instance (+0x18)
// of a kind in the mask; its first object handle's live actor must pass the +0x16c and data bit tests (kinds 0xeb1800;
// kinds 0x880000 the data ones too). Grab kinds (0x631800, or 0x800000 whose actor's slot 15 says so) are tested by
// 0xe2ae0 and stop the search when they hold (12); the others keep the nearest within the radius
s32 near_search_report2() {
    const u32 shape = u32(coll_hit2().shape);
    if (!shape) return 0xb;
    const u32 inst = *ptr<be<u32>>(shape + 0x18);
    if (!inst) return 0xb;
    u8* in = p8(inst);
    auto* r = ptr<NearSearch2>(u32(coll_query2().data));
    u32 h = 0;
    if (const u32 ring = w(in, 0xf4)) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) {
                h = *ptr<be<u32>>(n + 8);
                break;
            }
    }
    u8* obj = handle_obj(h);
    const u32 kind = w(in, 0xec);
    if ((kind & u32(r->mask)) == 0) return 0xb;
    if (kind & 0xeb1800u) {
        u32 no = 0;
        if (u32(r->need) != 0) no = (u32(w(obj, 0x16c)) & u32(r->need)) == 0 ? 1u : 0u;
        no |= u32(w(obj, 0x16c)) & u32(r->refuse);
        if (kind & 0x880000u) {
            u32 nd = 0;
            if (u32(r->need_data) != 0) nd = (u32(r->need_data) & u32(at<be<u16>>(actor_data2(obj), 0xe))) == 0 ? 1u : 0u;
            no |= nd | (u32(r->refuse_data) & u32(at<be<u16>>(actor_data2(obj), 0xe)));
        }
        if (no != 0) return 0xb;
    }
    bool grab = (kind & 0x631800u) != 0;
    if (!grab && (kind & 0x800000u)) grab = engine::vcall<u32>(obj, 15) != 0;
    if (grab) {
        u8 local[0x10];
        auto* rb = reinterpret_cast<u8*>(r);
        if (grab_fit2(obj, r->at, r->facing, reinterpret_cast<engine::Vec4*>(rb + 0x3c),
                      reinterpret_cast<engine::Vec4*>(rb + 0x5c), reinterpret_cast<engine::Vec4*>(rb + 0x4c),
                      reinterpret_cast<be<s32>*>(local)) == -1)
            return 0xb;
        r->found = inst;
        return 0xc;
    }
    const f32 dy = f32(at<be<f32>>(in, 0x54)) - f32(r->at.y), dx = f32(at<be<f32>>(in, 0x50)) - f32(r->at.x),
              dz = f32(at<be<f32>>(in, 0x58)) - f32(r->at.z);
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (!(f32(r->best) > d2)) return 0xb;
    if (!(f32(r->r2) > d2)) return 0xb;
    r->best = d2;
    r->found = inst;
    return 0xb;
}

// @gow2 00063574  (GOW1 creature_grab_search, generalised) the instance of a kind in `mask` nearest to `at` within
// `radius` (or the first grab that holds), searched by creature `c` (its instance skipped); `need` / `refuse` the
// actor bits (+0x16c), `need_data` / `refuse_data` its data's +0xe bits. 0: none
u8* near_search2(u8* c, u32 mask, engine::Vec4 centre, f32 radius, u32 need, u32 refuse, u32 need_data, u32 refuse_data) {
    NearSearch2 r{};
    r.at = centre;
    r.facing = engine::Vec4{-f32(at<be<f32>>(c, 0x70)), -f32(at<be<f32>>(c, 0x74)), -f32(at<be<f32>>(c, 0x78)),
                            -f32(at<be<f32>>(c, 0x7c))};
    r.r2 = radius * radius;
    r.mask = mask;
    r.need = need;
    r.refuse = refuse;
    r.need_data = need_data;
    r.refuse_data = refuse_data;
    r.best = 3.40282347e38f;
    r.found = 0u;
    CollQuery2& q = coll_query2();
    q._00 = mask;
    q.mask = 0u;
    q.report = near_search_report2;
    q.data = addr_of(&r);
    q._20 = 0u;
    q._10[1] = w(c, 4);
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    level_touch_bounds2(radius, u32(g_006b9ce8), centre);
    return p8(u32(r.found));
}

// @gow2 00092838  (GOW1 player_context_prompt 0x72370) the context button (R1) a frame; hero state +0x3ac says the
// R1 prompt may show. After a hidden HUD (creature +0x16c bit 4, or item slot 0 not active) it stays off for two
// frames (+0x4d8). In play: a save altar in reach (+0x58 its id, +0x5c its distance, +0x60 its glow) is used with
// the button within 4 units when the hero stands free (prompts reset). Else, unless a move holds the target (flags
// 0x600000) or the creature says no (slot 28), the grab it would make sets the prompt (0x31800: the actor's +0x290
// byte 3 bit 0x10; 0x200000: +0x1e0 byte 0x71 bit 2; 0x400000: +0x1e0 byte 0x46 bit 4, its byte 0x45 hero state
// bit 0x20), and the button posts event 0x400. Standing still (no 0x104c) an actor of mask 0x880000 within 32 of
// the hero's front, or the screen object within 52, may be taken with the button: both hit volume sets get the
// pair move (0x16; 5 for an object with flag 0x2000, on pad bit 0x40). The prompt shows "PB_R1BtnStatic" (or
// "PB_R1BtnHold" in state 0x8000) while something is held and a move allows it
void player_context2(u8* p) {
    u8* H = g_005775b8;   // (+0x4d8 lies in 0x577a24: hs8(), a fix)
    w(H, 0x3ac) = 0u;
    u8* c = p8(u32(w(p, 4)));
    if ((u32(w(c, 0x16c)) & 4) || !(u32(w(p8(u32(g_00576658[0])), 0x1c)) & 8)) w(hs8(), 0x4d8) = 2u;
    bool used = false;
    u32 icon = 0;
    const char* name = "PB_R1BtnStatic";
    auto tail = [&] {
        if (s32(w(hs8(), 0x4d8)) > 0) w(hs8(), 0x4d8) = u32(s32(w(hs8(), 0x4d8)) - 1);
        w(p, 0x58) = 0u;
        f(p, 0x5c) = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
        w(p, 0x60) = 0u;
        if (used) {
            prompts_reset2();
            return;
        }
        const u32 h = engine::name_hash(name, 0);
        hud_slot_set2(0, s32((icon | u32(w(H, 0x3ac))) != 0 ? h : 0u));
    };
    if (u32(g_00576758) != 0 || (u32(w(H, 0xa0)) & 8) || u32(w(hs8(), 0x4d8)) != 0) {
        tail();
        return;
    }
    u8* in = p8(engine::vcall<u32>(c, 12));
    auto pressed = [&] { return (u32(w(in, 0x38)) & 0x80) && u32(w(H, 0x3a8)) == 0; };
    if (const s32 altar = s32(w(p, 0x58)); altar > 0) {
        u8* pc = p8(u32(w(p, 4)));
        if (f32(f(p, 0x5c)) < 4.0f && !(u32(w(pc, 0x168)) & 0x941e) && f32(f(pc, 0x170)) > 0.0f) {
            if (pressed()) {
                checkpoint_reach2(altar);
                used = true;
            } else {
                w(H, 0x3ac) = 1u;
            }
        }
        if (u8* glow = p8(u32(w(p, 0x60)))) {
            const f32 d = f32(f(p, 0x5c)) - 2.0f;
            f32 v;
            if (d < 0.0f) {
                v = 1.0f - 0.0f;
            } else {
                const f32 k = d * 0.125f;
                v = k > 1.0f ? 0.0f : 1.0f - k;
            }
            f(glow, 0x30) = v;
        }
    }
    if (!used) {
        if (!move_holds(c) && engine::vcall<u32>(c, 28) == 0) {
            if (u8* g = creature_grab_search2(c)) {
                const u32 kind = w(p8(u32(w(g, 4))), 0xec);
                if (kind & 0x31800) {
                    w(H, 0x3ac) = p8(u32(w(g, 0x290)))[3] & 0x10u;
                } else if (kind & 0x200000) {
                    w(H, 0x3ac) = p8(u32(w(g, 0x1e0)))[0x71] & 2u;
                } else if (kind & 0x400000) {
                    w(H, 0x3ac) = p8(u32(w(g, 0x1e0)))[0x46] & 4u;
                    if (p8(u32(w(g, 0x1e0)))[0x45] != 0) w(H, 0xa0) = u32(w(H, 0xa0)) | 0x20u;
                    else w(H, 0xa0) = u32(w(H, 0xa0)) & ~0x20u;
                }
            }
        }
        if (pressed()) {
            script_event_post2(0x400, 0, 0, 0, u32(w(p8(u32(w(p, 4))), 4)));
            if (u32(g_00575314) != 0) hud_slot_set2(1, 0);
        }
    }
    if (move_holds(c) || engine::vcall<u32>(c, 28) != 0) {
        tail();
        return;
    }

    if (!(u32(w(c, 0x168)) & 0x104c)) {
        // the R1 take: the point half the body ahead (+0x124 along row 1, less +0x128 along row 2)
        u8* r = c + 0x50;
        const f32 a = f(c, 0x124), b = f(c, 0x128);
        auto m = [r](u32 o) { return f32(f(r, o)); };
        const f32 x = std::fmaf(a * m(0x10), 0.5f, m(0x30)) - b * m(0x20) * 0.5f;
        const f32 y = std::fmaf(a * m(0x14), 0.5f, m(0x34)) - b * m(0x24) * 0.5f;
        const f32 z = std::fmaf(a * m(0x18), 0.5f, m(0x38)) - b * m(0x28) * 0.5f;
        const f32 ww = std::fmaf(a * m(0x1c), 0.5f, m(0x3c)) - b * m(0x2c) * 0.5f;
        engine::Vec4 at;
        at.x = x;
        at.y = y;
        at.z = z;
        at.w = ww;
        u8* o = nullptr;
        s32 kind = 0x16;
        bool found = false;
        u32 go = 0;
        if (u8* a1 = near_search2(c, 0x880000, at, 32.0f, 0, 0x40000, 0x400, 0)) {   // TOC 0x53a900
            u32 h = 0;
            if (u8* head = p8(u32(w(a1, 0xf4)))) {
                for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
                    if (!(u32(w(n, 8)) & 0xe0000000u)) {
                        h = w(n, 8);
                        break;
                    }
                }
            }
            if (!(h & 0xe0000000u)) {
                u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
                if (u32(w(e, 0)) == h) o = p8(u32(w(e, 8)));
            }
            w(H, 0x3ac) = obj_def_flags(o) & 0x800u;
            found = true;
            if ((obj_def_flags(o) & 0x2000) == 0x2000) {
                name = "";   // (0x4c2140)
                kind = 5;
                go = (u32(w(p8(u32(w(p, 8))), 0x1c)) >> 6) & 1;
            } else {
                go = u32(w(in, 0x38)) & 0x80;
            }
        }
        if (screen_obj2() && !(u32(w(p8(u32(w(p, 4))), 0x168)) & 0x4000)) {
            u8* so = screen_obj2();
            const f32 dx = x - f32(f(so, 0xb8)), dy = y - f32(f(so, 0xbc)), dz = z - f32(f(so, 0xc0));
            if (std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) <= 2704.0f) {   // TOC 0x53a908
                kind = 0x16;
                go = u32(w(in, 0x38)) & 0x80;
                o = so + 0x38;
                w(H, 0x3ac) = 1u;
                found = true;
            }
        }
        if (found && go && u32(w(H, 0x3a8)) == 0) {
            if (!(obj_def_flags(o) & 0x1000)) fates_mode_set2(0, 1, 0, 1);
            u8* ohv = p8(u32(w(o, 0x1c0)));
            u8* chv = p8(u32(w(p8(u32(w(p, 4))), 0x1c0)));
            hv_move_event2(chv, kind, addr_of(o), hv_move_number(ohv), obj_def_class2(o), trunc_s32(f(o, 0x170)), 0);
            u8* hc = p8(u32(w(p, 4)));
            const s32 hm = hv_move_number(chv);
            hv_move_event2(ohv, kind, addr_of(hc), hm, obj_def_class2(hc), trunc_s32(f(p8(u32(w(p, 4))), 0x170)), 0);
            combat_pair_link2(chv, ohv);
        }
    }

    // the prompt's look
    if (u32(w(H, 0x3ac)) == 0) {
        if (u8* held = p8(u32(w(p8(u32(w(c, 0x3bc))), 4)))) {
            u8* hv = p8(u32(w(c, 0x1c0)));
            const u32 st = w(c, 0x168);
            if (u8* mv = p8(u32(w(hv, 0xb0))); mv && move_event_pick2(mv, 0x1b, 0, -1, -1, -1, 0) != nullptr) {
                icon = 1;
                name = "PB_R1BtnStatic";
            } else if (st & 0x8000) {
                if (u32(w(p8(u32(w(held, 8))), 0)) != 2) {
                    icon = 1;
                    name = "PB_R1BtnHold";
                }
            } else if ((st & 1) || (st & 0x104c)) {
                u8* m2 = p8(u32(w(hv, 0xb0)));
                if (!m2 || (p8(u32(w(m2, 0x6c)))[5] & 0x1c)) {
                    icon = 1;
                    name = "PB_R1BtnStatic";
                }
            }
        }
    }
    tail();
}

}  // namespace gowc::game
