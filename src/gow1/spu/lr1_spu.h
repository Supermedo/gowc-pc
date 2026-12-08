// SuperMedo God of War Collection PC - the effects DSP SPU program (SPU ELF 0x4bd580, entry 0x4080 -> main
// 0xbcd8; "@spu lr1" addresses are its local-store addresses): the LR1 reverb a bus effect runs on its fx bus
// (scream/lr1_reverb.cpp fills its parameter block). One job per bus effect and block: the bus's 256 frames
// in, the reverb (4 lanes) out into the block's speakers by the effect's placement and into the fx buses by
// its send levels.
//
// The reverb: a 48000-frame line with up to 4 taps (the early reflections, pre-delay + drf_time * {0.471,
// 0.591, 0.919, 0.989}) and a feedback network of 16 delay lines (601..1447 frames, rodata 0xee50) in 4 groups
// of 4, each line's length swept by +-6 frames by a sine oscillator (1 Hz + 0.1 Hz per line, 16 phases), read
// through a first-order all-pass for the fraction of a frame, a DC blocker and a low-pass (fbk_abs), scaled by
// its RT60 gain 10^(-3 len / (time60 * 48000)), mixed by a 16-point Hadamard transform and written back. Mode 0
// feeds the network with the filtered taps (or the dry input when there are none); mode 1 feeds it the dry
// input and the tap line with the network's output. Out of it: the taps (+-, scaled by wet * drf_level) and
// group 2 of the network (wet * fbk_level), through the output low-pass (lp_cutoff) and high-pass (hp_cutoff).
//
// Everything the program keeps across blocks is in the effect's state block (0x1900, PPU memory, written back
// by every job) in the PS3 layout below; the parameter block's tail past the 13 Lr1Params is the program's
// scratch (it works on its own copy of the block). The delay memory is main memory: the program DMAs windows of
// it into local store (memcpy here, see lr1_lines.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/scream/effects.h"
#include "gow1/scream/lr1_reverb.h"
#include "gow1/scream/next_synth.h"

