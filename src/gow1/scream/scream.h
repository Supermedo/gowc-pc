// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM, Sony's sound engine (the "989 Sound"
// library, "SCREAM PS3 v5.5.2, built Jun 24 2008"), core part (0x3d1e40..0x3e8000).
//
// Shared definitions of the SCREAM core: handles and handlers, sound banks (blocks), sounds, grains,
// voices, the registered handler types and plugins, and every global the core keeps.
//
// The voice synthesizer underneath ("next-synth", 0x3e8000.., cellAudio ports and the tick thread) and the
// stream player (snd_stream, 0x3f2000..) are separate libraries; they are called through fn_ placeholders.
//
// Handles: a u32 with bit 31 = handler active, bits 24..28 = handler type (HandlerKind), bits 16..23 = slot
// index in the type's handler pool, bits 0..15 = serial number (bumped on every reuse).
//
// Memory comes from the two callbacks the game registers with snd_RegisterMainMemAllocator.
#pragma once
#include <cstdarg>
#include <utility>

#include "gowc/types.h"

namespace gowc::snd {

// Big-endian 32-bit function pointer field. On the PS3 it held the address of an OPD descriptor; the
// port's code lives below 4 GB too, so the field holds the native function address.
template <class F>
struct fnp {
    be<u32> addr;
    fnp() = default;
    fnp(std::nullptr_t) : addr(0) {}
    fnp(F* f) : addr(to_addr(f)) {}
    fnp& operator=(F* f) { addr = to_addr(f); return *this; }
    F* get() const { return reinterpret_cast<F*>(static_cast<std::uintptr_t>(u32(addr))); }
    explicit operator bool() const { return u32(addr) != 0; }
    template <class... A>
    decltype(auto) operator()(A&&... a) const { return get()(std::forward<A>(a)...); }
    static u32 to_addr(F* f) {
        auto v = reinterpret_cast<std::uintptr_t>(f);
        if (v >> 32) fatal_pointer_above_4g(reinterpret_cast<const void*>(v));
        return static_cast<u32>(v);
    }
};
static_assert(sizeof(fnp<void()>) == 4);

// ---------------------------------------------------------------------------------------------------------
// Handles and handlers

// handler type numbers (bits 24..28 of a handle); names from the table at 0x53260c
enum HandlerKind : u32 {
    kHandlerBasic = 0,          // "HANDLER_TYPE_BASIC"
    kHandlerMidi = 1,           // "HANDLER_TYPE_MIDI"
    kHandlerAme = 2,            // "HANDLER_TYPE_AME"
    kHandlerAmeSubStream = 3,   // "HANDLER_TYPE_AME_SUB_STREAM"
    kHandlerVagStream = 4,      // "HANDLER_TYPE_VAG_STREAM" (snd_stream)
    kHandlerBlock = 5,          // "HANDLER_TYPE_BLOCK": a sound of an SFX block (SoundHandler)
};
constexpr u32 kHandleActive = 0x80000000u;
inline u32 handle_kind(u32 handle) { return (handle >> 24) & 0x1f; }
inline u32 handle_slot(u32 handle) { return (handle >> 16) & 0xff; }

// 192 voices; a handler owns a set of them as a bit set (6 words, voice v = bit v&31 of word v>>5)
constexpr int kNumVoices = 0xc0;
struct VoiceFlags {
    be<u32> bits[6];
};
GOWC_SIZE(VoiceFlags, 0x18);

struct Effect;
struct SFX;
struct SFXBlock;
struct Handler;

// An effect attached to a handler (pool of 64 at 0x92a0b0)
struct Effect {
    be<u32> flags;          // 0x00 bit 0 = in use; other bits say what kind of effect it is
    be<s32> _04;            // 0x04 auto-pan: ticks left until the next step
    be<s32> _08;            // 0x08 auto-pan: 1 = step every _1c ticks
    bep<Effect> next;       // 0x0c next effect of the same handler
    fnp<s32(Effect*, Handler*)> callback;   // 0x10 run every tick (auto-pan: auto_pan_effect)
    be<s32> _14;            // 0x14
    be<s32> _18;            // 0x18 auto-pan: step (degrees, or 1/32 degree when |step| > 1)
    be<s32> _1c;            // 0x1c auto-pan: ticks between steps
    be<s32> _20;            // 0x20 auto-pan: target pan
};
GOWC_SIZE(Effect, 0x24);

// Common head of every handler (sounds, MIDI, AME, streams, ...). Initialized by 0x3db670.
struct Handler {
    be<u32> handle;           // 0x00 see the top of the file
    be<u32> data;             // 0x04 the SFX for a sound handler (SoundHandler::sound), type-specific otherwise
    bep<Effect> effects;      // 0x08
    be<s16> sound_vol;        // 0x0c the SFX's own volume (0..127), or what a parent sound passed to a child
    be<s16> _0e;              // 0x0e 0x400 at start
    be<s16> _10;              // 0x10
    be<s16> sound_pan;        // 0x12 the SFX's own pan, or what a parent sound passed to a child
    be<s16> _14;              // 0x14
    be<s16> vol;              // 0x16 current volume (0..0x400; PlayParams mask 0x08)
    be<s16> _18;              // 0x18 PlayParams mask 0x100, 0x400 by default
    be<s16> _1a;              // 0x1a PlayParams mask 0x200
    be<s16> pan;              // 0x1c current pan (degrees; PlayParams mask 0x10; <= -20000: special)
    be<s16> _1e;              // 0x1e PlayParams mask 0x40
    be<s16> pitch_mod;        // 0x20 current pitch modifier (PlayParams mask 0x02) = pm_base + pm_mod
    u8 flags;                 // 0x22 bit 2 = stopping, 0x10 = played a tone, 0x20 = stop requested
    s8 vol_group;             // 0x23
    VoiceFlags voices;        // 0x24 voices this handler plays on
    be<u32> flags_3d;         // 0x3c which of vec[0..3] (bits 1, 2, 4, 8) and range (0x10) are set
    struct Vec3Param {
        be<u32> mode;
        be<f32> x, y, z;
    } vec[4];                 // 0x40 PlayParams masks 0x2000, 0x4000, 0x8000, 0x10000
    be<f32> range[2];         // 0x80 PlayParams mask 0x20000
    be<u32> range_mode;       // 0x88
    be<u32> _8c;              // 0x8c PlayParams mask 0x80 (0 otherwise)
    be<f32> _90[3];           // 0x90
    be<f32> fx_send;          // 0x9c effect-bus send level (voice flag 1)
    be<f32> fx_gains[8];      // 0xa0 per-output-channel gains of the effect send
    be<f32> vol_scale;        // 0xc0 1.0 unless the play parameters give one
    bep<Handler> prev_active; // 0xc4 active handler list (g_active_head / g_active_tail)
    bep<Handler> next_active; // 0xc8
    bep<Handler> parent;      // 0xcc
    bep<Handler> first_child; // 0xd0
    bep<Handler> next_sibling;// 0xd4
};
GOWC_SIZE(Handler, 0xd8);

// one of the four LFOs of a sound handler
struct LFOTracker {
    be<s16> _00;              // 0x00 wave: index into g_lfo_wave_funcs (0 off, 1 cosine, 2 square, 3 triangle, 4 saw, 5 random)
    u8 _02;                   // 0x02 what it modulates (lfo_update): 1 volume, 2 pan, 3 pitch mod, 4 pitch bend,
                              //      5 rate of LFO _03, 6 depth of LFO _03
    u8 _03;                   // 0x03 the LFO targets 5 and 6 modulate (index into SoundHandler::lfo)
    u8 _04;                   // 0x04 bit 0 = inverted output, bit 1 = random start phase
    u8 _05;                   // 0x05 bit 0 = in the running list g_lfo_list
    be<u16> _06;              // 0x06 LFO grain data u16 +6
    be<u32> _08;              // 0x08 LFO grain data u16 +6 (the depth before LFO target 6 modulates _06)
    be<u32> _0c;              // 0x0c phase << 16 (LFO grain: data u16 +0xa, random when _04 & 2); one cycle = 0x800 << 16
    be<u32> _10;              // 0x10 LFO grain data u32 +0xc: phase step per tick (LFO target 5 modulates it)
    be<u32> _14;              // 0x14 LFO grain data u32 +0xc: the step before modulation
    be<u32> _18;              // 0x18 LFO grain: 0, data u16 +4 for wave 2 (square: duty phase; random: current value)
    be<u32> _1c;              // 0x1c random wave: 1 = the value of the first half cycle is set
    be<s32> range;            // 0x20 output scale for the target (lfo_calc_range)
    be<u32> _24;              // 0x24 cleared by lfo_calc_range
    be<u32> owner;            // 0x28 handle of the handler when the LFO started
    bep<Handler> handler;     // 0x2c the sound handler it belongs to (a SoundHandler)
    bep<LFOTracker> next;     // 0x30 next running LFO (g_lfo_list)
};
GOWC_SIZE(LFOTracker, 0x34);

// A playing sound of an SFX block (handler type kHandlerBlock); pool of 256 at 0x92a9b0
struct SoundHandler : Handler {
    u8 note;                  // 0xd8 60 at start (0x3e0d80 sets note/fine from one value: v / 128, v % 128)
    u8 fine;                  // 0xd9
    be<s16> pitch_bend;       // 0xda current pitch bend (PlayParams mask 0x04) = pb_base + pb_mod
    // (modulation, base value) pairs; the current values in Handler are base + modulation
    be<s16> vol_mod;          // 0xdc added to sound_vol by the tone grain
    be<s16> vol_base;         // 0xde
    be<s16> mod_18;           // 0xe0
    be<s16> base_18;          // 0xe2
    be<s16> mod_1a;           // 0xe4
    be<s16> base_1a;          // 0xe6
    be<s16> pan_mod;          // 0xe8
    be<s16> pan_base;         // 0xea
    be<s16> mod_1e;           // 0xec
    be<s16> base_1e;          // 0xee
    be<s16> pb_mod;           // 0xf0
    be<s16> pb_base;          // 0xf2
    be<s16> pm_mod;           // 0xf4
    be<s16> pm_base;          // 0xf6
    be<s16> countdown;        // 0xf8 ticks until the next grain runs
    be<s16> next_grain;       // 0xfa index of the next grain to run (-1 = done)
    s8 regs[4];               // 0xfc local registers of the grain script (signed bytes)
    u8 cycle_active;          // 0x100 a Play Cycle grain is running one block of its cycle
    u8 _101;                  // 0x101
    be<s16> cycle_left;       // 0x102 grains left in the current block (do_grain counts it down)
    be<s16> cycle_skip;       // 0x104 grains skipped when the block is done (the later blocks)
    u8 _unk_106[2];           // 0x106
    bep<SFXBlock> block;      // 0x108
    LFOTracker lfo[4];        // 0x10c
    be<s32> start_tick;       // 0x1dc
    bep<SFX> sfx;             // 0x1e0 the sound (same as Handler::data)
};
GOWC_SIZE(SoundHandler, 0x1e4);

// A registered handler type (stream, MIDI, ... register theirs; table g_handler_types)
struct HandlerType {
    be<u32> id;               // 0x00
    be<u32> num_kinds;        // 0x04 how many of kinds[] are used
    be<u32> kinds[8];         // 0x08 handler kinds (indexes into g_handler_types) this type serves
    fnp<void()> init;         // 0x28 called by init_handler_types
    fnp<Handler*(u32 handle)> lookup;   // 0x2c handle -> handler
    // the sound API (sound_api.cpp) forwards to these for handles/blocks of this type; all optional
    fnp<s32(SFXBlock* b, s32 index)> is_looper;                       // 0x30
    fnp<u32(SFXBlock* b, s32 index, s32 vol, s32 pan, s16 pm, s16 pb)> play;   // 0x34 returns a handle
    fnp<void(u32 handle, s32 vol, s32 pan, s32 x)> set_vol_pan;       // 0x38
    fnp<void(u32 handle, s32 note)> set_note;                         // 0x3c
    fnp<void(u32 handle, s16 pb)> set_pitch_bend;                     // 0x40
    fnp<void(u32 handle, s16 pm)> set_pitch_mod;                      // 0x44
    fnp<s8(u32 handle, s32 reg)> get_reg;                             // 0x48
    fnp<void(u32 handle, s32 reg, s8 value)> set_reg;                 // 0x4c
    fnp<void(u32 handle, const be<s32>* regs)> set_regs;                 // 0x50 four registers
    fnp<s32(Handler* h)> update;        // 0x54 every tick (update_handlers); nonzero: stop the handler
    fnp<void(Handler*, s32)> stop;      // 0x58
    fnp<void(Handler* h)> volume_changed;   // 0x5c a volume group the handler is in changed (refresh_group_volumes)
    fnp<void(Handler* h, s32 paused)> pause;   // 0x60 pause_handler (1) / continue_handler (0)
    fnp<void(u32 handle, const be<u32>* p)> set_params_14;            // 0x64 PlayParams::_14 (mask 0x80)
    fnp<void(u32 handle, const be<f32>* fx)> set_fx;                  // 0x68 PlayParams::fx_send.. (0x24)
    fnp<void(u32 handle, s32 vol, s32 pan, s32 x)> set_vol_pan_x;     // 0x6c
    fnp<void(u32 handle, s16 a, s16 b)> set_18_1a;                    // 0x70 Handler::_18/_1a
    fnp<void(u32 handle, const Handler::Vec3Param* v, u32 mask)> set_vec;   // 0x74 masks 0x2000..0x10000
    fnp<void(u32 handle, const be<u32>* range)> set_range;            // 0x78 f32 range[2], u32 mode
    be<u32> _7c;              // 0x7c version word
};
GOWC_SIZE(HandlerType, 0x80);

// Parameters of a sound start or change (play_sound_params, set_sound_params); `mask` says which are set.
struct PlayParams {
    be<s32> vol;              // 0x00 mask 0x08
    be<s32> pan;              // 0x04 mask 0x10; mask 0x20: auto-pan to it
    be<s16> pitch_mod;        // 0x08 mask 0x02
    be<s16> pitch_bend;       // 0x0a mask 0x04
    s8 regs[4];               // 0x0c mask 0x01 the sound's grain registers
    be<u32> mask;             // 0x10
    be<u32> _14[4];           // 0x14 mask 0x80 (Handler::_8c)
    be<f32> fx_send;          // 0x24 mask 0x800 (-2.0 = leave)
    be<f32> fx_gains[8];      // 0x28 mask 0x1000
    be<f32> vol_scale;        // 0x48 mask 0x400
    u8 _unk_4c[4];            // 0x4c
    be<s32> _50;              // 0x50 mask 0x40 (Handler::_1e)
    be<s16> _54;              // 0x54 mask 0x100 (Handler::_18)
    be<s16> _56;              // 0x56 mask 0x200 (Handler::_1a)
    Handler::Vec3Param vec[4];   // 0x58 masks 0x2000, 0x4000, 0x8000, 0x10000
    be<f32> range[2];         // 0x98 mask 0x20000
    be<u32> range_mode;       // 0xa0
    union {
        bep<SFXBlock> block;  // 0xa4 mask 0x20000000
        char bank_name[8];    // 0xa4 otherwise (empty: search every block)
    };
    union {
        be<s16> index;        // 0xac mask 0x40000000
        char sound_name[16];  // 0xac otherwise
    };
};
GOWC_SIZE(PlayParams, 0xbc);

// ---------------------------------------------------------------------------------------------------------
// Sound banks

// One grain (instruction) of a sound's script: opcode byte, three argument bytes, delay. Grains with more
// parameters use the 24 argument bits as a byte offset into the block's grain data (SFXBlock +0x34),
// see grain_data(). The script grains read the argument bytes signed; Play Cycle keeps its counter in
// arg[2] (the bank data is written).
struct Grain {
    u8 type;                  // 0x00 GrainType (index into g_grain_handlers, 0..50)
    u8 arg[3];                // 0x01
    be<s32> delay;            // 0x04 ticks to wait after this grain
};
GOWC_SIZE(Grain, 8);
inline u32 grain_data_offset(const Grain* g) { return u32(g->arg[0]) << 16 | u32(g->arg[1]) << 8 | g->arg[2]; }

// grain types (Grain::type), names from the debug strings
enum GrainType : u8 {
    kGrainNull = 0, kGrainTone = 1, kGrainXrefId = 2, kGrainXrefNum = 3, kGrainLfo = 4,
    kGrainStartChildSound = 5, kGrainStopChildSound = 6, kGrainPlugin = 7, kGrainBranch = 8,
    kGrainTone2 = 9, kGrainDucker = 10, kGrainReverb = 11,
    kGrainControlNull = 20, kGrainLoopStart = 21, kGrainLoopEnd = 22, kGrainLoopContinue = 23,
    kGrainStopSound = 24, kGrainRandomPlay = 25, kGrainRandomDelay = 26, kGrainRandomPitchbend = 27,
    kGrainSetPitchbend = 28, kGrainAddPitchbend = 29, kGrainSetRegister = 30, kGrainSetRegisterRandom = 31,
    kGrainIncRegister = 32, kGrainDecRegister = 33, kGrainTestRegister = 34, kGrainMarker = 35,
    kGrainGotoMarker = 36, kGrainGotoRandomMarker = 37, kGrainWaitForVoices = 38, kGrainPlayCycle = 39,
    kGrainAddRegister = 40, kGrainKeyOffVoices = 41, kGrainSilenceVoices = 42, kGrainOnStopMarker = 43,
    kGrainCopyRegister = 44, kGrainStream = 45, kGrainGotoRandomMarkerEx = 46, kGrainDelay = 47,
    kGrainRandomPlayEx = 48, kGrainStreamMultiTrackVolumes = 49, kGrainStreamMultiTrackVolumesEx = 50,
};

// A sound of an SFX block
struct SFX {
    s8 vol;                   // 0x00
    s8 vol_group;             // 0x01
    be<s16> pan;              // 0x02
    s8 num_grains;            // 0x04 (read unsigned by the grain loop)
    s8 instance_limit;        // 0x05
    be<u16> flags;            // 0x06 bit 0, bit 1 = ..., 0x4000 = has been played
    bep<Grain> grains;        // 0x08 first grain
};
GOWC_SIZE(SFX, 0xc);

// name table entry of a block with names (flags & 0x100)
struct SoundName {
    char name[16];            // 0x00
    be<s16> index;            // 0x10 sound index in the block
    be<s16> _12;              // 0x12
};
GOWC_SIZE(SoundName, 0x14);

struct BlockNames {
    char name[8];             // 0x00 the block's name
    bep<SoundName> sounds;    // 0x08 hashed name table
    bep<u8> vag_names;        // 0x0c sample name table
    bep<u8> vag_imports;      // 0x10
    bep<u8> vag_exports;      // 0x14
    be<s16> hash_start[32];   // 0x18 first entry of each hash chain
};

constexpr u32 kBlockSBlk = 0x6b6c4253;   // 'SBlk' as the (little-endian) exporter wrote it
constexpr u32 kBlockSBv2 = 0x32764253;   // 'SBv2' (a SoundBank: MIDI programs and sounds)
// SFXBlock::flags / SoundBank::flags
constexpr u32 kBlockRelocated = 0x1;     // offsets turned into pointers (relocate_bank)
constexpr u32 kBlockResolved = 0x2;      // MIDI references looked up (resolve_banks)
constexpr u32 kBlockHasMidi = 0x8;       // the file's third chunk held MIDI data (loaded with it)
constexpr u32 kBlockUserMemory = 0x20;   // loaded in the caller's memory: not freed on unload
constexpr u32 kBlockHasNames = 0x100;    // SFXBlock::names
constexpr u32 kBlockHasUserData = 0x200; // SFXBlock::user_data

// An SFX block (a loaded .bnk). Fields are relocated to pointers when the bank is loaded.
struct SFXBlock {
    be<u32> data_id;          // 0x00 kBlockSBlk
    be<s16> version;          // 0x04
    u8 _06;                   // 0x06
    s8 _07;                   // 0x07
    be<u32> flags;            // 0x08 0x100 = has names (names)
    be<u32> bank_id;          // 0x0c printed as four characters
    s8 block_num;             // 0x10
    u8 _11;                   // 0x11
    be<s16> header_offset;    // 0x12 bytes from the start of the loaded file (that memory is freed on unload)
    be<s16> _14;              // 0x14 (SoundBank: number of sounds)
    be<s16> num_sounds;       // 0x16
    be<s16> num_grains;       // 0x18
    be<s16> num_vags;         // 0x1a
    bep<SFX> sounds;          // 0x1c num_sounds entries
    be<u32> _20;              // 0x20 the grains, num_grains entries (SoundBank: the programs)
    be<u32> vag_data;         // 0x24 sample data (set by the loader; the tones' Tone::vag are relocated by it)
    be<u32> vag_size;         // 0x28
    be<u32> sram_size;        // 0x2c
    bep<SFXBlock> next;       // 0x30 next block of g_blocks / g_blocks2
    bep<u8> grain_data;       // 0x34 parameter blocks of the grains with more arguments (see grain_data())
    bep<BlockNames> names;    // 0x38 valid if flags & 0x100
    be<u32> user_data;        // 0x3c 16 bytes of user data per sound (get_sound_user_data)
};
GOWC_OFFSET(SFXBlock, next, 0x30);
GOWC_OFFSET(SFXBlock, names, 0x38);

struct SoundBank;
struct MidiBlock;
struct Tone;

// A sound of a SoundBank (a MIDI/AME sequence, types 4 and 5, or another kind)
struct BankSound {
    be<s32> type;             // 0x00 4 = MIDI, 5 = AME
    bep<SoundBank> bank;      // 0x04 set by resolve_banks
    u8 _unk_08[4];            // 0x08
    be<u32> midi_id;          // 0x0c MidiBlock::id of the sequence
    u8 _unk_10[8];            // 0x10
    bep<MidiBlock> midi;      // 0x18 set by resolve_banks
};
GOWC_SIZE(BankSound, 0x1c);

// A MIDI program of a SoundBank
struct BankProgram {
    s8 num_tones;             // 0x00
    u8 _unk_01[3];            // 0x01
    bep<Tone> tones;          // 0x04
};
GOWC_SIZE(BankProgram, 8);

// A SoundBank ('SBv2'): MIDI programs and tones. Shares the head and the list link with SFXBlock.
struct SoundBank {
    be<u32> data_id;          // 0x00 kBlockSBv2
    be<u32> version;          // 0x04
    be<u32> flags;            // 0x08 kBlock* flags
    be<u32> bank_id;          // 0x0c
    s8 bank_num;              // 0x10
    u8 _11;                   // 0x11
    be<s16> header_offset;    // 0x12 as SFXBlock
    be<s16> num_sounds;       // 0x14
    be<s16> num_programs;     // 0x16
    be<s16> num_tones;        // 0x18
    be<s16> num_vags;         // 0x1a
    bep<BankSound> sounds;    // 0x1c
    bep<BankProgram> programs;   // 0x20
    bep<Tone> tones;          // 0x24
    be<u32> vag_data;         // 0x28 sample data (set by the loader)
    be<u32> vag_size;         // 0x2c
    bep<SoundBank> next;      // 0x30 g_sound_banks
};
GOWC_SIZE(SoundBank, 0x34);

// A MIDI sequence block ('MID ' / 'AME '), or a multi-MIDI block ('MMID') holding several. The ids are
// compared both ways round (big- and little-endian exports).
constexpr u32 kMidiMID = 0x4d494420;     // 'MID '
constexpr u32 kMidiAME = 0x414d4520;     // 'AME '
constexpr u32 kMidiMMID = 0x4d4d4944;    // 'MMID'
struct MidiBlock {
    be<u32> data_id;          // 0x00
    be<s16> version;          // 0x04
    s8 flags;                 // 0x06
    s8 num_blocks;            // 0x07 MMID: entries of blocks[]
    be<u32> id;               // 0x08
    bep<MidiBlock> next;      // 0x0c g_midi_blocks
    be<u32> bank_id;          // 0x10 the SoundBank (or SFX block) whose programs it plays (MMID: blocks[0])
    be<u32> bank;             // 0x14 that bank (find_bank_by_id), 0 if it is not loaded
    be<u32> data;             // 0x18 the sequence (relocated)
    bep<MidiBlock> parent;    // 0x1c the MMID block it belongs to
    u8 _unk_20[8];            // 0x20
    be<u32> ame_data[2];      // 0x28 AME: two more relocated offsets
    bep<MidiBlock>* blocks() { return reinterpret_cast<bep<MidiBlock>*>(&bank_id); }   // 0x10 MMID sub-blocks
};

// the parameter block of a grain with more arguments: its 24 argument bits are a byte offset into the
// grain data of the sound's block
inline u8* grain_data(const SoundHandler* h, const Grain* g) { return h->block->grain_data.get() + grain_data_offset(g); }

// ---------------------------------------------------------------------------------------------------------
// Plugins (an extension the game registers by four-character id, e.g. 'SMPD'; called with plugin_call)
struct Plugin {
    be<u32> id;               // 0x00
    be<s32> num_funcs;        // 0x04
    bep<Plugin> next;         // 0x08
    be<u32> _0c;              // 0x0c
    fnp<s32(u32, u32, u32, u32, u32)> funcs[1];   // 0x10 num_funcs entries
};

// Optional callbacks the game installs with set_sound_callbacks (0x3d4f90)
struct SoundCallbacks {
    fnp<void(void* bank, s32 loaded)> bank_event;   // 0x00 a bank was loaded (1) or is about to be unloaded (0)
    fnp<void(s32 group, s32 vol)> group_volume;     // 0x04 a volume group's volume changed (0x3d4230)
};

// ---------------------------------------------------------------------------------------------------------
// Voices (192 of 100 bytes at 0x924db0); the synthesizer itself is next-synth
// A tone: one sample (VAG) with its key/pitch/envelope settings (the data of a Tone grain)
struct Tone {
    s8 priority;              // 0x00
    s8 vol;                   // 0x01
    s8 center_note;           // 0x02 negative: the sample is at the PS1 rate (pitch scaled by 0x10f4a/0x10000)
    s8 center_fine;           // 0x03
    be<s16> pan;              // 0x04
    s8 map_low;               // 0x06
    s8 map_high;              // 0x07
    s8 pb_low;                // 0x08 pitch bend range down (semitone/128 units per 256 of bend)
    s8 pb_high;               // 0x09 pitch bend range up
    be<u16> adsr1;            // 0x0a
    be<u16> adsr2;            // 0x0c
    be<u16> flags;            // 0x0e bit 6 = looped, bit 7 = 16-bit PCM (else ADPCM)
    be<u32> vag;              // 0x10 sample data offset (added to the synth's sample base)
    be<u32> vag_size;         // 0x14 bytes
};
GOWC_SIZE(Tone, 0x18);

// voice state (Voice::state)
enum VoiceState : s32 {
    kVoiceFree = 0,
    kVoicePlaying = 1,        // started (in the started-voice list g_started_voices)
    kVoiceAllocated = 2,      // allocated, not started yet
    kVoiceReserved = 3,       // reserved for the caller (reserve_voice), never stolen
    kVoiceStream = 4,         // owned by snd_stream (pitch in base_pitch)
};
// reason passed to a voice callback
enum VoiceEvent : s32 { kVoiceStolen = 1, kVoiceEnded = 2, kVoiceKilled = 3 };

struct Voice {
    bep<Voice> next;          // 0x00 started-voice list (g_started_voices)
    be<s32> index;            // 0x04 voice number
    be<s32> state;            // 0x08 VoiceState
    bep<Handler> owner;       // 0x0c the handler playing on this voice (passed to the callback)
    fnp<void(s32 voice, Handler* owner, s32 reason)> callback;   // 0x10 VoiceEvent
    bep<Tone> tone;           // 0x14 the tone a playing voice plays
    s8 note;                  // 0x18 key
    s8 fine;                  // 0x19 fine tune
    u8 priority;              // 0x1a 0x7f = not in the started list (never unlinked)
    s8 vol_group;             // 0x1b voice range / volume group it was allocated in
    be<u32> start_tick;       // 0x1c tick it was allocated or started (oldest is stolen first)
    be<s32> vol;              // 0x20 volume/pan pair written by compute_volume_pan (0x3d1f28)
    be<s32> pan;              // 0x24 degrees, or <= -20000 = positional (not panned)
    be<f32> gains[8];         // 0x28 per-output-channel gains handed to next-synth
    be<s16> _48;              // 0x48 pitch bend (-0x8000..0x7fff); cleared when the pitch is recomputed (time scale change)
    be<s16> detune;           // 0x4a extra pitch in 1/128 semitones
    be<u32> locked;           // 0x4c bit 0: never stolen
    bep<void> _50;            // 0x50 owner object (block) the voice was started for; kill_voices_of matches it
    be<u16> flags;            // 0x54 bit 0 = also send to the effect bus, bit 3 = noise, bit 4 = dry output muted, bit 6 looped, bit 7 PCM
    u8 _unk_56[2];            // 0x56
    s8 tone_vol;              // 0x58 sound voices: the tone grain's volume (0..127); stream voices: base_pitch()
    u8 _59;
    be<s16> tone_pan;         // 0x5a sound voices: the tone grain's pan (degrees, or <= -20000)
    be<f32>& base_pitch() { return *reinterpret_cast<be<f32>*>(&tone_vol); }
    const be<f32>& base_pitch() const { return *reinterpret_cast<const be<f32>*>(&tone_vol); }
    s8 stream_vol;            // 0x5c stream voices: volume (set_vol_pan)
    u8 _5d;                   // 0x5d
    be<s16> stream_pan;       // 0x5e stream voices: pan
    u8 _unk_60[4];            // 0x60
};
GOWC_SIZE(Voice, 100);

// ---------------------------------------------------------------------------------------------------------
// Globals (defined in globals.cpp, PS3 addresses in the tags there; the function-pointer tables whose
// initial values are SCREAM functions are defined next to those functions)

// data
extern be<s32> g_group_volume[32];        // 0x531900 0x400 = full
extern be<s32> g_group_atten[32];         // 0x531980 16.16 multiplier, 0x10000 = 1.0
extern be<s32> g_master_volume;           // 0x531a00
extern be<s32> g_playback_mode;           // 0x531a04 0x8002
extern be<s16> g_volume_curve;            // 0x531a08 1 (2 = linear)
extern be<s32> g_tick_thread_priority;    // 0x531a14 10
extern be<s32> g_system_state;            // 0x531a18 -1 = not started, 1 = running
extern be<s32> g_531a1c;                  // 0x531a1c 1
extern be<f32> g_531a20;                  // 0x531a20 1.0 time scale (set_time_scale)
extern be<u32> g_531a24;                  // 0x531a24 1: bit 0 = the tick rate follows the time scale, bit 1 = voice pitches do
extern char g_stream_root[16];            // 0x531a30 "/app_home"
extern be<s16> g_cos_table[513];          // 0x531a40 quarter cosine wave, 0x7fff * cos(i / 512 * 90 degrees)
extern be<s32> g_531e44;                  // 0x531e44 2: the LFOs run every this many ticks (0 = never)
extern fnp<s32(LFOTracker* lfo, s32 phase)> g_lfo_wave_funcs[6];   // 0x531e48 LFO wave shapes (lfo.cpp)
extern be<s32> g_bank_fd;                 // 0x531e60 -1: the open bank/MIDI file (open_bank_file)
extern fnp<void*(u32 size, u32 use, u32 flags)> g_mem_alloc;   // 0x531e64 snd_RegisterMainMemAllocator (bank.cpp); use 3 = MIDI, 0xb = bank
extern fnp<void(void* p)> g_mem_free;     // 0x531e68 (bank.cpp)
extern be<u16> g_random_table[250];       // 0x531e6c
extern be<u32> g_random_seed;             // 0x532060 state of the seeding LCG (lcg_rand15)
extern bep<be<s16>> g_pan_table;          // 0x532064 -> g_default_pan_table
extern be<s16> g_default_pan_table[0x168];   // 0x532068 {left, right} per degree
extern be<s16> g_pan_table2[0x168];       // 0x532338
extern fnp<void(const char*)> g_print_func;   // 0x532608 where print() output goes (printf)
extern const char* const g_handler_type_names[6];   // 0x53260c
struct VoiceRange { be<s16> first, last; };   // voices a range (volume group) may allocate
extern VoiceRange g_voice_ranges[32];     // 0x532624 {0, 0xbf}, the rest {0, 0} until set_voice_range
extern be<u32> g_semitone_table[12];      // 0x5326a4 0x8000 * 2^(n/12)
extern be<u32> g_finetune_table[128];     // 0x5326d4

// A grain handler: runs one grain of h's sound; returns extra ticks to add to the grain's delay, or a
// negative value to stop the sound. Called by do_grain (0x3e27f8) through g_grain_handlers.
using GrainFunc = s32(SoundHandler* h, SFX* sfx, Grain* g);
extern fnp<GrainFunc> g_grain_handlers[51];   // 0x5328d4 by Grain::type (grain_table.cpp)

// bss
// A volume-group ducker (set_group_ducker / update_duckers): while a sound of group `source` plays, the
// groups in `mask` are attenuated towards `target` (16.16, 0x10000 = 1.0).
struct GroupDucker {
    be<s32> source;           // 0x00 group whose sounds duck the others; -1 = ducker unused
    be<u32> mask;             // 0x04 groups 0..30 that get ducked
    be<s32> target;           // 0x08 attenuation reached while ducked
    be<s32> attack;           // 0x0c set_group_ducker's argument: attack time; live: step per tick
    be<s32> release;          // 0x10 the same for the release
    be<s32> current;          // 0x14 current attenuation
};
GOWC_SIZE(GroupDucker, 0x18);
extern GroupDucker g_group_duckers[32];   // 0x812078
extern be<u32> g_812380;                  // 0x812380 sample base (synth_set_sample_base)
extern bep<SoundCallbacks> g_sound_callbacks;   // 0x812384 set_sound_callbacks
extern bep<Plugin> g_plugins;             // 0x812388
extern fnp<void(s32, u32, u32, u32, u32)> g_error_callback;   // 0x81238c
extern be<u32> g_version;                 // 0x812390 0x102 after start
extern be<s32> g_quiet;                   // 0x812394 nonzero: print() is silent
extern be<s32> g_812398;                  // 0x812398 nonzero: compute_volume_pan squares both volumes
extern be<u32> g_user_data[16];           // 0x81239c
extern bep<LFOTracker> g_lfo_list;        // 0x8123dc running LFOs (linked through LFOTracker::next)
extern be<s32> g_lfo_count;               // 0x8123e0 how many (at most 10)
extern be<u32> g_file_base;               // 0x8123e4 offset of the bank in the open file (open_bank_file)
extern be<u32> g_file_chunk_base;         // 0x8123ec file position of the MIDI file being read
extern be<s32> g_load_error;              // 0x8123f0 why the last load failed (0x100 open, 0x101 read, 0x102 memory, 0x107 format)
extern bep<SoundBank> g_sound_banks;      // 0x8123f4 loaded SoundBanks (SBv2, linked through next)
extern bep<SFXBlock> g_blocks2;           // 0x8123f8 loaded SFX blocks (linked through next)
extern bep<MidiBlock> g_midi_blocks;      // 0x8123fc MIDI/AME blocks (linked through next)
extern bep<SFXBlock> g_812400;            // 0x812400 more blocks (linked through next), searched after g_blocks2
extern be<s32> g_unloading_multi_midi;    // 0x812404 1 while unload_midi unloads the blocks of an MMID
extern be<s16> g_random_index;            // 0x812408 next index into g_random_table (0..249)
extern be<s32> g_81240c;                  // 0x81240c 0..127 (set_81240c)
extern be<s32> g_grain_debug;             // 0x812410 nonzero: debug_print() prints
extern char g_print_buffer[0x200];        // 0x812418
extern fnp<s32(u32 handle)> g_812618;    // 0x812618 hooks installed by snd_stream, called by update_streams:
extern fnp<s32(u32 handle, s32 mode)> g_81261c;   // 0x81261c   does the stream need service?, service it,
extern fnp<s32(u32 handle, void* out)> g_812620;  // 0x812620   then query it (0x38-byte result, unused)
extern bep<Handler> g_active_head;        // 0x812624 active handler list
extern bep<Handler> g_active_tail;        // 0x812628
extern bep<HandlerType> g_handler_types[8];   // 0x81262c by handler kind
extern be<s32> g_tick;                    // 0x81264c
extern be<u32> g_in_tick, g_pending_ticks;  // 0x812650 sound_tick running; ticks owed (counted while locked out)
extern bep<Voice> g_started_voices;       // 0x812658 started voices, linked through Voice::next
extern be<u32> g_mutexes_ready;          // 0x81265c g_mutexes initialized (mutex_create)
extern s8 g_global_regs[64];              // 0x812660 global registers of the grain scripts (1-based in the API)
extern be<s32> g_8126a0;                  // 0x8126a0 gotos the running sound did this tick (more than 8: wait a tick)
extern be<s32> g_8126a4;                  // 0x8126a4 grain stepping mode (0 = run by delays, 1 = g_8126a8 grains a tick)
extern be<s32> g_8126a8;                  // 0x8126a8 grains per tick in stepping mode 1
// hooks installed by snd_stream's init (0x3f3fd8); the Stream grains check all of them for null
struct StreamParams;                      // play.h
extern fnp<u32(StreamParams* p)> g_8126ac;   // 0x8126ac start a stream (0x3f3450), returns its handle or 0
extern fnp<void(StreamParams* p)> g_8126b0;  // 0x8126b0 fill StreamParams with defaults (0x3f1768)
extern fnp<s32(u32 handle, s32 what, be<f32>* v)> g_8126b4;   // 0x8126b4 set stream values (0x3f1448); what 8 = 8 track levels
extern fnp<s32(u32 handle, s32 what, be<f32>* v)> g_8126b8;   // 0x8126b8 get them (0x3f0290)
extern Voice g_voices[kNumVoices];        // 0x924db0
extern be<u32> g_9298b8;                  // 0x9298b8
extern Effect g_effects[64];              // 0x92a0b0
extern SoundHandler g_sound_handlers[256];   // 0x92a9b0
extern s8 g_silent_ticks[0x240];          // 0x948db0 per voice: ticks a keyed-on voice may stay silent before it is released (4); only 192 used
extern VoiceFlags g_voices_released;      // 0x948ff0 keyed off, waiting for the synth to fall silent (then voice_ended)
extern VoiceFlags g_voices_keyed_on;      // 0x949008 keyed on (sounding)
extern VoiceFlags g_voices_kill;          // 0x949020 to be silenced at once (flush_kills)
extern VoiceFlags g_voices_key_on;        // 0x949038 to be keyed on (flush_key_ons)
extern VoiceFlags g_voices_key_off;       // 0x949050 to be keyed off (flush_key_offs)
extern VoiceFlags g_voices_reserved;      // 0x949068 reserve_voice
extern VoiceFlags g_voices_949080;        // 0x949080 only cleared (init_voices)
struct ScreamMutex {                      // mutex_create .. mutex_destroy
    be<u32> used;
    u8 _unk_04[4];
    alignas(8) u8 lwmutex[0x18];            // sys_lwmutex_t
};
GOWC_SIZE(ScreamMutex, 0x20);
extern ScreamMutex g_mutexes[8];          // 0x949098

// ---------------------------------------------------------------------------------------------------------
// Functions every part of the core calls (the rest is declared in each part's header)

void tick_lock();                          // 0x3d4480 (next-synth lock 0, blocking)
void tick_unlock();                        // 0x3d4428
s32 tick_trylock();                        // 0x3d4450
void report_error(s32 cause, u32 a, u32 b, u32 c, u32 d);   // 0x3d4fa0 "SCREAM Error: cause %d"
void vprint(const char* fmt, va_list ap);  // 0x3db520
void print(const char* fmt, ...);          // 0x3db5e8 unless g_quiet
void debug_print(const char* fmt, ...);    // 0x3db588 only if g_grain_debug
u16 rand16();                              // 0x3d89e8
Handler* get_handler(u32 handle);          // 0x3dcc08 null if the handle is stale/invalid
HandlerType* get_handler_type(s32 kind);   // 0x3dbae0
s32 next_voice(const Handler* h, s32 from);   // 0x3db6e0 first voice >= from the handler owns, -1 if none
s32 get_tick();                            // 0x3dd768
bool has_voices(const Handler* h);         // 0x3ddda8

}  // namespace gowc::snd

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
GOWC_OFFSET(gowc::snd::Handler, voices, 0x24);
GOWC_OFFSET(gowc::snd::Handler, flags_3d, 0x3c);
GOWC_OFFSET(gowc::snd::Handler, prev_active, 0xc4);
GOWC_OFFSET(gowc::snd::Handler, next_sibling, 0xd4);
GOWC_OFFSET(gowc::snd::SoundHandler, countdown, 0xf8);
GOWC_OFFSET(gowc::snd::SoundHandler, block, 0x108);
GOWC_OFFSET(gowc::snd::SoundHandler, lfo, 0x10c);
GOWC_OFFSET(gowc::snd::SoundHandler, start_tick, 0x1dc);
GOWC_OFFSET(gowc::snd::HandlerType, init, 0x28);
GOWC_OFFSET(gowc::snd::HandlerType, stop, 0x58);
GOWC_OFFSET(gowc::snd::BlockNames, hash_start, 0x18);
GOWC_OFFSET(gowc::snd::Plugin, funcs, 0x10);
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
