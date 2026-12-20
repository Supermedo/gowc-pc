// SuperMedo God of War Collection PC - decompiled GOW2: the concussion bursts (0x103c28-0x106fc4).
// GOW1's bursts (src/gow1/foe/concussion.cpp) were rewritten for GOW2, so nothing here is shared: the template is
// keyed over time instead of a start / end radius, and the shapes are new.
//
// The template (the script object's +0x74 for SCR_Concussion; GOW2 has no "Concussion" tweak template):
//   +0x00 u8 type: 0 a flat ring, 1 a rising column, 2 a cone, 3 a ring (any height), 4 a swept box (keys of half
//         width / half height / angle / distance), 5 a box ahead (keys of half sizes / angle / distance)
//   +0x01 u8 flags: 1 / 2 / 4 the effect scaled with the shape (x / y / z), 8 the effect's clips follow the burst
//         ("Link Duration"), 0x20 no orientation (the matrix's rotation dropped), 0x40 handed to the owner's
//         listener slot 2 (its damage scale)
//   +0x04 the effect's name hash (0: none)   +0x08 a joint name hash (0: the owner's matrix)
//   +0x0c a self-relative link to the hit entry (+0x16 the damage, a half float; +0x19 flags, 0x10 unblockable,
//         0x40 a "strong" hit; +4 / +0xa the push halves, combat_contact2.cpp)
//   +0x10 the stun time (not 0: the burst stuns instead of damaging)   +0x14 s8 the move number for the hit events
//   +0x18 the block mask   +0x1c the segments' durations (12-bit count, 20-bit self-relative offset; floats)
//   +0x20 u8 the effect's WAD level kind (0: the owner's level)
//   +0x24 the keys of types 4 / 5 (16 / 20-byte records, same packing; type 2: the cone's angle, a float)
//   +0x28 the radius keys (floats, same packing)
// Each key set is played by a small "track" object (a vtable of count / set / scale / blend: GOW2's 0x512aa0 scalar,
// 0x512ad0 four floats, 0x512ae8 five floats). The burst's state keeps two sets of the three tracks and flips between
// them every frame, so the report can sweep from the last frame's shape to this one.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/coll2.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::u8 g_0058cfb4[0x14];         // the "ConcussionInstanceData" dyna descriptor (unit_inits.cpp)
extern gowc::be<gowc::u32> g_0057683c;   // the material's flags word offset (bit 0: can be hit)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
}

namespace gowc::engine {
void instance_set_time_group2(Instance* in, s16 group);                                     // 0x24c484
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384
void anim_player_seek2(void* anim, f32 time);                                                // 0x20e36c
f32 anim_player_length2(void* anim);                                                         // 0x20ea10
void message_post2(ObjClass* sys, void* instance, const void* msg);                          // 0x2347b4
}  // namespace gowc::engine

namespace gowc::orb {
void fx_handle_construct_def2(FxHandle2* h, const engine::ObjDef* def, u32 flags);   // 0xc8f04 (effect_handle2.cpp)
}

