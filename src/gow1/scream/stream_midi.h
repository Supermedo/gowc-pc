// SuperMedo God of War Collection PC - decompiled GOW1: snd_stream's .mid sequencer (0x3f92c8..0x3fa5f0).
// A stream file "X" may come with "X.mid" (open_mid loads it into one of the 0x68-byte extra slots). The
// sequence runs alongside the stream: service_update starts it when the voices start and then moves it on
// once per update by the update period. It plays no notes; it keeps the song position (bars, beats, ticks,
// tempo and time signature from the meta events) that query_file_info hands to the game, and runs the
// marker texts (meta event 6): "R..." sound / global register arithmetic, "X..." quantize requests and
// "Fname(a,b,c,d)" calls of a registered marker function.
#pragma once
#include "gowc/types.h"
#include "gow1/scream/scream.h"

namespace gowc::snd::stream {

// Sequence::flags
enum : u32 {
    kSeqTick = 0x01,          // a tick passed this update
    kSeqBeat = 0x02,          // a beat started
    kSeqBar = 0x04,           // a bar started
    kSeqTempo = 0x08,         // tempo meta event (0x51): recompute the step
    kSeqTimeSig = 0x10,       // time signature meta event (0x58): recompute ticks per beat
    kSeqLoop = 0x20,          // start again at the end of the track
    kSeqEnded = 0x40,         // end of track (0x2f)
    kSeqSubBeat = 0x80,       // a 1/32 of a bar unit started ((beat_unit * ticks_per_beat) / 32 ticks)
    kSeqQuantize = 0x100,     // an "X" marker was read
};

// one loaded .mid file (an extra slot, 0x68 bytes)
struct Sequence {
    bep<u8> data;             // 0x00 the whole file (MThd, then one MTrk)
    u8 in_use;                // 0x04 slot taken (alloc_extra_slot)
    u8 _05[3];
    be<u32> cursor;           // 0x08 byte offset of the next event in data (0x16 = the first)
    be<u32> track_len;        // 0x0c MTrk length
    be<u32> tempo;            // 0x10 microseconds per quarter note (500000)
    be<u32> beats_per_bar;    // 0x14 time signature numerator (4)
    be<u32> beat_unit;        // 0x18 time signature denominator as a note value (4)
    be<u32> ticks_per_beat;   // 0x1c (division * 4) / beat_unit
    be<u32> step;             // 0x20 tick units (tick_unit per tick) one update moves on
    be<u32> tick_unit;        // 0x24 (ticks_per_beat << 12) / division
    be<s32> period_us;        // 0x28 update period
    be<u32> frac;             // 0x2c tick units carried to the next update
    be<u32> pending_ticks;    // 0x30 ticks not counted into the bar / beat counters yet
    be<u32> tick_in_bar;      // 0x34
    be<u32> sub_in_bar;       // 0x38 sub-beats (kSeqSubBeat) in the bar
    be<u32> beat_in_bar;      // 0x3c
    be<u32> bar;              // 0x40
    be<u32> flags;            // 0x44 kSeq*
    be<u64> now;              // 0x48 ticks played since the last event
    be<u64> delta;            // 0x50 the next event's delta time
    be<u32> quantize;         // 0x58 "X" marker: 0 off, 8/0x10/0x20/0x40 = 1/32 ... 1/4 notes, 0x100 bar, 0x400
    be<s32> quantize_count;   // 0x5c "X" marker count
    be<u32> handle;           // 0x60 the stream's root handler (sound registers)
    u8 _64[4];
};
static_assert(sizeof(Sequence) == 0x68);
GOWC_OFFSET(Sequence, cursor, 0x08);
GOWC_OFFSET(Sequence, tempo, 0x10);
GOWC_OFFSET(Sequence, ticks_per_beat, 0x1c);
GOWC_OFFSET(Sequence, period_us, 0x28);
GOWC_OFFSET(Sequence, bar, 0x40);
GOWC_OFFSET(Sequence, flags, 0x44);
GOWC_OFFSET(Sequence, now, 0x48);
GOWC_OFFSET(Sequence, delta, 0x50);
GOWC_OFFSET(Sequence, quantize, 0x58);
GOWC_OFFSET(Sequence, handle, 0x60);

// a function the "F" markers can call (8 of them at 0x924a70)
struct MarkerFn {
    be<u32> used;             // 0x00
    char name[0x20];          // 0x04 (a 32-character name's terminator lands on fn's first byte)
    fnp<void(u32 handle, s32 a, s32 b, s32 c, s32 d)> fn;   // 0x24
};
static_assert(sizeof(MarkerFn) == 0x28);
extern MarkerFn g_marker_fns[8];

void seq_retime(Sequence* q);                         // 0x3f92c8 after a tempo / time signature event
void seq_count_ticks(Sequence* q);                    // 0x3f9360 pending ticks into the bar counters
s32 parse_int(const char* s, s32 n);                  // 0x3f9438 n characters, optional '-'; 0 if not a number
void seq_read_delta(Sequence* q);                     // 0x3f94e8 variable-length delta time at the cursor
void seq_marker(Sequence* q, const char* text, s32 len);   // 0x3f9558
void seq_event(Sequence* q);                          // 0x3f9d68 one event at the cursor
void seq_run(Sequence* q);                            // 0x3fa078 every event that is due
void seq_update(Sequence* q, s32 period_us);          // 0x3fa178 one update
s32 seq_start(u32 handle, Sequence* q, s32 period_us, s32 loop);   // 0x3fa240 1, or 0 if not a .mid
s32 unregister_marker_fn(const char* name);           // 0x3fa3d0 slot, or -1
s32 register_marker_fn(const char* name, u32 fn);     // 0x3fa4b0 slot, -1 (full) or -2 (name too long)

}  // namespace gowc::snd::stream
