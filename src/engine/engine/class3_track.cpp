// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a class 3 (animation) channel's tracks:
// a track found or added for frame data and bound to it; the channels' trivial slots; class3_channel_init. Moved from src/gow1/engine/world_class.cpp;
// class3_channel_apply (world_class.cpp) and class3_pose_channel_apply (model.cpp) moved.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

namespace gowc::engine {

using C3ChFn = void (*)();
// the plain channel's vtable (the one class3_channel_init gives): GOW1 0x4d4120 in src/gow1/engine/world_class.cpp,
// GOW2 0x514e28 in src/gow2/engine/class3_level2.cpp
extern const C3ChFn class3_channel_base_vt[];

namespace {
// tracks hang off a channel's ring at +0x18 and evaluators off a track's ring at +0xc, linked at +4 (0 stays 0)
u8* class3_obj_of(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u32 class3_link_of(u8* o) { return o ? addr_of(o) + 4 : 0; }
u8* class3_first(u8* head) { return class3_obj_of(u32(*reinterpret_cast<be<u32>*>(head))); }
u8* class3_next(u8* o) { return class3_obj_of(u32(*reinterpret_cast<be<u32>*>(o + 4))); }

void class3_tail_insert(u8* sent, u8* obj) {
    auto* head = reinterpret_cast<ObjLink*>(sent);
    auto* link = obj ? reinterpret_cast<ObjLink*>(obj + 4) : nullptr;
    ObjLink* tail = *reinterpret_cast<bep<ObjLink>*>(sent + 4);
    *reinterpret_cast<bep<ObjLink>*>(sent + 4) = link;
    if (link) {
        link->next = head;
        link->prev = tail;
    }
    tail->next = link;
}

void class3_insert_before(ObjLink* at, u8* obj) {
    auto* link = obj ? reinterpret_cast<ObjLink*>(obj + 4) : nullptr;
    ObjLink* prev = at->prev.get();
    if (link) {
        link->next = at;
        link->prev = prev;
    }
    at->prev = link;
    if (prev) prev->next = link;
}
}  // namespace

// @gow1 0011f5a0 @gow2 00210488
void* class3_channel_add_track(u8* ch, u32 flags) {
    auto* track = static_cast<u8*>(vcall<void*>(ch, 4, flags));
    class3_tail_insert(ch + 0x18, track);
    auto* n = reinterpret_cast<be<u32>*>(ch + 0x10);
    *n = u32(*n) + 1;
    return track;
}

// @gow1 00134b88 @gow2 00227138
void* class3_track_bind_frame(u8* track, u8* data, u32 mode) {
    auto* node = static_cast<u8*>(vcall<void*>(track, 2, data, mode));
    const u32 flags = u32(*reinterpret_cast<be<u32>*>(data));
    auto* sent = reinterpret_cast<ObjLink*>(track + 0xc);
    if (flags & 0x108) {
        class3_tail_insert(track + 0xc, node);
    } else {
        ObjLink* at = sent;
        for (ObjLink* n = sent->next.get(); n && n != sent; n = n->next.get()) {
            u8* o = reinterpret_cast<u8*>(n) - 4;
            if (u32(*reinterpret_cast<be<u32>*>(o + 0x30)) & 0x100) {
                at = n;
                break;
            }
        }
        class3_insert_before(at, node);
    }
    auto* c = reinterpret_cast<be<u32>*>(track + 0x18);
    *c = u32(*c) + 1;
    return node;
}

// @gow1 0011fa94 @gow2 00210ae4
void* class3_channel_open_track(u8* ch, u8* data, u32 mode) {
    auto* head = reinterpret_cast<ObjLink*>(ch + 0x18);
    u8* track = nullptr;
    const u32 want = u32(*reinterpret_cast<be<u32>*>(data));
    for (ObjLink* n = head->next.get(); n && n != head; n = n->next.get()) {
        u8* t = reinterpret_cast<u8*>(n) - 4;
        const u32 flags = u32(*reinterpret_cast<be<u32>*>(t + 0x14));
        if ((flags & 0x90) == 0 && (flags & want) != 0) {
            track = t;
            break;
        }
    }
    if (!track) track = static_cast<u8*>(class3_channel_add_track(ch, 0x40));
    return class3_track_bind_frame(track, data, mode);
}

// @gow1 0037da3c @gow2 0040f0b0
u32 c3ch_kind_0(void*) { return 0; }

// @gow1 00373a80 @gow2 004057d0 @gow1 0037dd84 @gow2 0040f404
u32 c3ch_kind_3(void*) { return 3; }

// @gow1 00373a90 @gow2 004057e0
u32 c3ch_kind_5(void*) { return 5; }

// @gow1 00373b54 @gow2 00405814 @gow2 00405838 @gow2 00405858 @gow2 0040586c @gow2 00405878 @gow2 00405894 @gow2 004058a4 @gow2 004214a4 @gow2 00428c0c  @gow1 00373b1c  @gow1 00373b44  @gow1 00373b08  @gow1 00373ae8  @gow1 00373ac4  @gow1 00373b28
u32 c3ch_kind_6(void*) { return 6; }

// @gow1 00373a88 @gow2 004057d8
u32 c3ch_kind_8(void*) { return 8; }

// @gow1 00373a98 @gow2 004057e8
u32 c3ch_kind_9(void*) { return 9; }

// @gow1 00373aa0 @gow2 004057f0
u32 c3ch_kind_10(void*) { return 10; }

// @gow1 00373ab0 @gow2 00405800
u32 c3ch_kind_11(void*) { return 11; }

// @gow1 0037fcb4 @gow2 003a75c8 @gow2 00411398
u32 c3ch_kind_12(void*) { return 12; }

// @gow1 0037fcc4 @gow2 004113a8
u32 c3ch_kind_13(void*) { return 13; }

// @gow1 00373a74 @gow1 0037dd8c @gow2 0040f40c @gow1 00373b4c @gow1 00373b30 @gow1 00373b14 @gow1 00373b3c @gow1 00373b00 @gow1 00373af0 @gow1 00373acc @gow1 00373adc
// @gow1 00373b74 @gow1 00373b84 @gow1 00373b94 @gow1 00373ba4 @gow1 00373bb4 @gow2 004057b0 @gow2 004057c4 @gow2 0040581c @gow2 0040582c @gow2 00405840 @gow2 00405850 @gow2 00405864 @gow2 00405880 @gow2 0040588c @gow2 0040589c @gow2 004058b4 @gow2 004058c4 @gow2 004058d4 @gow2 004058e4 @gow2 004058f4 @gow2 00405904
u32 c3ch_ret0(void*) { return 0; }

// @gow1 00373b6c @gow1 00373b7c @gow1 00373b8c @gow1 00373b9c @gow1 00373bac @gow2 00405824 @gow2 004058ac @gow2 004058bc @gow2 004058cc @gow2 004058dc @gow2 004058ec @gow2 004058fc
u32 c3ev_entries(void* e) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(e) + 0x68); }

