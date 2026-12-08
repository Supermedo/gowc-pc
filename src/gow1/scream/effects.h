// SuperMedo God of War Collection PC - decompiled GOW1: next-synth's effects (DSP plugins): the registry of
// effect types (by ~crc32 of the name), the effect chains on the output buses, and the small parameter
// blocks (placement, filter) effects keep for the SPU mixer (0x3ecbbc..0x3edbe8).
#pragma once
#include "gowc/types.h"
#include "gow1/scream/scream.h"

namespace gowc::snd {

struct DspEffect;

// how an effect gets its memory (the game's: 0x810378)
struct FxAllocator {
    fnp<void*(u32 size, u32 align)> alloc;   // 0x00
    fnp<void(void* p)> free;                 // 0x04
};

// what get_buffers reports: the effect's blocks the SPU mixer DMAs in and out
struct EffectBuffers {
    bep<u8> params;           // 0x00
    be<u32> params_size;      // 0x04
    bep<u8> state;            // 0x08
    be<u32> state_size;       // 0x0c
    be<u32> _10;              // 0x10 0x10000
    be<u32> _14;              // 0x14 0xc
};

// a registered effect type (a static object of the effect's unit)
struct EffectType {
    bep<EffectType> next;                                       // 0x00
    be<u32> id;                                                 // 0x04 ~crc32 of the name
    fnp<DspEffect*(const void* preset, FxAllocator* a)> create;   // 0x08
    bep<FxAllocator> allocator;                                 // 0x0c the default (register_effect_type)
    be<u32> spu_code;                                           // 0x10 the effect's SPU code (in the effects DSP image)
    be<u32> spu_code_size;                                      // 0x14
};

// the common head of every effect instance; the callbacks are the effect's "vtable"
struct DspEffect {
    bep<DspEffect> next;                                       // 0x00
    be<u32> serial;                                         // 0x04
    bep<FxAllocator> allocator;                             // 0x08
    bep<EffectType> type;                                   // 0x0c
    fnp<s32(DspEffect*)> cb_10;                                // 0x10
    fnp<void(DspEffect*)> destroy;                             // 0x14
    fnp<s32(DspEffect*, EffectBuffers*)> get_buffers;          // 0x18
    fnp<u8(DspEffect*, u32 param, const void* value)> set_param;   // 0x1c by name hash (sound/param_names.h)
    fnp<u8(DspEffect*, u32 param, void* value)> get_param;         // 0x20
    fnp<void(DspEffect*)> update;                              // 0x24 pushes changed parameters to the SPU block
    fnp<u32(DspEffect*)> preset;                               // 0x28
};
GOWC_OFFSET(DspEffect, preset, 0x28);

// the effect registry (0x924260)
struct EffectRegistry {
    be<s32> serial;           // 0x00 the last instance number
    bep<EffectType> types;    // 0x04
    be<u32> _08;
};

// an effect's placement (0x10 + 0x10 bytes; LR1 keeps it at +0xa0)
struct EffectPlacement {
    be<f32> angle;            // 0x00 radians [0, 2pi)
    be<f32> spread;           // 0x04 [0, 2pi]
    be<s32> mode;             // 0x08 0..3
    be<s32> extra;            // 0x0c
    be<f32> level_a;          // 0x10 [0, 1]
    be<f32> level_b;          // 0x14 [0, 1]
    be<f32> marker;           // 0x18 0xe4969569: "not computed yet"
    be<u32> _1c;
};

// a filter setting (LR1 keeps one at +0xc0)
struct FilterParams {
    be<s32> type;             // 0x00 0..8, or 9 = a band-pass from two gains (spu/filter_spu.cpp)
    be<f32> a;                // 0x04
    be<f32> b;                // 0x08
    be<f32> c;                // 0x0c
};

// a filter setting as the SPU mixer reads it (each value splatted to a vector)
struct FilterBlock {
    be<s32> type[4];          // 0x00
    be<f32> a[4];             // 0x10
    be<f32> b[4];             // 0x20
    be<f32> c[4];             // 0x30
};

// an output bus's effect chain (two effects at most)
struct EffectChain {
    be<u32> count;            // 0x00
    u8 owned[4];              // 0x04 created by set_bus_effects (destroyed with the chain)
    bep<DspEffect> fx[2];        // 0x08
};
// a bus (0x924180, 9 of them: index 0 is bus -1)
struct Bus {
    bep<Bus> route;           // 0x00 the bus it feeds
    bep<EffectChain> chain;   // 0x04
};
// a chain description handed to set_bus_effects
struct EffectDesc {
    be<u32> type_id;          // 0x00
    be<u32> preset;           // 0x04
    bep<FxAllocator> allocator;   // 0x08 null: the type's
};
struct BusDesc {
    be<s32> route;            // 0x00
    bep<struct EffectDescList> effects;   // 0x04
};
struct EffectDescList {
    be<u32> count;            // 0x00
    bep<EffectDesc> items;    // 0x04
};

extern Bus g_buses[9];
extern EffectChain g_chains[9];

EffectRegistry* effect_registry();                                         // 0x3eda8c
void register_effect_type(EffectRegistry* r, EffectType* t, FxAllocator* a);   // 0x3edac0
DspEffect* create_effect(EffectRegistry* r, u32 type_id, u32 preset, FxAllocator* a);   // 0x3edafc
void destroy_chain(EffectChain* c);                                        // 0x3ed558
u32 bus_effect(s32 bus, u32 i);                                            // 0x3ed640
u32 bus_effect_count(s32 bus);                                             // 0x3ed698
s32 route_bus(s32 bus, s32 to);                                            // 0x3ed6d4
s32 set_bus_effect(s32 bus, DspEffect* fx);                                   // 0x3ed764
void clear_bus_effects();                                                  // 0x3ed80c
s32 set_bus_effects(s32 bus, const BusDesc* d);                            // 0x3ed890
void reset_buses();                                                        // 0x3eda3c

void set_placement(EffectPlacement* p, f32 level_a, f32 level_b, f32 angle, f32 spread, s32 mode, s32 extra);   // 0x3ecfdc
void place(EffectPlacement* p, f32 angle, f32 spread, s32 mode, s32 extra);   // 0x3ed064
void set_filter(FilterParams* f, f32 a, f32 b, f32 c, s32 type);           // 0x3ecbbc
void expand_filter(FilterBlock* out, f32 a, f32 b, f32 c, s32 type);       // 0x3ecc74 set_filter's clamps, splatted
void expand_filter_vsx(FilterBlock* out, f32 a, f32 b, f32 c, s32 type);  // 0x3ecda0 vector path (type 9 kept)
s32 apply_gain_shape(const be<s32>* gain, const void* in_obj, const void* out_obj);  // 0x3ecad4
void clamp_gains(be<f32>* dst, const be<f32>* src, u32 count);            // 0x3ecedc 0..1, at most 8
void clamp_gains_scatter(be<f32>* dst, const be<f32>* src, u32 count, const be<s32>* index);  // 0x3ecf38
void fill_gains(f32 value, be<f32>* dst);                                  // 0x3ecfa4 eight slots

// fsel-style clamps the PS3 code uses (a NaN takes the last branch)
inline f32 clamp_max(f32 v, f32 hi) { return (v - hi >= 0.0f) ? hi : v; }
inline f32 clamp_min0(f32 v) { return (v >= 0.0f) ? v : 0.0f; }

}  // namespace gowc::snd