namespace gowc::game {
u8* wad_level_by_kind2(u32 kind, u8* dflt);                       // 0x44960 (play_fx2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);                // 0x256c6c (creature2.cpp)
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xec504 (hit_volume2.cpp)
s32 hv_try_block2(u8* hv, u8* attacker, u32 data, s32 move, u32 mask);   // 0xe34dc (combat_contact2.cpp)
s32 hv_target_class2(u8* hv);                                     // 0xe3f00 (hit_volume2.cpp)
s32 obj_def_class2(u8* o);                                        // 0x63e08 (hit_volume2.cpp)
f32 hv_hit_pushed2(f32 dmg, u8* hv, u32 attacker, s32 move, s32 cls, const u8* entry, engine::Vec4 n, u32 team,
                   u32 flags);                                    // 0xef520 (combat_contact2.cpp)
void creature_stun2(f32 t, u8* c, u8* by, u32 unused, u32 hold);  // 0x633cc (combat_contact2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);             // 0x8a4d4 (rage_titans2.cpp)

namespace {
using engine::Instance;
using engine::Mat4;
using engine::ObjClass;
using engine::ObjHdr;
using engine::Vec4;

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
template <class T>
const T& at(const void* base, u32 off) { return *reinterpret_cast<const T*>(static_cast<const u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u32 w(const void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
f32 f(const void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// a half float as the PS3 widens it
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
// fctidz, the low word
u32 to_s64_low(f32 v) {
    if (!(v == v) || v <= -9.2233720e18f) return 0u;
    if (v >= 9.2233720e18f) return 0xffffffffu;
    return u32(u64(s64(v)));
}
// a handle's table entry {handle, instance, object} when it is still this handle's (no top-bit check)
u8* handle_entry(u32 h) {
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? e : nullptr;
}
// ... with the top-bit check: its object (null: gone)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = handle_entry(h);
    return e ? p8(w(e, 8)) : nullptr;
}
// a self-relative link (the word plus its own address; 0: none)
const u8* rel(const void* at_) {
    const u32 v = w(at_, 0);
    return v ? p8(v + addr_of(at_)) : nullptr;
}
// a packed key list: the low 12 bits the count, the top 20 bits (signed) an offset from the word itself
u32 keys_count(const void* at_) { return w(at_, 0) & 0xfff; }
u32 keys_at(const void* at_) {
    const u32 v = w(at_, 0);
    return v ? u32(s32(v) >> 12) + addr_of(at_) : 0u;
}
// a child object of the instance of class `cls` (its list link less 0x14; null: none)
u8* first_child(Instance* in, u32 cls) {
    const u32 link = w(in, 0xb8 + engine::child_slot(cls) * 4);
    return link && link != 0x14 ? p8(link - 0x14) : nullptr;
}
void level_enter(u8* lvl) {
    ObjClass* c = engine::obj_class_by_index(at<be<u16>>(lvl, 6));
    c->vt->slot_40(c, reinterpret_cast<ObjHdr*>(lvl + 4));
}
// the stamp after a local matrix change (inlined by the PS3 here)
void touch(Instance* in) {
    const u64 s = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = s;
    in->stamp = s16(in->joint) == -1 ? s : 0;
}

// ---- the key tracks

constexpr u32 kTrackScalar = 0x512aa0, kTrack4 = 0x512ad0, kTrack5 = 0x512ae8;
constexpr f32 kPi2 = std::bit_cast<f32>(0x40c90fdbu);

// @gow2 00103c28  a + (b - a) * (t / dur)
f32 key_lerp(f32 t, f32 a, f32 b, f32 dur) { return std::fmaf(b - a, t / dur, a); }
// @gow2 00103c38  the same for an angle of `period`: from a + period when that is the shorter way up
f32 key_lerp_angle(f32 t, f32 a, f32 b, f32 period, f32 dur) {
    if (!(std::fabs(b - a) < std::fabs(a + (period - b)))) a = a + period;
    return key_lerp(t, a, b, dur);
}

// a track: its vtable word, then 1 / 4 / 5 floats
u32 track_count(u8* tr, const u8* t) {
    switch (u32(w(tr, 0))) {
    case kTrackScalar: return keys_count(t + 0x28);   // @gow2 003b4ca0
    case kTrack4: return keys_count(t + 0x24);        // @gow2 003b4cbc
    default: return keys_count(t + 0x24);             // @gow2 003b4d38
    }
}
void track_set(u8* tr, const u8* t, s32 i) {
    switch (u32(w(tr, 0))) {
    case kTrackScalar:   // @gow2 003b5068
        f(tr, 4) = f(p8(keys_at(t + 0x28) + u32(i) * 4), 0);
        break;
    case kTrack4: {      // @gow2 003b4cc8
        const u8* k = p8(keys_at(t + 0x24) + u32(i) * 16);
        for (u32 j = 0; j < 4; ++j) f(tr, 4 + j * 4) = f(k, j * 4);
        break;
    }
    default: {           // @gow2 003b4d44
        const u8* k = p8(keys_at(t + 0x24) + u32(i) * 20);
        for (u32 j = 0; j < 5; ++j) f(tr, 4 + j * 4) = f(k, j * 4);
        break;
    }
    }
}
void track_scale(u8* tr, f32 s) {
    switch (u32(w(tr, 0))) {
    case kTrackScalar:   // @gow2 003b4cac
        f(tr, 4) = f32(f(tr, 4)) * s;
        break;
    case kTrack4:        // @gow2 003b4d10  (the angle, +0xc, kept)
        f(tr, 4) = f32(f(tr, 4)) * s;
        f(tr, 0x10) = s * f32(f(tr, 0x10));
        f(tr, 8) = s * f32(f(tr, 8));
        break;
    default:             // @gow2 003b4d9c  (the angle, +0x10, kept)
        f(tr, 4) = f32(f(tr, 4)) * s;
        f(tr, 8) = s * f32(f(tr, 8));
        f(tr, 0x14) = s * f32(f(tr, 0x14));
        f(tr, 0xc) = s * f32(f(tr, 0xc));
        break;
    }
}
void track_blend(u8* tr, const u8* t, s32 i0, s32 i1, f32 lt, f32 dur) {
    switch (u32(w(tr, 0))) {
    case kTrackScalar: {   // @gow2 003b4fc8
        const u32 k = keys_at(t + 0x28);
        f(tr, 4) = key_lerp(lt, f(p8(k + u32(i0) * 4), 0), f(p8(k + u32(i1) * 4), 0), dur);
        break;
    }
    case kTrack4: {        // @gow2 003b4ee0
        const u32 k = keys_at(t + 0x24);
        const u8* a = p8(k + u32(i0) * 16);
        const u8* b = p8(k + u32(i1) * 16);
        f(tr, 4) = key_lerp(lt, f(a, 0), f(b, 0), dur);
        f(tr, 8) = key_lerp(lt, f(a, 4), f(b, 4), dur);
        f(tr, 0xc) = key_lerp_angle(lt, f(a, 8), f(b, 8), 360.0f, dur);
        f(tr, 0x10) = key_lerp(lt, f(a, 0xc), f(b, 0xc), dur);
        break;
    }
    default: {             // @gow2 003b4dd0
        const u32 k = keys_at(t + 0x24);
        const u8* a = p8(k + u32(i0) * 20);
        const u8* b = p8(k + u32(i1) * 20);
        f(tr, 4) = key_lerp(lt, f(a, 0), f(b, 0), dur);
        f(tr, 8) = key_lerp(lt, f(a, 4), f(b, 4), dur);
        f(tr, 0xc) = key_lerp(lt, f(a, 8), f(b, 8), dur);
        f(tr, 0x10) = key_lerp_angle(lt, f(a, 0xc), f(b, 0xc), 360.0f, dur);
        f(tr, 0x14) = key_lerp(lt, f(a, 0x10), f(b, 0x10), dur);
        break;
    }
    }
}

// @gow2 00104080  the track at `time`: the segment (the template's +0x1c durations) that holds it blends key i to
// key i + 1 (both kept below the track's count); past the last segment the last key. `seg` (when given) gets the
// segment's number less one... as the PS3 counts it: the second key's index less one, or count - 2 past the end
void track_eval(const u8* t, f32 time, u8* tr, s32* seg) {
    const s32 n = s32(track_count(tr, t));
    const s32 cnt = s32(keys_count(t + 0x1c));
    if (cnt > 0) {
        const u32 d = keys_at(t + 0x1c);
        f32 acc = 0.0f;
        for (s32 i = 0; i < cnt; ++i) {
            const f32 dur = f(p8(d + u32(i) * 4), 0);
            if (time > acc || time == acc) {
                const f32 end = dur + acc;
                if (time < end) {
                    const s32 i0 = n - 1 > i ? i : n - 1;
                    const s32 i1 = n - 1 > i + 1 ? i + 1 : n - 1;
                    track_blend(tr, t, i0, i1, time - acc, dur);
                    if (seg) *seg = i1 - 1;
                    return;
                }
                acc = end;
            } else {
                acc = acc + dur;
            }
        }
    }
    if (seg) *seg = n - 2;
    track_set(tr, t, n - 1);
}

// @gow2 001042ac  the template's whole duration (its segments' sum)
f32 conc_duration(const u8* t) {
    f32 s = 0.0f;
    const s32 cnt = s32(keys_count(t + 0x1c));
    for (s32 i = 0; i < cnt; ++i) s = s + f(p8(keys_at(t + 0x1c) + u32(i) * 4), 0);
    return s;
}

// ---- the burst's state (0xc8 bytes, the "ConcussionInstanceData" pool of the level's heap)
//   +0x00 the facing (-row 2 of the matrix, normalised; w -row2.w)   +0x10 the centre (row 3)
//   +0x20 the time   +0x24 the duration   +0x28 the segment last seen (a new one empties the hit list but for the
//   owner)   +0x2c the damage   +0x30 the owner's team (its instance's +0xec)   +0x34 the instances hit (ten)
//   +0x5c u16 how many   +0x5e u8 the track set of this frame   +0x5f s8 frames to wait (starts at -2)
//   +0x60 / +0x94 the two track sets (scalar +0, four floats +8, five floats +0x1c)
constexpr u32 kSetSize = 0x34;
u32 cur_set(u8* s) { return s8(s[0x5f]) >= 0 ? (s[0x5e] & 1u) : 0u; }
u32 other_set(u8* s) { return s8(s[0x5f]) >= 0 ? (u32(s[0x5e] + 1) & 1u) : 0u; }
u8* scalar_tr(u8* s, u32 k) { return s + 0x60 + k * kSetSize; }
u8* tr4(u8* s, u32 k) { return s + 0x68 + k * kSetSize; }
u8* tr5(u8* s, u32 k) { return s + 0x7c + k * kSetSize; }
void hit_add(u8* s, u32 inst) {
    const u16 n = at<be<u16>>(s, 0x5c);
    at<be<u16>>(s, 0x5c) = u16(n + 1);
    w(s, 0x34 + u32(n) * 4) = inst;
}

// @gow2 001046d0  a state from the level's heap (+0x9c; no pool: null)
u8* conc_state_alloc(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058cfb4, ptr<mem::Heap>(u32(w(level, 0x9c))));
    static const bool hlog = std::getenv("GOWC_HEAPLOG") != nullptr;   // (PC test aid) every shockwave state asked for
    static int logged = 0;
    if (hlog && logged < 64) {
        ++logged;
        std::fprintf(stderr, "[conc] level %08x '%.16s' heap %08x: pool %08x\n", addr_of(level), ptr<const char>(u32(w(level, 0x9c)) + 0x1c),
                     u32(w(level, 0x9c)), addr_of(pool));
    }
    return pool ? static_cast<u8*>(mem::pool_alloc(pool)) : nullptr;
}
// @gow2 00104670  back to the pool of the heap it came from
void conc_state_free(void* s) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058cfb4, mem::heap_of(addr_of(s)))) mem::pool_free(pool, s);
}

void conc_run(u8* o);
void conc_release(u8* o);
s32 conc_report();

// @gow2 001048f0  (the command's creation callback, also called directly) the state made from the matrix at +0x70:
// the facing and centre, the owner's instance (+0x6c's entry, no top-bit check) as the first hit, the duration;
// run and release set. No state: the command ends.
void conc_setup(u8* o) {
    ObjClass* c22 = engine::class_by_type(22);
    u8* s = conc_state_alloc(p8(c22->vt->slot_48(c22)));
    if (!s) {
        at<be<u16>>(o, 4) = u16(at<be<u16>>(o, 4) | 3);
        return;
    }
    for (u32 k = 0; k < 2; ++k) {
        w(s, 0x60 + k * kSetSize) = kTrackScalar;
        w(s, 0x68 + k * kSetSize) = kTrack4;
        w(s, 0x7c + k * kSetSize) = kTrack5;
    }
    w(s, 0x28) = 0xffffffffu;
    f(s, 0x20) = 0.0f;
    s[0x5e] = 0;
    s[0x5f] = 0xfe;
    at<be<u16>>(s, 0x5c) = 0;
    const u8* m = p8(w(o, 0x70));
    const u8* t = p8(w(o, 0x68));
    const f32 y = -f(m, 0x24), x = -f(m, 0x20), z = -f(m, 0x28);
    f32 nx = x, ny = y, nz = z;
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = z * inv;
        nx = x * inv;
        ny = y * inv;
    }
    f(s, 0) = nx;
    f(s, 4) = ny;
    f(s, 8) = nz;
    f(s, 0xc) = -f(m, 0x2c);
    for (u32 j = 0; j < 4; ++j) f(s, 0x10 + j * 4) = f(m, 0x30 + j * 4);
    u32 first = 0;
    if (u8* e = handle_entry(w(o, 0x6c))) first = w(e, 4);
    hit_add(s, first);
    f(s, 0x24) = conc_duration(t);
    at<bfn<void(u8*)>>(o, 0x3c) = conc_run;
    w(o, 0x50) = addr_of(s);
    at<bfn<void(u8*)>>(o, 0x48) = conc_release;
}

