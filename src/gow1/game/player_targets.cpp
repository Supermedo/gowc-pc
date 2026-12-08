// SuperMedo God of War Collection PC - decompiled GOW1: the hero's targets (player_frame 0x7a3a4): the
// line-of-sight timers of the hero list's actors, the auto-aim pick (the actors around the hero whose bounds
// the level reports, scored by distance over the stick's direction) and the lock-on marker ("goTargetLK",
// PlayerCtl +0x80) put on the picked actor.
#include <cmath>
#include <cstdio>   // TEMP s78
#include <cstdlib>  // TEMP s78

#include "gow1/engine/channel_set.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/game/statics.h"
#include "gow1/mem/heap.h"
#include "gow1/rope/creature.h"
#include "gow1/render/video.h"   // TEMP s78

extern "C" {
extern gowc::bep<void> g_0053a6b4;                         // the object handle table (level_loader.cpp)
extern gowc::bep<gowc::engine::ObjClass> g_00563984;       // the default level
extern gowc::u8 g_0053aaa4[0x294];                         // the player's state (0x53a710 + 0x394)
extern gowc::be<gowc::f32> g_0052b750;                     // the frame step
// not decompiled yet
}

#include "gow1/game/player_aim_b.h"
namespace gowc::game {

struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp
struct HeroStatics;
extern HeroStatics g_hero_statics;                // 0x539c70 hero_viewport.cpp (+0x38c the actor list)

using engine::Vec4;

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u8* sv(u32 off) { return player_block_at(off); }
template <class T>
T& svar(u32 off) { return *reinterpret_cast<T*>(sv(off)); }
// an actor's aim point (slot 29, a hidden-return call: out, actor, which)
Vec4 slot29_point(void* obj, u32 which) {
    Vec4 p;
    void* const* vt = static_cast<bep<void* const>*>(obj)->get();
    reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[29])(&p, obj, which);
    return p;
}

// the object handle table's entry for a handle's index
struct HandleEntry {
    be<u32> handle;
    bep<engine::Instance> instance;
    bep<u8> obj;
};
HandleEntry* handle_entry(u32 h) { return ptr<HandleEntry>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12); }

// the targets the level reported: count (+0x424), handles (+0x428), the nearest (+0x63c, its distance +0x640),
// the hero's position (+0x644)
be<s32>& target_count() { return svar<be<s32>>(0x424); }
be<u32>* targets() { return reinterpret_cast<be<u32>*>(sv(0x428)); }
}  // namespace

// @gow1 00072e5c  the point to aim at for a handle: an actor's aim point (slot 29) or an instance's model
// matrix row 3; 0 when the handle is stale
u32 handle_aim_point(u32 h, Vec4* out) {
    if (!(h & 0xe0000000u)) {
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == h && e->obj) {
            *out = slot29_point(e->obj.get(), 0);
            return 1;
        }
    }
    HandleEntry* e = handle_entry(h);
    if (u32(e->handle) != h || !e->instance) return 0;
    engine::Mat4 m;
    engine::instance_model_matrix(&m, e->instance.get());
    out->x = m.m[12], out->y = m.m[13], out->z = m.m[14], out->w = m.m[15];
    return 1;
}

// TEMP s78 (GOWC_S78_TGT): the auto-aim's candidates and rejects, every 10th frame
static bool s78_on() { static const bool on = std::getenv("GOWC_S78_TGT") != nullptr; return on; }
static bool s78_frame() { return s78_on() && (render::g_video.frame % 10) == 0; }

// @gow1 00075210  the level's report for each actor whose bounds touch the hero's sphere: the actor's handle
// (the instance's first listed object, +0xf4) is kept when 0x5f900 is 0 (bit 0x200 set: not aimed at) and it
// has an aim point;
// the nearest is remembered
s32 target_collect() {
    auto* in = static_cast<u8*>(engine::g_coll_hit.instance.get());
    const u32 ring = u32(at<be<u32>>(in, 0xf4));
    if (ring == 0) return engine::kCollContinue;
    const u32 first = u32(*ptr<be<u32>>(ring));
    if (first == ring) return engine::kCollContinue;
    const u32 h = u32(*ptr<be<u32>>(first + 8));
    if (h == 0) return engine::kCollContinue;
    if (!(h & 0xe0000000u)) {
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == h && e->obj && engine::actor_targetable(e->obj.get()) != 0) {
            if (s78_frame()) std::fprintf(stderr, "s78rej f%d h %x obj %x not-targetable\n", s32(render::g_video.frame), h, addr_of(e->obj.get()));
            return engine::kCollContinue;
        }
    }
    Vec4 pt;
    if (handle_aim_point(h, &pt) == 0) {
        if (s78_frame()) std::fprintf(stderr, "s78rej f%d h %x no-aim-point\n", s32(render::g_video.frame), h);
        return engine::kCollContinue;
    }
    const f32 dy = f32(pt.y) - f32(svar<be<f32>>(0x648));
    const f32 dx = f32(pt.x) - f32(svar<be<f32>>(0x644));
    const f32 dz = f32(pt.z) - f32(svar<be<f32>>(0x64c));
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    const s32 n = target_count();
    if (d < f32(svar<be<f32>>(0x640))) {
        svar<be<f32>>(0x640) = d;
        svar<be<s32>>(0x63c) = n;
    }
    target_count() = n + 1;
    targets()[n] = h;
    return 0;
}

