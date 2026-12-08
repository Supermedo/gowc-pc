// SuperMedo God of War Collection PC - decompiled GOW1: a creature stance's frame (0xbc474) and what it uses:
// the animation player's per-clip seek / rate (0x117b7c / 0x117d0c over the channels' 0x122e8c / 0x121b44),
// the stance's seek / rate of its clip (0xbb878 / 0xbb8d0) and its state events (0xbbd5c).
//
// The stance (game/creature_stance.cpp, 0xe8 bytes) is used here by offset:
//   +0x88 creature, +0x8c held object, +0x94 the event whose sound plays on the second body, +0x98 the state
//   records (36 bytes: +0x18 flags, +0x1c a byte table of next states, +0x20 the state after the clip),
//   +0x9c the AI table (+8 + set * 4: the set's states, 28 bytes: +8 an event ring, +0x10 the clip, +0x14 1 =
//   the clip is seeked, not played), +0xa0 the set, +0xa4 the animation player, +0xa8 1 = blends only,
//   +0xac the state record, +0xb0 the state, +0xb4 the clip, +0xb8 the state's speed, +0xbc the clip's point
//   at the last frame, +0xc0, +0xc4 the playing eval, +0xd4 1 = an eval is held, +0xd6 the state (-1 none),
//   +0xd8 the wanted state, +0xda the state that ended, +0xdc the events that fired (one bit each).
// State events (ring nodes: +0 next, +0xa the blend pick they belong to, +0xc a hash, +0x12 a half-float,
// +0x14 / +0x16 the window in the clip (0..65535), +0x1b the action, +0x1c the body).
#include <bit>
#include <cmath>

#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/object.h"

namespace gowc::game {
struct CreatureStance;
void stance_drop_held(CreatureStance* s);    // 0xbb3f4 creature_stance.cpp
void stance_stop_sound(CreatureStance* s);   // 0xbb41c creature_stance.cpp
}

namespace gowc::engine {
void class3_channel_tell_done(u8* ch, f32 a, f32 b);   // 0x120a38 world_class.cpp

// @gow1 001aebd8  a class-26 sound's pitch (+0xa8)
void c26_obj_set_pitch(void* o, s32 v) { *reinterpret_cast<be<s32>*>(static_cast<u8*>(o) + 0xa8) = v; }

}  // namespace gowc::engine

namespace gowc::foe {

namespace {

template <typename T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u8* at(u8* o, u32 off) { return ptr<u8>(u32(fld<be<u32>>(o, off))); }
f32 getf(u8* o, u32 off) { return fld<be<f32>>(o, off); }
void setf(u8* o, u32 off, f32 v) { fld<be<f32>>(o, off) = v; }
f32 clip_len(u8* e) { u8* c = at(e, 0x3c); return c ? getf(c, 0x1c) : 0.0f; }

f32 half(u16 h) {
    const u32 bits = (u32(h) << 16 & 0x80000000u) | (u32(h) << 13 & 0x0fffe000u);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// slw / rotlw as the PPC does them
u32 bit_of(s32 i) { return (u32(i) & 63) < 32 ? 1u << (u32(i) & 31) : 0u; }
u32 clear_mask(s32 i) { return std::rotl(0xfffffffeu, s32(u32(i) & 31)); }

// a clip index of the channel's record resolved through its groups (record +0x12 count, +0x18 offsets; a
// group: +8 flags, +0xc count, +0x30 offsets). *group is the group when it is a blend group (flag 0x20)
u8* resolve_clip(u8* ch, u32 idx, u8** group) {
    u8* rec = at(ch, 0xc);
    *group = nullptr;
    const u32 n = fld<be<u16>>(rec, 0x12);
    for (u32 k = 0; k < n; ++k) {
        u8* g = ptr<u8>(addr_of(rec) + u32(fld<be<u32>>(rec, 0x18 + k * 4)));
        const u32 cnt = fld<be<u32>>(g, 0xc);
        if (idx < cnt) {
            const u32 f = fld<be<u32>>(g, 8);
            if (f & 0x20000) return nullptr;
            if (f & 0x20) *group = g;
            return ptr<u8>(addr_of(g) + u32(fld<be<u32>>(g, 0x30 + idx * 4)));
        }
        idx -= cnt;
    }
    return nullptr;
}

// every live eval (+0x30 without 0x90) of the channel's tracks playing `clip` (or, on a blend track of
// `group`, all of them) given to fn
template <typename Fn>
void for_clip_evals(u8* ch, u8* clip, u8* group, Fn fn) {
    u8* end = ch + 0x14;
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); t != end; t = node(fld<be<u32>>(t, 4))) {
        const u32 tf = fld<be<u32>>(t, 0x14);
        if (tf & 0x90) continue;
        const bool blend = (tf & 0x20) != 0;
        if (blend && (!(tf & 0x40000) || at(t, 0x20) != group)) continue;
        u8* eend = t + 8;
        for (u8* e = node(fld<be<u32>>(t, 0xc)); e != eend; e = node(fld<be<u32>>(e, 4))) {
            if (!blend && at(e, 0x3c) != clip) continue;
            if (u32(fld<be<u32>>(e, 0x30)) & 0x90) continue;
            fn(e);
        }
    }
}

}  // namespace

