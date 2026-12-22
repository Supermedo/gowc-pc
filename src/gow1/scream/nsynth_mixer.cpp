// SuperMedo God of War Collection PC - decompiled GOW1: next-synth's mixer, the PPU side (0x3ea9d4..0x3ed4a8).
// On the PS3 each port block is mixed by WWS jobs on the SPUs: the "next-synth" voice program (0x4ac000,
// 0xe5fc bytes) per batch of 8 voices, each bus effect's DSP program (e.g. LR1 at 0x4bd600) and a final mix
// job writing the cellAudio block. The PPU side snapshots the voice table per block, moves voices between the
// key lists and queues the jobs.
//
// NATIVE: there are no SPU jobs on PC. The voice key lists, the per-block snapshots and the effects' parameter
// updates run as on the PS3; the jobs themselves (0x3ebbd4 builds their descriptors, 0x3eb034 queues them) are
// replaced by mix_block, which runs them synchronously through the decompiled SPU program, so the queue is
// never busy.
#include <cstring>

#include "gowc/game.h"
#include "gow1/scream/effects.h"
#include "gow1/scream/next_synth.h"
#include "gow1/scream/lr1_reverb.h"
#include "gow1/spu/lr1_spu.h"
#include "gow1/spu/next_synth_spu.h"

#include <bit>

