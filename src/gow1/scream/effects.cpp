// SuperMedo God of War Collection PC - decompiled GOW1: next-synth's effect registry, bus effect chains and
// effect parameter helpers (see effects.h).
#include "gow1/scream/effects.h"

#include <bit>
#include <cstring>

#include "gow1/scream/next_synth.h"

namespace gowc::snd {

Bus g_buses[9];           // @gow1 00924180 @gow2 0094d700
EffectChain g_chains[9];  // @gow1 009241c8 @gow2 0094d748

namespace {
u8 g_registry_ready;          // @gow1 00924258 @gow2 0094d7d8 the static's guard
EffectRegistry g_registry;    // @gow1 00924260 @gow2 0094d7e0
constexpr f32 kTwoPi = 6.2831855f;
}  // namespace

// @gow1 003ecbbc @gow2 00456e8c  types 0..3 allow c up to 32, 4..8 up to 14.55; 9 keeps two gains
void set_filter(FilterParams* f, f32 a, f32 b, f32 c, s32 type) {
    if (type == 9) {
        f->c = 0.0f;
        f->type = 9;
        f->a = clamp_min0(clamp_max(a, 1.0f));
        f->b = clamp_min0(clamp_max(b, 1.0f));
        return;
    }
    f32 c_max;
    s32 t;
    if (type > 3) {
        c_max = 14.550747f;
        t = type > 8 ? 8 : type;
    } else {
        c_max = 32.0f;
        t = type < 0 ? 0 : type;
    }
    f->type = t;
    f->a = clamp_min0(clamp_max(a, 32.0f));
    f32 cc = 1.9209290e-08f;   // 0x32a501ad
    if (c >= cc) cc = (c - c_max >= 0.0f) ? c_max : c;
    f->b = b;
    f->c = cc;
}

// @gow1 003ecc74 @gow2 00456f44
void expand_filter(FilterBlock* out, f32 a, f32 b, f32 c, s32 type) {
    if (type == 9) {
        a = clamp_min0(clamp_max(a, 1.0f));
        b = b < 0.0f ? 0.0f : clamp_max(b, 1.0f);
        c = 0.0f;
    } else {
        const f32 c_max = type > 3 ? 14.550747f : 32.0f;
        c = c < 1.9209290e-08f ? 1.9209290e-08f : ((c_max - c >= 0.0f) ? c : c_max);
        if (type > 8) type = 8;
        if (type < 0) type = 0;
        a = a < 0.0f ? 0.0f : ((a - 32.0f >= 0.0f) ? 32.0f : a);
    }
    for (int i = 0; i < 4; ++i) {
        out->type[i] = type;
        out->a[i] = a;
        out->b[i] = b;
        out->c[i] = c;
    }
}

// Soft-knee shaper used by the voice gain stage: |x|<1/3 → 2x; 1/3..2/3 → cubic knee; else ±1;
// then × gain[2] and clamp to [-1, 1]. gain[0]==0 skips. in_obj/out_obj keep the sample pointer at +0x30;
// out_obj's first word is the sample count.
// @gow1 003ecad4 @gow2 00456da4
s32 apply_gain_shape(const be<s32>* gain, const void* in_obj, const void* out_obj) {
    if (s32(gain[0]) == 0) return 0;
    const s32 n = s32(*reinterpret_cast<const be<u32>*>(out_obj));
    if (n <= 0) return 0;
    const f32* in = reinterpret_cast<const bep<f32>*>(static_cast<const u8*>(in_obj) + 0x30)->get();
    f32* out = reinterpret_cast<const bep<f32>*>(static_cast<const u8*>(out_obj) + 0x30)->get();
    const f32 scale = reinterpret_cast<const be<f32>*>(gain)[1];
    const f32 post = reinterpret_cast<const be<f32>*>(gain)[2];
    constexpr f32 k1_3 = 0x1.555556p-2f;   // 1/3
    constexpr f32 k2_3 = 0x1.555556p-1f;   // 2/3
    for (s32 i = 0; i < n; ++i) {
        f32 x = in[i] * scale;
        f32 ax = x < 0.0f ? -x : x;
        f32 y = x + x;
        if (ax >= k1_3) {
            if (ax < k2_3) {
                if (x < 0.0f) {
                    const f32 t = ax * -3.0f + 2.0f;
                    y = (t * t - 3.0f) * k1_3;
                } else {
                    const f32 t = x * -3.0f + 2.0f;
                    y = -(t * t - 3.0f) * k1_3;
                }
            } else {
                y = x < 0.0f ? -1.0f : 1.0f;
            }
        }
        f32 o = y * post;
        if (o > 1.0f) o = 1.0f;
        if (o < -1.0f) o = -1.0f;
        out[i] = o;
    }
    return 0;
}

// @gow1 003ecda0 @gow2 00457070  like expand_filter but keeps type 9 and caps a at 32 (or 1 when type is 9)
void expand_filter_vsx(FilterBlock* out, f32 a, f32 b, f32 c, s32 type) {
    const f32 a_cap = type == 9 ? 1.0f : 32.0f;
    a = clamp_min0(clamp_max(a, a_cap));
    if (type > 9) type = 9;
    if (type < 0) type = 0;
    c = clamp_min0(clamp_max(c, 32.0f));
    if (c < 1.9209290e-08f) c = 1.9209290e-08f;
    if (type == 9) b = clamp_min0(clamp_max(b, 1.0f));
    for (int i = 0; i < 4; ++i) {
        out->type[i] = type;
        out->a[i] = a;
        out->b[i] = b;
        out->c[i] = c;
    }
}

// @gow1 003ecedc @gow2 004571ac
void clamp_gains(be<f32>* dst, const be<f32>* src, u32 count) {
    if (count == 0) return;
    if (count > 8) count = 8;
    for (u32 i = 0; i < count; ++i) {
        f32 v = src[i];
        if (v > 1.0f) v = 1.0f;
        if (v < 0.0f) v = 0.0f;
        dst[i] = v;
    }
}

// @gow1 003ecf38 @gow2 00457208
void clamp_gains_scatter(be<f32>* dst, const be<f32>* src, u32 count, const be<s32>* index) {
    if (count == 0) return;
    if (count > 8) count = 8;
    for (u32 i = 0; i < count; ++i) {
        f32 v = src[i];
        if (v > 1.0f) v = 1.0f;
        if (v < 0.0f) v = 0.0f;
        dst[s32(index[i])] = v;
    }
}

// @gow1 003ecfa4 @gow2 00457274
void fill_gains(f32 value, be<f32>* dst) {
    f32 v = value;
    if (v > 1.0f) v = 1.0f;
    if (v < 0.0f) v = 0.0f;
    for (int i = 0; i < 8; ++i) dst[i] = v;
}

// @gow1 003ecfdc @gow2 004572ac
void set_placement(EffectPlacement* p, f32 level_a, f32 level_b, f32 angle, f32 spread, s32 mode, s32 extra) {
    place(p, angle, spread, mode, extra);
    p->marker = std::bit_cast<f32>(0xe4969569u);
    p->level_a = clamp_min0(clamp_max(level_a, 1.0f));
    p->level_b = clamp_min0(clamp_max(level_b, 1.0f));
}

// @gow1 003ed064 @gow2 00457334  the angle wrapped into [0, 2pi), the spread clamped to [0, 2pi], modes above 3 become 3
void place(EffectPlacement* p, f32 angle, f32 spread, s32 mode, s32 extra) {
    while (angle < 0.0f) angle += kTwoPi;
    while (angle >= kTwoPi) angle -= kTwoPi;
    p->angle = angle;
    p->spread = clamp_min0(clamp_max(spread, kTwoPi));
    if (u32(mode) > 3) mode = 3;
    p->extra = extra;
    p->mode = mode;
}

// @gow1 003ed558 @gow2 00457828  destroys the effects the chain created and empties it
void destroy_chain(EffectChain* c) {
    for (u32 i = 0; i < u32(c->count); ++i) {
        DspEffect* fx = c->fx[i];
        if (fx == nullptr) continue;
        c->fx[i] = nullptr;
        if (c->owned[i] == 0) continue;
        fx->destroy(fx);
        c->owned[i] = 0;
    }
    c->count = 0;
}

// @gow1 003ed640 @gow2 00457910
u32 bus_effect(s32 bus, u32 i) {
    if (bus >= 8) return 0;
    EffectChain* c = g_buses[bus + 1].chain;
    if (c == nullptr || i >= u32(c->count)) return 0;
    return addr_of(c->fx[i].get());
}

// @gow1 003ed698 @gow2 00457968
u32 bus_effect_count(s32 bus) {
    if (bus >= 8) return 0;
    EffectChain* c = g_buses[bus + 1].chain;
    return c ? u32(c->count) : 0;
}

// @gow1 003ed6d4 @gow2 004579a4
s32 route_bus(s32 bus, s32 to) {
    if (bus == -1 || bus == to) return 0;
    nsynth::voice_lock(-1, 1);
    g_buses[bus + 1].route = &g_buses[to + 1];
    nsynth::voice_unlock(-1);
    return 1;
}

// @gow1 003ed764 @gow2 00457a34  one effect (not owned) on the bus
s32 set_bus_effect(s32 bus, DspEffect* fx) {
    nsynth::voice_lock(-1, 1);
    Bus& b = g_buses[bus + 1];
    if (EffectChain* old = b.chain) {
        b.chain = nullptr;
        destroy_chain(old);
    }
    EffectChain* c = &g_chains[bus + 1];
    b.chain = c;
    c->fx[0] = fx;
    c->count = 1;
    nsynth::voice_unlock(-1);
    return 1;
}

// @gow1 003ed80c @gow2 00457adc
void clear_bus_effects() {
    nsynth::voice_lock(-1, 1);
    for (Bus& b : g_buses) {
        if (EffectChain* c = b.chain) {
            b.chain = nullptr;
            destroy_chain(c);
        }
    }
    nsynth::voice_unlock(-1);
}

// @gow1 003ed890 @gow2 00457b60  creates the described effects (two at most) and routes the bus
s32 set_bus_effects(s32 bus, const BusDesc* d) {
    nsynth::voice_lock(-1, 1);
    Bus& b = g_buses[bus + 1];
    if (EffectChain* old = b.chain) {
        b.chain = nullptr;
        destroy_chain(old);
    }
    EffectChain* chain = nullptr;
    const EffectDescList* list = d->effects;
    if (list != nullptr && u32(list->count) != 0) {
        const u32 n = u32(list->count) > 2 ? 2 : u32(list->count);
        chain = &g_chains[bus + 1];
        for (u32 i = 0; i < n; ++i) {
            const EffectDesc* e = list->items.get() + i;
            if (e == nullptr) continue;   // (only when items is null and i is 0)
            chain->fx[i] = create_effect(effect_registry(), e->type_id, e->preset, e->allocator);
            chain->owned[i] = 1;
        }
        chain->count = n;
    }
    if (bus != -1 && bus != s32(d->route)) b.route = &g_buses[s32(d->route) + 1];
    b.chain = chain;
    nsynth::voice_unlock(-1);
    return 1;
}

// @gow1 003eda3c @gow2 00457d0c
void reset_buses() {
    for (int i = 0; i < 9; ++i) {
        g_buses[i].chain = nullptr;
        g_buses[i].route = nullptr;
        g_chains[i].fx[1] = nullptr;
        g_chains[i].count = 0;
        std::memset(g_chains[i].owned, 0, 4);
        g_chains[i].fx[0] = nullptr;
    }
}

// @gow1 003eda8c @gow2 00457d5c
EffectRegistry* effect_registry() {
    if (!g_registry_ready) {
        g_registry._08 = 0;
        g_registry.serial = 0;
        g_registry.types = nullptr;
        g_registry_ready = 1;
    }
    return &g_registry;
}

// @gow1 003edac0 @gow2 00457d90  appended to the list
void register_effect_type(EffectRegistry* r, EffectType* t, FxAllocator* a) {
    t->next = nullptr;
    t->allocator = a;
    if (r->types == nullptr) {
        r->types = t;
        return;
    }
    EffectType* last = r->types;
    while (last->next != nullptr) last = last->next;
    last->next = t;
}

// @gow1 003edafc @gow2 00457dcc
DspEffect* create_effect(EffectRegistry* r, u32 type_id, u32 preset, FxAllocator* a) {
    EffectType* t = r->types;
    while (t != nullptr && u32(t->id) != type_id) t = t->next;
    if (t == nullptr) return nullptr;
    if (a == nullptr) a = t->allocator;
    DspEffect* fx = t->create(reinterpret_cast<const void*>(uintptr_t(preset)), a);
    if (fx == nullptr) return nullptr;
    fx->type = t;
    fx->next = nullptr;
    r->serial = s32(r->serial) + 1;
    fx->serial = r->serial;
    return fx;
}

}  // namespace gowc::snd