// @gow1 00122e8c  the channel's evals of clip `idx` seeked to `t` (held under the length plus a frame)
void anim_channel_seek_clip(u8* ch, u32 idx, f32 t) {
    u8* group;
    u8* clip = resolve_clip(ch, idx, &group);
    for_clip_evals(ch, clip, group, [&](u8* e) {
        const f32 end = clip_len(e) + engine::class3_eval_dt(e);
        setf(e, 0xc, t >= end ? end : t);
    });
}

// @gow1 00121b44  the channel's evals of clip `idx` given the rate `rate`
void anim_channel_clip_rate(u8* ch, u32 idx, f32 rate) {
    u8* group;
    u8* clip = resolve_clip(ch, idx, &group);
    for_clip_evals(ch, clip, group, [&](u8* e) { setf(e, 0x10, rate); });
}

// @gow1 00117b7c @gow2-open 0020f140  every channel of the player: clip `idx` seeked to `t`
void anim_player_seek_clip(void* player, u32 idx, f32 t) {
    u8* head = static_cast<u8*>(player) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0))
        anim_channel_seek_clip(node(l), idx, t);
}

// @gow1 00117d0c  (GOW2 0x20e3ec: gow2/engine/anim_clip_evals2.cpp) every channel of the player: clip `idx` given the rate `rate`
void anim_player_clip_rate(void* player, u32 idx, f32 rate) {
    u8* head = static_cast<u8*>(player) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0))
        anim_channel_clip_rate(node(l), idx, rate);
}

// @gow1 000bb878  the stance's clip seeked to `frac` of its length
void stance_seek(void* stance, f32 frac) {
    u8* s = static_cast<u8*>(stance);
    anim_player_seek_clip(at(s, 0xa4), u32(fld<be<s32>>(s, 0xb4)), clip_len(at(s, 0xc4)) * frac);
}

// @gow1 000bb8d0  the stance's clip given the rate `rate`
void stance_rate(void* stance, f32 rate) {
    u8* s = static_cast<u8*>(stance);
    anim_player_clip_rate(at(s, 0xa4), u32(fld<be<s32>>(s, 0xb4)), rate);
}