// @gow1 0037da34 @gow2 0040f0a8 @gow2 0040f0b8 @gow1 00373aa8 @gow1 00373ab8 @gow2 004057f8 @gow2 00405808 @gow1 0037fcbc @gow2 004113a0
u32 c3ch_ret1(void*) { return 1; }

// @gow1 00373a7c @gow1 0037da30 @gow2 0040f0a4 @gow1 00373af8 @gow1 00373b24 @gow1 00373b10 @gow1 00373b38 @gow2 004057cc @gow2 00405810 @gow2 00405834 @gow2 00405848 @gow2 0040584c @gow2 00405860 @gow2 00405874 @gow2 00405888 @gow1 00373afc @gow1 00373ae4 @gow1 00373ac0
void c3ch_nop(void*) {}

// @gow1 00120d10 @gow2 00211d18 @gow2 002127cc @gow1 00121750
void class3_channel_init(u8* ch, u8* def, u8* anim, u32 off, u8 a, u8 b) {
    auto* w = reinterpret_cast<be<u32>*>(ch);
    w[1] = 0;
    w[2] = 0;
    *reinterpret_cast<bep<const C3ChFn>*>(ch) = class3_channel_base_vt;
    auto* ring = reinterpret_cast<be<u32>*>(ch + 0x18);
    *ring = addr_of(ring);
    w[7] = addr_of(ring);
    w[4] = 0;
    *reinterpret_cast<bep<u8>*>(ch + 0x14) = anim;
    w[8] = off;
    w[9] = a;
    w[10] = b;
    w[0x15] = 0;
    *reinterpret_cast<bep<u8>*>(ch + 0x0c) = def;
    w[0x13] = 0;
    w[0x14] = 0;
    w[0x17] = 0;
    LevelLinkRing* head = *reinterpret_cast<bep<LevelLinkRing>*>(def + 4);
    if (head && head->next.get() != head) {
        u32 i = 0;
        u32 dst = 0x30;
        for (LevelLinkRing* n = head->next; n != head; n = n->next) {
            ++i;
            w[0x13] = i;
            *reinterpret_cast<bep<ObjClass>*>(ch + dst) = n->object;
            dst += 4;
        }
    }
}