// @gow2 0010471c  (release) a "Link Duration" effect is told to stop (its instance's +0xf8 cleared) unless the
// command's level is being torn down; the state freed
void conc_release(u8* o) {
    u8* fx = nullptr;
    if (u8* e = handle_entry(w(o, 0x64))) fx = p8(w(e, 8));
    u8* s = p8(w(o, 0x50));
    const u8* t = p8(w(o, 0x68));
    const u32 dying = u32(at<be<u16>>(engine::c4_obj_parent_level(reinterpret_cast<ObjHdr*>(o)), 8)) & 2;
    if (!dying && fx && (t[1] & 8)) {
        w(fx, 4) = u32(w(fx, 4)) | orb::kFx2Stop;
        w(p8(w(fx, 0x10)), 0xf8) = 0u;
    }
    w(o, 0x50) = 0u;
    conc_state_free(s);
}

}  // namespace

// @gow2 00104af8  a burst: `damage` (scaled by the owner's listener slot 2 when the owner has one), owned by the
// handle `owner`, at `at`. The effect ("Effect Name") is made with the level of the template's WAD kind (else `level`
// and `inner`) entered: a plain effect handle either way (flag 1 for "Link Duration"); its instance moved to `at`
// (time group 2 when the owner is the player), its class-15 part's clips restarted (rate 0 for "Link Duration": the
// run seeks them, else 1). The command is created (creation callback conc_setup), given the effect's handle (+0x64),
// the template (+0x68), the owner (+0x6c) and the matrix (+0x70, read at once), set up, given the damage and the
// owner's team, and activated. Returns the effect's instance (null: no effect).
Instance* concussion_burst2(f32 damage, u32 owner_h, u8* inner, u8* level, const u8* t, const Mat4* m) {
    u8* owner = nullptr;
    if (!(owner_h & 0xe0000000u)) {
        if (u8* e = handle_entry(owner_h)) {
            owner = p8(w(e, 8));
            if (owner && u32(w(owner, 0x1b0)))
                damage = damage * engine::vcall<f32>(p8(w(owner, 0x1b0)), 2, s32(s8(t[1] & 0x40)));
        }
    }
    Instance* in = nullptr;
    orb::FxHandle2* fx = nullptr;
    if (w(t, 4)) {
        if (t[0x20]) {
            level = wad_level_by_kind2(t[0x20], nullptr);
            inner = nullptr;
        }
        level_enter(level);
        const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(t, 4)));
        if (inner) level_enter(inner);
        ObjClass* c22 = engine::class_by_type(22);
        fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
        orb::fx_handle_construct_def2(fx, def, (t[1] & 8) ? 1u : 0u);
        if (inner) {
            ObjClass* c1 = engine::class_by_type(1);
            c1->vt->slot_44(c1);
        }
        c22->vt->slot_44(c22);
        if (!fx || s32(u32(fx->flags)) < 0) fx = nullptr;   // NB a dead handle is forgotten, not freed
        else in = fx->instance.get();
    }
    ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(&conc_setup));
    u8* o = reinterpret_cast<u8*>(h);
    if (in) {
        if (owner && (u32(w(owner, 0x16c)) & 0x200000)) engine::instance_set_time_group2(in, 2);
        in->local = *m;
        touch(in);
        if (u8* part = first_child(in, 15)) {
            const s32 n = s32(w(p8(w(part, 0xd0)), 4));
            for (s32 i = 0; i != n && n > 0; ++i) {
                u8* list = p8(w(part, 0xd0));
                u8* clip = p8(w(p8(w(p8(w(list, 8)), u32(i) * 4)), 0x4c));
                if (!clip) continue;
                engine::anim_play_clip2(-1.0f, reinterpret_cast<engine::Obj*>(clip), 0, nullptr, 0, 1, 0);
                engine::anim_player_seek2(clip, 0.0f);
                f(clip, 0x2c) = (t[1] & 8) ? 0.0f : 1.0f;
            }
        }
    }
    w(o, 0x64) = fx ? u32(fx->handle) : 0u;
    w(o, 0x68) = addr_of(t);
    w(o, 0x6c) = owner_h;
    w(o, 0x70) = addr_of(m);
    conc_setup(o);
    if (u8* s = p8(w(o, 0x50))) {
        f(s, 0x2c) = damage;
        w(s, 0x30) = owner ? u32(w(p8(w(owner, 4)), 0xec)) : 0u;
    }
    ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    return in;
}