// @gow1 000bbd5c  state event `idx` fires: marked in +0xdc, then its action (1 an effect at a joint, 2 a step
// sound by the creature's speed, 3 a sound, 4 an effect, 5..7 material sounds, 8 ..., 9 the creature's own
// sound when it walks, 10 the creature's +0x334 set from the half-float, and the mark cleared)
void stance_fire_event(u8* s, u8* ev, s32 idx) {
    const u32 bit = bit_of(idx);
    fld<be<u32>>(s, 0xdc) = u32(fld<be<u32>>(s, 0xdc)) | bit;
    auto* cr = reinterpret_cast<engine::Actor*>(at(s, 0x88));
    const u32 hash = fld<be<u32>>(ev, 0xc);
    switch (fld<u8>(ev, 0x1b)) {
    case 1: creature_joint_fx_hash(cr, hash, -1); break;
    case 2: {
        u8* c = at(s, 0x88);
        const f32 sp = std::sqrt(std::fmaf(getf(c, 0xe0), getf(c, 0xe0),
                                           std::fmaf(getf(c, 0xd8), getf(c, 0xd8), getf(c, 0xdc) * getf(c, 0xdc))));
        s32 n = s32((sp * 3.0f) / (getf(c, 0x150) * 16.0f));
        if (n <= 0) n = 0;
        else if (n != 1) n = 2;
        stance_event_sound(s, ev, nullptr, n);
        break;
    }
    case 3: stance_event_sound(s, ev, nullptr, -1); break;
    case 4: stance_event_script(s, ev); break;
    case 5: creature_material_sound(cr, hash, 4); break;
    case 6: creature_material_sound(cr, hash, 5); break;
    case 7: creature_material_sound(cr, hash, 6); break;
    case 8: creature_ride_fx(cr, hash); break;
    case 9: {
        u8* c = at(s, 0x88);
        if (!(u32(fld<be<u32>>(c, 0x160)) & 0x400)) break;
        u8* o = engine::vcall<u8*>(c, 6);
        auto* name = reinterpret_cast<const char*>(at(o, 0x2b4) + 0x3c);
        if (name[0]) stance_event_sound(s, ev, name, -1);
        break;
    }
    case 10:
        setf(at(s, 0x88), 0x334, half(fld<be<u16>>(ev, 0x12)));
        fld<be<u32>>(s, 0xdc) = u32(fld<be<u32>>(s, 0xdc)) & ~bit;
        break;
    default: break;
    }
}

