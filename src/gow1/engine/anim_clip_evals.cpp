// SuperMedo God of War Collection PC - decompiled GOW1: an animation player's live evals of one clip, per
// channel: listed (0x1218a8, the layer's channel 0x117a58) and restarted at a time (0x1235a0, every channel
// 0x117aec). A clip index runs over the channel record's groups (record +0x12 count, +0x18 offsets; a group:
// +8 flags, +0xc count, +0x30 clip offsets); a blend group (flag 0x20) is matched by its tracks (+0x20)
// instead of by clip. Tracks hang off the channel at +0x18 (+0x14 flags), their evals at +0xc (+0x30 flags,
// +0x3c clip); links point 4 bytes into each node.
#include "gow1/engine/object.h"

namespace gowc::engine {

namespace {

template <typename T>
T& fld(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u8* link_of(u8* n) { return n ? n + 4 : nullptr; }

// the clip `idx` names in the channel's record (null when past the end or in a group with flag 0x20000);
// *group the blend group it is in (flag 0x20), else null
u8* channel_clip(u8* ch, u32 idx, u8** group) {
    u8* rec = ptr<u8>(u32(fld<be<u32>>(ch, 0xc)));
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

bool eval_live(u8* e) { return (u32(fld<be<u32>>(e, 0x30)) & 0x90) == 0; }

}  // namespace

// @gow1 001218a8  the channel's live evals of clip `idx` (on a blend track of its group: all of them) into
// out, at most max; their count
s32 anim_channel_clip_evals(u8* ch, u32 idx, u32, bep<u8>* out, s32 max) {
    u8* group;
    u8* clip = channel_clip(ch, idx, &group);
    s32 n = 0;
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); link_of(t) != ch + 0x18; t = node(fld<be<u32>>(t, 4))) {
        const u32 tf = fld<be<u32>>(t, 0x14);
        if (tf & 0x90) continue;
        const bool blend = (tf & 0x20) != 0;
        if (blend && ptr<u8>(u32(fld<be<u32>>(t, 0x20))) != group) continue;
        for (u8* e = node(fld<be<u32>>(t, 0xc)); link_of(e) != t + 0xc; e = node(fld<be<u32>>(e, 4))) {
            if (!blend && ptr<u8>(u32(fld<be<u32>>(e, 0x3c))) != clip) continue;
            if (!eval_live(e)) continue;
            out[n++] = e;
            if (n >= max) return n;
        }
    }
    return n;
}

// @gow1 001235a0  the channel's live evals of clip `idx` (blend tracks: those of its group with flag 0x40000)
// restarted at `t`: +0x54 the start time, +0x58 the clip, the time +0xc (held under the length plus a frame)
void anim_channel_clip_start_at(f32 t, u8* ch, u32 idx) {
    u8* group;
    u8* clip = channel_clip(ch, idx, &group);
    for (u8* tr = node(fld<be<u32>>(ch, 0x18)); link_of(tr) != ch + 0x18; tr = node(fld<be<u32>>(tr, 4))) {
        const u32 tf = fld<be<u32>>(tr, 0x14);
        if (tf & 0x90) continue;
        const bool blend = (tf & 0x20) != 0;
        if (blend && (!(tf & 0x40000) || ptr<u8>(u32(fld<be<u32>>(tr, 0x20))) != group)) continue;
        for (u8* e = node(fld<be<u32>>(tr, 0xc)); link_of(e) != tr + 0xc; e = node(fld<be<u32>>(e, 4))) {
            u8* c = ptr<u8>(u32(fld<be<u32>>(e, 0x3c)));
            if (!blend && c != clip) continue;
            if (!eval_live(e)) continue;
            fld<be<f32>>(e, 0x54) = t;
            fld<be<u32>>(e, 0x58) = addr_of(c);
            const f32 len = c ? f32(fld<be<f32>>(c, 0x1c)) : 0.0f;
            const f32 end = len + class3_eval_dt(e);
            fld<be<f32>>(e, 0xc) = t < end ? t : end;
        }
    }
}

// @gow1 00117a58  (GOW2 0x20f01c: gow2/engine/anim_clip_evals2.cpp) the live evals of clip `idx` on the player's channel of `layer` (+0x2c; 0 when it has none)
s32 anim_player_clip_evals(Obj* anim, u32 idx, u32 layer, bep<u8>* out, s32 max) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0)) {
        u8* ch = node(l);
        if (u32(fld<be<u32>>(ch, 0x2c)) == layer) return anim_channel_clip_evals(ch, idx, layer, out, max);
    }
    return 0;
}

// @gow1 00117aec  (GOW2 0x20f0b0: gow2/engine/anim_clip_evals2.cpp) every channel of the player: clip `idx` restarted at `t`
void anim_player_clip_start_at(f32 t, Obj* anim, u32 idx) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0))
        anim_channel_clip_start_at(t, node(l), idx);
}

}  // namespace gowc::engine