namespace gowc::spu::lr1 {

constexpr u32 kBlockFrames = 256;

// ---------------------------------------------------------------- the job's local store heap (the WWS
// runtime's stack allocator: blocks come zeroed from either end; a free only checks the size against what is
// in use at that end)
struct Heap {
    u8* base;                 // 0x00
    u8* low;                  // 0x04 the next block from the low end
    u8* high;                 // 0x08 the last block from the high end
    u32 used;                 // 0x10
    u32 capacity;             // 0x14
    u32 align;                // 0x1c
};
void heap_init(Heap& h, u8* base, u32 size, u32 align);   // lr1 0d820 (main's set-up of the job heap)
u8* alloc_low(Heap& h, u32 size);                          // lr1 0d930
u8* alloc_high(Heap& h, u32 size);                         // lr1 0da88
void free_low(Heap& h, u32 size);                          // lr1 0d8c8
void free_high(Heap& h, u32 size);                         // lr1 0d858

// the job's context (main's sp+0x50)
struct Ctx {
    Heap* heap;               // 0x00
    u32 first;                // 0x08 1 on the first block after a reset (the gains jump to their targets)
    snd::nsynth::Panner* panner;   // 0x18 the job's copy of the panner
};

// the block's shape the stages share (sp+0x70 in 0xc310)
struct Info {
    u32 frames;               // 0x00 256
    u32 channels;             // 0x04 the reverb's output channels (4)
    u32 lanes;                // 0x08 interleaved lanes of the output buffer (more than 3 takes the 4-lane paths)
    u32 rate;                 // 0x0c 48000
    f32 inv_rate;             // 0x10
    f32 inv_frames;           // 0x14
    f32 block_time;           // 0x18 frames / 48000
    u32 bytes;                // 0x1c frames * 4
    f32* out;                 // 0x30 the reverb's output, 4 lanes interleaved (0x1000 from the heap; the other
                              //      outputs, +0x34..+0x4c, are null)
};

// ---------------------------------------------------------------- the parameter block's scratch (P+0x10 on)

// the tap line's taps (R+0x50)
struct TapDesc {
    be<u32> memory;           // 0x00 the delay memory (the tap line is its first part)
    be<u32> count;            // 0x04 at most 16 (4 are used; a 16th would run past the block)
    be<u32> flags;            // 0x08 bit 0: the taps' windows come from the heap's low end (else the high end)
    be<f32> lo;               // 0x0c tap times are clamped into [lo, hi] seconds
    be<f32> hi;               // 0x10 and the line holds hi seconds
    be<f32> time[15];         // 0x14
};
static_assert(sizeof(TapDesc) == 0x50);

// a feedback line's set-up (R+0x130 + 0x10 * line)
struct LineDesc {
    be<u32> memory;           // 0x00 its delay memory
    be<f32> max_delay;        // 0x04 frames (seconds when flags bit 1 is clear): the line's length
    be<f32> delay;            // 0x08 this block's delay
    be<u32> flags;            // 0x0c bit 0 window from the heap's low end (else high), bit 1 in frames; top byte the index
};

// a first-order section's setting (0x7ed0 / 0x8020): type 0 pass, 1 DC blocker, 2 one-pole low-pass, 3 all-pass
struct FirstOrderDesc {
    be<s32> type[4];          // 0x00
    be<f32> value[4];         // 0x10 [0, 1]: the pole (types 1, 2) or the fraction of a frame (3)
};

// a group's delay sweep (R+0x530 + 0x40 * group)
struct OscDesc {
    be<f32> depth[4];         // 0x00 frames (6)
    be<f32> length[4];        // 0x10 the lines' lengths
    be<f32> rate[4];          // 0x20 Hz
    be<f32> phase[4];         // 0x30 degrees
};

struct Work {
    snd::Lr1Params params;    // 0x000
    be<u32> delay_memory;     // 0x034
    u8 _038[0x18];
    TapDesc taps;             // 0x050
    u8 _0a0[0x10];
    snd::FilterBlock tap_lp;  // 0x0b0 the taps' low-pass (drf_abs)
    FirstOrderDesc tap_dc;    // 0x0f0 their DC blocker
    u8 _110[0x20];
    LineDesc lines[16];       // 0x130
    snd::FilterBlock group_lp[4];   // 0x230 each group's low-pass (fbk_abs)
    struct {
        FirstOrderDesc f;
        u8 _20[0x20];
    } group_dc[4];            // 0x330
    struct {
        FirstOrderDesc f;
        u8 _20[0x20];
    } group_ap[4];            // 0x430 the fractional delay all-passes
    OscDesc osc[4];           // 0x530
    snd::FilterBlock out_lp;  // 0x630 lp_cutoff
    snd::FilterBlock out_hp;  // 0x670 hp_cutoff
};
static_assert(sizeof(Work) == 0x6b0);
GOWC_OFFSET(Work, lines, 0x130);
GOWC_OFFSET(Work, osc, 0x530);

// ---------------------------------------------------------------- the state block (0x1900)

// a 4-lane biquad in the state block (mix::Biquad4's layout, big-endian)
struct Biquad {
    be<f32> a1[4], a2[4];         // 0x00 0x10
    be<f32> b0[4], b1[4], b2[4];  // 0x20 0x30 0x40
    be<f32> x2[4], x1[4];         // 0x50 0x60
    be<f32> y2[4], y1[4];         // 0x70 0x80
};
static_assert(sizeof(Biquad) == 0x90);

// a first-order section: y = c1 x + c2 x1 - c0 y1, the coefficients stepped per frame by d0..d2 (0x8080 sets
// the steps that reach a new target over the block)
struct FirstOrder {
    be<f32> c0[4], c1[4], c2[4];   // 0x00
    be<f32> d0[4], d1[4], d2[4];   // 0x30
    be<f32> x1[4], y1[4];          // 0x60
};
static_assert(sizeof(FirstOrder) == 0x80);

// the tap line (state + 0x10): a circular buffer of hi seconds in the delay memory, read at up to 16 taps
struct DelayTaps {
    be<u32> base;             // 0x00 main memory
    be<u32> end;              // 0x04
    be<u32> frames;           // 0x08 its length (hi * 48000 rounded up to whole blocks)
    be<u32> size;             // 0x0c bytes
    be<u32> write;            // 0x10 where the next block goes
    be<u32> count;            // 0x14 taps
    bep<f32> block;           // 0x18 the block to write (local store)
    be<u32> filled;           // 0x1c frames written so far (at most `frames`)
    be<u32> misalign[16];     // 0x20 read & 15
    be<u32> offset[16];       // 0x60 read & 127: where the tap's frames start in its window
    be<f32> time[16];         // 0xa0 the time the tap was set up for
    be<f32> frac[16];         // 0xe0 1 - the fraction of a frame (the program does not use it)
    be<u32> delay[16];        // 0x120 frames (rounded up)
    be<u32> read[16];         // 0x160 main memory
    bep<u8> window[16];       // 0x1a0 the tap's window (local store)
    bep<f32> data[16];        // 0x1e0 its frames in the window
    be<u32> window_size[16];  // 0x220
};
static_assert(sizeof(DelayTaps) == 0x260);

// a feedback line (state + 0x3e0 + 0x80 * line): a circular buffer in the delay memory. Each block one window
// of it comes into local store (two parts when it wraps): from the write position (aligned down to 128 bytes)
// to the end of the frames read `whole` frames back, so the block's input is written into the same window
struct Line {
    be<u32> base;             // 0x00 main memory
    be<u32> end;              // 0x04
    be<u32> frames;           // 0x08 floor(max_delay)
    be<u32> size;             // 0x0c frames * 4
    be<u32> alloc;            // 0x10 size rounded up to 128 bytes (the next line follows)
    be<f32> delay;            // 0x14 this block's delay, clamped into [max_delay - 128, max_delay]
    be<f32> frac;             // 0x18 its fraction of a frame
    be<f32> max_delay;        // 0x1c
    be<u32> whole;            // 0x20 its whole frames
    be<u32> read;             // 0x24 main memory: write - whole frames (wrapped)
    be<u32> write;            // 0x28 main memory
    be<u32> filled;           // 0x2c frames written so far (at most `frames`; below it the window is zeroed)
    bep<u8> window;           // 0x30 local store
    bep<f32> read_ptr;        // 0x34 the read frames in the window
    bep<f32> write_ptr;       // 0x38 the write frames in the window
    be<u32> window_size;      // 0x3c
    be<u32> ea1;              // 0x40 the window's first part: main memory
    be<u32> bytes1;           // 0x44 and size
    be<u32> part1;            // 0x48 frames of the window in the first part (from write_ptr on)
    be<u32> ea2;              // 0x4c the second part (the line's start) when the window wraps
    be<u32> bytes2;           // 0x50
    be<u32> part2;            // 0x54
    be<u32> read1;            // 0x58 frames read from read_ptr on
    be<u32> read2;            // 0x5c frames read from the second part (from read_ptr when read1 is 0)
    be<u32> index;            // 0x60 the line's index (LineDesc flags >> 24)
    u8 _64[0x1c];
};
static_assert(sizeof(Line) == 0x80);

// a group's delay sweep: a sine oscillator y = 2 cos(w) y1 - y2 per lane, w = 2 pi rate * block time
struct OscState {
    be<f32> depth[4];         // 0x00
    be<f32> length[4];        // 0x10
    be<f32> coef[4];          // 0x20 2 cos(w)
    be<f32> y1[4];            // 0x30 sin(phase)
    be<f32> y2[4];            // 0x40 sin(phase - w)
    u8 _50[0x10];
};
static_assert(sizeof(OscState) == 0x60);

// state +0x17a0: the send gain ramp (the gains in use and the per-frame step to the target's)
struct GainRamp {
    be<f32> gain[8];
    be<f32> step[8];
};
// state +0x17e0: the placement's, with the source channel per speaker (pan::assign; -1 all of them)
struct PlaceRamp {
    be<f32> gain[8];
    be<f32> step[8];
    be<s32> channel[8];
};

struct State {
    be<u32> serial;           // 0x0000 the parameter block's serial last seen
    be<u32> reset_serial;     // 0x0004 its reset serial taken
    be<u32> ready;            // 0x0008 nonzero once set up (the PPU waits for it)
    u8 _000c[4];
    DelayTaps taps;           // 0x0010
    Biquad tap_lp;            // 0x0270
    u8 _0300[0x30];
    FirstOrder tap_dc;        // 0x0330
    u8 _03b0[0x30];
    Line lines[16];           // 0x03e0
    be<f32> line_gain[16];    // 0x0be0 RT60 gains, per group of 4
    struct {
        Biquad q;
        u8 _90[0x30];
    } group_lp[4];            // 0x0c20
    struct {
        FirstOrder f;
        u8 _80[0x30];
    } group_dc[4];            // 0x0f20
    struct {
        FirstOrder f;
        u8 _80[0x30];
    } group_ap[4];            // 0x11e0
    OscState osc[4];          // 0x14a0
    Biquad out_lp;            // 0x1620
    u8 _16b0[0x30];
    Biquad out_hp;            // 0x16e0
    u8 _1770[0x30];
    GainRamp send;            // 0x17a0
    PlaceRamp place;          // 0x17e0
    Biquad out_filter;        // 0x1840 the effect's filter (FilterBlock P+0x700)
    u8 _18d0[0x30];
};
static_assert(sizeof(State) == 0x1900);
GOWC_OFFSET(State, lines, 0x3e0);
GOWC_OFFSET(State, osc, 0x14a0);
GOWC_OFFSET(State, send, 0x17a0);
GOWC_OFFSET(State, out_filter, 0x1840);

// ---------------------------------------------------------------- kernels (lr1_dsp.cpp)

// 4 lanes interleaved -> 4 planar buffers / back
void deinterleave4(const f32* src, f32* o0, f32* o1, f32* o2, f32* o3, u32 frames);    // lr1 04600
void interleave4(const f32* i0, const f32* i1, const f32* i2, const f32* i3, f32* dst, u32 frames);   // lr1 04700
// dst += src * g per lane (4-lane frames), g stepped by dg per frame; g becomes the gain after the block
void mix4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]);      // lr1 08c48
// dst = src * g per lane
void scale4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]);    // lr1 08f58
// dst += mono src * g per lane
void spread4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]);   // lr1 094b0
// the 16-point Hadamard transform of 4 4-lane buffers (the 16 lines), times gain / 4, into `out`
void hadamard16(const f32* const in[4], f32* const out[4], u32 frames, f32 gain);   // lr1 0ca40
// first-order sections
void first_order_set(FirstOrderDesc& d, s32 type, f32 value);                    // lr1 07ed0
void first_order_set4(FirstOrderDesc& d, s32 type, const f32 value[4]);          // lr1 08020
void first_order_design(const FirstOrderDesc& d, FirstOrder& f, const Info& info);   // lr1 08080
void first_order_run(FirstOrder& f, const f32* in, f32* out, u32 frames);        // lr1 07f40
// the delay sweeps
void osc_init(const OscDesc& d, OscState& o, u32 blocks_per_second, f32 block_time);   // lr1 083c8
void osc_step(OscState& o, f32 scale, f32 out[4]);                               // lr1 08370
// a FilterBlock's 4 lanes (set_filter's clamps, as the PPU's expand_filter) / designed into a Biquad
void filter_expand(snd::FilterBlock& f, s32 type, const f32 a[4], const f32 b[4], const f32 c[4]);   // lr1 067f8
void filter_design4(const snd::FilterBlock& f, Biquad& q, f32 inv_rate);         // lr1 07b58
// the 4-lane biquad (mix::biquad4) on a state block's Biquad
void biquad(const snd::FilterBlock& f, Biquad& q, const f32* in, f32* out, u32 frames);   // lr1 04200