namespace gowc::snd::nsynth {

namespace {

// a voice's state block, 192 of them (0x827500): what SCREAM's voice code writes for the synth program
struct VoiceState {
    be<u32> key;              // 0x00 0=ADPCM, 1=PCM16, 2=PCM32 while playing; else free
    be<f32> pitch;            // 0x04 playback rate (1.0 = unity; clamped 0..4)
    u8 _08[8];
    be<u32> length;           // 0x10 samples (or bytes for the position range when key != 0)
    be<s32> loop_sample;      // 0x14 -1 = one-shot
    be<u32> length2;          // 0x18
    be<u32> start;            // 0x1c sample start address
    be<u32> loop;             // 0x20 loop point address
    be<u32> size;             // 0x24 sample size in bytes (position range length)
    be<u32> alloc_mode;       // 0x28 1: sources were alloc'd (free on clear)
    be<u32> source_count;     // 0x2c 16-byte entries in sources
    be<s32> _30;              // 0x30 -1 after a sample starts
    bep<bep<u8>> sources;     // 0x34 live table: what to copy each block; block copy: where to
    u8 _38[0x48];
    be<u32> flags;            // 0x80 bit 0: keyed, 1: key-off, 2: cleared per block / hard key-off
    be<u32> index;            // 0x84
    u8 _88[8];
    be<f32> dry_gain[8];      // 0x90 speaker dry gains (also an EffectPlacement)
    be<f32> fx_gain[8];       // 0xb0 effect-send gains
    // 0xd0 ADSR envelope: 0x10-byte stages at +0x00/+0x20/+0x50/+0x60/+0x70
    u8 envelope[0x80];
    FilterParams band[4];     // 0x150
    FilterParams master;      // 0x190
    // 0x1a0 gain stage (init_gain / set_gain)
    be<s32> gain_mode;        // 0x1a0
    be<f32> gain_a;           // 0x1a4
    be<f32> gain_b;           // 0x1a8
    u8 _1ac[4];
    be<f32> gain_coeff[8];    // 0x1b0 .. 0x1cc
    u8 _1d0[0x200 - 0x1d0];
};
static_assert(sizeof(VoiceState) == 0x200);
GOWC_OFFSET(VoiceState, dry_gain, 0x90);
GOWC_OFFSET(VoiceState, envelope, 0xd0);
GOWC_OFFSET(VoiceState, master, 0x190);
GOWC_OFFSET(VoiceState, gain_mode, 0x1a0);

// a voice's SPU parameter block (0x83f500 + i * 0x300); the synth program writes +0x104 (nonzero while it
// still sounds)
struct VoiceSpu {
    u8 _000[0x10];
    be<s32> offset;           // 0x10 bytes into the sample (non-ADPCM position out)
    be<u32> position;         // 0x14 current read pointer
    u8 _018[0x1c];
    be<u32> _34;              // 0x34
    u8 _038[0xc8];
    bep<u8> base;             // 0x100 -> +0x000
    be<s32> sounding;         // 0x104
    be<u32> index;            // 0x108
    u8 _10c[0x300 - 0x10c];
};
static_assert(sizeof(VoiceSpu) == 0x300);
GOWC_OFFSET(VoiceSpu, position, 0x14);
GOWC_OFFSET(VoiceSpu, sounding, 0x104);

// a voice's node in the key lists (0x814c40, 0x18 bytes)
struct VoiceNode;
struct KeyList {
    bep<VoiceNode> head;
    bep<VoiceNode> tail;
};
struct VoiceNode {
    be<u32> voice;            // 0x00
    be<s32> list;             // 0x04 -1 free, 0..2
    bep<bep<VoiceNode>> head; // 0x08 the list's head word
    bep<bep<VoiceNode>> tail; // 0x0c its tail word
    bep<VoiceNode> prev;      // 0x10
    bep<VoiceNode> next;      // 0x14
};
static_assert(sizeof(VoiceNode) == 0x18);

// a queued block (0x814b10, 0x14 bytes)
struct Block {
    bep<f32> port;            // 0x00 the cellAudio block it fills
    be<u32> arg;              // 0x04
    u8 _08[0xc];
};

// what the effects and filters hand the mix program per block (0x923600, copied to 0x923d80 + block * 0x80)
struct MixParams {
    be<u32> _00;              // 0x00 1
    be<u32> magic;            // 0x04 0xcacacaca
    be<u32> _08;              // 0x08
    u8 _0c[4];
    FilterParams filters[4];  // 0x10
    FilterParams master;      // 0x50
    u8 _60[0x20];
};
static_assert(sizeof(MixParams) == 0x80);
static_assert(sizeof(FilterParams) == 0x10);

// what the mix job keeps across blocks (0x923680, right after g_mix; DMA'd in and put back by every mix
// job): its own address first, the meters from +0x30 (mix_channel_f0..f3)
struct MixState {
    bep<MixState> self;       // 0x00
    u8 _04[0x6fc];
};
static_assert(sizeof(MixState) == 0x700);

be<u32> g_block_count;               // @gow1 00814b00 @gow2 0083e080 blocks queued since the last sync (8 at most)
be<u32> g_814b08;                    // @gow1 00814b08
Block g_blocks[8];                   // @gow1 00814b10
be<s32> g_dsp_arg;                   // @gow1 00814c38 @gow2 0083e1b8
u8 g_queued;                         // @gow1 00814c3c @gow2 0083e1bc jobs went out (the next sync retires them)
VoiceNode g_nodes[192];              // @gow1 00814c40 @gow2 0083e1c0
KeyList g_free;                      // @gow1 00815e40 @gow2 0083f3c0
KeyList g_keys[3];                   // @gow1 00815e48 @gow2 0083f3c8
VoiceState g_voices[192];            // @gow1 00827500 @gow2 00850a80
bep<u8> g_program;                   // @gow1 00827480 @gow2 00850a00 the synth's SPU program
be<u64> g_program_size;              // @gow1 00827488 @gow2 00850a08
VoiceSpu g_voice_spu[192];           // @gow1 0083f500 @gow2 00868a80
alignas(128) u8 g_snapshots[8][192 * 0x200];   // @gow1 00863500 @gow2 0088ca80 the voice table as each queued block saw it
u8 g_sounding[0xc0];                 // @gow1 00923500 @gow2 0094ca80
alignas(128) MixParams g_mix;        // @gow1 00923600 @gow2 0094cb80
alignas(128) MixState g_mix_state;   // @gow1 00923680 @gow2 0094cc00
alignas(128) f32 g_mix_scratch[8 * 256];   // PC: the block being mixed (see mix_block)
alignas(128) MixParams g_mix_blocks[8];        // @gow1 00923d80 @gow2 0094d300 (0x80 apart)

// one synth-job batch of up to 8 voices (26 per port block); pointer slots are 8 bytes with a 32-bit bep
// in the first 4. spu[7] is only the pointer word so the batch stays 0x110.
struct JobPtr {
    bep<u8> p;
    u8 _04[4];
};
struct SynthJobBatch {
    u8 _00[0x78];
    be<s32> count;            // 0x78 voices in this batch (1..8)
    u8 _7c[0x18];
    JobPtr snap[8];           // 0x94 snapshot VoiceState*
    JobPtr spu[7];            // 0xd4
    bep<u8> spu7;             // 0x10c
};
static_assert(sizeof(SynthJobBatch) == 0x110);
GOWC_OFFSET(SynthJobBatch, count, 0x78);
GOWC_OFFSET(SynthJobBatch, snap, 0x94);
GOWC_OFFSET(SynthJobBatch, spu, 0xd4);

inline bep<u8>& job_spu(SynthJobBatch& b, s32 i) {
    return i < 7 ? b.spu[i].p : b.spu7;
}

SynthJobBatch g_synth_jobs[8][26];   // @gow1 00816a80 @gow2 00840000  8 blocks × 26 batches

constexpr u32 kSynthProgram = GOWC_PICK(0x4ac000, 0x4ee900);   // the next-synth SPU ELF (byte-identical in both games)
constexpr u32 kSynthProgramSize = 0xe5fc;
constexpr u32 kProgramMagic = 0x499602d2;

// @gow1 003ed2d0 @gow2 004575a0
void reset_voice_spu() {
    for (u32 i = 0; i < 0xc0; ++i) {
        g_voice_spu[i].index = i;
        g_voice_spu[i].base = reinterpret_cast<u8*>(&g_voice_spu[i]);
        g_voices[i].index = i;
    }
}

// @gow1 003ed320 @gow2 004575f0
VoiceState* voice_state(u32 voice) { return &g_voices[voice]; }

// @gow1 003ed334 @gow2 00457604 @gow1 003ed338 @gow2 00457608  empty stubs after reset_voice_spu
void voice_stub_ed334() {}
void voice_stub_ed338() {}

// speaker-order remap into the mix state's float banks (0x923680)
be<s32> g_channel_remap[8] = {2, 0, 4, 6, 7, 5, 1, 3};   // @gow1 004882d0 @gow2 004ccb38

f32 mix_block0_float(u32 bank_off, u32 ch) {
    if (ch > 7) ch = 7;
    const u32 i = u32(g_channel_remap[ch]);
    return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(&g_mix_state) + bank_off + i * 4);
}

// @gow1 003ed380 @gow2 00457650
f32 mix_channel_f0(u32 ch) { return mix_block0_float(0x30, ch); }
// @gow1 003ed3b4 @gow2 00457684
f32 mix_channel_f1(u32 ch) { return mix_block0_float(0x50, ch); }
// @gow1 003ed3e8 @gow2 004576b8
f32 mix_channel_f2(u32 ch) { return mix_block0_float(0x70, ch); }
// @gow1 003ed41c @gow2 004576ec
f32 mix_channel_f3(u32 ch) { return mix_block0_float(0x90, ch); }

// @gow1 003ed544  CRT stub (init/destruction); static-init 0x3ed548 tails into it
void boot_empty_ed544() {}
// @gow1 003ed548
void boot_empty_ed548() { boot_empty_ed544(); }

// @gow1 003ed450 @gow2 00457720
void set_master_filter(f32 cutoff) {
    const f32 c = cutoff * 1.5f;
    set_filter(&g_mix.master, 1.0f, c, 0.5f, c <= 300.0f);
}

// @gow1 003ed4a8 @gow2 00457778
void reset_mix(f32 cutoff, s32 _08) {
    g_mix_state.self = &g_mix_state;
    g_mix.magic = 0xcacacacau;
    g_mix._00 = 1;
    g_mix._08 = u32(_08);
    set_master_filter(cutoff);
    for (u32 i = 0; i < 4; ++i) set_filter(&g_mix.filters[i], 1.0f, cutoff, 0.5f, 0);
}

// @gow1 003ed33c @gow2 0045760c
void reset_effects() {
    reset_voice_spu();
    reset_mix(120.0f, 0);
}

// @gow1 003eaa20 @gow2 00454cf0  moves a voice's node to the end of another list (-1 the free one); 0 if it is there already
u32 move_voice(VoiceNode* n, s32 list) {
    if (s32(n->list) == list) return 0;
    // unlink
    if (n->head->get() == n) {
        *n->head = n->next;
    } else {
        VoiceNode* prev = n->prev;
        prev->next = n->next;
        if (n->next != nullptr) n->next->prev = prev;
    }
    if (n->tail->get() == n) *n->tail = n->prev;
    // append
    KeyList* to = (list >= 0 && list <= 2) ? &g_keys[list] : &g_free;
    n->list = list;
    n->prev = nullptr;
    n->next = nullptr;
    n->head = &to->head;
    n->tail = &to->tail;
    if (to->head == nullptr) {
        to->head = n;
        to->tail = n;
        return 1;
    }
    to->tail->next = n;
    n->prev = to->tail;
    to->tail = n;
    return 1;
}

// the bus effects' jobs (an LR1 reverb's blocks: 0x780 parameters, 0x1900 state), bus 0 first: each reads its
// fx bus and adds into the speakers (port, planar by the layout) and the fx buses
void run_effects(const EffectBuffers* buffers, f32* port, f32* fx_bus, u32 mask) {
    spu::lr1::Job job{};
    f32* at = port;
    for (u32 n = 0; n < 8; ++n) {
        job.port[n] = (mask & (1u << n)) ? at : nullptr;
        if (mask & (1u << n)) at += spu::lr1::kBlockFrames;
    }
    for (u32 i = 0; i < 8; ++i) job.buses[i] = fx_bus + i * spu::lr1::kBlockFrames;
    job.mask = mask;
    job.panner = &g_panner;
    for (u32 bus = 0; bus < 8; ++bus) {
        const EffectBuffers& b = buffers[bus];
        if (b.params.get() == nullptr || b.state.get() == nullptr) continue;
        if (u32(b.params_size) != sizeof(Lr1SpuParams) || u32(b.state_size) != 0x1900) continue;
        const auto* params = reinterpret_cast<const Lr1SpuParams*>(b.params.get());
        if (params->delay_memory.get() == nullptr) continue;
        job.params = params;
        job.state = b.state.get();
        job.bus = bus;
        spu::lr1::job(job);
    }
}

// NATIVE: on the PS3 this fills the block's WWS job descriptors (the voice batches of each key list via
// pack_voice_jobs, an effect job per bus, the mix job) and queues them on SPURS. Here the same jobs run at
// once, in the job list's order, through the decompiled SPU programs: the voice batches (spu/next_synth_spu.cpp),
// then each bus's effect on its fx bus (the LR1 reverb program 0x4bd600, spu/lr1_spu.cpp: out into the
// speakers and, by its send levels, the fx buses), then the mix job.
// @gow1 003eb034 @gow2 00455304
void mix_block(u32 block) {
    EffectBuffers buffers[8]{};
    for (u32 bus = 0; bus < 8; ++bus) {
        auto* fx = reinterpret_cast<DspEffect*>(uintptr_t(bus_effect(s32(bus), 0)));
        if (fx == nullptr) continue;
        fx->update(fx);
        fx->get_buffers(fx, &buffers[bus]);
    }
    // PC: the jobs mix into a block of their own and only the finished block goes into the port. On the PS3 the
    // SPU jobs mix in local store and the mix job's DMA puts the whole block into the port; mixed in place, the
    // port held the jobs' planar host-order sums until the mix job's store, and when the game falls behind the
    // device (in a test every bad block it read was the one being mixed) played those as big-endian floats,
    // values up to 3e38 and NaNs, heard as full-scale crackle and drop-outs
    f32* const dest = g_blocks[block].port.get();
    f32* port = g_mix_scratch;
    auto* fx_bus = ptr<f32>(u32(g_blocks[block].arg));
    const u32 mask = g_panner.mask;
    u32 batches = 0;
    for (u32 k = 0; k < 3; ++k) batches = pack_voice_jobs(g_keys[k].head.get(), block, batches);
    if (batches == 0) {
        std::memset(port, 0, 8 * 256 * sizeof(f32));
        if (fx_bus != nullptr) std::memset(fx_bus, 0, 8 * 256 * sizeof(f32));
    }
    for (u32 i = 0; i < batches; ++i) {
        SynthJobBatch& b = g_synth_jobs[block][i];
        spu::nsynth::SynthJob job{};
        job.port = port;
        job.fx = fx_bus;
        job.count = b.count;
        job.mode = (i == 0 ? 1u : 0u) | (i + 1 == batches ? 2u : 0u);
        job.mask = mask;
        job.panner = &g_panner;
        for (s32 v = 0; v < 8; ++v) {
            job.snap[v] = b.snap[v].p.get();
            job.spu[v] = job_spu(b, v).get();
        }
        spu::nsynth::synth_job(job);
    }
    if (fx_bus != nullptr) run_effects(buffers, port, fx_bus, mask);
    spu::nsynth::MixJob mix{};
    mix.port = port;
    mix.params = reinterpret_cast<const u8*>(&g_mix_blocks[block]);
    mix.state = reinterpret_cast<u8*>(&g_mix_state);
    mix.mask = mask;
    mix.panner = &g_panner;
    spu::nsynth::mix_job(mix);
    std::memcpy(dest, port, sizeof(g_mix_scratch));
}

}  // namespace