// @gow1 00120278 @gow2 002113c0
void class3_channel_apply(u8* ch) {
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* ehead = t + 0xc;
        for (u8* e = class3_first(ehead); class3_link_of(e) != addr_of(ehead);) {
            reinterpret_cast<void (*)(u8*)>((*reinterpret_cast<bep<const C3ChFn>*>(e)).get()[3])(e);
            e = class3_next(e);
        }
    }
}

// @gow1 00127ba0 @gow2 0021934c  slot 3: the evaluators, then (with a model) the bind pose into the local joints and a new
// transform stamp; without one, the single-joint matrix from angles, scale and position
void class3_pose_channel_apply(u8* ch) {
    class3_channel_apply(ch);
    auto w = [ch](u32 off) -> u32 { return *reinterpret_cast<be<u32>*>(ch + off); };
    if (auto* m = ptr<Model>(w(0x80))) {
        const u32 n = w(0x64);
        auto* dst = ptr<Mat4>(w(0x60));
        auto* src = reinterpret_cast<const Mat4*>(ptr<u8>(w(0x70)) + 0x30);
        for (u32 i = 0; i < n; ++i)
            for (int k = 0; k < 16; ++k) dst[i].m[k] = f32(src[i].m[k]);
        g_xform_stamp = u64(g_xform_stamp) + 1;
        m->stamp = 0;
        return;
    }
    auto* mat = ptr<Mat4>(w(0x60));
    const auto* ang = ptr<be<f32>>(w(0x208));
    mat_rotation(ang[0], ang[1], ang[2], mat);
    const auto* sc = ptr<be<f32>>(w(0x210));
    for (int r = 0; r < 3; ++r) {
        const f32 s = sc[r];
        for (int c = 0; c < 4; ++c) mat->m[r * 4 + c] = f32(mat->m[r * 4 + c]) * s;
    }
    const auto* pos = ptr<be<f32>>(w(0x20c));
    for (int c = 0; c < 4; ++c) mat->m[12 + c] = f32(pos[c]);
}

// @gow1 0011f6cc @gow2 002106ec
u32 class3_channel_eval_count(u8* ch) {
    u8* head = ch + 0x18;
    u32 n = 0;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t))
        n += u32(*reinterpret_cast<be<u32>*>(t + 0x18));
    return n;
}

// @gow1 00134800 @gow2 0022750c  an evaluator for `clip` made by the track (its slot 0x08), linked into the track's ring
// before the first one keyed `key` or lower (so the ring stays sorted from the highest key down, equal keys
// newest first), counted (+0x18) and keyed (its +0x18).
// (Fixed 2026-12-09, issue #4: this walked on while the key was <= `key`, the opposite of the PS3's
// `cmpw key_at_pos, key; ble insert` at 0x134878 / 0x227584, so every blend track had its clips in reverse: the
// hero's walk / run blend took run, walk and slow walk for its three turn clips and never played the walk.)
u8* class3_track_add_eval(u8* t, u8* clip, u32 mode, s32 key) {
    u8* e = vcall<u8*>(t, 2, clip, mode);
    u8* head = t + 0xc;
    u8* pos = class3_first(head);
    while (pos && head != pos + 4 && s32(*reinterpret_cast<be<s32>*>(pos + 0x18)) > key) pos = class3_next(pos);
    // (a null link is never met: the ring always comes back to the head)
    u8* at = pos ? pos + 4 : nullptr;
    const u32 node = class3_link_of(e);
    auto* n = ptr<be<u32>>(node);
    auto* a = reinterpret_cast<be<u32>*>(at);
    const u32 prev = a[1];
    n[0] = addr_of(at);
    a[1] = node;
    n[1] = prev;
    *ptr<be<u32>>(prev) = node;
    *reinterpret_cast<be<u32>*>(t + 0x18) = u32(*reinterpret_cast<be<u32>*>(t + 0x18)) + 1;
    *reinterpret_cast<be<s32>*>(e + 0x18) = key;
    return e;
}