// @gow2 00105180  SCR_Concussion: a burst of the template at +0x74, its damage the hit entry's, at the owner's
// matrix (its world one when it follows a joint) or at the "Joint Name" joint's, the rotation dropped for "No
// Orient"; owned by the object, in its level. The command waits for good. NB the owner's handle is not checked.
void scr_concussion2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    const u32 h = w(o, 0x64);
    u8* owner = nullptr;
    if (!(h & 0xe0000000u))
        if (u8* e = handle_entry(h)) owner = p8(w(e, 8));
    auto* in = ptr<Instance>(u32(w(owner, 4)));
    engine::Model* model = in->model.get();
    Mat4 m;
    if (s16(in->joint) != -1) {
        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
        m = in->world;
    } else {
        m = in->local;
    }
    const u8* t = p8(w(o, 0x74));
    if (const u32 joint = w(t, 8)) {
        const s32 j = model_find_joint2(model, joint);
        if (j > -1) {
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            m = model->world_joints.get()[j];
        }
    }
    if (t[1] & 0x20)
        for (u32 i = 0; i < 12; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    ObjClass* c1 = engine::class_by_type(1);
    auto* inner = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(in)));
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(in)));
    const u8* entry = rel(t + 0xc);
    concussion_burst2(half(at<be<u16>>(entry, 0x16)), h, inner, p8(w(lvl, 0x88)), t, &m);
    at<be<s16>>(o, 0x2a) = -1;
}