// @gow1 000bc474  the stance's frame: the player's rate set to t, the blends run (a..h, flags 0x80e00); a
// state (+0xd6) plays its clip (seeked by `a` for seek states, else at the speed `g` asks for), moves on to the
// wanted / next state when its speed ran out, and fires its events whose window holds the clip's point (an
// event is fired once per pass; it re-arms when the point leaves its window while `a` is 0..1). Returns the
// state's distance this frame (its clip length times its speed; 0 without a state)
f32 stance_frame(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, f32 h, f32 t, void* stance, void* actor) {
    u8* s = static_cast<u8*>(stance);
    u8* cr = static_cast<u8*>(actor);
    auto* gs = reinterpret_cast<game::CreatureStance*>(s);
    u8* anim = at(s, 0xa4);
    setf(anim, 0x3c, t);
    constexpr u32 kBlend = 0x80e00;
    if (u32(fld<be<u32>>(s, 0xa8)) == 1) {
        anim_player_blend(anim, b, c, d, e, f, g, h, kBlend);
        if (a >= 0.0f) {
            stance_seek(s, a);
            stance_rate(s, 0.0f);
        }
        setf(s, 0xb8, 0.0f);
        fld<be<s16>>(s, 0xda) = -1;
        fld<be<s16>>(s, 0xd6) = -1;
        game::stance_drop_held(gs);
        game::stance_stop_sound(gs);
        setf(s, 0xbc, 0.0f);
        fld<be<u32>>(s, 0xdc) = 0;
        return 0.0f;
    }

    f32 point = 0.0f;
    if (u16(fld<be<u16>>(s, 0xd4))) {
        u8* ev = at(s, 0xc4);
        point = getf(ev, 0xc) / clip_len(ev);
    }
    if (u16(fld<be<u16>>(s, 0xd6)) != 0xffff) {
        if (getf(s, 0xbc) > point && (a < 0.0f || !(a <= 1.0f))) {
            // the clip wrapped: the events re-arm
            setf(s, 0xbc, 0.0f);
            fld<be<u32>>(s, 0xdc) = 0;
            game::stance_drop_held(gs);
        }
        setf(s, 0xbc, point);
    }

    if (getf(s, 0xb8) <= 0.0f) {
        // the state's speed ran out: the wanted state (through the record's table), or the record's next one
        // once the clip played to its end
        const u16 want = fld<be<u16>>(s, 0xd8);
        const u16 cur = fld<be<u16>>(s, 0xd6);
        bool change = false;
        if (want == cur) {
            u8* rec = at(s, 0xac);
            if (rec && s32(fld<be<s32>>(rec, 0x20)) != -1 && point >= 1.0f) {
                fld<be<u16>>(s, 0xda) = cur;
                fld<be<u16>>(s, 0xd6) = u16(u32(fld<be<u32>>(rec, 0x20)));
                change = true;
            }
        } else if (u16(fld<be<u16>>(s, 0xda)) != want) {
            fld<be<s16>>(s, 0xda) = -1;
            u8* rec = at(s, 0xac);
            u8* table = rec ? at(rec, 0x1c) : nullptr;
            if (table) {
                const s16 v = s8(table[want]);
                fld<be<s16>>(s, 0xd8) = v;
                fld<be<s16>>(s, 0xd6) = v;
            } else {
                fld<be<u16>>(s, 0xd6) = want;
            }
            change = true;
        }
        if (change) {
            game::stance_drop_held(gs);
            game::stance_stop_sound(gs);
            fld<be<u32>>(s, 0xdc) = 0;
            setf(s, 0xbc, 0.0f);
            const u32 st = u16(fld<be<u16>>(s, 0xd6));
            u8* states = at(at(s, 0x9c) + 8 + s32(s16(fld<be<s16>>(s, 0xa0))) * 4, 0);
            u8* state = states + st * 28;
            u8* old = at(s, 0xb0);
            const s32 old_clip = old ? s32(fld<be<s32>>(old, 0x10)) : -1;
            const s32 clip = fld<be<s32>>(state, 0x10);
            if (clip == old_clip || clip == -1) {
                point = 0.0f;
            } else {
                fld<be<u32>>(s, 0xb0) = addr_of(state);
                u8* rec = at(s, 0x98) + st * 36;
                fld<be<u32>>(s, 0xac) = addr_of(rec);
                fld<be<u32>>(s, 0xc0) = 0;
                fld<be<s32>>(s, 0xb4) = clip;
                bep<engine::Obj> out[0x40];
                engine::anim_play_clip(reinterpret_cast<engine::Obj*>(anim), u32(clip), out, 0x40, 1, 0);
                if (u16(fld<be<u16>>(s, 0xd4))) fld<be<u32>>(at(s, 0xc4), 0x44) = 0;
                u8* ev = reinterpret_cast<u8*>(out[0].get());
                fld<be<u32>>(s, 0xc4) = addr_of(ev);
                fld<be<u16>>(s, 0xd4) = 1;
                if (s32(fld<be<s32>>(state, 0x14)) == 1) fld<be<u32>>(ev, 0x44) = addr_of(s);
                if (u32(fld<be<u32>>(rec, 0x18)) & 8) setf(at(at(s, 0xc4), 0x50), 0x54, getf(cr, 0x150));
                if (u32(fld<be<u32>>(rec, 0x18)) & 0x40) anim_player_seek_clip(anim, u32(clip), 0.0f);
                setf(s, 0xb8, (u32(fld<be<u32>>(rec, 0x18)) & 4) ? 1.0f : 0.0f);
                point = 0.0f;
            }
        }
    }

    // the state's clip: seeked by `a` (seek states), else played at the rate the wanted speed g asks for
    if (u8* st = at(s, 0xb0); st && s32(fld<be<s32>>(st, 0x14)) == 1) {
        const u32 clip = u32(fld<be<s32>>(st, 0x10));
        if (a >= 0.0f) {
            anim_player_seek_clip(anim, clip, clip_len(at(s, 0xc4)) * a);
            anim_player_clip_rate(anim, u32(fld<be<s32>>(at(s, 0xb0), 0x10)), 0.0f);
        } else {
            u8* cl = at(at(s, 0xc4), 0x3c);
            const f32 dist = getf(cl, 0x14);
            if (dist > 0.0f) anim_player_clip_rate(anim, clip, g / (dist / getf(cl, 0x1c)));
            else anim_player_clip_rate(anim, clip, 1.0f);
        }
    }
    const s32 pick = anim_player_blend(anim, b, c, d, e, f, g, h, kBlend);

    if (u16(fld<be<u16>>(s, 0xd6)) == 0xffff) {
        game::stance_drop_held(gs);
        game::stance_stop_sound(gs);
    } else {
        if (u8* held = at(s, 0x8c)) {
            u8* hev = at(held, 0x64);
            if (f32(u16(fld<be<u16>>(hev, 8))) / 65535.0f > point ||
                !(f32(u16(fld<be<u16>>(hev, 0xa))) / 65535.0f >= point))
                game::stance_drop_held(gs);
        }
        const u32 st = u16(fld<be<u16>>(s, 0xd6));
        u8* states = at(at(s, 0x9c) + 8 + s32(s16(fld<be<s16>>(s, 0xa0))) * 4, 0);
        u8* ring = states + st * 28 + 8;
        s32 idx = 0;
        for (u8* ev = at(ring, 0); ev != ring; ev = at(ev, 0), ++idx) {
            const u32 kind = u16(fld<be<u16>>(ev, 0xa));
            if (kind != u32(pick == -1 ? 0 : pick)) continue;
            const f32 lo = f32(u16(fld<be<u16>>(ev, 0x14))) / 65535.0f;
            const f32 hi = f32(u16(fld<be<u16>>(ev, 0x16))) / 65535.0f;
            if (lo <= point && hi >= point) {
                if (!(u32(fld<be<u32>>(s, 0xdc)) & bit_of(idx))) {
                    stance_fire_event(s, ev, idx);
                } else if (u8* snd = at(s, 0x94)) {
                    // the second body's looping sound follows the creature's speed
                    const s8 body = s8(fld<u8>(snd, 0x1c));
                    s32 vol = 0;
                    if (body == 1 || body == 2) {
                        const f32 v = getf(cr, body == 1 ? 0x24c : 0x250);
                        vol = s32((v / (half(fld<be<u16>>(snd, 0x12)) * 16.0f)) * 32767.0f);
                    }
                    engine::c26_obj_set_pitch(at(cr, 0x190), vol);
                }
            } else if (a >= 0.0f && a <= 1.0f) {
                fld<be<u32>>(s, 0xdc) = u32(fld<be<u32>>(s, 0xdc)) & clear_mask(idx);
            }
        }
    }
    if (u32(fld<be<u32>>(s, 0xc0)) || !u16(fld<be<u16>>(s, 0xd4))) return 0.0f;
    return clip_len(at(s, 0xc4)) * getf(s, 0xb8);
}

