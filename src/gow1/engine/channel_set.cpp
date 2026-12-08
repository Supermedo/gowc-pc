// SuperMedo God of War Collection PC - decompiled GOW1: channel sets (see channel_set.h).
#include "gow1/engine/channel_set.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"

#include <cstring>

namespace gowc::engine {

namespace {
template <class T> T load_be(const u8* p) { return T(*reinterpret_cast<const be<T>*>(p)); }
using VFn = void (*)();
const VFn k_channel_set_vt[] = {reinterpret_cast<VFn>(channel_set_destruct), reinterpret_cast<VFn>(channel_set_destroy),
                                reinterpret_cast<VFn>(channel_set_update)};   // @gow1 004d68a0 @gow2 00517370
}  // namespace

// @gow1 001be158 @gow2 002b2c64  another description (the arrays stay as they are)
void channel_set_set_desc(ChannelSet* s, const void* desc) { s->desc = static_cast<const ChannelDesc*>(desc); }

// @gow1 001be160  one update: the channels move to prev and are rebuilt from the owner's bytes (analog
// inputs scaled, or looked up in a table), the held / newly pressed button bits and pad codes are collected,
// then every channel is clamped to its range
void channel_set_update(ChannelSet* s) {
    const u32 n = s->desc->channels;
    for (u32 i = 0; i < n; ++i) {
        s->prev.get()[i] = f32(s->value.get()[i]);
        s->value.get()[i] = 0.0f;
    }
    const ChannelDesc* d = s->desc.get();
    s->prev_bits = u32(s->bits);
    s->code_bits = 0;
    s->bits = 0;

    // 16-byte inputs: byte, channel, bias, range; offset, scale, table
    const u8* in = ptr<u8>(u32(d->inputs));
    for (u32 i = 0; i < u32(d->input_count); ++i, in += 0x10) {
        const u8* owner = s->owner.get();
        s32 v = s32(owner[0x10 + in[0]]) - s32(in[2]);
        const u32 table = load_be<u32>(in + 0xc);
        if (table != 0) {
            s->value.get()[in[1]] = f32(ptr<be<f32>>(table)[v]);
            continue;
        }
        const s32 range = s32(in[3]);
        if (v > range) v = range;
        if (v < 0) v = 0;
        const f32 scaled = f32(v) * load_be<f32>(in + 8) / f32(range) + load_be<f32>(in + 4);
        s->value.get()[in[1]] = f32(s->value.get()[in[1]]) + scaled;
    }

    // 8-byte button records: pad bit, set bit; kind 0 held, 1 newly pressed (and not set the update before)
    const u8* cb = ptr<u8>(u32(d->combos));
    for (u32 i = 0; i < u32(d->combo_count); ++i, cb += 8) {
        const u32 kind = load_be<u32>(cb + 4);
        const u8* owner = s->owner.get();
        const u32 held = load_be<u32>(owner + 0x28);
        if (kind == 0) {
            if (held & (1u << cb[0])) s->bits = u32(s->bits) | (1u << cb[1]);
        } else if (kind == 1) {
            const u32 pressed = held & ~load_be<u32>(owner + 0x2c);
            if (pressed & (1u << cb[0])) s->bits = u32(s->bits) | ((1u << cb[1]) & ~u32(s->prev_bits));
        }
    }

    // 8-byte pad codes: code, bit
    const u8* pc = ptr<u8>(u32(d->codes));
    for (u32 i = 0; i < u32(d->code_count); ++i, pc += 8)
        if (media::pad_code_entered(s->owner.get(), load_be<u32>(pc)))
            s->code_bits = u32(s->code_bits) | (1u << pc[4]);

    for (u32 i = 0; i < n; ++i) {
        const u8* r = ptr<u8>(u32(s->desc->ranges)) + i * 0xc;
        be<f32>& v = s->value.get()[i];
        const f32 lo = load_be<f32>(r), hi = load_be<f32>(r + 4);
        if (f32(v) < lo) v = lo;
        if (f32(v) > hi) v = hi;
    }
}

// @gow1 001be6cc @gow1 001be620  two zeroed arrays of desc's channel count
void channel_set_construct(ChannelSet* s, void* owner, const void* desc) {
    s->code_bits = 0;
    s->bits = 0;
    s->prev_bits = 0;
    s->owner = static_cast<u8*>(owner);
    s->desc = static_cast<const ChannelDesc*>(desc);
    s->vt = k_channel_set_vt;
    s->value = static_cast<be<f32>*>(mem::alloc(u32(s->desc->channels) * 4));
    s->prev = static_cast<be<f32>*>(mem::alloc(u32(s->desc->channels) * 4));
    std::memset(s->value.get(), 0, u32(s->desc->channels) * 4);
    std::memset(s->prev.get(), 0, u32(s->desc->channels) * 4);
}

// @gow1 001be560 @gow2 002b2fbc @gow1 001be5c0 @gow2 002b301c
void channel_set_destruct(ChannelSet* s) {
    s->vt = k_channel_set_vt;
    if (s->value) mem::free_checked(s->value.get());
    if (s->prev) mem::free_checked(s->prev.get());
}

// @gow1 001be4e8 @gow2 002b2f44
void channel_set_destroy(ChannelSet* s) {
    channel_set_destruct(s);
    mem::free_checked(s);
}

}  // namespace gowc::engine