namespace {

// @gow2 00106334  (run) a frame of the burst: k = time / duration (before this frame's step). After two frames'
// wait the time steps by the frame (the owner's time group: 2 for the player) and the track set flips. The type's
// shape is played from its keys (times 16): types 0 / 2 / 3 the radius about the centre; 1 a column of the first
// key's radius whose centre rises by k times the last key's; 4 / 5 a box whose centre is the facing turned by the
// key's angle, times the key's distance, from the centre (its radius: 4 the larger half size, 5 the half sizes'
// length / 2). A new segment empties the hit list but for the owner. The effect's instance (if any) is rebuilt from
// the facing with the y axis, its columns scaled by the shape (/ 16) for "Scale X/Y/Z"; for "Link Duration" its
// class-3 player and class-15 part's clips seek to k of their length. Then the level is queried in the sphere
// (report conc_report, skipping the owner's instance), and past the end the command ends.
void conc_run(u8* o) {
    u8* s = p8(w(o, 0x50));
    const f32 k = f32(f(s, 0x20)) / f32(f(s, 0x24));
    f32 cx = f(s, 0x10), cy = f(s, 0x14), cz = f(s, 0x18), cr = f(s, 0x1c);
    Instance* in = nullptr;
    if (u8* e = handle_entry(w(o, 0x64)); e && w(e, 8)) in = ptr<Instance>(u32(w(p8(w(e, 8)), 0x10)));
    const u8* t = p8(w(o, 0x68));
    s32 seg = -1;
    u8* owner = nullptr;
    if (!(u32(w(o, 0x6c)) & 0xe0000000u))
        if (u8* e = handle_entry(w(o, 0x6c))) owner = p8(w(e, 8));
    const u32 group = owner && (u32(w(owner, 0x16c)) & 0x200000) ? 2u : 1u;
    if (s8(s[0x5f]) < 0) s[0x5f] = u8(s[0x5f] + 1);
    if (s8(s[0x5f]) >= 0) {
        s[0x5e] = u8((s[0x5e] + 1) & 1);
        f(s, 0x20) = std::fmaf(f32(g_0056bafc[group]), f32(g_0056baf0), f(s, 0x20));
    }
    const f32 time = f(s, 0x20);
    const u32 cs = cur_set(s);
    switch (t[0]) {
    case 0:
    case 2:
    case 3: {
        u8* tr = scalar_tr(s, cs);
        track_eval(t, time, tr, &seg);
        track_scale(tr, 16.0f);
        cr = f(tr, 4);
        break;
    }
    case 1: {
        u8 a[8], b[8];
        w(a, 0) = kTrackScalar;
        w(b, 0) = kTrackScalar;
        cz = cz + 0.0f;
        cx = cx + 0.0f;
        track_eval(t, 0.0f, a, nullptr);
        f(a, 4) = f32(f(a, 4)) * 16.0f;
        track_eval(t, 10000.0f, b, nullptr);
        f(b, 4) = f32(f(b, 4)) * 16.0f;
        f(scalar_tr(s, cs), 4) = k * f32(f(b, 4));
        cr = f(a, 4);
        cy = cy + f32(f(scalar_tr(s, cs), 4));
        break;
    }
    case 4: {
        u8* tr = tr4(s, cs);
        track_eval(t, time, tr, &seg);
        track_scale(tr, 16.0f);
        Mat4 r;
        for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        engine::mat_rotation(0.0f, f32(f(tr, 0xc)) / 360.0f * kPi2, 0.0f, &r);
        const f32 hw = f(tr, 4), hh = f(tr, 8);
        cr = (hw > hh ? hw : hh) * 0.5f;
        const f32 dx = f(s, 0), dy = f(s, 4), dz = f(s, 8), dw = f(s, 0xc);
        const f32 vx = std::fmaf(dw, r.m[12], std::fmaf(dz, r.m[8], std::fmaf(dx, r.m[0], dy * f32(r.m[4]))));
        const f32 vy = std::fmaf(dw, r.m[13], std::fmaf(dz, r.m[9], std::fmaf(dx, r.m[1], dy * f32(r.m[5]))));
        const f32 vz = std::fmaf(dw, r.m[14], std::fmaf(dz, r.m[10], std::fmaf(dx, r.m[2], dy * f32(r.m[6]))));
        const f32 d = f(tr, 0x10);
        cz = std::fmaf(vz, d, cz);
        cx = std::fmaf(vx, d, cx);
        cy = std::fmaf(vy, d, cy);
        break;
    }
    case 5: {
        u8* tr = tr5(s, cs);
        track_eval(t, time, tr, &seg);
        track_scale(tr, 16.0f);
        Mat4 r;
        for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        engine::mat_rotation(0.0f, f32(f(tr, 0x10)) / 360.0f * kPi2, 0.0f, &r);
        const f32 dx = f(s, 0), dy = f(s, 4), dz = f(s, 8), dw = f(s, 0xc);
        const f32 vx = std::fmaf(dw, r.m[12], std::fmaf(dz, r.m[8], std::fmaf(dx, r.m[0], dy * f32(r.m[4]))));
        const f32 vy = std::fmaf(dw, r.m[13], std::fmaf(dz, r.m[9], std::fmaf(dx, r.m[1], dy * f32(r.m[5]))));
        const f32 vz = std::fmaf(dw, r.m[14], std::fmaf(dz, r.m[10], std::fmaf(dx, r.m[2], dy * f32(r.m[6]))));
        const f32 ax = f32(f(tr, 4)) * 0.5f, ay = f32(f(tr, 8)) * 0.5f, az = f32(f(tr, 0xc)) * 0.5f;
        const f32 d = f(tr, 0x14);
        cx = std::fmaf(vx, d, cx);
        cz = std::fmaf(vz, d, cz);
        cy = std::fmaf(vy, d, cy);
        cr = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
        break;
    }
    default:
        break;
    }
    if (s32(u32(w(s, 0x28))) != seg) {
        w(s, 0x28) = u32(seg);
        at<be<u16>>(s, 0x5c) = 1;
    }
    if (in) {
        const u32 fl = t[1];
        if (fl & 7) {
            f32 sx = 1.0f, sy = 1.0f, sz = 1.0f;
            if (t[0] == 4) {
                u8* tr = tr4(s, cs);
                if (fl & 1) sx = f32(f(tr, 4)) * 0.0625f;
                if (fl & 2) sy = f32(f(tr, 8)) * 0.0625f;
                if (fl & 4) {
                    const f32 a = f(tr, 4), b = f(tr, 8);
                    sz = (a > b ? a : b) * 0.0625f;
                }
            } else if (t[0] == 5) {
                u8* tr = tr5(s, cs);
                if (fl & 1) sx = f32(f(tr, 4)) * 0.0625f;
                if (fl & 2) sy = f32(f(tr, 8)) * 0.0625f;
                if (fl & 4) sz = f32(f(tr, 0xc)) * 0.0625f;
            } else {
                const f32 v = f(scalar_tr(s, cs), 4);
                if (fl & 1) sx = v * 0.0625f;
                if (fl & 2) sy = v * 0.0625f;
                if (fl & 4) sz = v * 0.0625f;
            }
            // row 0 = the y axis x the facing, row 1 = the y axis, row 2 = the facing; column j scaled by s[j]
            const f32 dx = f(s, 0), dy = f(s, 4), dz = f(s, 8), dw = f(s, 0xc);
            Mat4& m = in->local;
            m.m[0] = sx * (dz - dy * 0.0f);
            m.m[1] = sy * std::fmaf(dx, 0.0f, -(dz * 0.0f));
            m.m[2] = sz * (dy * 0.0f - dx);
            m.m[3] = 0.0f;
            m.m[4] = sx * 0.0f;
            m.m[5] = sy * 1.0f;
            m.m[6] = sz * 0.0f;
            m.m[7] = 0.0f;
            m.m[8] = sx * dx;
            m.m[9] = sy * dy;
            m.m[10] = sz * dz;
            m.m[11] = dw;
            for (u32 j = 0; j < 4; ++j) m.m[12 + j] = f(s, 0x10 + j * 4);
            touch(in);
        }
        if (u8* player = first_child(in, 3); player && (t[1] & 8))
            engine::anim_player_seek2(player, k * engine::anim_player_length2(player));
        if (u8* part = first_child(in, 15); part && (t[1] & 8)) {
            const s32 n = s32(w(p8(w(part, 0xd0)), 4));
            for (s32 i = 0; i != n && n > 0; ++i) {
                u8* list = p8(w(part, 0xd0));
                u8* clip = p8(w(p8(w(p8(w(list, 8)), u32(i) * 4)), 0x4c));
                if (!clip) continue;
                engine::anim_player_seek2(clip, k * engine::anim_player_length2(clip));
            }
        }
    }
    CollQuery2& q = coll_query2();
    q._00 = 0x100003;
    q.report = conc_report;
    q._10[1] = owner ? u32(w(owner, 4)) : 0u;
    q._20 = 0;
    q.data = addr_of(o);
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    level_touch_spheres2(cr, u32(g_006b9ce8), Vec4{cx, cy, cz, cr});
    if (f32(f(s, 0x20)) / f32(f(s, 0x24)) > 1.0f) at<be<u16>>(o, 4) = u16(at<be<u16>>(o, 4) | 3);
}

// @gow2 00103c68  p on the inner side of the plane through a with normal n ((p - a) . n <= 0)
bool behind(const Vec4& a, const Vec4& n, const Vec4& p) {
    const f32 d = std::fmaf(f32(p.z) - f32(a.z), n.z,
                            std::fmaf(f32(p.x) - f32(a.x), n.x, (f32(p.y) - f32(a.y)) * f32(n.y)));
    return d < 0.0f || d == 0.0f;
}
Vec4 sub(const Vec4& a, const Vec4& b) { return Vec4{f32(a.x) - f32(b.x), f32(a.y) - f32(b.y), f32(a.z) - f32(b.z), 0.0f}; }
// u x v as the PS3 rounds it (each term a multiply-subtract)
Vec4 cross(const Vec4& u, const Vec4& v) {
    return Vec4{std::fmaf(u.y, v.z, -(f32(u.z) * f32(v.y))), std::fmaf(u.z, v.x, -(f32(u.x) * f32(v.z))),
                std::fmaf(u.x, v.y, -(f32(u.y) * f32(v.x))), 0.0f};
}

// @gow2 00103cc4  p inside the six-sided cell between the quads a[0..3] and b[0..3] (b[i] across from a[i])
bool in_cell(const Vec4* a, const Vec4* b, const Vec4& p) {
    if (!behind(a[0], cross(sub(a[3], a[0]), sub(a[1], a[0])), p)) return false;
    if (!behind(b[0], cross(sub(b[1], b[0]), sub(b[3], b[0])), p)) return false;
    if (!behind(a[0], cross(sub(a[1], a[0]), sub(b[0], a[0])), p)) return false;
    if (!behind(a[1], cross(sub(a[2], a[1]), sub(b[1], a[1])), p)) return false;
    if (!behind(a[2], cross(sub(a[3], a[2]), sub(b[2], a[2])), p)) return false;
    return behind(a[3], cross(sub(a[0], a[3]), sub(b[3], a[3])), p);
}

// the facing turned about y by `angle` degrees (row vector times the rotation, w included)
Vec4 turned(u8* s, f32 angle) {
    Mat4 r;
    for (u32 i = 0; i < 16; ++i) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    engine::mat_rotation(0.0f, angle / 360.0f * kPi2, 0.0f, &r);
    const f32 dx = f(s, 0), dy = f(s, 4), dz = f(s, 8), dw = f(s, 0xc);
    return Vec4{std::fmaf(dw, r.m[12], std::fmaf(dz, r.m[8], std::fmaf(dx, r.m[0], dy * f32(r.m[4])))),
                std::fmaf(dw, r.m[13], std::fmaf(dz, r.m[9], std::fmaf(dx, r.m[1], dy * f32(r.m[5])))),
                std::fmaf(dw, r.m[14], std::fmaf(dz, r.m[10], std::fmaf(dx, r.m[2], dy * f32(r.m[6])))),
                std::fmaf(dw, r.m[15], std::fmaf(dz, r.m[11], std::fmaf(dx, r.m[3], dy * f32(r.m[7]))))};
}

Vec4 vadd(const Vec4& a, const Vec4& b) { return Vec4{f32(a.x) + f32(b.x), f32(a.y) + f32(b.y), f32(a.z) + f32(b.z), 0.0f}; }
Vec4 vsub(const Vec4& a, const Vec4& b) { return Vec4{f32(a.x) - f32(b.x), f32(a.y) - f32(b.y), f32(a.z) - f32(b.z), 0.0f}; }
Vec4 vmul(const Vec4& a, f32 k) { return Vec4{f32(a.x) * k, f32(a.y) * k, f32(a.z) * k, 0.0f}; }
// v x (0, 1, 0) as the PS3 writes it (with the zero terms)
Vec4 side_of(const Vec4& v) {
    return Vec4{f32(v.y) * 0.0f - f32(v.z), std::fmaf(v.z, 0.0f, -(f32(v.x) * 0.0f)), f32(v.x) - f32(v.y) * 0.0f, 0.0f};
}
Vec4 norm3(const Vec4& v) {
    const f32 l = std::sqrt(std::fmaf(v.z, v.z, std::fmaf(v.y, v.y, f32(v.x) * f32(v.x))));
    if (l == 0.0f) return v;
    const f32 inv = 1.0f / l;
    return Vec4{f32(v.x) * inv, f32(v.y) * inv, f32(v.z) * inv, 0.0f};
}

// type 4's quad of a track set (the box's face at this key): the turned facing v (its middle M the centre plus v
// times the distance), the side S = (v x up) times the half width, U = (S x v) times the half height (NB not
// normalised: it carries the half width too); the corners M - S - U, M - S + U, M + S + U, M + S - U
void quad4(u8* s, u8* tr, Vec4* q) {
    const Vec4 v = turned(s, f(tr, 0xc));
    const f32 hw = f32(f(tr, 4)) * 0.5f, hh = f32(f(tr, 8)) * 0.5f, d = f(tr, 0x10);
    const Vec4 m{std::fmaf(v.x, d, f(s, 0x10)), std::fmaf(v.y, d, f(s, 0x14)), std::fmaf(v.z, d, f(s, 0x18)), 0.0f};
    const Vec4 sd = vmul(side_of(v), hw);
    const Vec4 u = vmul(cross(sd, v), hh);
    q[0] = vsub(vsub(m, sd), u);
    q[1] = vadd(vsub(m, sd), u);
    q[2] = vadd(vadd(m, sd), u);
    q[3] = vsub(vadd(m, sd), u);
}

// type 5's box: the turned facing v, the side A = (v x up) normalised times half x, B = (A x v) normalised times
// half y, N = v times half z; the middle M is the centre plus v times the distance. The near quad (q[0..3]) is
// M - N -/+ ..., the far one (q[4..7]) M + N: each A- B-, A- B+, A+ B+, A+ B-
void box5(u8* s, u8* tr, Vec4* q) {
    const Vec4 v = turned(s, f(tr, 0x10));
    const Vec4 a = norm3(side_of(v));
    const Vec4 b = norm3(cross(a, v));
    const f32 ha = f32(f(tr, 4)) * 0.5f, hb = f32(f(tr, 8)) * 0.5f, hc = f32(f(tr, 0xc)) * 0.5f, d = f(tr, 0x14);
    const Vec4 m{std::fmaf(v.x, d, f(s, 0x10)), std::fmaf(v.y, d, f(s, 0x14)), std::fmaf(v.z, d, f(s, 0x18)), 0.0f};
    const Vec4 A = vmul(a, ha), B = vmul(b, hb), N = vmul(v, hc);
    const Vec4 lo = vsub(m, A), hi = vadd(m, A);
    const Vec4 c[4] = {vsub(lo, B), vadd(lo, B), vadd(hi, B), vsub(hi, B)};
    for (u32 i = 0; i < 4; ++i) {
        q[i] = vsub(c[i], N);
        q[4 + i] = vadd(c[i], N);
    }
}

// @gow2 00104338  a blocked burst: the creature's moves hear event 0x12 (the template's move number)
void conc_blocked(u8* c, const u8* t, Vec4 /*n*/) {
    if (u8* hv = p8(w(c, 0x1c0))) hv_move_event2(hv, 0x12, 0, s32(s8(t[0x14])), -1, -1, 0);
}

// @gow2 00104394  a creature caught by the burst. With a stun time (+0x10): a creature that can be stunned
// (instance +0xec 0x80000) is stunned for it by the owner's instance, and its moves hear event 0x15 (the owner's
// class). Otherwise its moves take the hit entry's damage (the state's), pushed along n, the owner's team; flags 1
// the owner and the creature are friends (instance flag 1 both), 2 a strong entry (+0x19 0x40). Returns the damage
// dealt.
f32 conc_hit(u8* owner, u8* c, u8* s, const u8* t, Vec4 n) {
    const f32 stun = f(t, 0x10);
    u8* hv = p8(w(c, 0x1c0));
    if (stun != 0.0f) {
        if (!(u32(w(p8(w(c, 4)), 0xec)) & 0x80000)) return 0.0f;
        creature_stun2(stun, c, owner ? p8(w(owner, 4)) : nullptr, addr_of(s), 0);
        if (!hv) return 0.0f;
        s32 cls = -1;
        if (owner && w(owner, 0x1c0)) cls = hv_target_class2(p8(w(owner, 0x1c0)));
        hv_move_event2(hv, 0x15, addr_of(owner), s32(s8(t[0x14])), cls, -1, 0);
        return 0.0f;
    }
    if (!hv) return 0.0f;
    const u8* entry = rel(t + 0xc);
    u32 flags = (entry[0x19] & 0x40) ? 2u : 0u;
    s32 cls = -1;
    if (owner) {
        if (u32(w(p8(w(c, 4)), 0xec)) & u32(w(p8(w(owner, 4)), 0xec)) & 1) flags |= 1;
        cls = obj_def_class2(owner);
    }
    return hv_hit_pushed2(f(s, 0x2c), hv, addr_of(owner), s32(s8(t[0x14])), cls, rel(t + 0xc), n, w(s, 0x30), flags);
}

// @gow2 00105508  the burst's query report: a shape with no instance (or ten hits) stops the query (12); an instance
// already hit, or a material that cannot be hit, is skipped (11). A plain instance (no +0xec 0x1880000) gets the
// damage message 0x40f (the player owning the burst counts it, 0x8a4d4). A creature (the first object handle in the
// instance's ring) is tested by its point (the hit's point; its radius the hit's +0x20) against the type's shape:
// 0 the ring between the radius this frame and last (flat distance, within 32 vertically), 3 the same in 3D (any
// height), 2 the cone of half "angle" (+0x24) between 0.9 and 1.1 of the radius, within 32 vertically, 1 the
// column of the first key's radius (the point at most its radius above / below the rising centre), 4 the cell swept
// between last frame's quad and this one's, 5 the box. A creature that blocks (the entry not unblockable: the
// template's block mask in its moves, else its listener) gets event 0x12; else it is hit (conc_hit) and counted.
s32 conc_report() {
    CollQuery2& q = coll_query2();
    CollHit2& hit = coll_hit2();
    u8* o = p8(q.data);
    const u8* t = p8(w(o, 0x68));
    u8* s = p8(w(o, 0x50));
    if (!u32(hit.shape)) return engine::kCollStop;
    const u32 inst = w(p8(hit.shape), 0x18);
    if (!inst) return engine::kCollStop;
    const u32 nh = at<be<u16>>(s, 0x5c);
    if (nh > 9) return engine::kCollStop;
    for (u32 i = 0; i < nh; ++i)
        if (u32(w(s, 0x34 + i * 4)) == inst) return engine::kCollContinue;
    if (!(u32(w(p8(u32(hit.material) + u32(g_0057683c)), 0)) & 1)) return engine::kCollContinue;
    u8* owner = nullptr;
    u32 player = 0;
    if (!(u32(w(o, 0x6c)) & 0xe0000000u)) {
        if (u8* e = handle_entry(w(o, 0x6c))) {
            owner = p8(w(e, 8));
            if (owner) player = u32(w(owner, 0x16c)) & 0x200000;
        }
    }
    u8* in = p8(inst);
    if (!(u32(w(in, 0xec)) & 0x1880000)) {
        struct {
            be<u16> kind;
            u16 _02;
            be<u32> v[4];
        } msg{};
        msg.kind = 0x40f;
        msg.v[0] = to_s64_low(f(s, 0x2c));
        hit_add(s, inst);
        if (player) player_hits_add2(1.0f, u32(g_00577968), in);
        engine::message_post2(engine::class_by_type(19), in, &msg);
        return 0;
    }
    u32 h = 0;
    if (u8* head = p8(w(in, 0xf4))) {
        for (u8* e = p8(w(head, 0)); e != head; e = p8(w(e, 0))) {
            if (!(u32(w(e, 8)) & 0xe0000000u)) {
                h = w(e, 8);
                break;
            }
        }
    }
    u8* c = handle_obj(h);
    if (!c) return 0;
    const Vec4 p = hit.point;
    const f32 r = hit.t;
    const f32 px = f(s, 0x10), py = f(s, 0x14), pz = f(s, 0x18), pw = f(s, 0x1c);
    f32 dx, dy, dz, dw;
    if (t[0] == 1) {
        dz = f32(p.z) - (pz + 0.0f);
        dw = f32(p.w) - (pw + 0.0f);
        dx = f32(p.x) - (px + 0.0f);
        dy = f32(p.y) - (py + f32(f(scalar_tr(s, cur_set(s)), 4)));
    } else {
        dw = f32(p.w) - pw;
        dz = f32(p.z) - pz;
        dy = f32(p.y) - py;
        dx = f32(p.x) - px;
    }
    const f32 dx2 = dx * dx, dz2 = dz * dz;
    const f32 d = std::sqrt(std::fmaf(dy, dy, dx2) + dz2);
    Vec4 nrm{0.0f, 0.0f, 1.0f, 0.0f};
    if (d > 0.0001f || d == 0.0001f) nrm = Vec4{dx / d, dy / d, dz / d, dw / d};
    bool in_shape = false;
    switch (t[0]) {
    case 0:
    case 3: {
        const f32 dist = t[0] == 0 ? std::sqrt(dz2 + (dx2 + 0.0f)) : d;
        const f32 a = f(scalar_tr(s, cur_set(s)), 4), b = f(scalar_tr(s, other_set(s)), 4);
        const f32 lo = b > a ? a : b;
        const f32 hi = b < a ? a : b;
        if (!(dist + r > lo || dist + r == lo)) return 0;
        if (!(dist - r < hi || dist - r == hi)) return 0;
        in_shape = t[0] == 3 || std::fabs(f32(p.y) - py) < 32.0f;
        break;
    }
    case 2: {
        const f32 cone = math::sin_cos(f(t, 0x24) * 0.5f / 180.0f * 3.14159274f, 1);
        f32 hx = dx, hz = dz, hy = 0.0f;
        const f32 flat = std::sqrt(dz2 + (dx2 + 0.0f));
        if (flat != 0.0f) {
            const f32 inv = 1.0f / flat;
            hz = inv * dz;
            hx = dx * inv;
            hy = inv * 0.0f;
        }
        const f32 rad = f(scalar_tr(s, cur_set(s)), 4);
        if (rad * 0.9f >= d) return 0;
        if (!(rad * 1.1f > d)) return 0;
        if (!(std::fabs(f32(p.y) - py) < 32.0f)) return 0;
        in_shape = cone < std::fmaf(hz, f(s, 8), std::fmaf(hx, f(s, 0), hy * f32(f(s, 4))));
        break;
    }
    case 1: {
        u8 a[8];
        w(a, 0) = kTrackScalar;
        track_eval(t, 0.0f, a, nullptr);
        const f32 rad = f32(f(a, 4)) * 16.0f;
        const bool vert = std::fabs(dy) - r < 0.0f || std::fabs(dy) - r == 0.0f;
        const f32 flat = std::sqrt(dz2 + (dx2 + 0.0f)) - r;
        in_shape = vert && (rad > flat || rad == flat);
        break;
    }
    case 4: {
        Vec4 qa[4], qb[4];
        quad4(s, tr4(s, other_set(s)), qa);
        quad4(s, tr4(s, cur_set(s)), qb);
        in_shape = in_cell(qa, qb, p);
        break;
    }
    case 5: {
        Vec4 box[8];
        box5(s, tr5(s, cur_set(s)), box);
        in_shape = in_cell(box, box + 4, p);
        break;
    }
    default:
        return 0;
    }
    if (!in_shape) return 0;
    const u8* entry = rel(t + 0xc);
    bool blocked = false;
    if (!(entry[0x19] & 0x10)) {
        if (u8* hv = p8(w(c, 0x1c0))) {
            const u32 mask = w(t, 0x18);
            u32 v = w(p8(w(hv, 0x44)), 0x10);
            u8* headm = hv + 0xa8;
            for (u8* nd = p8(w(headm, 0)); nd != headm; nd = p8(w(nd, 0))) v |= u32(w(p8(w(nd, 8)), 0x10));
            blocked = (mask & v) != 0 ||
                      hv_try_block2(hv, owner ? p8(w(owner, 4)) : in, 0, s32(s8(t[0x14])), mask) != 0;
        }
    }
    if (blocked) {
        conc_blocked(c, t, nrm);
        return 0;
    }
    const f32 dealt = conc_hit(owner, c, s, t, nrm);
    hit_add(s, inst);
    if (player && dealt != 0.0f) player_hits_add2(1.0f, u32(g_00577968), in);
    return 0;
}

}  // namespace

// @gow2 0011e3a8  (GOW1 scr_explode_death 0xf22b0) SCR_ExplodeDeath: message 0x412 to the creature its handle (+0x64)
// names, then done (+0x2a -1). NB a dead creature's handle reads the instance of a null object (address 4) on the PS3;
// here it is 0
void scr_explode_death2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    u8* creature = handle_obj(w(o, 0x64));
    struct {
        be<u16> type;
        u8 _pad[2];
        be<u32> a, b, c, d;
    } msg{};
    msg.type = 0x412;
    engine::message_post2(engine::class_by_type(19), creature ? p8(w(creature, 4)) : nullptr, &msg);
    at<be<s16>>(o, 0x2a) = s16(-1);
}

}  // namespace gowc::game