// @gow1 00133a98 @gow2 00226228
void class3_eval_fade_out(u8* e, f32 time) {
    *reinterpret_cast<be<f32>*>(e + 0x38) = time;
    auto* f = reinterpret_cast<be<u32>*>(e + 0x30);
    *f = u32(*f) | 0x80;
}

// @gow1 00133af0 @gow2 00226280
void class3_eval_fade_stop(u8* e) {
    *reinterpret_cast<be<u32>*>(e + 0x38) = 0;
    auto* f = reinterpret_cast<be<u32>*>(e + 0x30);
    *f = u32(*f) & ~0x90u;
}

// @gow1 001347d0 @gow2 00227108
void class3_track_fade_out(u8* t, f32 time) {
    *reinterpret_cast<be<f32>*>(t + 0x1c) = time;
    auto* f = reinterpret_cast<be<u32>*>(t + 0x14);
    *f = u32(*f) | 0x80;
}

// @gow1 001347e4 @gow2 0022711c
void class3_track_fade_stop(u8* t) {
    *reinterpret_cast<be<u32>*>(t + 0x1c) = 0;
    auto* f = reinterpret_cast<be<u32>*>(t + 0x14);
    *f = u32(*f) & ~0x90u;
}

// @gow1 00134914 @gow2 00227290  every evaluator of a track gets the blend rate
void class3_track_set_rate(u8* t, f32 rate) {
    u8* head = t + 0xc;
    for (u8* e = class3_first(head); class3_link_of(e) != addr_of(head); e = class3_next(e))
        *reinterpret_cast<be<f32>*>(e + 0x24) = rate;
}

// @gow1 00133b1c @gow2 00226380
void class3_eval_release_binds(u8* e) {
    auto* head = reinterpret_cast<ObjLink*>(e + 0x48);
    ObjLink* n = head->next.get();
    while (n != head) {
        ObjHdr* o = *reinterpret_cast<bep<ObjHdr>*>(reinterpret_cast<u8*>(n) + 8);
        if (u16(o->state) & 4) {
            ObjClass* m = g_006cffd0[u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(o) + 2))];
            m->vt->deactivate(m, o);
        }
        ObjClass* m = g_006cffd0[u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(o) + 2))];
        m->vt->destroy(m, o);
        ObjLink* next = n->next.get();
        ObjLink* prev = n->prev.get();
        prev->next = n->next;
        ObjLink* nx = n->next.get();
        n->next = nullptr;
        nx->prev = prev;
        n->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
}

// @gow1 001207ec @gow2 002117f0
void class3_channel_clear_eval_flags(u8* ch, u32 mask) {
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            auto* f = reinterpret_cast<be<u32>*>(e + 0x30);
            *f = u32(*f) & ~mask;
        }
    }
}

// @gow1 001208ac @gow2 002118b0
void class3_channel_set_eval_flags(u8* ch, u32 mask) {
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            auto* f = reinterpret_cast<be<u32>*>(e + 0x30);
            *f = u32(*f) | mask;
        }
    }
}

// @gow1 00373a68 @gow2 004057b8
void class3_eval_mark_data(u8* e) {
    *reinterpret_cast<be<u32>*>(e + 0x40) = u32(*reinterpret_cast<be<u32>*>(e + 0x3c));
}

namespace {
u32 c3w(u8* o, u32 off) { return *reinterpret_cast<be<u32>*>(o + off); }
f32 c3f(u8* o, u32 off) { return f32(*reinterpret_cast<be<f32>*>(o + off)); }
u32 c3at(u32 table, u32 i) { return *ptr<be<u32>>(table + i * 4); }
// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 c3_to_s32(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
// a mask group's lowest set bit (31 - cntlzw)
u32 morph_bit(u32 low) { return 31 - u32(std::countl_zero(low)); }
// a weighted 18.14 delta as a 16-bit step (mullw then srawi)
u16 morph_step(s32 wt, s32 delta, u32 shift) { return u16(s32(u32(wt) * u32(delta >> 14)) >> shift); }

}  // namespace