// @gow1 00072ff4  the auto-aim pick: the actors within range * 16 of the hero are collected (with_ground:
// the query also takes the 0x100000 shapes); while the stick is pushed less than 0.8 the current target is
// kept when still found, else the actor ahead in the stick's direction (more than 0.5 of it, measured across
// the hero's up) scoring the least distance / cos^2 is taken (0: none)
be<u32>* target_pick(be<u32>* out, PlayerCtl* p, u32 cur, f32 range, u32 with_ground) {
    svar<be<s32>>(0x63c) = -1;
    target_count() = 0;
    svar<be<f32>>(0x640) = 3.40282347e38f;
    auto* in = static_cast<u8*>(static_cast<void*>(p->creature->instance.get()));
    const f32 px = at<be<f32>>(in, 0x50), py = at<be<f32>>(in, 0x54), pz = at<be<f32>>(in, 0x58),
              pw = at<be<f32>>(in, 0x5c);
    engine::CollQuery& q = engine::g_coll_query;
    q._10[5] = 0u;   // +0x24
    svar<be<f32>>(0x648) = py;
    q._00 = with_ground != 0 ? 0x100003u : 3u;
    q._10[1] = addr_of(in);   // +0x14 the instance skipped
    q.report = target_collect;
    svar<be<f32>>(0x64c) = pz;
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q._10[3] = 0u;
    q._10[4] = addr_of(p);   // +0x20
    svar<be<f32>>(0x644) = px;
    svar<be<f32>>(0x650) = pw;
    engine::level_touch_bounds(g_00563984.get(), Vec4{px, py, pz, pw}, range * 16.0f);

    auto* js = p->joints.get();
    auto* ci = static_cast<u8*>(static_cast<void*>(p->creature->instance.get()));
    const f32 ux = at<be<f32>>(js, 0xa0), uy = at<be<f32>>(js, 0xa4), uz = at<be<f32>>(js, 0xa8);
    const f32 mx = at<be<f32>>(js, 0xf0), my = at<be<f32>>(js, 0xf4), mz = at<be<f32>>(js, 0xf8);
    const f32 strength = at<be<f32>>(js, 0xfc);
    const f32 hx = at<be<f32>>(ci, 0x50), hy = at<be<f32>>(ci, 0x54), hz = at<be<f32>>(ci, 0x58);

    if (s78_frame()) {
        std::fprintf(stderr, "s78pick f%d hero %.0f %.0f %.0f range %.1f cur %x n %d stick %.2f %.2f %.2f str %.2f up %.2f %.2f %.2f\n",
                    s32(render::g_video.frame), hx, hy, hz, f32(range), cur, s32(target_count()), mx, my, mz, strength, ux, uy, uz);
        for (s32 i = 0; i < s32(target_count()); ++i) {
            Vec4 pt;
            const u32 th = targets()[i];
            if (handle_aim_point(th, &pt) == 0) continue;
            f32 dy = f32(pt.y) - hy, dx = f32(pt.x) - hx, dz = f32(pt.z) - hz;
            const f32 along = std::fmaf(uz, dz, std::fmaf(dx, ux, uy * dy));
            const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            dy -= uy * along, dx -= along * ux, dz -= uz * along;
            const f32 c = std::fmaf(mz, dz, std::fmaf(dx, mx, my * dy)) / dist;
            u8* o = (th & 0xe0000000u) ? nullptr : (u32(handle_entry(th)->handle) == th ? handle_entry(th)->obj.get() : nullptr);
            const Vec4 p1 = o ? slot29_point(o, 1) : pt;   // TEMP s79: the aim sphere too
            std::fprintf(stderr, "s78cand h %x obj %x hp %.0f pt %.0f %.0f %.0f dist %.0f c %.2f p1 %.0f %.0f %.0f %.0f\n", th, o ? addr_of(o) : 0u,
                        o ? f32(at<be<f32>>(o, 0x164)) : -1.0f, f32(pt.x), f32(pt.y), f32(pt.z), dist, c, f32(p1.x), f32(p1.y),
                        f32(p1.z), f32(p1.w));
        }
    }
    s32 found = -1;
    for (s32 i = 0; i < s32(target_count()); ++i)
        if (u32(targets()[i]) == cur) found = i;
    if (!(strength > 0.8f) && found != -1) {
        *out = u32(targets()[found]);
        return out;
    }
    if (s32(target_count()) <= 0) {
        *out = 0u;
        return out;
    }
    f32 best = 3.40282347e38f;
    s32 pick = -1;
    for (s32 i = 0; s32(target_count()) > i; ++i) {
        Vec4 pt;
        if (handle_aim_point(targets()[i], &pt) == 0) continue;
        f32 dy = f32(pt.y) - hy, dx = f32(pt.x) - hx, dz = f32(pt.z) - hz;
        f32 along = uy * dy;
        along = std::fmaf(dx, ux, along);
        along = std::fmaf(uz, dz, along);
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        dy -= uy * along;
        dx -= along * ux;
        dz -= uz * along;
        const f32 c = std::fmaf(mz, dz, std::fmaf(dx, mx, my * dy)) / dist;
        if (!(c > 0.5f)) continue;
        const f32 score = dist / (c * c);
        if (score < best) {
            best = score;
            pick = i;
        }
    }
    *out = pick != -1 ? u32(targets()[pick]) : 0u;
    return out;
}

