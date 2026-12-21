// SuperMedo God of War Collection PC - decompiled GOW1: snd_stream ("snd_stream v4.2.0, built Jun 24 2008"),
// SCREAM's file streamer (0x3efdb8..0x3fa780): streams VAG/WAV/XVAG/MP3 files through a service thread per
// stream into next-synth voices. Start-up and the service threads' idle loop.
#pragma once
#include "gowc/types.h"
#include "gow1/scream/scream.h"
#include "sdk/ps3_api.h"

namespace gowc::snd::stream {

// the file functions snd_stream reads through (9 entries; the game installs its own)
struct FileIo {
    be<u32> fn[9];            // fnp entries, see g_default_file_io
};

// snd_StreamParams (0x34 bytes, size word first)
struct Params {
    be<u32> size;             // 0x00 0x34
    be<u32> _04;
    be<s32> priority;         // 0x08 the service threads' (0x191)
    be<s32> _0c;              // 0x0c 0x192
    be<s32> _10;              // 0x10 0x193
    be<u32> _14;
    be<s32> log_level;        // 0x18 3
    be<u32> multichannel_count;   // 0x1c streams with a multichannel buffer (at most 0x20)
    be<u32> mp3_count;        // 0x20 streams with an mp3 decode buffer (0x2000, at most 0x20)
    be<u32> extra_count;      // 0x24 streams with an extra read buffer
    be<u32> extra_size;       // 0x28 its size (0: 0x800)
    be<f32> tick_rate;        // 0x2c service rate (Hz, 60)
    be<u32> flags;            // 0x30 1: one service thread for every stream, 2, 4
};
static_assert(sizeof(Params) == 0x34);

// a file queued on a stream (17 of them)
struct QueuedFile {
    char name[0x100];         // 0x000 path (null-terminated); name[0]==0 when flags&2 (binary)
    bep<FileIo> io;           // 0x100
    be<s32> fd;               // 0x104 -1
    be<u32> _108, _10c;       // 0x108 path: _d0 / 0; binary: bin_off / bin_len
    be<u32> _110;             // 0x110 0 path, 2 binary
    be<u32> byte_length;      // 0x114 file size in bytes (0 → duration APIs return 14400)
    be<u32> _118;             // 0x118 frames consumed by decode
    be<u32> _11c;             // 0x11c seek cursor (samples or bytes)
    be<s32> _120;             // 0x120 -1
    be<s32> _124;             // 0x124 -1
    be<f32> time_base;        // 0x128 seconds added to / subtracted from play/remain time
    be<s32> block_bytes;      // 0x12c seek alignment / bytes per sample group
    be<u32> file_pos;         // 0x130 current byte offset in the file (after seek)
    be<u32> _134;
    be<u32> format;           // 0x138 1 PCM16, 3/4 other, 2..4 VAG ADPCM ((n>>4)*28)
    be<u32> sample_bytes;     // 0x13c bytes per sample (2 for PCM16)
    be<u32> sample_rate;      // 0x140 44100
    be<f32> sample_rate_f;    // 0x144
    be<u32> channels;         // 0x148 1
    be<s32> loop_count;       // 0x14c set_loop_count argument
    be<s32> loop_accum;       // 0x150 absolute loops (or count + loop_base)
    be<s32> loop_base;        // 0x154 added when set_loop_count >= 0
    be<u64> file_base;        // 0x158 absolute origin for FileIo seeks
    u8 _160[0x2f9 - 0x160];
    u8 timing_ready;          // 0x2f9 nonzero: play/remain/duration APIs read this file
    u8 _2fa[2];
    bep<u8> info;             // 0x2fc opaque header block query_file_info reads
    u8 flag_300;              // 0x300 update_streams phase (0/1/2)
    u8 _301[3];
    be<u32> _304;             // 0x304 from StreamParams::_104
};
static_assert(sizeof(QueuedFile) == 0x308);
GOWC_OFFSET(QueuedFile, byte_length, 0x114);
GOWC_OFFSET(QueuedFile, time_base, 0x128);
GOWC_OFFSET(QueuedFile, block_bytes, 0x12c);
GOWC_OFFSET(QueuedFile, file_pos, 0x130);
GOWC_OFFSET(QueuedFile, format, 0x138);
GOWC_OFFSET(QueuedFile, sample_bytes, 0x13c);
GOWC_OFFSET(QueuedFile, loop_count, 0x14c);
GOWC_OFFSET(QueuedFile, loop_accum, 0x150);
GOWC_OFFSET(QueuedFile, file_base, 0x158);
GOWC_OFFSET(QueuedFile, timing_ready, 0x2f9);
GOWC_OFFSET(QueuedFile, info, 0x2fc);
GOWC_OFFSET(QueuedFile, flag_300, 0x300);

// a stream (0x35a8 bytes; its first part is a SCREAM handler of kind kHandlerVagStream)
struct Stream {
    u8 handler[0xe0];         // 0x000
    be<u64> thread;           // 0x0e0
    ps3::sys_lwcond_t wake;   // 0x0e8 signalled when there is work
    ps3::sys_lwmutex_t lock;  // 0x0f0
    ps3::sys_lwmutex_t lock2; // 0x108
    bep<u8> buffer;           // 0x120 the read / decode ring (planar per channel)
    bep<u8> decode_src;       // 0x124 interleaved source for the current decode burst
    u8 _128;
    u8 skip_mc_vol_atten;     // 0x129 nonzero: skip the 0.73 multi-channel volume scale
    u8 _12a[2];
    be<u32> flags;            // 0x12c StreamParams flags (e.g. 0x08000000)
    be<u32> burst_bytes;      // 0x130 aligned read quantum * channels
    be<u32> pending;          // 0x134 work queued for the service thread
    be<u32> buffer_size;      // 0x138
    be<u32> buf_span;         // 0x13c bytes per channel plane in the ring
    be<u32> read_pos;         // 0x140 ring read / decode write cursor
    be<u32> _144;             // 0x144 saved read_pos
    be<u32> write_pos;        // 0x148 ring write (also voice playhead while _1b8)
    be<u32> decode_pos;       // 0x14c samples/bytes progressed by decode
    be<u32> prev_write;       // 0x150 last write_pos seen from the voice
    be<u32> byte_pos;         // 0x154 samples consumed across the play queue
    be<u32> file_end[17];     // 0x158 per-slot end byte (0 → QueuedFile::byte_length)
    be<u32> seek_aligned;     // 0x19c last aligned seek target
    be<u32> prev_format;      // 0x1a0 0: first file; else must match QueuedFile::format
    be<u32> prev_rate;        // 0x1a4 integer sample rate of the first file
    be<u32> prev_channels;    // 0x1a8
    be<u32> pad_accum;        // 0x1ac zero_ring bytes accumulated toward buf_span
    be<u32> state;            // 0x1b0 2/3 = busy for the slot-ready checks
    be<u32> thread_running;   // 0x1b4
    be<u32> _1b8;             // 0x1b8 nonzero: voices are keyed and the playhead runs
    be<u32> quit;             // 0x1bc the thread exits when set
    be<u32> _1c0;             // 0x1c0
    be<s32> voices[8];        // 0x1c4 -1
    be<u32> current_file;     // 0x1e4
    be<u32> file_count;       // 0x1e8 0x11; also used as a file index by some getters
    be<u32> file_sel;         // 0x1ec play-head file index
    be<f32> rate;             // 0x1f0 pending seek time (sec); 0 while playing
    be<f32> gains[8];         // 0x1f4
    be<u32> sync_handle;      // 0x214 stream to watch (update stops it when markers match)
    be<u32> sync_flags;       // 0x218
    be<u32> sync_align;       // 0x21c
    QueuedFile files[17];     // 0x220
};
static_assert(sizeof(Stream) == 0x35a8);
GOWC_OFFSET(Stream, files, 0x220);
GOWC_OFFSET(Stream, skip_mc_vol_atten, 0x129);
GOWC_OFFSET(Stream, flags, 0x12c);
GOWC_OFFSET(Stream, decode_src, 0x124);
GOWC_OFFSET(Stream, buf_span, 0x13c);
GOWC_OFFSET(Stream, read_pos, 0x140);
GOWC_OFFSET(Stream, write_pos, 0x148);
GOWC_OFFSET(Stream, decode_pos, 0x14c);
GOWC_OFFSET(Stream, byte_pos, 0x154);
GOWC_OFFSET(Stream, file_end, 0x158);
GOWC_OFFSET(Stream, seek_aligned, 0x19c);
GOWC_OFFSET(Stream, state, 0x1b0);
GOWC_OFFSET(Stream, rate, 0x1f0);
GOWC_OFFSET(Stream, gains, 0x1f4);
GOWC_OFFSET(Stream, sync_handle, 0x214);

// the streamer's globals (0x924620)
struct Globals {
    bep<FileIo> io;               // 0x00 g_user_file_io or g_default_file_io
    bep<Stream> streams;          // 0x04
    be<s32> stream_count;         // 0x08
    be<u32> single_thread;        // 0x0c flags & 1
    be<u32> flag_4;               // 0x10 flags & 4
    be<u32> flag_2;               // 0x14 2 when flags & 2
    be<u32> multichannel_mask;    // 0x18 occupancy bits for multichannel_buffers
    be<u32> multichannel_size;    // 0x1c
    be<u32> multichannel_count;   // 0x20
    be<u32> mp3_mask;             // 0x24 occupancy bits for mp3_buffers
    be<u32> mp3_count;            // 0x28
    be<u32> extra_size;           // 0x2c
    be<u32> extra_count;          // 0x30
    bep<u8> multichannel_buffers; // 0x34
    bep<u8> mp3_buffers;          // 0x38 0x2000 each
    bep<u8> extra_buffers;        // 0x3c
    bep<u8> extra_slots;          // 0x40 0x68 each
    be<u32> _44;
};
extern Globals g_stream;

void* alloc_aligned(u32 size, u32 align, u32 use);   // 0x3efdb8 through SCREAM's allocator
void free_aligned(void* p);                          // 0x3efe78
u8* alloc_multichannel();                            // 0x3efec0
void free_multichannel(u8* p);                       // 0x3eff58
u8* alloc_mp3();                                     // 0x3effd8
void free_mp3(u8* p);                                // 0x3f0068
void release_memory();                               // 0x3f00e0
s32 stream_index_ready(s32 index);                   // 0x3f0140
void volume_changed_nop(Handler* h);                 // 0x3f0190
be<u32>* handler_type_version();                     // 0x3f0198 &g_handler_type._7c
u32 handler_type_version_value();                    // 0x3f01a0 0x40200
s64 stub_neg1();                                     // 0x3f01b0
void stub_nop();                                     // 0x3f01b8
s32 set_file_io(const FileIo* io);                   // 0x3f01c0 null: the defaults
s32 file_flag_300(u32 handle);                       // 0x3f0240
s32 copy_gains(u32 handle, s32 count, be<f32>* out); // 0x3f0290
s32 buffer_progress(u32 handle, f32* remain_frac, f32* avail_frac, s32* remain, s32* avail);  // 0x3f0320
s32 file_field_150(u32 handle);                      // 0x3f0438
s32 handle_ok(u32 handle);                           // 0x3f0488 0 if valid, -1 if not
s32 get_1b8(u32 handle);                             // 0x3f04c8
s32 handle_stream_ready(u32 handle);                 // 0x3f0500
s32 query_file_info(u32 handle, be<u32>* out);       // 0x3f0588 11 words from files[file_sel].info; 1/0
s32 align_seek(u32 handle, u32 pos);                 // 0x3f07f8 aligns to block_bytes*channels → seek_aligned
s32 queue_depth(u32 handle);                         // 0x3f08b8 files behind the play head (0..0x10)
f32 play_time_sec(u32 handle);                       // 0x3f09a0
u32 play_time_1024(u32 handle);                      // 0x3f0ac8 seconds * 1024
f32 remain_time_sec(u32 handle);                     // 0x3f0b00
u32 remain_time_1024(u32 handle);                    // 0x3f0ca0
f32 duration_sec(u32 handle);                        // 0x3f0cd8
u32 duration_1024(u32 handle);                       // 0x3f0e28
void set_rate(u32 handle, f32 rate);                 // 0x3f0e60
s32 service_update(u32 handle, s32 mode);            // 0x3f0ed8 g_81261c: flag_300 1→2 / 2→tick
void set_fx(u32 handle, const be<f32>* fx);          // 0x3f1060 HandlerType::set_fx
void set_vol_pan(u32 handle, s32 vol, s32 pan, s32 x);  // 0x3f1250 HandlerType::set_vol_pan
s32 set_track_gains(u32 handle, s32 count, be<f32>* gains);  // 0x3f1448 g_8126b4
void default_stream_params(::gowc::snd::StreamParams* p);  // 0x3f1768 g_8126b0
void detach_from_parent(Handler* h);                 // 0x3f1870
void detach_from_parent_locked(u32 unused, Handler* h);  // 0x3f1a18
s32 update(Handler* h);                              // 0x3f1ac8 HandlerType::update
Handler* lookup(u32 handle);                         // 0x3f1db0 HandlerType::lookup
void wait_index_idle(s32 index);                     // 0x3f1e60 ready + handle inactive
void stop_all_streams();                             // 0x3f1f00 stop each active, then wait
s32 shutdown();                                      // 0x3f2008 0, or -1 if not started
void wait_handle_idle(u32 handle);                   // 0x3f2158
void set_loop_count(u32 handle, s32 count);          // 0x3f21e8
void pause(Handler* h, s32 paused);                  // 0x3f2328 HandlerType::pause
void stop(Handler* h, s32 immediate);                // 0x3f2520 HandlerType::stop
s32 buffer_looping(Stream* s, StreamParams* p);      // 0x3f26f8 queue a file onto an existing stream
void setup_stream_file(Stream* s, StreamParams* p);  // 0x3f2b10 fill files[current_file] + handler fields
u32 start_stream(StreamParams* p);                   // 0x3f3450 g_8126ac; handle or 0
// convenience starts: a/b are filename+_d0, or bin_off+bin_len when flags&2
u32 start_args(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 e4, u32 flags,
               u32 sync);                            // 0x3f3828
u32 start_args_sync(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 flags,
                    u32 sync);                       // 0x3f3900 e4=0
u32 start_args_nosync(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 e4,
                      u32 flags);                    // 0x3f3910
u32 start_args_nosync_e0(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group,
                         u32 flags);                 // 0x3f39d8 e4=0
u32 start_args_marked(u32 a, u32 b, s32 ec, s32 vol, s32 pan, s32 vol_group, u32 e4,
                      u32 flags);                    // 0x3f39e8 queue_mark=1
u32 start_args_marked_e0(u32 a, u32 b, s32 ec, s32 vol, s32 pan, s32 vol_group,
                         u32 flags);                 // 0x3f3ac8 e4=0
void copy_bytes_rev(const void* src, void* dst, s32 n);  // 0x3f4278
u32 bswap_u32(u32 v);                                // 0x3f42b8
u32 bswap_u32_alt(u32 v);                            // 0x3f4300 same as bswap_u32
u16 bswap_u16(u16 v);                                // 0x3f4348
s16 bswap_s16(s16 v);                                // 0x3f4390
s32 fourcc_eq(const void* a, const void* b);         // 0x3f43d8 1 if 4 bytes match
s32 find_riff_chunk(const char* fourcc, u32 fd, FileIo* io, u32 user);  // 0x3f4430
void decode_pcm16(Stream* s, QueuedFile* qf, u32 nbytes); // 0x3f45c0 planar + bswap16
void decode_bytes(Stream* s, QueuedFile* qf, u32 nbytes); // 0x3f4860 planar copy (block_bytes)
void seek_pcm(f32 sec, QueuedFile* qf);               // 0x3f4ac0
void seek_vag(f32 sec, QueuedFile* qf);               // 0x3f4bf0
s32 dec_open_nop();                                  // 0x3f4d60 → -1
s32 dec_open_nop2();                                 // 0x3f4d68 → -1
s32 dec_open_mem(u32 base, s32* out);                // 0x3f4d70 slot in g_9491e0 (handle: its 32-bit address)
s32 dec_read_nop();                                  // 0x3f4df0 → -1
s64 dec_seek_mem(u32 h, s64 off, s32 whence);        // 0x3f4df8 (64-bit result, as slot 4 is called)
s32 dec_tell_nop();                                  // 0x3f4ea0 → -1
s32 dec_close_mem(u32 h);                            // 0x3f4ea8
s32 dec_ok();                                        // 0x3f4ed0 → 0
s32 dec_read_mem(u32 h, void* dst, u32 nbytes, s32* got);  // 0x3f6c48
s32 open_xvag(Stream* s, QueuedFile* qf);            // 0x3f4f00 XVAG header @qf+0x160
s32 open_vag(Stream* s, QueuedFile* qf);             // 0x3f5200 VAGp 0x30 header
s32 open_wav(Stream* s, QueuedFile* qf);             // 0x3f53c8 RIFF PCM16
void decode_playback_buf(Stream* s, QueuedFile* qf, u32 buf_off, u32 nbytes);  // 0x3f5780
u8* alloc_extra_slot(Stream* s);                     // 0x3f5840 from g_stream.extra_slots
s32 loop_seek(Stream* s, QueuedFile* qf);            // 0x3f5948 rewind to file_base on loop
s32 open_mid(Stream* s, QueuedFile* qf);             // 0x3f5a78 load "%s.mid" into an extra slot
s32 open_xvag_chunks(Stream* s, QueuedFile* qf);     // 0x3f5c78 chunked XVAG (fmat/pmod/cpan)
s32 open_by_magic(Stream* s, QueuedFile* qf);        // 0x3f6498 RIFF/VPK/XVAG/VAGp dispatch
void zero_ring(Stream* s, QueuedFile* qf, u32 nbytes);  // 0x3f6740 clear planar ring from read_pos
s32 open_queued_file(Stream* s);                     // 0x3f6878 open files[file_count]; 0 / -1
void copy_blocks_to_ring(Stream* s, QueuedFile* qf, u32 nbytes);  // 0x3f6d10 planar from decode_src
void set_xvag_chunk_plugin(const char* fourcc, u32 fnp, u32 arg);  // 0x3f6f18
void release_stream_voices(Stream* s);               // 0x3f6f58 unreserve voices[8]
void close_or_advance_file(Stream* s);               // 0x3f7028 close fd; queue next or reset
s32 fill_stream(Stream* s);                          // 0x3f7208 read/decode/pad; returns thread_running
s32 start_stream_voices(Stream* s);                  // 0x3f7c90 one voice per channel, keyed on together; 0 / -1
void key_off_stream_voices(Stream* s);               // 0x3f7c40 key-off handler voice bits
s32 default_params(Params* p);                       // 0x3f17f8 0, or -7 for a wrong size
void log(s32 level, const char* fmt, ...);           // 0x3f2170
s32 init(s32 handle_count, u32 buffer_size, Params* p);   // 0x3f3fd8

}  // namespace gowc::snd::stream