// (moved from src/gow1/engine/world_class.cpp)
// Channel slot 2, the output pass: every masked value is reset to its rest value, then each evaluator of
// each track (a track's evaluators last to first) adds its weight (+0x1c * +0x20 * +0x28, 10-bit fixed
// point) times its 18.14 delta: scalars at >> 12, normals at >> 13, each normal then scaled back to
// length 127. The values are little-endian halfwords (the PS3 byte-swaps them around the add; the port
// reads them natively).
// @gow1 00136bcc @gow2 00229358
void morph_channel_apply(u8* ch) {
    if (const u32 fn = c3w(ch, 0x110)) {
        reinterpret_cast<void (*)(u8*)>(uintptr_t(fn))(ch);
        return;
    }
    auto* w = reinterpret_cast<be<u32>*>(ch);
    const be<u16>* masks = ptr<be<u16>>(u32(w[0x1e]));
    const u32 sizes = w[0x19];
    for (u32 i = 0; i < u32(w[9]); ++i) {
        const be<u16>* m = masks + i * 0x3e;
        const s32 split = s32(c3w(ch, 0x12c + i * 4));
        const u32 total = (c3at(sizes, i) >> 4) + 1;   // the list's mask halfwords
        const u32 scalars = split < 0 ? total : u32(split);
        const auto* rest = ptr<u16>(c3at(w[0x1b], i));
        auto* out = ptr<u16>(c3at(w[0x1c], i));
        for (u32 g = 0; g != scalars; ++g)
            for (u32 bits = m[g]; bits;) {
                const u32 low = bits & (0u - bits);
                bits ^= low;
                const u32 k = morph_bit(low) + g * 16;
                out[k] = rest[k];
            }
        if (split < 0) continue;
        for (u32 g = u32(split); g < total; ++g) {
            const u32 bits = m[g];
            for (u32 j = 0; j < 4; ++j)
                if (bits & (0xfu << (j * 4))) std::memcpy(out + g * 16 + j * 4, rest + g * 16 + j * 4, 8);
        }
    }
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_obj_of(c3w(t, 0x10)); class3_link_of(e) != addr_of(eh);
             e = class3_obj_of(c3w(e, 8))) {
            const s32 wt = c3_to_s32(c3f(e, 0x1c) * c3f(e, 0x20) * c3f(e, 0x28) * 1024.0f);
            if (wt == 0) continue;
            const u32 deltas = c3w(e, 0x5c);
            for (u32 i = 0; i < u32(w[9]); ++i) {
                const be<u16>* m = masks + i * 0x3e;
                const s32 split = s32(c3w(ch, 0x12c + i * 4));
                const u32 total = (c3at(sizes, i) >> 4) + 1;   // the list's mask halfwords
                const u32 scalars = split < 0 ? total : u32(split);
                const auto* d = ptr<be<s32>>(c3at(deltas, i));
                auto* out = ptr<u16>(c3at(w[0x1c], i));
                for (u32 g = 0; g != scalars; ++g)
                    for (u32 bits = m[g]; bits;) {
                        const u32 low = bits & (0u - bits);
                        bits ^= low;
                        const u32 k = morph_bit(low) + g * 16;
                        out[k] = u16(out[k] + morph_step(wt, d[k], 12));
                    }
                if (split < 0) continue;
                for (u32 g = u32(split); g < total; ++g) {
                    const u32 bits = m[g];
                    for (u32 j = 0; j < 4; ++j) {
                        if (!(bits & (0xfu << (j * 4)))) continue;
                        u16* v = out + g * 16 + j * 4;
                        const be<s32>* dv = d + g * 16 + j * 4;
                        const s16 x = s16(u16(v[0] + morph_step(wt, dv[0], 13)));
                        const s16 y = s16(u16(v[1] + morph_step(wt, dv[1], 13)));
                        const s16 z = s16(u16(v[2] + morph_step(wt, dv[2], 13)));
                        const s32 len2 = s32(u32(s32(x) * x) + u32(s32(y) * y) + u32(s32(z) * z));
                        const u32 f = u32(c3_to_s32(127.0f / std::sqrt(f32(len2)) * 16384.0f));
                        v[0] = u16((u32(s32(x)) * f) >> 14);
                        v[1] = u16((u32(s32(y)) * f) >> 14);
                        v[2] = u16((u32(s32(z)) * f) >> 14);
                    }
                }
            }
        }
    }
}

}  // namespace gowc::engine