// @gow1 000797cc  the hero's targets this frame: each actor of the hero list counts its time (+0x188) and,
// a second after its last look (+0x184), is looked at once a frame from the hero's eyes (height * 0.7 * 16);
// a blocked one goes to the end of the list. Then the combat control's target (+0x80) is picked again
// (the auto-aim, or the re-aim of a combo move with flags 0x18) and the lock-on marker is put on it, scaled
// and lifted by the actor's marker size (slot 12's +0x3c: +0x14 scale, +0x18 height) and tinted (the stats'
// +0x36c / +0x37c colours), or hidden
void player_targets(PlayerCtl* p) {
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0) return;
    auto* hero = ptr<PlayerCtl>(u32(svar<be<u32>>(0x628)));
    rope::Creature* hc = hero->creature;
    auto* hin = static_cast<u8*>(static_cast<void*>(hc->instance.get()));
    const f32 hw = at<be<f32>>(hin, 0x5c), hx = at<be<f32>>(hin, 0x50), hz = at<be<f32>>(hin, 0x58),
              hy = at<be<f32>>(hin, 0x54);
    const f32 h = engine::vcall<f32>(hc, 23) * 0.7f;
    const Vec4 eye{hx + 0.0f, std::fmaf(h, 16.0f, hy), hz + 0.0f, hw + 0.0f};

    auto* head = reinterpret_cast<ListHead*>(reinterpret_cast<u8*>(&g_hero_statics) + 0x38c);
    bool looked = false;
    for (ListHead* n = head->next.get(); n != head;) {
        ListHead* next = n->next.get();
        const u32 data = u32(at<be<u32>>(n, 8));
        u8* o = ptr<u8>(u32(*ptr<be<u32>>(data + 4)));
        const f32 step = g_0052b750;
        at<be<f32>>(o, 0x188) = step + f32(at<be<f32>>(o, 0x188));
        f32 since = f32(at<be<f32>>(o, 0x184)) + step;
        if (!looked && since >= 1.0f) {
            const Vec4 aim = slot29_point(o, 1);
            engine::CollQuery& q = engine::g_coll_query;
            q._00 = 0xff94e00cu;
            q.mask = 0x0d330040u;
            q.flags = 2u;
            q._10[5] = 0u;
            q.report = nullptr;
            q._10[0] = 0u, q._10[1] = 0u, q._10[2] = 0u, q._10[3] = 0u, q._10[4] = 0u;
            if (engine::level_hit_segment(g_00563984.get(), eye, aim) == 0) {
                since = 0.0f;
            } else {
                // blocked: to the end of the list (a fresh node)
                ListHead* prev = n->prev.get();
                prev->next = n->next.get();
                n->next->prev = prev;
                n->next = nullptr;
                n->prev = nullptr;
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
                auto* m = static_cast<ListHead*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
                m->prev = nullptr;
                at<be<u32>>(m, 8) = data;
                ListHead* tail = head->prev.get();
                m->next = head;
                head->prev = m;
                m->prev = tail;
                tail->next = m;
            }
            looked = true;
        }
        at<be<f32>>(o, 0x184) = since;
        n = next;
    }

    rope::Creature* c = p->creature;
    u8* cc = engine::vcall<u8*>(c, 12);
    be<u32>& target = at<be<u32>>(cc, 0x80);
    bool pick = true;
    if (u32(at<be<u32>>(cc, 0x4c)) != 0) {
        const u16 mf = at<be<u16>>(ptr<u8>(u32(at<be<u32>>(cc, 0x54))), 0xe);
        if (!(mf & 0x10)) {
            pick = false;
        } else if (mf & 8) {
            be<u32> t;
            player_combo_reaim(&t, p, target, svar<be<f32>>(0x30));
            target = u32(t);
            pick = false;
        }
    }
    if (pick) {
        be<u32> t;
        target_pick(&t, p, target, svar<be<f32>>(0x2c), 1);
        target = u32(t);
    }
    if (s78_frame())
        std::fprintf(stderr, "s78tgt f%d playing %d mf %x pick %d target %x\n", s32(render::g_video.frame),
                    s32(u32(at<be<u32>>(cc, 0x4c)) != 0),
                    u32(at<be<u32>>(cc, 0x4c)) ? u32(u16(at<be<u16>>(ptr<u8>(u32(at<be<u32>>(cc, 0x54))), 0xe))) : 0u,
                    int(pick), u32(target));

    const u32 th = target;
    u8* tobj = nullptr;
    if (!(th & 0xe0000000u)) {
        HandleEntry* e = handle_entry(th);
        if (u32(e->handle) == th) tobj = e->obj.get();
    }
    auto* marker = reinterpret_cast<engine::Instance*>(ptr<u8>(u32(at<be<u32>>(p, 0x80))));
    auto* mk = reinterpret_cast<u8*>(marker);
    auto marker_class = [mk] { return engine::obj_class_of(reinterpret_cast<engine::ObjHdr*>(mk)); };
    if (u32(at<be<u32>>(cc, 0x4c)) == 0 || !(u16(at<be<u16>>(ptr<u8>(u32(at<be<u32>>(cc, 0x54))), 0xe)) & 8) ||
        !tobj) {
        if (!(u16(at<be<u16>>(mk, 4)) & 4)) return;
        engine::ObjClass* cls = marker_class();
        engine::vcall<void>(cls, 8, mk);
        return;
    }
    u8* tin = ptr<u8>(u32(at<be<u32>>(tobj, 4))) + 0x20;   // the target's local matrix
    f32 x = at<be<f32>>(tin, 0x30), y = at<be<f32>>(tin, 0x34), z = at<be<f32>>(tin, 0x38), w = at<be<f32>>(tin, 0x3c);
    f32 s, o;
    u8* sz = engine::vcall<u8*>(tobj, 12);
    if (!sz) {
        s = 1.0f, o = 0.0f;
    } else {
        u8* info = ptr<u8>(u32(at<be<u32>>(sz, 0x3c)));
        s = at<be<f32>>(info, 0x14);
        const f32 lift = f32(at<be<f32>>(info, 0x18)) * 16.0f;
        w = std::fmaf(lift, at<be<f32>>(tin, 0x1c), w);
        x = std::fmaf(lift, at<be<f32>>(tin, 0x10), x);
        y = std::fmaf(lift, at<be<f32>>(tin, 0x14), y);
        z = std::fmaf(lift, at<be<f32>>(tin, 0x18), z);
        o = s * 0.0f;
    }
    be<f32>* m = marker->local.m;
    m[0] = s, m[1] = o, m[2] = o, m[3] = 0.0f;
    m[4] = o, m[5] = s, m[6] = o, m[7] = 0.0f;
    m[8] = o, m[9] = o, m[10] = s, m[11] = 0.0f;
    m[12] = x, m[13] = y, m[14] = z, m[15] = w;
    engine::node_touch(marker);
    // the marker's model part (its class 15 child; the part's node sits at +0x14): drawn, tinted
    const u32 e = u32(at<be<u32>>(mk, 0xb8 + u32(g_00698648[15]) * 4));
    u8* r = e ? ptr<u8>(e - 0x14) : nullptr;
    at<be<u64>>(r, 0xc0) = u64(at<be<u64>>(r, 0xc0)) | 0x1000u;
    at<be<u64>>(r, 0xc8) = u64(at<be<u64>>(r, 0xc8)) & ~u64(0x1000);
    const u32 col = u32(at<be<u32>>(p, 0x84)) != 0 ? 0x36c : 0x37c;
    at<be<f32>>(r, 0xb0) = f32(svar<be<f32>>(col));
    at<be<f32>>(r, 0xb4) = f32(svar<be<f32>>(col + 4));
    at<be<f32>>(r, 0xb8) = f32(svar<be<f32>>(col + 8));
    at<be<u32>>(p, 0x84) = 1u;
    if (u16(at<be<u16>>(mk, 4)) & 4) return;
    engine::ObjClass* cls = marker_class();
    engine::vcall<void>(cls, 6, mk);
}

}  // namespace gowc::game