// @gow1 00121d88  (class-3 channel slot 0x18) play clip `index` counted across the channel's bank: the
// bank (+0xc) holds +0x12 clip sets (offsets from +0x18 on); each set has +0xc clips. The set found is
// passed only when its flags have bit 0x20; a set flagged 0x20000, or an index past the last set, plays
// nothing. Then the channel's slot 0x2c (play) runs with (set, clip, a, b, 0).
u32 channel_play_index(u8* ch, u32 index, s32 a, s32 b) {
    u8* bank = ptr<u8>(u32(fld<be<u32>>(ch, 0xc)));
    u8* set = nullptr;
    u8* clip = nullptr;
    u32 sets = u16(fld<be<u16>>(bank, 0x12));
    if (sets) {
        const be<u32>* next = reinterpret_cast<const be<u32>*>(bank + 0x1c);
        u8* s = bank + u32(fld<be<u32>>(bank, 0x18));
        bool found = true;
        while (index >= u32(fld<be<u32>>(s, 0xc))) {
            index -= u32(fld<be<u32>>(s, 0xc));
            if (--sets == 0) { found = false; break; }
            s = bank + u32(*next++);
        }
        if (found) {
            const u32 flags = fld<be<u32>>(s, 8);
            if (!(flags & 0x20000)) {
                clip = s + u32(*reinterpret_cast<const be<u32>*>(s + 0x30 + s32(index << 2)));
                if (flags & 0x20) set = s;
            }
        }
    }
    using Play = u32 (*)(u8* ch, u8* set, u8* clip, s32 a, s32 b, u32 c);
    const auto* vt = reinterpret_cast<bep<void (* const)()>*>(ch)->get();
    return reinterpret_cast<Play>(vt[11])(ch, set, clip, a, b, 0);   // slot 0x2c
}

