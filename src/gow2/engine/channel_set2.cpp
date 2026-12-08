// SuperMedo God of War Collection PC - decompiled GOW2: channel sets (see channel_set2.h; GOW1 channel_set.cpp).
#include "gow2/engine/channel_set2.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gow1/engine/channel_set.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
void channel_set_update2(ChannelSet2* s);

namespace {
using VFn = void (*)();
// GOW2's table 0x517370 (tagged on GOW1's k_channel_set_vt in channel_set.cpp; the shared destructor still
// stores that one)
const VFn k_channel_set_vt2[] = {reinterpret_cast<VFn>(channel_set_destruct), reinterpret_cast<VFn>(channel_set_destroy),
                                 reinterpret_cast<VFn>(channel_set_update2)};
u32 channels(const ChannelSet2* s) { return *reinterpret_cast<const be<u32>*>(s->desc.get() + 0x14); }
}  // namespace

// @gow2 002b3124 @gow2 002b307c  GOW1 channel_set_construct 0x1be6cc: two zeroed arrays of desc's channel count
void channel_set_construct2(ChannelSet2* s, void* owner, const void* desc) {
    s->vt = k_channel_set_vt2;
    s->owner = static_cast<u8*>(owner);
    s->desc = static_cast<const u8*>(desc);
    s->prev_bits = 0;
    s->bits = 0;
    s->value = static_cast<be<f32>*>(mem::alloc(channels(s) * 4));
    s->prev = static_cast<be<f32>*>(mem::alloc(channels(s) * 4));
    std::memset(s->value.get(), 0, channels(s) * 4);
    std::memset(s->prev.get(), 0, channels(s) * 4);
}

// @gow2 002b2c6c  (GOW1 channel_set_update 0x1be160) one update: the channels move to prev and are rebuilt from the
// owner's bytes (16-byte analog inputs at desc +0 / +4: scaled into range, or looked up in a table), the button bits
// (64-bit in GOW2; 8-byte records at desc +8 / +0xc: kind 0 held, 1 newly pressed and not set the update before)
// collected, then every channel clamped to its range (desc +0x10). GOW2 has no pad codes.
void channel_set_update2(ChannelSet2* s) {
    auto word = [](const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); };
    const u32 n = channels(s);
    for (u32 i = 0; i < n; ++i) {
        s->prev.get()[i] = f32(s->value.get()[i]);
        *reinterpret_cast<be<u32>*>(&s->value.get()[i]) = 0u;
    }
    s->prev_bits = u64(s->bits);
    s->bits = 0;
    const u8* d = s->desc.get();
    const u8* in = ptr<u8>(word(d, 0));
    for (s32 i = 0; i < s32(word(d, 4)); ++i, in += 0x10) {
        s32 v = s32(s->owner.get()[0x10 + in[0]]) - s32(in[2]);
        if (const u32 table = word(in, 0xc)) {
            s->value.get()[in[1]] = f32(ptr<be<f32>>(table)[v]);
            continue;
        }
        const s32 range = in[3];
        if (v > range) v = range;
        if (v < 0) v = 0;
        const f32 scaled = f32(v) * f32(*reinterpret_cast<const be<f32>*>(in + 8)) / f32(range) +
                           f32(*reinterpret_cast<const be<f32>*>(in + 4));
        s->value.get()[in[1]] = f32(s->value.get()[in[1]]) + scaled;
    }
    auto bit32 = [](u32 b) { return b < 32 ? 1u << b : 0u; };
    const u8* cb = ptr<u8>(word(d, 8));
    if (static const bool pm = std::getenv("GOWC_PADMAP") != nullptr; pm) {   // (PC test aid) each descriptor's button map, once
        static const u8* shown[8] = {};
        bool seen = false;
        for (const u8* sd : shown) seen = seen || sd == d;
        if (!seen) {
            for (auto& sd : shown) if (!sd) { sd = d; break; }
            std::fprintf(stderr, "padmap desc %08x:", addr_of(d));
            for (s32 i = 0; i < s32(word(d, 0xc)); ++i) std::fprintf(stderr, " raw%u->bit%u/k%u", cb[i * 8], cb[i * 8 + 1], word(cb + i * 8, 4));
            std::fprintf(stderr, "\n");
        }
    }
    for (s32 i = 0; i < s32(word(d, 0xc)); ++i, cb += 8) {
        const u32 kind = word(cb, 4);
        const u8* owner = s->owner.get();
        if (kind == 0) {
            if (word(owner, 0x28) & bit32(cb[0])) s->bits = u64(s->bits) | (u64(1) << (cb[1] & 63));
        } else if (kind == 1) {
            const u32 pressed = word(owner, 0x28) & ~word(owner, 0x2c);
            if (pressed & bit32(cb[0]))
                s->bits = u64(s->bits) | (u64(s64(s32(bit32(cb[1])))) & ~u64(s->prev_bits));
        }
    }
    for (u32 i = 0; i < n; ++i) {
        const u8* r = ptr<u8>(word(s->desc.get(), 0x10)) + i * 0xc;
        be<f32>& v = s->value.get()[i];
        const f32 lo = *reinterpret_cast<const be<f32>*>(r), hi = *reinterpret_cast<const be<f32>*>(r + 4);
        if (f32(v) < lo) v = lo;
        if (f32(v) > hi) v = hi;
    }
}

}  // namespace gowc::engine