// ---------------------------------------------------------------- the delay lines (lr1_lines.cpp)

void taps_set(TapDesc& t, u32 memory, u32 count, f32 lo, f32 hi, const f32* times, u32 flags);   // lr1 04828
void taps_load(const TapDesc& t, DelayTaps& d, const Info& info, Ctx& ctx);     // lr1 04ca0
void taps_read(const DelayTaps& d, u32 tap, f32* dst, u32 frames);              // lr1 048e0
void taps_set_block(DelayTaps& d, f32* block);                                  // lr1 04810
void taps_store(const TapDesc& t, DelayTaps& d, u32 frames, Ctx& ctx);          // lr1 04a70
void line_load(const LineDesc& q, Line& l, const Info& info, Ctx& ctx);         // lr1 056e8
void line_read(const Line& l, f32* dst, u32 frames);                            // lr1 05e68
void line_write(const Line& l, const f32* src, u32 frames);                     // lr1 061a8
void line_store(const LineDesc& q, Line& l, const Info& info, Ctx& ctx);        // lr1 05448

// ---------------------------------------------------------------- the reverb (lr1_reverb.cpp)

void reverb_setup(Work& r, State& s, const Info& info, Ctx& ctx);               // lr1 09c88
void reverb(Work& r, State& s, const f32* in, const Info& info, Ctx& ctx);      // lr1 0a828