// @gow1 003ec4b8 @gow2 00456788  the effects and voice lists reset, the synth program found, the jobs set up
void mixer_init(s32 dsp_arg, u32 priority) {
    reset_effects();
    reset_buses();
    std::memset(g_sounding, 0, sizeof(g_sounding));
    g_keys[2].tail = nullptr;
    g_program = reinterpret_cast<u8*>(uintptr_t(kSynthProgram));
    g_program_size = kSynthProgramSize;
    g_keys[0].head = nullptr;
    g_keys[0].tail = nullptr;
    g_keys[1].head = nullptr;
    g_keys[1].tail = nullptr;
    g_keys[2].head = nullptr;
    g_free.head = nullptr;
    g_free.tail = nullptr;
    for (u32 i = 0; i < 0xc0; ++i) {
        VoiceNode& n = g_nodes[i];
        n.voice = i;
        n.tail = &g_free.tail;
        n.list = -1;
        n.head = &g_free.head;
        n.prev = i == 0 ? nullptr : &g_nodes[i - 1];
        n.next = i == 0xbf ? nullptr : &g_nodes[i + 1];
    }
    g_free.head = &g_nodes[0];
    g_free.tail = &g_nodes[0xbf];
    g_dsp_arg = dsp_arg;
    // the PS3 scans the program backwards for its end magic; the result is not used (and on PC the program
    // is not in memory: the scan is skipped)
    (void)kProgramMagic;
    start_jobs(priority);
}