// @gow1 00123304  every eval of the channel's tracks (blend tracks only when bit 0x40000 is set) seeked to
// `t` (held under its clip's length plus a frame), with `t` and the clip noted at +0x54 / +0x58
void anim_channel_seek_all(u8* ch, f32 t) {
    u8* end = ch + 0x14;
    for (u8* tr = node(fld<be<u32>>(ch, 0x18)); tr != end; tr = node(fld<be<u32>>(tr, 4))) {
        const u32 tf = fld<be<u32>>(tr, 0x14);
        if ((tf & 0x20) && !(tf & 0x40000)) continue;
        u8* eend = tr + 8;
        for (u8* e = node(fld<be<u32>>(tr, 0xc)); e != eend; e = node(fld<be<u32>>(e, 4))) {
            setf(e, 0x54, t);
            fld<be<u32>>(e, 0x58) = u32(fld<be<u32>>(e, 0x3c));
            const f32 stop = clip_len(e) + engine::class3_eval_dt(e);
            setf(e, 0xc, t >= stop ? stop : t);
        }
    }
}

// @gow1 00117c0c  every channel of the animation player seeked to `t`
void anim_player_seek(void* player, f32 t) {
    u8* head = static_cast<u8*>(player) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0))
        anim_channel_seek_all(node(l), t);
}

// @gow1 0012345c  every eval of every track of the channel moved on by `dt` (held under its clip's length plus a
// frame)
void anim_channel_advance_all(f32 dt, u8* ch) {
    u8* end = ch + 0x14;
    for (u8* tr = node(fld<be<u32>>(ch, 0x18)); tr != end; tr = node(fld<be<u32>>(tr, 4))) {
        u8* eend = tr + 8;
        for (u8* e = node(fld<be<u32>>(tr, 0xc)); e != eend; e = node(fld<be<u32>>(e, 4))) {
            f32 t = dt + getf(e, 0xc);
            const f32 stop = clip_len(e) + engine::class3_eval_dt(e);
            if (!(t < stop)) t = stop;
            setf(e, 0xc, t);
        }
    }
}

// @gow1 00117474 @gow2-open 0020e980  every channel of the animation player told its finished tracks (a, b)
void anim_player_tell_done(void* player, f32 a, f32 b) {
    u8* head = static_cast<u8*>(player) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0))
        engine::class3_channel_tell_done(node(l), a, b);
}

// @gow1 0012399c @gow2-twin 00215630  the axis (0 x, 1 y, 2 z) with the largest size; ties go to the later axis
s32 vec_major_axis(engine::Vec4 v) {
    const f32 ax = std::fabs(f32(v.x)), ay = std::fabs(f32(v.y)), az = std::fabs(f32(v.z));
    if (!(ax > ay)) return ay > az ? 1 : 2;
    return ax > az ? 0 : 2;
}

// @gow1 001239f4 @gow2-twin 00215688  three points (w 1): two at the origin and `p`; the word at +0x30 cleared
void points_from_position(be<f32>* m, const be<f32>* p) {
    m[8] = p[0];
    m[9] = p[1];
    m[10] = p[2];
    m[11] = 1.0f;
    m[4] = 0.0f;
    m[0] = 0.0f;
    m[1] = 0.0f;
    m[2] = 0.0f;
    m[3] = 1.0f;
    m[7] = 1.0f;
    m[5] = 0.0f;
    m[6] = 0.0f;
    m[12] = 0.0f;
}

}  // namespace gowc::foe