// ---------------------------------------------------------------- the job (lr1_spu.cpp)

// dst[i] += the sum of frame i's 4 lanes times the gain (stepped per frame); returns the gain after
f32 mix_sum4(const f32* src, f32* dst, u32 frames, f32 g0, f32 dg);            // lr1 095a8
// dst[i] += lane `ch` of frame i times the gain; returns the gain after
f32 mix_lane4(const f32* src, f32* dst, u32 frames, s32 ch, f32 g0, f32 dg);   // lr1 09768
// the send and placement gains (as next-synth's 0xb580 / 0xb858)
void send_setup(const be<f32>* levels, GainRamp& r, const Info& info, const Ctx& ctx);       // lr1 087e8
void place_setup(snd::EffectPlacement& pl, PlaceRamp& r, const Info& info, const Ctx& ctx); // lr1 08ac0
// the reverb's output into the fx buses by the send gains
void mix_sends(GainRamp& r, const Info& info, f32* const* buses, u32 count, u32 frames);   // lr1 088a0
// the reverb's output into the speakers (out[n] speaker n) by the placement gains
void mix_speakers(PlaceRamp& r, const Info& info, f32* const* out, u32 mask, u32 frames);  // lr1 09910
// the delay memory the PPU allocates (as scream's lr1_delay_memory_size 0x446a08)
u32 delay_memory_size(u32 block_frames);                                                   // lr1 09c08

// one bus effect's block (what main 0xbcd8 gets from its buffer sets)
struct Job {
    const snd::Lr1SpuParams* params;   // the effect's parameter block (the job works on a copy)
    u8* state;                         // its state block (0x1900, updated in place)
    u32 bus;                           // the bus it runs on: its input
    f32* buses[8];                     // the 8 fx buses (256 floats each): the input and the sends' targets
    f32* port[8];                      // the block's speakers (null where the layout has none)
    u32 mask;                          // the layout
    const snd::nsynth::Panner* panner; // the job works on a copy
};
void job(const Job& j);                // lr1 0bcd8 (main) -> 0c310 (the driver)

}  // namespace gowc::spu::lr1