// @gow1 003ebbd4 @gow2 00455ea4  NATIVE: on the PS3 this registers the "next-synth" job binary, creates the WWS job queue
// on SPURS (priority min(priority, 15) on every SPU) and builds the job descriptors for the 8 blocks
// (26 synth jobs, 8 effect jobs and a mix job each). The native mixer needs none of it.
void start_jobs(u32 priority) { (void)priority; }

// @gow1 003eadf4 @gow2 004550c4  1 while the queued jobs still run (native: never)
u8 mixer_busy() { return 0; }

// @gow1 003eae24 @gow2 004550f4  retires the last batch once its jobs are done: voices the synth program stopped go back to
// the free list; 0 while the jobs still run (@gow2-inline 0045524c: the GOW2 function list splits off its tail, the
// return of busy ^ 1 after the queue clear)
u8 mixer_sync() {
    if (g_block_count == 0) return 1;
    const u8 busy = mixer_busy();
    if (busy == 0) {
        if (g_queued) {
            for (u32 i = 0; i < 0xc0; ++i) {
                const s32 sounding = g_voice_spu[i].sounding;
                g_sounding[i] = sounding != 0;
                if (sounding == 0 && s32(g_nodes[i].list) != -1) move_voice(&g_nodes[i], -1);
                g_voices[i].flags = u32(g_voices[i].flags) & ~0x18u;
            }
            g_queued = 0;
            g_814b08 = 0;
            g_block_count = 0;
        }
        // the PS3 clears the job queue's buffer here (0x239998)
    }
    return busy ^ 1;
}

// @gow1 003ead38 @gow2 00455008
u8 mixer_has_room() { return u32(g_block_count) < 8; }

// @gow1 003eb884 @gow2 00455b54  snapshots the voice table for the block, moves keyed voices to their lists, then mixes it
void mixer_mix_block(f32* port, u32 arg, u64 time) {
    (void)time;   // the PS3 hands it to the mix job (0x14d5 per block)
    const u32 b = g_block_count;
    g_blocks[b].port = port;
    g_blocks[b].arg = arg;
    auto* snap = reinterpret_cast<VoiceState*>(g_snapshots[b]);
    bep<bep<u8>> dest[0xc0];
    for (u32 i = 0; i < 0xc0; ++i) {
        const u32 f = g_voices[i].flags;
        if (f & 1) g_voices[i].flags = f & ~4u;
        dest[i] = snap[i].sources;
    }
    std::memcpy(snap, g_voices, sizeof(g_voices));
    for (u32 i = 0; i < 0xc0; ++i) {
        VoiceState& v = g_voices[i];
        snap[i].sources = dest[i];
        const u32 f = v.flags;
        if (f & 1) {
            v.flags = f | 8;
            g_sounding[i] = 1;
            move_voice(&g_nodes[i], s32(u32(v.key)));
        }
        v.flags = u32(v.flags) & ~7u;
        // the voice's sources, 16 bytes each, into the block's copy (the PS3 assumes the destination is set
        // whenever there are sources; PC checks)
        if (u32(v.key) < 2 && v.sources != nullptr && u32(v.source_count) != 0 && dest[i] != nullptr) {
            u8* to = reinterpret_cast<u8*>(dest[i].get());
            for (u32 k = 0; k < u32(v.source_count); ++k, to += 0x10) {
                const u8* from = v.sources.get()[k].get();
                if (from != nullptr) std::memcpy(to, from, 0x10);
            }
        }
    }
    std::memcpy(&g_mix_blocks[b], &g_mix, 0x80);
    mix_block(b);
    g_block_count = b + 1;
}

// @gow1 003eafc0 @gow2 00455290  the PS3 wakes the job queue's SPURS workload (cellSpursReadyCountStore 1)
void mixer_kick_jobs() { g_queued = 1; }

// @gow1 003eaff8 @gow2 004552c8
void mixer_kick() {
    if (g_block_count == 0) return;
    mixer_kick_jobs();
}

// @gow1 003eb00c @gow2 004552dc  the PS3 shuts the job queue's SPURS workload down (native: nothing runs)
void mixer_shutdown() {}

// dry-gain channel order: next-synth's 8 outputs remapped into the voice's dry_gain slots
be<u32> g_dry_gain_map[8] = {1, 6, 5, 2, 0, 7, 3, 4};   // @gow1 00487a30 @gow2 004cc298

// @gow1 003e8bd8 @gow2 00452ea8  a source-list word from the SPU block, or -1 when the voice has no sources
u32 voice_source_word(u32 voice) {
    if (u32(g_voices[voice].source_count) != 0) return g_voice_spu[voice]._34;
    return 0xffffffffu;
}

// @gow1 003e8c24 @gow2 00452ef4  sources[i] of a voice (0 when the voice has no sources)
u32 voice_source_at(u32 voice, s32 i) {
    if (s32(g_voices[voice].source_count) == 0) return 0;
    return u32(uintptr_t(g_voices[voice].sources.get()[i].get()));
}

// @gow1 003e8c80 @gow2 00452f50  unused filter slot on this synth (the PS3 build has nothing behind it)
s32 voice_set_filter_unused(u32 /*voice*/, s32 /*type*/, f32 /*a*/, f32 /*b*/, f32 /*c*/) { return 0; }

// Bytes played into the sample (or the raw SPU offset for PCM). `position` gets the current read
// pointer when the voice is still inside its sample range; otherwise the sample start.
// @gow1 003e8c88 @gow2 00452f58
s32 voice_position(u32 voice, s32* offset, u32* position) {
    if (voice > 0xbf) return -1;
    voice_lock(s32(voice), 1);
    VoiceState& v = g_voices[voice];
    if (u32(v.key) > 2) {
        voice_unlock(s32(voice));
        return -1;
    }
    VoiceSpu& spu = g_voice_spu[voice];
    if (s32(spu.sounding) != 0) {
        const u32 pos = spu.position;
        const u32 start = v.start;
        if (start <= pos && pos < start + u32(v.size)) {
            if (offset) {
                if (u32(v.key) == 0) {
                    *offset = s32(pos - start);
                } else {
                    *offset = s32(spu.offset);
                }
            }
            if (position) *position = pos;
            voice_unlock(s32(voice));
            return 0;
        }
    }
    if (offset) *offset = 0;
    if (position) {
        *position = v.start;
        voice_unlock(s32(voice));
        return 0;
    }
    voice_unlock(s32(voice));
    return 0;
}

// @gow1 003e8e98 @gow2 00453168
s32 voice_set_fx_gains(u32 voice, const be<f32>* gains, s32 count) {
    voice_lock(s32(voice), 1);
    if (count > 0) {
        s32 n = count > 8 ? 8 : count;
        for (s32 i = 0; i < n; i++) g_voices[voice].fx_gain[i] = gains[i];
    }
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e8f54 @gow2 00453224
s32 voice_set_dry_gains(u32 voice, const be<f32>* gains, s32 count) {
    voice_lock(s32(voice), 1);
    if (count > 0) {
        for (s32 i = 0; i < count; i++) {
            g_voices[voice].dry_gain[u32(g_dry_gain_map[i])] = gains[i];
        }
    }
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e9004 @gow2 004532d4
s32 voice_set_pitch(u32 voice, f32 pitch) {
    voice_lock(s32(voice), 1);
    f32 p = pitch;
    if (p > 4.0f) p = 4.0f;
    if (p < 0.0f) p = 0.0f;
    g_voices[voice].pitch = p;
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e908c @gow2 0045335c  attach a source pointer table and clear the sample fields
s32 voice_set_sources(u32 voice, bep<u8>* sources) {
    voice_lock(s32(voice), 1);
    VoiceState& v = g_voices[voice];
    v.size = 0;
    v.sources = sources;
    v._30 = 0;
    v.length = 0;
    v.loop_sample = 0;
    v.length2 = 0;
    v.start = 0;
    v.loop = 0;
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e911c @gow2 004533ec  write word +0xc of sources[i]
s32 voice_set_source_word(u32 voice, s32 i, u32 value) {
    voice_lock(s32(voice), 1);
    *reinterpret_cast<be<u32>*>(g_voices[voice].sources.get()[i].get() + 0xc) = value;
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e91b4 @gow2 00453484
s32 voice_set_source(u32 voice, s32 i, u8* source) {
    voice_lock(s32(voice), 1);
    g_voices[voice].sources.get()[i] = source;
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e9248 @gow2 00453518  drop the source table (and free it when alloc_mode == 1)
s32 voice_clear_sources(u32 voice) {
    voice_lock(s32(voice), 1);
    VoiceState& v = g_voices[voice];
    if (s32(v.alloc_mode) == 1) {
        auto* snap = reinterpret_cast<VoiceState*>(&g_snapshots[0][voice * 0x200]);
        g_state.free(snap->sources.get());
    }
    v._30 = -1;
    v.sources = nullptr;
    v.source_count = 0;
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e9344 @gow2 00453614  arm a voice with a sample (format 0..2); clears any source table
s32 voice_start_sample(u32 voice, u32 format, u32 length, s32 loop_sample, u32 length2, u32 start,
                       u32 size, u32 loop) {
    voice_lock(s32(voice), 1);
    VoiceState& v = g_voices[voice];
    v.key = format;
    if (format < 3) {
        v.length = length;
        v.loop_sample = loop_sample;
        v.length2 = length2;
        v.start = start;
        v.loop = loop;
        v.size = size;
    }
    v.sources = nullptr;
    v._30 = -1;
    v.source_count = 0;
    voice_unlock(s32(voice));
    return 1;
}

// Soft key-off: clear the keyed bit, set bit 1 for the synth program.
// @gow1 003e949c @gow2 0045376c
void voice_key_off_soft(u32 voice) {
    voice_lock(s32(voice), 1);
    g_voices[voice].flags = (u32(g_voices[voice].flags) | 2u) & ~1u;
    voice_unlock(s32(voice));
}

// @gow1 003e9430 @gow2 00453700  a voice's key-off: the keyed bits cleared, bit 2 set for the synth program
void voice_key_off(s32 voice) {
    voice_lock(voice, 1);
    g_voices[voice].flags = (u32(g_voices[voice].flags) & ~3u) | 4;
    voice_unlock(voice);
}

// Key on: set bit 0, clear the soft key-off bit 1 (the PS3's rotate-and-mask drops 2, not 4; a voice keyed
// off then on before the mixer saw it would otherwise go straight to its release), mark the voice sounding.
// @gow1 003e9508 @gow2 004537d8
void voice_key_on(u32 voice) {
    voice_lock(s32(voice), 1);
    g_sounding[voice] = 1;
    g_voices[voice].flags = (u32(g_voices[voice].flags) | 1u) & ~2u;
    voice_unlock(s32(voice));
}

// @gow1 003e8c70 @gow2 00452f40  nonzero while a voice sounds (as the mixer last saw it). The index is signed: a stream
// without voices asks for -1, which reads the byte before the table (0x9234ff, zero in .bss) - 0 here.
u8 voice_sounding(u32 voice) {
    const s32 v = s32(voice);
    if (v < 0 || v >= s32(sizeof g_sounding)) return 0;
    return g_sounding[v];
}

// @gow1 003e9624 @gow2 004538f4
s32 voice_set_master_gains(u32 voice, f32 a, f32 b) {
    voice_lock(s32(voice), 1);
    set_filter(&g_voices[voice].master, a, b, 0.0f, 9);
    voice_unlock(s32(voice));
    return 0;
}

// @gow1 003e96bc @gow2 0045398c
s32 voice_set_master_filter(u32 voice, s32 type, f32 a, f32 b, f32 c) {
    voice_lock(s32(voice), 1);
    set_filter(&g_voices[voice].master, a, b, c, type);
    voice_unlock(s32(voice));
    return 0;
}

// @gow1 003e976c @gow2 00453a3c
s32 voice_set_band_filter(u32 voice, s32 band, s32 type, f32 a, f32 b, f32 c) {
    voice_lock(s32(voice), 1);
    set_filter(&g_voices[voice].band[band], a, b, c, type);
    voice_unlock(s32(voice));
    return 0;
}

// @gow1 003e9f08 @gow2 004541d8  nonzero while the mixer still has queued work
u8 voice_mixer_busy() { return mixer_busy(); }

namespace {

#include "_adsr_tables.inc"

constexpr f32 kAdsrRateScale = 0.001f;     // 0x3a83126f
constexpr f32 kAdsrLevelScale = 0.0625f;   // 0x3d800000 (1/16)
constexpr f32 kAdsrExpCurve = -5.0f;       // 0xc0a00000

struct EnvStage {
    be<f32> level;   // 0x00
    be<f32> curve;   // 0x04
    be<f32> rate;    // 0x08
    be<s32> mode;    // 0x0c
};
static_assert(sizeof(EnvStage) == 0x10);

EnvStage* env_at(u8* base, u32 off) { return reinterpret_cast<EnvStage*>(base + off); }

// @gow1 003eca58 @gow2 00456d28
void init_gain(void* gain, s32 mode, f32 a, f32 b) {
    auto* g = static_cast<be<u32>*>(gain);
    auto* gf = reinterpret_cast<be<f32>*>(gain);
    gf[11] = 1.5f;                         // +0x2c
    g[0] = u32(mode);                      // +0x00
    gf[1] = a;                             // +0x04
    gf[2] = b;                             // +0x08
    gf[4] = std::bit_cast<f32>(0x3f245a1du);   // +0x10
    gf[5] = std::bit_cast<f32>(0xbf245a1du);   // +0x14
    gf[6] = 1.0f;                          // +0x18
    gf[7] = -1.0f;                         // +0x1c
    gf[8] = std::bit_cast<f32>(0x3fa5e82du);   // +0x20
    gf[10] = std::bit_cast<f32>(0xbfa5e82du);  // +0x28
    gf[9] = 1.5f;                          // +0x24
}

// @gow1 003ecaa4 @gow2 00456d74
void set_gain_coeffs(void* gain, s32 mode, f32 a, f32 b, f32 c0, f32 c1, f32 c2, f32 c3, f32 c4, f32 c5,
                     f32 c6, f32 c7) {
    auto* g = static_cast<be<u32>*>(gain);
    auto* gf = reinterpret_cast<be<f32>*>(gain);
    gf[11] = c7;
    g[0] = u32(mode);
    gf[1] = a;
    gf[2] = b;
    gf[4] = c0;
    gf[5] = c1;
    gf[6] = c2;
    gf[7] = c3;
    gf[8] = c4;
    gf[9] = c5;
    gf[10] = c6;
}

// @gow1 003ec72c @gow2 004569fc  write one 0x10-byte envelope stage (level, curve, rate, mode-as-word)
void set_env_stage(u8* envelope, s32 index, f32 level, f32 rate, f32 curve, u32 mode) {
    EnvStage* s = env_at(envelope, u32(index) * 0x10);
    s->mode = s32(mode);
    s->level = level;
    s->rate = rate;
    s->curve = curve;
}

// @gow1 003ec7e0 @gow2 00456ab0  fill a voice's ADSR envelope block from the classic SCREAM rate tables
void set_adsr_block(s32 attack, s32 decay, s32 sustain_level, s32 sustain_rate, s32 release, u32 flags,
                    u8* env) {
    std::memset(env, 0, 0x80);
    *reinterpret_cast<be<s32>*>(env + 0xc) = 2;

    EnvStage* attack_s = env_at(env, 0x20);
    attack_s->mode = sustain_level > 0xe ? 6 : 5;
    attack_s->level = 1.0f;
    if (flags & 1) {
        attack_s->curve = kAdsrExpCurve;
        attack_s->rate = g_adsr_exp_attack[attack] * kAdsrRateScale;
    } else {
        attack_s->curve = 0.0f;
        attack_s->rate = g_adsr_lin_attack[attack] * kAdsrRateScale;
    }

    const f32 sus = f32(sustain_level + 1) * kAdsrLevelScale;
    EnvStage* decay_s = env_at(env, 0x50);
    decay_s->mode = 6;
    if (sustain_level > 0xe) {
        decay_s->rate = 0.0f;
        decay_s->level = 1.0f;
    } else {
        decay_s->curve = kAdsrExpCurve;
        decay_s->rate = g_adsr_decay[decay] * kAdsrRateScale;
        decay_s->level = sus;
    }

    EnvStage* sustain_s = env_at(env, 0x60);
    sustain_s->level = sus;
    sustain_s->mode = 6;
    sustain_s->curve = 0.0f;
    if (sustain_rate == 0x7f) {
        sustain_s->rate = 1.0f;
    } else {
        const u32 smode = (flags >> 1) & 3;
        if (smode == 1) {
            sustain_s->level = 0.0f;
            sustain_s->rate = g_adsr_exp_release[sustain_rate] * kAdsrRateScale;
        } else if (smode == 0) {
            sustain_s->level = 0.0f;
            sustain_s->rate = g_adsr_lin_sustain[sustain_rate] * kAdsrRateScale;
        } else if (smode == 2) {
            sustain_s->level = 1.0f;
            sustain_s->rate = g_adsr_exp_attack[sustain_rate] * kAdsrRateScale;
        } else if (smode == 3) {
            sustain_s->level = 1.0f;
            sustain_s->rate = g_adsr_lin_attack[sustain_rate] * kAdsrRateScale;
        }
    }

    EnvStage* release_s = env_at(env, 0x70);
    release_s->level = 0.0f;
    release_s->mode = 8;
    // release index is spaced 0x10 bytes in the sustain/release tables
    if (flags & 8) {
        release_s->curve = kAdsrExpCurve;
        release_s->rate = g_adsr_exp_release[release * 4] * kAdsrRateScale;
    } else {
        release_s->curve = 0.0f;
        release_s->rate = g_adsr_lin_sustain[release * 4] * kAdsrRateScale;
    }
}

}  // namespace

// @gow1 003e9584 @gow2 00453854
s32 voice_set_gain(u32 voice, f32 a, f32 b, s32 mode) {
    voice_lock(s32(voice), 1);
    init_gain(&g_voices[voice].gain_mode, mode, a, b);
    voice_unlock(s32(voice));
    return 0;
}

// @gow1 003e9830 @gow2 00453b00
s32 voice_set_placement(u32 voice, f32 level_a, f32 level_b, f32 angle, f32 spread, s32 mode, s32 extra) {
    voice_lock(s32(voice), 1);
    set_placement(reinterpret_cast<EffectPlacement*>(g_voices[voice].dry_gain), level_a, level_b, angle, spread,
                  mode, extra);
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e9900 @gow2 00453bd0
s32 voice_set_envelope_stage(u32 voice, s32 index, f32 level, f32 rate, f32 curve, u32 mode) {
    voice_lock(s32(voice), 1);
    set_env_stage(g_voices[voice].envelope, index, level, rate, curve, mode);
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003e99c0 @gow2 00453c90
s32 voice_set_adsr(u32 voice, s32 attack, s32 decay, s32 sustain_level, s32 sustain_rate, s32 release,
                   u32 flags) {
    voice_lock(s32(voice), 1);
    set_adsr_block(attack, decay, sustain_level, sustain_rate, release, flags, g_voices[voice].envelope);
    voice_unlock(s32(voice));
    return 1;
}

// @gow1 003ecc6c @gow2 00456f3c
s32 voice_param_stub() { return 0; }

// Attach a source table to a voice and give every block snapshot its own count×0x10 scratch (either
// `scratch` or a fresh alloc of count×0x80). Live `sources` is the pointer table; snapshots get the
// scratch slices. alloc_mode is 1 when this function allocated.
// @gow1 003e9a90 @gow2 00453d60
s32 voice_alloc_sources(u32 voice, bep<u8>* sources, u32 count, u8* scratch) {
    VoiceState& v = g_voices[voice];
    const u32 bytes = count << 7;   // 8 snapshots × count × 0x10
    if (scratch == nullptr) {
        v.alloc_mode = 1;
        scratch = static_cast<u8*>(g_state.alloc(bytes));
    } else {
        v.alloc_mode = 0;
    }
    std::memset(scratch, 0, bytes);
    voice_lock(s32(voice), 1);
    u8* slice = scratch;
    const u32 step = count * 0x10;
    for (u32 b = 0; b < 8; ++b, slice += step) {
        auto* snap = reinterpret_cast<VoiceState*>(&g_snapshots[b][voice * 0x200]);
        snap->sources = reinterpret_cast<bep<u8>*>(slice);
        snap->_30 = -1;
        snap->source_count = 0;
    }
    v.sources = sources;
    v.source_count = count;
    v._30 = -1;
    voice_unlock(s32(voice));
    return 1;
}

// Pack a key-list of voices into synth-job batches of 8 for `block`, starting at batch `first`.
// Returns the batch index after the last one written. Pads a partial batch by repeating the last voice.
// @gow1 003eab68 @gow2 00454e38
u32 pack_voice_jobs(void* key_list_node, u32 block, u32 first) {
    auto* node = static_cast<VoiceNode*>(key_list_node);
    u32 batch = first;
    if (node == nullptr) return batch;
    s32 slot = 0;
    SynthJobBatch* b = &g_synth_jobs[block][batch];
    while (node != nullptr) {
        const u32 voice = node->voice;
        b->snap[slot].p = reinterpret_cast<u8*>(&g_snapshots[block][voice * 0x200]);
        job_spu(*b, slot) = reinterpret_cast<u8*>(&g_voice_spu[voice]);
        slot += 1;
        node = node->next;
        if (slot == 8) {
            b->count = 8;
            batch += 1;
            slot = 0;
            b = &g_synth_jobs[block][batch];
        }
    }
    if (slot != 0) {
        if (slot < 8) {
            const s32 last = slot - 1;
            for (s32 i = slot; i < 8; ++i) {
                b->snap[i].p = b->snap[last].p;
                job_spu(*b, i) = job_spu(*b, last);
            }
        }
        b->count = slot;
        batch += 1;
    }
    return batch;
}

// @gow1 003ead2c @gow2 00454ffc
u32 mixer_queued_blocks() { return g_block_count; }

// Copy `count` envelope stages from `stages` into `envelope` (each 0x10 bytes: level, curve, rate, mode).
// @gow1 003ec74c @gow2 00456a1c
void set_env_stages(u8* envelope, const void* stages, s32 count) {
    const auto* s = static_cast<const EnvStage*>(stages);
    for (s32 i = 0; i < count; ++i) {
        set_env_stage(envelope, i, s[i].level, s[i].rate, s[i].curve, u32(s32(s[i].mode)));
    }
}

}  // namespace gowc::snd::nsynth
