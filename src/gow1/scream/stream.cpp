// SuperMedo God of War Collection PC - decompiled GOW1: snd_stream start-up, memory and the service threads'
// loop (see stream.h).
#include "gow1/scream/stream.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "gow1/scream/handler.h"
#include "gow1/scream/lfo.h"
#include "gow1/scream/play.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/stream_midi.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/voice.h"
#include "gow1/scream/volume.h"

namespace gowc::ps3std {
f64 pow_d(f64 base, f64 exp);   // 0x319844 (sdk/ps3std/math_lib.cpp)
}

namespace gowc::snd::stream {

using namespace gowc::ps3;

void service_stream(Stream* s);      // 0x3f8588 (below)
void shared_service_thread(u64);     // 0x3f8990
void stop_threads();                 // 0x3f8b10
s32 timer_usleep(u64 us);            // 0x3fa5f8

Globals g_stream;   // @gow1 00924620 @gow2 0094dba0

namespace {

// the PS3's lwz / stw (big-endian), so the header code's byte swaps of little-endian file fields stay right
u32 load_u32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | u32(p[3]); }
void store_u32(u8* p, u32 v) {
    p[0] = u8(v >> 24);
    p[1] = u8(v >> 16);
    p[2] = u8(v >> 8);
    p[3] = u8(v);
}
u16 load_u16(const u8* p) { return u16(u32(p[0]) << 8 | u32(p[1])); }   // (lhz)

using AnyFn = void (*)();
template <class F>
u32 fn_addr(F* f) { return fnp<F>::to_addr(f); }

be<s32> g_log_level = 3;      // @gow1 005345c0 @gow2 0056f870
be<u64> g_tick_us;            // @gow1 005345c8 @gow2 0056f878 microseconds between services
char g_log_buffer[0x200];     // @gow1 00924668 @gow2 0094dbe8

FileIo g_default_file_io;     // @gow1 00949198 @gow2 00972718
FileIo g_user_file_io;        // @gow1 009491bc @gow2 0097273c
u8 g_9491e0[0x200];           // @gow1 009491e0 @gow2 00972760
FileIo g_decoders;            // @gow1 009493e0 @gow2 00972960

// the VAG stream handler type
HandlerType g_handler_type = [] {   // @gow1 005345d0 @gow2 0056f880
    HandlerType t{};
    t.id = 0;
    t.num_kinds = 1;
    t.kinds[0] = kHandlerVagStream;
    t.lookup.addr = fn_addr(lookup);
    t.set_vol_pan.addr = fn_addr(set_vol_pan);
    t.update.addr = fn_addr(update);
    t.stop.addr = fn_addr(stop);
    t.volume_changed.addr = fn_addr(volume_changed_nop);
    t.pause.addr = fn_addr(pause);
    t.set_fx.addr = fn_addr(set_fx);
    t._7c = 0x40200;
    return t;
}();

// @gow1 003fa740 @gow2 00464a10
s32 mutex_create(sys_lwmutex_t* m) {
    sys_lwmutex_attribute_t attr{};
    return sys_lwmutex_create(m, &attr);
}
// @gow1 003fa6f0 @gow2 004649c0
s32 mutex_lock(sys_lwmutex_t* m) { return sys_lwmutex_lock(m, 0); }
// @gow1 003fa6c8 @gow2 00464998
s32 mutex_unlock(sys_lwmutex_t* m) { return sys_lwmutex_unlock(m); }

void thread_quit(Stream* s) {
    s->_1c0 = 0;
    s->quit = 0;
    sys_ppu_thread_exit(1);
}

// @gow1 003f87b8 @gow2 00462a88  "snd_stream_service_thread" (one per stream): waits for work, a quarter second at a time
void service_thread(u64 arg) {
    Stream* s = g_stream.streams.get() + u32(arg);
    s->prev_format = 0;
    s->thread_running = 1;
    for (;;) {
        if (s32 r = mutex_lock(&s->lock)) {
            log(2, "acquire mutex: %d\n", r);
            thread_quit(s);
        }
        for (;;) {
            s32 wait = 0;
            if (u32(s->pending) == 0) wait = sys_lwcond_wait(&s->wake, 250000);
            if (s32 r = mutex_unlock(&s->lock)) log(2, "release mutex: %d, %d\n", r, wait);
            if (s->quit) thread_quit(s);
            if (wait == s32(0x8001000b)) break;   // timed out: take the lock again
            if (wait != 0) {
                log(2, "sys_lwcond_wait: %d\n", wait);
                thread_quit(s);
            }
            service_stream(s);
            if (s32 r = mutex_lock(&s->lock)) {
                log(2, "acquire mutex: %d\n", r);
                thread_quit(s);
            }
        }
    }
}

// @gow1 003f3ad8 @gow2 0045dda8  one block for the streams and every optional buffer
s32 allocate(s32 count, u32 buffer_size, const Params* p) {
    const u32 read_size = (buffer_size + 0x7f) & ~0x7fu;
    const u32 reads = u32(count) * read_size;
    g_stream.stream_count = count;
    const u32 streams_size = (u32(count) * 0x35a8 + 0x7f) & ~0x7fu;
    u32 total = streams_size + reads;
    if (u32(p->multichannel_count) != 0) {
        g_stream.multichannel_size = read_size;
        g_stream.multichannel_count = u32(count) > u32(p->multichannel_count) ? u32(p->multichannel_count) : u32(count);
        if (u32(g_stream.multichannel_count) > 0x20) {
            g_stream.multichannel_count = 0x20;
            log(3, "%s(%d) : multiChannelStreamCount clamped to limit of %d\n", "common/snd_stream.c", 0x138, 0x20);
        }
        total += u32(g_stream.multichannel_size) * u32(g_stream.multichannel_count);
    }
    if (u32(p->mp3_count) != 0) {
        g_stream.mp3_count = u32(count) > u32(p->mp3_count) ? u32(p->mp3_count) : u32(count);
        if (u32(g_stream.mp3_count) > 0x20) {
            g_stream.mp3_count = 0x20;
            log(3, "%s(%d) : mp3StreamCount clamped to limit of %d\n", "common/snd_stream.c", 0x149, 0x20);
        }
        total += u32(g_stream.mp3_count) << 13;
    }
    u32 slots_size = 0;
    if (u32(p->extra_count) != 0) {
        const u32 n = u32(count) > u32(p->extra_count) ? u32(p->extra_count) : u32(count);
        g_stream.extra_count = n;
        g_stream.extra_size = (u32(p->extra_size) + 0x7f) & ~0x7fu;
        if (u32(g_stream.extra_size) == 0) g_stream.extra_size = 0x800;
        slots_size = (n * 0x68 + 0x7f) & ~0x7fu;
        total += slots_size + n * u32(g_stream.extra_size);
    }
    auto* block = static_cast<u8*>(alloc_aligned(total, 0x80, 0x201));
    g_stream.streams = reinterpret_cast<Stream*>(block);
    if (block == nullptr) return 0;

    // the optional buffers follow the streams and the read buffers, in this order
    u8* at = block + streams_size + reads;
    if (u32(g_stream.multichannel_count) != 0) g_stream.multichannel_buffers = at;
    at += u32(g_stream.multichannel_count) * u32(g_stream.multichannel_size);
    if (u32(g_stream.mp3_count) != 0) g_stream.mp3_buffers = at;
    if (u32(g_stream.extra_count) != 0) {
        g_stream.extra_slots = at + (u32(g_stream.mp3_count) << 13);
        g_stream.extra_buffers = g_stream.extra_slots.get() + slots_size;
    }

    for (s32 i = 0; i < count; ++i) {
        Stream* s = g_stream.streams.get() + i;
        std::memset(s, 0, sizeof(Stream));
        s->buffer = block + streams_size + u32(i) * read_size;
        s->buffer_size = read_size;
        s->thread = ~0ull;
        s->file_count = 0x11;
        for (be<s32>& v : s->voices) v = -1;
        for (QueuedFile& f : s->files) {
            f._120 = -1;
            f.sample_rate = 44100;
            f.channels = 1;
            f.fd = -1;
            f._124 = -1;
            f.sample_rate_f = 44100.0f;
        }
    }
    // the extra slots: a 5-byte header at the start of each slot's buffer
    for (u32 i = 0; i < u32(g_stream.extra_count); ++i) {
        u8* slot = g_stream.extra_slots.get() + i * 0x68;
        slot[4] = 0;
        *reinterpret_cast<be<u32>*>(slot + 0x44) = 0;
        *reinterpret_cast<be<u32>*>(slot + 0x58) = 0;
        u8* buf = g_stream.extra_buffers.get() + i * u32(g_stream.extra_size);
        *reinterpret_cast<bep<u8>*>(slot) = buf;
        buf[0] = 5;
        buf[1] = 4;
        buf[2] = 3;
        buf[3] = 2;
        buf[4] = 1;
    }
    return 1;
}

// ---- the default file functions (cellFs; slots 0, 1, 3, 6 are not supported)

// @gow1 003f4ed8 @gow2 0045f1a8 @gow1 003f4ee0 @gow2 0045f1b0 @gow1 003f4ee8 @gow2 0045f1b8 @gow1 003f4ef0 @gow2 0045f1c0
s32 file_unsupported() { return -1; }

// @gow1 003f4ef8 @gow2 0045f1c8
s32 file_ok() { return 0; }

// slot 2: opens `path` read-only (-2, *fd -1: failed). The four slots take the same arguments as the game's
// own table (media::stream_file_*, FileOpenFn etc. below): native out-parameters, extra words ignored.
// @gow1 003f9260 @gow2 00463530
s32 file_open(const char* path, s32* fd, s32, s32, u32) {
    be<s32> h;
    if (cellFsOpen(path, 0, &h, nullptr, 0) != 0) {
        *fd = -1;
        return -2;
    }
    *fd = s32(h);
    return 0;
}

// slot 4: seeks (whence 0 / 1 / 2: set / current / end); the new position, -3 on failure
// @gow1 003f91a8 @gow2 00463478
s64 file_seek(u32 fd, s64 offset, s32 whence, u32) {
    be<u64> pos = u64(-1);
    if (u32(whence) > 2) return -3;
    if (cellFsLseek(s32(fd), offset, whence, &pos) != 0) return -3;
    return s64(u64(pos));
}

// slot 5: reads `n` bytes (-4 on failure); `got` (if any) gets the count read
// @gow1 003f9130 @gow2 00463400
s32 file_read(u32 fd, void* buf, s32 n, s32* got, s32, s32, u32) {
    be<u64> nread;
    if (cellFsRead(s32(fd), buf, u64(u32(n)), &nread) != 0) {
        if (got) *got = 0;
        return -4;
    }
    if (got) *got = s32(u64(nread));
    return 0;
}

// slot 7: closes (-5 on failure)
// @gow1 003f90e8 @gow2 004633b8
s32 file_close(u32 fd, u32) { return cellFsClose(s32(fd)) != 0 ? -5 : 0; }

// @gow1 003f8e40 @gow2 00463110  the function tables, then each stream's locks and service thread
s32 start_threads(s32 count, const Params* p) {
    const u32 file_io[9] = {fn_addr(file_unsupported), fn_addr(file_unsupported), fn_addr(file_open),
                            fn_addr(file_unsupported), fn_addr(file_seek), fn_addr(file_read),
                            fn_addr(file_unsupported), fn_addr(file_close), fn_addr(file_ok)};
    for (int i = 0; i < 9; ++i) g_default_file_io.fn[i] = file_io[i];
    std::memset(g_9491e0, 0, sizeof(g_9491e0));
    const AnyFn decoders[9] = {
        reinterpret_cast<AnyFn>(dec_open_nop), reinterpret_cast<AnyFn>(dec_open_nop2),
        reinterpret_cast<AnyFn>(dec_open_mem), reinterpret_cast<AnyFn>(dec_read_nop),
        reinterpret_cast<AnyFn>(dec_seek_mem), reinterpret_cast<AnyFn>(dec_read_mem),
        reinterpret_cast<AnyFn>(dec_tell_nop), reinterpret_cast<AnyFn>(dec_close_mem),
        reinterpret_cast<AnyFn>(dec_ok)};
    for (int i = 0; i < 9; ++i) g_decoders.fn[i] = fn_addr(decoders[i]);
    for (s32 i = 0; i < count; ++i) {
        Stream* s = g_stream.streams.get() + i;
        if (mutex_create(&s->lock) != 0 || mutex_create(&s->lock2) != 0) {
            stop_threads();
            return 0;
        }
        sys_lwcond_attribute_t attr{};
        if (sys_lwcond_create(&s->wake, &s->lock, &attr) != 0) {
            stop_threads();
            return 0;
        }
        if (u32(g_stream.single_thread) == 0) {
            if (sys_ppu_thread_create(&s->thread, service_thread, u64(i), s32(p->priority), 0x1000, 1,
                                      "snd_stream_service_thread") != 0) {
                stop_threads();
                return 0;
            }
        } else if (i == 0) {
            if (sys_ppu_thread_create(&s->thread, shared_service_thread, 0, s32(p->priority), 0x1000, 1,
                                      "snd_stream_service_thread") != 0) {
                stop_threads();
                return 0;
            }
        } else {
            s->thread = g_stream.streams->thread;   // they share the first stream's thread
        }
    }
    return 1;
}

}  // namespace

// @gow1 003efdb8 @gow2 0045a088  aligned to the power of two >= align (at least 4; 1 for 1 and 2), the block's address kept
// in the word before
void* alloc_aligned(u32 size, u32 align, u32 use) {
    u32 mask = align;
    if (align != 0) {
        if (align <= 2) {
            mask = 1;
        } else {
            u32 p = 4;
            for (int i = 0; i < 30 && align > p; ++i) p <<= 1;
            mask = p - 1;
        }
    }
    auto* raw = static_cast<u8*>(g_mem_alloc(size + mask + 4, use, 0));
    if (raw == nullptr) return nullptr;
    const u32 at = (addr_of(raw) + mask + 4) & ~mask;
    auto* p = reinterpret_cast<u8*>(uintptr_t(at));
    *reinterpret_cast<bep<u8>*>(p - 4) = raw;
    return p;
}

// @gow1 003efe78 @gow2 0045a148
void free_aligned(void* p) { g_mem_free(reinterpret_cast<bep<u8>*>(static_cast<u8*>(p) - 4)->get()); }

// @gow1 003efec0 @gow2 0045a190  first free multichannel slot; 0 if none
u8* alloc_multichannel() {
    const u32 n = g_stream.multichannel_count;
    if (n == 0) return nullptr;
    u32 bit = 1;
    u32 i = 0;
    if ((u32(g_stream.multichannel_mask) & 1) != 0) {
        for (;;) {
            ++i;
            if (i >= n) return nullptr;
            bit = 1u << (i & 63);
            if ((bit & u32(g_stream.multichannel_mask)) == 0) break;
        }
    }
    g_stream.multichannel_mask = u32(g_stream.multichannel_mask) | bit;
    return g_stream.multichannel_buffers.get() + i * u32(g_stream.multichannel_size);
}

// @gow1 003eff58 @gow2 0045a228
void free_multichannel(u8* p) {
    const u32 n = g_stream.multichannel_count;
    if (n == 0) return;
    u8* base = g_stream.multichannel_buffers;
    const u32 stride = g_stream.multichannel_size;
    u32 bit = 0xfffffffeu;
    if (base != p) {
        u32 i = 0;
        u8* at = base + stride;
        for (;;) {
            ++i;
            if (i >= n) return;
            at += stride;
            if (at - stride == p) break;
        }
        bit = ~(1u << (i & 31));
    }
    g_stream.multichannel_mask = u32(g_stream.multichannel_mask) & bit;
}

// @gow1 003effd8 @gow2 0045a2a8  first free mp3 slot (0x2000 each); 0 if none
u8* alloc_mp3() {
    const u32 n = g_stream.mp3_count;
    if (n == 0) return nullptr;
    u32 bit = 1;
    u32 i = 0;
    if ((u32(g_stream.mp3_mask) & 1) != 0) {
        for (;;) {
            ++i;
            if (i >= n) return nullptr;
            bit = 1u << (i & 63);
            if ((bit & u32(g_stream.mp3_mask)) == 0) break;
        }
    }
    g_stream.mp3_mask = u32(g_stream.mp3_mask) | bit;
    return g_stream.mp3_buffers.get() + (i << 13);
}

// @gow1 003f0068 @gow2 0045a338
void free_mp3(u8* p) {
    const u32 n = g_stream.mp3_count;
    if (n == 0) return;
    u8* base = g_stream.mp3_buffers;
    u32 bit = 0xfffffffeu;
    if (base != p) {
        u32 i = 0;
        u8* at = base;
        for (;;) {
            at += 0x2000;
            ++i;
            if (i >= n) return;
            if (at == p) break;
        }
        bit = ~(1u << (i & 31));
    }
    g_stream.mp3_mask = u32(g_stream.mp3_mask) & bit;
}

// @gow1 003f00e0 @gow2 0045a3b0
void release_memory() {
    if (g_stream.streams != nullptr) {
        free_aligned(g_stream.streams.get());
        g_stream.streams = nullptr;
    }
    g_stream.io = &g_default_file_io;
    g_stream.stream_count = 0;
}

// @gow1 003f0140 @gow2 0045a410  1 when _1c0==0 and state is not 2 or 3
s32 stream_index_ready(s32 index) {
    Stream* s = g_stream.streams.get() + index;
    if (u32(s->_1c0) != 0) return 0;
    return (u32(s->state) - 2u) > 1u ? 1 : 0;
}

// @gow1 003f0190 @gow2 0045a460
void volume_changed_nop(Handler* /*h*/) {}

// @gow1 003f0198 @gow2 0045a468
be<u32>* handler_type_version() { return &g_handler_type._7c; }

// @gow1 003f01a0 @gow2 0045a470
u32 handler_type_version_value() { return 0x40200; }

// @gow1 003f01b0 @gow2 0045a480 @gow1 004494b0 @gow1 004494b8 @gow1 004494c0
s64 stub_neg1() { return -1; }

// @gow1 003f01b8 @gow2 0045a488
void stub_nop() {}

// @gow1 003f01c0 @gow2 0045a490
s32 set_file_io(const FileIo* io) {
    if (io == nullptr) {
        g_stream.io = &g_default_file_io;
        return 0;
    }
    g_user_file_io = *io;
    g_stream.io = &g_user_file_io;
    return 0;
}

// @gow1 003f0240 @gow2 0045a510
s32 file_flag_300(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return 0;
    return s->files[u32(s->file_sel)].flag_300;
}

// @gow1 003f0290 @gow2 0045a560
s32 copy_gains(u32 handle, s32 count, be<f32>* out) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return -1;
    for (s32 i = 0; i < count; ++i) out[i] = f32(s->gains[i]);
    return 0;
}

// @gow1 003f0320 @gow2 0045a5f0  ring-buffer fill: remain/avail as fractions and byte counts
s32 buffer_progress(u32 handle, f32* remain_frac, f32* avail_frac, s32* remain, s32* avail) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    f32 af = 0.0f, rf = 0.0f;
    s32 av = 0, rem = 0;
    s32 ok = -1;
    if (s != nullptr) {
        const u32 size = s->buffer_size;
        const u32 rd = s->read_pos;
        const u32 wr = s->write_pos;
        if (wr > rd) {
            av = s32(wr - rd);
            rem = s32(size - u32(av));
        } else {
            rem = s32(size - rd);
            av = s32(wr + u32(rem));
        }
        af = f32(u32(av)) / f32(size);
        rf = 1.0f - af;
        ok = 0;
    }
    if (remain_frac) *remain_frac = rf;
    if (avail_frac) *avail_frac = af;
    if (remain) *remain = rem;
    if (avail) *avail = av;
    return ok;
}

// @gow1 003f0438 @gow2 0045a708
s32 file_field_150(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return 0;
    return s32(s->files[u32(s->file_count)].loop_accum);
}

// @gow1 003f0488 @gow2 0045a758  0 if the handle resolves, -1 if not
s32 handle_ok(u32 handle) { return get_handler(handle) != nullptr ? 0 : -1; }

// @gow1 003f04c8 @gow2 0045a798
s32 get_1b8(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    return s ? s32(u32(s->_1b8)) : -1;
}

// @gow1 003f0500 @gow2 0045a7d0
s32 handle_stream_ready(u32 handle) {
    const s32 index = s32((handle >> 16) & 0xff);
    if (get_handler(handle) == nullptr) {
        Stream* s = g_stream.streams.get() + index;
        if ((u32(s->state) - 2u) > 1u) return 1;
    }
    return stream_index_ready(index);
}

namespace {

// VAG ADPCM: each 16-byte frame holds 28 samples → (bytes >> 4) * 28
u32 vag_bytes_to_samples(u32 bytes) {
    const u32 frames = bytes >> 4;
    return (frames << 5) - (frames << 2);
}

bool format_is_vag(u32 format) { return (format - 2u) <= 2u; }

u32 bytes_as_samples(u32 bytes, u32 format) {
    return format_is_vag(format) ? vag_bytes_to_samples(bytes) : bytes;
}

Handler* as_handler(Stream* s) { return reinterpret_cast<Handler*>(s); }

void update_stream_voices(Stream* s, QueuedFile* qf) {
    const u32 n = qf->channels;
    for (u32 i = 0; i < n; ++i) {
        const s32 v = s->voices[i];
        if (v != -1) update_voice_volume(v, 0);
    }
}

}  // namespace

// @gow1 003f0588 @gow2 0045a858  copies 11 words from files[file_sel].info (+0x10..); out[8] cleared on fail
s32 query_file_info(u32 handle, be<u32>* out) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr || out == nullptr) {
        if (out) out[8] = 0;
        return 0;
    }
    mutex_lock(&s->lock);
    QueuedFile& qf = s->files[u32(s->file_sel)];
    if (qf.flag_300 == 0) {
        mutex_unlock(&s->lock);
        out[8] = 0;
        return 0;
    }
    const be<u32>* info = reinterpret_cast<const be<u32>*>(qf.info.get());
    out[0] = u32(info[0x10 / 4]);
    out[1] = u32(info[0x14 / 4]);
    out[2] = u32(info[0x18 / 4]);
    out[3] = u32(info[0x1c / 4]);
    out[4] = u32(info[0x34 / 4]);
    out[5] = u32(info[0x38 / 4]);
    out[6] = u32(info[0x3c / 4]);
    out[7] = u32(info[0x40 / 4]);
    out[8] = u32(info[0x44 / 4]);
    out[9] = u32(info[0x58 / 4]);
    out[10] = u32(info[0x5c / 4]);
    mutex_unlock(&s->lock);
    return 1;
}

// @gow1 003f07f8 @gow2 0045aac8  align pos down to (block_bytes * channels) and store at seek_aligned
s32 align_seek(u32 handle, u32 pos) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    s32 out = -1;
    if (s == nullptr) return out;
    mutex_lock(&s->lock);
    QueuedFile& qf = s->files[u32(s->file_sel)];
    const u32 unit = u32(s32(qf.block_bytes)) * u32(qf.channels);
    out = s32(unit * (pos / unit));
    s->seek_aligned = u32(out);
    mutex_unlock(&s->lock);
    return out;
}

// @gow1 003f08b8 @gow2 0045ab88  queued files between file_sel and current_file (wrap 0x11); 0x10 when equal
s32 queue_depth(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return 0;
    mutex_lock(&s->lock);
    const s32 cur = s32(u32(s->current_file));
    const s32 sel = s32(u32(s->file_sel));
    s32 diff = cur - sel;
    if (sel >= cur) {
        if (sel <= cur) {
            mutex_unlock(&s->lock);
            return 0x10;
        }
        diff += 0x11;
    }
    mutex_unlock(&s->lock);
    return diff > 0 ? diff - 1 : 0;
}

// @gow1 003f09a0 @gow2 0045ac70  playhead time in seconds (VAG-scaled byte_pos / rate + time_base)
f32 play_time_sec(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    f32 t = 0.0f;
    if (s == nullptr) return t;
    mutex_lock(&s->lock);
    QueuedFile& qf = s->files[u32(s->file_sel)];
    if (qf.timing_ready) {
        const u32 samples = bytes_as_samples(u32(s->byte_pos), u32(qf.format));
        t = f32(samples) / f32(qf.sample_rate_f) + f32(qf.time_base);
    }
    mutex_unlock(&s->lock);
    return t;
}

// @gow1 003f0ac8 @gow2 0045ad98
u32 play_time_1024(u32 handle) { return u32(s64(play_time_sec(handle) * 1024.0f)); }

// @gow1 003f0b00 @gow2 0045add0  remaining time in seconds (14400 if byte_length==0)
f32 remain_time_sec(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    f32 t = 0.0f;
    if (s == nullptr) return t;
    mutex_lock(&s->lock);
    const u32 sel = s->file_sel;
    QueuedFile& qf = s->files[sel];
    if (qf.timing_ready) {
        const u32 len = qf.byte_length;
        if (len == 0) {
            t = 14400.0f;
        } else {
            u32 end = u32(s->file_end[sel]);
            if (end == 0) end = len;
            u32 left = 0;
            const u32 pos = s->byte_pos;
            if (end > pos) left = end - pos;
            const u32 samples = bytes_as_samples(left, u32(qf.format));
            t = f32(samples) / f32(qf.sample_rate_f) - f32(qf.time_base);
        }
    }
    mutex_unlock(&s->lock);
    return t;
}

// @gow1 003f0ca0 @gow2 0045af70
u32 remain_time_1024(u32 handle) { return u32(s64(remain_time_sec(handle) * 1024.0f)); }

// @gow1 003f0cd8 @gow2 0045afa8  full duration in seconds (14400 if byte_length==0)
f32 duration_sec(u32 handle) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    f32 t = 0.0f;
    if (s == nullptr) return t;
    mutex_lock(&s->lock);
    QueuedFile& qf = s->files[u32(s->file_sel)];
    if (qf.timing_ready) {
        const u32 len = qf.byte_length;
        if (len == 0) {
            t = 14400.0f;
        } else {
            const u32 samples = bytes_as_samples(len, u32(qf.format));
            t = f32(samples) / f32(qf.sample_rate_f);
        }
    }
    mutex_unlock(&s->lock);
    return t;
}

// @gow1 003f0e28 @gow2 0045b0f8
u32 duration_1024(u32 handle) { return u32(s64(duration_sec(handle) * 1024.0f)); }

// @gow1 003f0e60 @gow2 0045b130
void set_rate(u32 handle, f32 rate) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return;
    mutex_lock(&s->lock2);
    s->rate = rate;
    mutex_unlock(&s->lock2);
}

// @gow1 003f0ed8 @gow2 0045b1a8  update_streams hook: flag_300 1 starts (root handle), 2 continues
s32 service_update(u32 handle, s32 mode) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return 0;
    mutex_lock(&s->lock);
    QueuedFile& qf = s->files[u32(s->file_sel)];
    const u8 phase = qf.flag_300;
    if (phase == 0 || u32(s->_1b8) == 0) {
        mutex_unlock(&s->lock);
        return 0;
    }
    if (phase == 1) {
        Handler* root = as_handler(s);
        while (root->parent) root = root->parent;
        seq_start(u32(root->handle), reinterpret_cast<Sequence*>(qf.info.get()), mode, 1);
        qf.flag_300 = 2;
    } else if (phase == 2) {
        seq_update(reinterpret_cast<Sequence*>(qf.info.get()), mode);
    }
    mutex_unlock(&s->lock);
    return 1;
}

// @gow1 003f1060 @gow2 0045b330  PlayParams fx_send / fx_gains[8] / vol_scale (-1 clear, -2 leave)
void set_fx(u32 handle, const be<f32>* fx) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return;
    Handler* h = as_handler(s);
    QueuedFile* qf = &s->files[u32(s->file_count)];
    constexpr f32 kLeave = -2.0f;
    constexpr f32 kClear = -1.0f;
    const f32 send = f32(fx[0]);
    if (send == kClear) {
        h->fx_send = 0.0f;
    } else if (send != kLeave) {
        h->fx_send = send;
    }
    const f32 scale = f32(fx[9]);
    if (scale == kClear) {
        h->vol_scale = 1.0f;
    } else if (scale != kLeave) {
        h->vol_scale = scale;
    }
    for (s32 i = 0; i < 8; ++i) {
        const f32 g = f32(fx[i + 1]);
        if (g == kClear) {
            h->fx_gains[i] = 0.0f;
        } else if (g != kLeave) {
            h->fx_gains[i] = g;
        }
    }
    const s16 vol_save = s16(h->vol);
    const u32 mode = u32(get_playback_mode());
    if ((mode & 0x8003) != 0 && u32(qf->channels) > 2 && s->skip_mc_vol_atten == 0) {
        h->vol = s16(s32(f32(s32(vol_save)) * 0.730000019f));
    }
    if (u32(qf->channels) != 0) update_stream_voices(s, qf);
    h->vol = vol_save;
}

// @gow1 003f1250 @gow2 0045b520  vol < 0 → abs; 0x7fffffff → keep; pan -1 sound_pan, -2 keep
void set_vol_pan(u32 handle, s32 vol, s32 pan, s32 /*x*/) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return;
    Handler* h = as_handler(s);
    if (vol < 0) vol = -vol;
    else if (vol == 0x7fffffff) vol = s32(s16(h->vol));
    const s16 old_vol = s16(h->vol);
    if (pan == -1) pan = s32(s16(h->sound_pan));
    else if (pan == -2) pan = s32(s16(h->pan));
    if (s32(old_vol) == vol) {
        if (s32(s16(h->pan)) == pan) return;
    }
    h->pan = s16(pan);
    h->vol = s16(vol);
    const s16 new_vol = s16(vol);
    QueuedFile* qf = &s->files[u32(s->file_count)];
    const u32 mode = u32(get_playback_mode());
    if ((mode & 0x8003) != 0 && u32(qf->channels) > 2 && s->skip_mc_vol_atten == 0) {
        h->vol = s16(s32(f32(vol) * 0.730000019f));
    }
    if (u32(qf->channels) != 0) update_stream_voices(s, qf);
    h->vol = new_vol;
}

namespace {

// stream handler pad past Handler (0xd8): SoundHandler-like fields in handler[0xe0]
be<u16>& stream_u16(Stream* s, u32 off) {
    return *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(s) + off);
}
be<s16>& stream_vol_mod(Stream* s) {
    return *reinterpret_cast<be<s16>*>(reinterpret_cast<u8*>(s) + 0xdc);
}
be<s16>& stream_vol_base(Stream* s) {
    return *reinterpret_cast<be<s16>*>(reinterpret_cast<u8*>(s) + 0xde);
}

u32 mod17(s32 x) { return u32(x % 17); }

void copy_vec3(Handler::Vec3Param& dst, const Handler::Vec3Param& src) {
    dst.mode = u32(src.mode);
    dst.x = f32(src.x);
    dst.y = f32(src.y);
    dst.z = f32(src.z);
}

// QueuedFile defaults shared by buffer_looping / setup_stream_file (rates, loops, timing)
void init_queued_file_common(QueuedFile& qf, StreamParams* p) {
    qf.fd = -1;
    qf.byte_length = 0;
    qf._118 = 0;
    qf._120 = -1;
    qf._124 = -1;
    qf.time_base = f32(p->file_time_base);
    qf.loop_count = s32(u32(p->_e4));
    qf.loop_accum = s32(u32(p->_e4));
    qf.loop_base = 0;
    qf.sample_rate = 44100;
    qf.sample_rate_f = 44100.0f;
    qf.channels = 1;
    qf.file_pos = 0;
    qf._134 = 0;
    qf.format = 0;
    qf.sample_bytes = 0;
    reinterpret_cast<u8*>(&qf)[0x2f8] = 0;
    qf.timing_ready = 1;
}

// body of detach_from_parent without the tick lock
void detach_from_parent_core(Handler* h) {
    Handler* parent = h->parent;
    if (parent == nullptr) return;
    if (parent->first_child == h) {
        parent->first_child = h->next_sibling;
    } else {
        Handler* prev = parent->first_child;
        if (prev == nullptr) {
            h->parent = nullptr;
            return;
        }
        for (;;) {
            Handler* next = prev->next_sibling;
            if (next == h) break;
            if (next == nullptr) {
                h->parent = nullptr;
                return;
            }
            prev = next;
        }
        prev->next_sibling = h->next_sibling;
    }
    Handler* kids = h->first_child;
    if (kids != nullptr) {
        for (Handler* c = kids; c; c = c->next_sibling) c->parent = parent;
    }
    if (parent->first_child == nullptr) {
        parent->first_child = kids;
    } else if (kids != nullptr) {
        Handler* last = parent->first_child;
        while (last->next_sibling) last = last->next_sibling;
        last->next_sibling = kids;
    }
    h->parent = nullptr;
    if (handle_kind(u32(parent->handle)) == kHandlerBlock && parent->first_child == nullptr &&
        !has_voices(parent) &&
        s16(static_cast<SoundHandler*>(parent)->next_grain) == -1) {
        remove_handler_lfos(parent);
        free_handler(parent, 0);
    }
}

}  // namespace

// @gow1 003f1448 @gow2 0045b718  g_8126b4: copy track gains and push them to the stream voices
s32 set_track_gains(u32 handle, s32 count, be<f32>* gains_in) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return -1;
    if (count != 0) {
        for (s32 i = 0; i < count; ++i) s->gains[i] = f32(gains_in[i]);
    }
    if (u32(s->_1b8) == 0) return -1;
    QueuedFile& qf = s->files[u32(s->file_sel)];
    u32 n = u32(count);
    if (n > u32(qf.channels)) n = u32(qf.channels);
    if (n != 0) {
        for (u32 i = 0; i < n; ++i) {
            if (s32(s->voices[i]) == -1) return -1;
        }
    }
    mutex_lock(&s->lock);
    if (!qf.timing_ready) {
        mutex_unlock(&s->lock);
        return -1;
    }
    tick_lock();
    Handler* h = as_handler(s);
    const s16 vol_save = s16(h->vol);
    const u32 mode = u32(get_playback_mode());
    if ((mode & 0x8003) != 0 && u32(qf.channels) > 2 && s->skip_mc_vol_atten == 0) {
        h->vol = s16(s32(f32(s32(vol_save)) * 0.730000019f));
    }
    if (n != 0) {
        for (u32 i = 0; i < n; ++i) {
            const s32 vi = s->voices[i];
            Voice* v = &g_voices[vi];
            v->stream_vol = s8(s32(f32(gains_in[i]) * 127.0f));
            compute_volume_pan(s32(s16(stream_vol_mod(s))), s32(s16(stream_vol_base(s))),
                               s32(v->stream_vol), s32(s16(v->stream_pan)), 0, &v->vol, 3);
            update_voice_volume(vi, 1);
        }
    }
    h->vol = vol_save;
    tick_unlock();
    mutex_unlock(&s->lock);
    return 0;
}

// @gow1 003f1768 @gow2 0045ba38  g_8126b0
void default_stream_params(StreamParams* p) {
    std::memset(p, 0, sizeof(StreamParams));
    p->vol_scale = 1.0f;
    p->fx_send = 0.0f;
    p->_ec = -1;
    p->_54 = 0x400;
    p->vol_base = 0x400;
    for (s32 i = 0; i < 8; ++i) p->levels[i] = 1.0f;
}

// @gow1 003f1870 @gow2 0045bb40  unlink from parent; children move onto the parent; may free a finished Block parent
void detach_from_parent(Handler* h) {
    tick_lock();
    detach_from_parent_core(h);
    tick_unlock();
}

// @gow1 003f1a18 @gow2 0045bce8  under the stream lock; skip when parentless with children still attached
void detach_from_parent_locked(u32 /*unused*/, Handler* h) {
    auto* s = reinterpret_cast<Stream*>(h);
    mutex_lock(&s->lock);
    tick_lock();
    if (h->parent == nullptr && h->first_child != nullptr) {
        tick_unlock();
        mutex_unlock(&s->lock);
        return;
    }
    detach_from_parent_core(h);
    tick_unlock();
    mutex_unlock(&s->lock);
}

// @gow1 003f1ac8 @gow2 0045bd98  free when ready / stale; else watch sync_handle markers from query_file_info
s32 update(Handler* h) {
    auto* s = reinterpret_cast<Stream*>(h);
    if (!(h->flags & 2)) {
        if (handle_stream_ready(u32(h->handle))) free_handler(h, 0);
    } else if (u32(s->_1c0) == 0) {
        if (get_handler(u32(h->handle))) free_handler(h, 0);
    }
    if (!get_handler(u32(h->handle))) return 0;
    if (u32(s->sync_handle) == 0 || u32(s->_1b8) == 0) return 0;

    Handler* other = get_handler(u32(s->sync_handle));
    if (other == nullptr) {
        s->sync_handle = 0;
        continue_sound(u32(h->handle));
        return 0;
    }

    be<u32> info[11]{};
    query_file_info(u32(other->handle), info);

    u32 mode = s->sync_flags;
    u32 bit0;
    u32 align;
    const u32 info8 = u32(info[8]);
    if (mode & 4) {
        mode = u32(info[9]);
        bit0 = 0;
        align = u32(info[10]);
    } else {
        bit0 = mode & 1;
        align = u32(s->sync_align);
    }

    auto trigger = [&] {
        s->sync_handle = 0;
        stop_sound(u32(other->handle));
        continue_sound(u32(h->handle));
    };

    if (info8 & 0x100) {
        trigger();
        return 0;
    }
    if (mode == 0x400) return 0;
    if (info8 == 0) {
        if (mode == 2) trigger();
        return 0;
    }
    if ((mode & 0x78) != 0 && bit0 == 0 && (info8 & 0x80) != 0) {
        u32 n = (mode >> 3 & 1) | ((mode >> 4 & 1) << 1) | ((mode >> 5 & 1) << 2) | ((mode >> 6 & 1) << 3);
        n *= align;
        const u32 v = u32(info[5]);
        if (n != 0 && v == (v / n) * n) trigger();
        return 0;
    }
    if ((mode & 0x80) != 0 && (info8 & 0x46) != 0) {
        if (bit0 == 0) {
            if (align == 0) {
                trigger();
            } else {
                const u32 v = u32(info[6]);
                if (v == (v / align) * align) trigger();
            }
        } else if (u32(info[6]) == align) {
            trigger();
        }
        return 0;
    }
    if ((mode & 0x100) != 0 && (info8 & 0x44) != 0) {
        if (bit0 == 0) {
            if (align == 0) {
                trigger();
            } else {
                const u32 v = u32(info[7]);
                if (v == (v / align) * align) trigger();
            }
        } else if (u32(info[7]) == align) {
            trigger();
        }
        return 0;
    }
    if (((mode & 0x200) != 0 && (info8 & 0x40) != 0) || mode == 0) trigger();
    return 0;
}

// @gow1 003f1db0 @gow2 0045c080
Handler* lookup(u32 handle) {
    if (handle_kind(handle) != kHandlerVagStream) return nullptr;
    const s32 slot = s32(handle_slot(handle));
    if (slot >= s32(g_stream.stream_count)) {
        report_error(0x65, handle, 0, 0, 0);
        return nullptr;
    }
    Stream* s = g_stream.streams.get() + slot;
    if (u32(as_handler(s)->handle) != handle) return nullptr;
    return as_handler(s);
}

// @gow1 003f1e60 @gow2 0045c130  wait until the slot is ready and its handle is no longer active
void wait_index_idle(s32 index) {
    while (!stream_index_ready(index)) sys_timer_usleep(100000);
    Stream* s = g_stream.streams.get() + index;
    while (s32(u32(as_handler(s)->handle)) < 0) sys_timer_usleep(100000);
}

// @gow1 003f1f00 @gow2 0045c1d0
void stop_all_streams() {
    const s32 n = s32(g_stream.stream_count);
    if (n <= 0) return;
    for (s32 i = 0; i < n; ++i) {
        Stream* s = g_stream.streams.get() + i;
        Handler* h = as_handler(s);
        if (s32(u32(h->handle)) >= 0) continue;
        stop_sound(u32(h->handle));
        if (u32(g_stream.flag_4) == 1 && (u32(s->flags) & 0x08000000) != 0) {
            stop_sound(u32(h->handle));
        }
    }
    const s32 n2 = s32(g_stream.stream_count);
    for (s32 i = 0; i < n2; ++i) wait_index_idle(i);
}

// @gow1 003f2008 @gow2 0045c2d8  0, or -1 if stream_count is already 0
s32 shutdown() {
    if (s32(g_stream.stream_count) == 0) return -1;
    stop_all_streams();
    unregister_handler_type(&g_handler_type);
    stop_threads();
    release_memory();
    g_log_level = 3;
    g_tick_us = 0x411b;
    std::memset(&g_stream, 0, sizeof(g_stream));
    return 0;
}

// @gow1 003f2158 @gow2 0045c428
void wait_handle_idle(u32 handle) {
    if (handle == 0) return;
    wait_index_idle(s32(handle_slot(handle)));
}

// @gow1 003f21e8 @gow2 0045c4b8  files[file_count]: loop_count = count; loop_accum = count (<0) or count+loop_base
void set_loop_count(u32 handle, s32 count) {
    auto* s = reinterpret_cast<Stream*>(get_handler(handle));
    if (s == nullptr) return;
    const s32 r = sys_lwmutex_lock(&s->lock2, 10000000);
    if (r != 0) log(2, "Fail: SndStream snd_SetLoopingStreamCount acquire mutex returned %d\n", r);
    QueuedFile& qf = s->files[u32(s->file_count)];
    if (count < 0) {
        qf.loop_accum = count;
    } else {
        qf.loop_accum = count + s32(qf.loop_base);
    }
    qf.loop_count = count;
    const s32 u = sys_lwmutex_unlock(&s->lock2);
    if (u != 0) log(2, "SndStream snd_SetLoopingStreamCount release mutex returned %d\n", u);
}

namespace {

// stream lock already held
void pause_refresh_voices(Stream* s, Handler* h) {
    if (s32(s->voices[0]) <= -1) return;
    QueuedFile& qf = s->files[u32(s->file_sel)];
    if (!qf.timing_ready) return;
    tick_lock();
    const s16 vol_save = s16(h->vol);
    const u32 mode = u32(get_playback_mode());
    if ((mode & 0x8003) != 0 && u32(qf.channels) > 2 && s->skip_mc_vol_atten == 0) {
        h->vol = s16(s32(f32(s32(vol_save)) * 0.730000019f));
    }
    if (u32(qf.channels) != 0) {
        for (u32 i = 0; i < u32(qf.channels); ++i) update_voice_volume(s32(s->voices[i]), 1);
    }
    h->vol = vol_save;
    tick_unlock();
}

}  // namespace

// @gow1 003f2328 @gow2 0045c5f8  pause=1 only runs when state==1 (stop in progress): clear pause bits; else refresh voices
void pause(Handler* h, s32 paused) {
    auto* s = reinterpret_cast<Stream*>(h);
    if (paused) {
        if (u32(s->state) != 1) return;
        log(3, "SND_STREAM: Pause request during stop operation. Ignored.\n");
        h->flags = u8(h->flags & ~3);
    }
    if (s32(s->voices[0]) <= -1) return;
    mutex_lock(&s->lock);
    pause_refresh_voices(s, h);
    mutex_unlock(&s->lock);
}

// @gow1 003f2520 @gow2 0045c7f0
void stop(Handler* h, s32 immediate) {
    auto* s = reinterpret_cast<Stream*>(h);
    mutex_lock(&s->lock);
    s->sync_handle = 0;
    for (s32 i = 0; i < 0x11; ++i) {
        QueuedFile& qf = s->files[i];
        if (qf.flag_300 == 0) continue;
        qf.flag_300 = 0;
        u8* info = qf.info.get();
        if (info) {
            info[4] = 0;
            *reinterpret_cast<be<u32>*>(info + 0x58) = 0;
            *reinterpret_cast<be<u32>*>(info + 0x44) = 0;
        }
    }
    if (u32(g_stream.flag_4) == 0 || (u32(s->flags) & 0x08000000) == 0 || u32(s->state) != 0) {
        immediate = 1;
    }
    if (h->flags & 2) {
        h->flags = u8(h->flags & ~3);
        immediate = 1;
        pause_refresh_voices(s, h);
    }
    tick_lock();
    if (h->parent != nullptr && immediate == 1) detach_from_parent_core(h);
    tick_unlock();
    if (u32(g_stream.flag_4) != 0 && (u32(immediate) | u32(s->state)) == 0) {
        s->state = 3;
    } else {
        s->state = 1;
    }
    mutex_unlock(&s->lock);
}

// @gow1 003f26f8 @gow2 0045c9c8  snd_BufferLoopingStream: queue one StreamParams file onto an existing stream
s32 buffer_looping(Stream* s, StreamParams* p) {
    if (u32(s->current_file) == u32(s->file_count) && (u32(p->flags) & 0x70) == 0) return 0;
    const s32 lr = sys_lwmutex_lock(&s->lock, 10000000);
    if (lr != 0) {
        log(2, "Fail: SndStream snd_BufferLoopingStream acquire mutex returned %d\n", 1);
        as_handler(s)->flags = u8(as_handler(s)->flags & ~4);
        return 0;
    }
    u32 flags = u32(p->flags);
    if (flags & 0x40) {
        s->pending = 0;
        s->current_file = mod17(s32(u32(s->file_count)) + 1);
        flags = u32(p->flags);
    }
    u32 slot;
    if (flags & 0x10) {
        if (u32(s->pending) == 0) {
            slot = u32(s->current_file);
        } else {
            s->pending = u32(s->pending) - 1;
            s32 cur = s32(u32(s->current_file)) - 1;
            if (cur < 0) {
                s->current_file = 0x10;
                slot = 0x10;
            } else {
                s->current_file = u32(cur);
                slot = u32(cur);
            }
            flags = u32(p->flags);
        }
    } else if (flags & 0x20) {
        slot = mod17(s32(u32(s->file_count)) + 1);
    } else {
        slot = u32(s->current_file);
    }
    QueuedFile& qf = s->files[slot];
    if (flags & 2) {
        qf.name[0] = 0;
        qf._108 = u32(p->bin_off);
        qf._10c = u32(p->bin_len);
        qf._110 = 2;
    } else {
        std::strncpy(qf.name, p->filename.get(), 0xff);
        qf.name[0xff] = 0;
        qf._108 = u32(p->_d0);
        qf._10c = 0;
        qf._110 = 0;
    }
    init_queued_file_common(qf, p);
    if ((u32(p->flags) & 0x20) == 0 || u32(s->pending) != 0) {
        u32 next = u32(s->current_file) + 1;
        s->current_file = next;
        if (next > 0x10) s->current_file = 0;
        s->pending = u32(s->pending) + 1;
    }
    const s32 sr = sys_lwcond_signal(&s->wake);
    if (sr != 0) {
        log(2, "Fail: SndStream snd_BufferLoopingStream sys_mutex_unlock returned %d\n", sr);
    }
    const s32 ur = sys_lwmutex_unlock(&s->lock);
    if (ur != 0) log(2, "Fail: SndStream snd_BufferLoopingStream release mutex returned %d\n", ur);
    return 1;
}

// @gow1 003f2b10 @gow2 0045cde0  fill files[current_file] from StreamParams and the handler head
void setup_stream_file(Stream* s, StreamParams* p) {
    Handler* h = as_handler(s);
    QueuedFile& qf = s->files[u32(s->current_file)];
    if (u32(p->flags) & 2) {
        qf.name[0] = 0;
        qf._108 = u32(p->bin_off);
        qf._10c = u32(p->bin_len);
        qf._110 = 2;
    } else {
        std::strncpy(qf.name, p->filename.get(), 0xff);
        qf.name[0xff] = 0;
        qf._108 = u32(p->_d0);
        qf._10c = 0;
        qf._110 = 0;
    }
    qf.io = g_stream.io;
    init_queued_file_common(qf, p);
    qf.flag_300 = 0;
    qf._304 = u32(p->_104);
    s->file_count = u32(s->current_file);
    u32 next = u32(s->current_file) + 1;
    s->current_file = next;
    if (next > 0x10) s->current_file = 0;
    s->_1b8 = 0;
    s->state = 0;
    h->data = 1;
    s->flags = u32(p->flags) & ~4u;
    h->vol_group = s8(s32(p->vol_group));
    const u32 fl = u32(p->flags);
    if (fl & 0x40000000) {
        stream_u16(s, 0xd8) = u16(p->_a4);
        stream_u16(s, 0xda) = u16(p->_a6);
    } else {
        stream_u16(s, 0xd8) = 0;
        stream_u16(s, 0xda) = 0;
    }
    if (fl & 0x20000000) {
        stream_vol_mod(s) = s16(p->vol);
    } else {
        stream_vol_mod(s) = 0x7f;
    }
    h->sound_vol = s16(stream_vol_mod(s));
    if (fl & 0x10000000) {
        stream_vol_base(s) = s16(p->pan);
    } else {
        stream_vol_base(s) = 0;
    }
    h->flags_3d = 0;
    h->sound_pan = s16(stream_vol_base(s));
    if (fl & 8) {
        for (s32 i = 0; i < 8; ++i) s->gains[i] = f32(p->levels[i]);
    } else {
        for (s32 i = 0; i < 8; ++i) s->gains[i] = 1.0f;
    }
    u32 mask = u32(p->mask);
    if (mask == 0) {
        log(3,
            "Warning: stream %d SndStreamStartArgs.mask is 0 - recommend you fill it out with the "
            "appropriate SND_MASK_* values. Attempting backwards compatibility.\n",
            u32(h->handle));
        h->fx_send = f32(p->fx_send);
        for (s32 i = 0; i < 8; ++i) h->fx_gains[i] = f32(p->fx_gains[i]);
        h->vol_scale = f32(p->vol_scale);
        if (f32(h->vol_scale) < 0.0f || f32(h->vol_scale) > 1.0f) h->vol_scale = 1.0f;
        h->vol = s16(p->vol_base);
        h->pan = s16(p->pan_base);
        h->_1e = 0;
        h->_14 = 0;
        h->_8c = u32(p->_14);
        h->_90[0] = f32(p->_18[0]);
        h->_90[1] = f32(p->_18[1]);
        h->_90[2] = f32(p->_18[2]);
        h->_0e = 0x400;
        h->pitch_mod = 0;
        h->_18 = 0x400;
        h->_1a = 0;
        h->_10 = 0;
    } else {
        if (mask & 2) {
            h->pitch_mod = s16(p->pitch_mod);
        } else {
            h->pitch_mod = 0;
        }
        if (mask & 8) {
            h->vol = s16(p->vol_base);
        } else {
            h->vol = 0x400;
        }
        if (mask & 0x30) {
            h->pan = s16(p->pan_base);
        } else {
            h->pan = s16(mask & 0x30);
        }
        if (mask & 0x40) {
            h->_14 = 0;
            h->_1e = s16(p->_50);
        } else {
            h->_1e = s16(mask & 0x40);
            h->_14 = 0;
        }
        if (mask & 0x100) {
            h->_0e = 0x400;
            h->_18 = s16(p->_54);
        } else {
            h->_0e = 0x400;
            h->_18 = 0x400;
        }
        if (mask & 0x200) {
            h->_10 = 0;
            h->_1a = s16(p->_56);
        } else {
            h->_1a = s16(mask & 0x200);
            h->_10 = 0;
        }
        if (mask & 0x400) {
            h->vol_scale = f32(p->vol_scale);
        } else {
            h->vol_scale = 1.0f;
        }
        if (mask & 0x800) {
            h->fx_send = f32(p->fx_send);
        } else {
            h->fx_send = 0.0f;
        }
        if (mask & 0x1000) {
            for (s32 i = 0; i < 8; ++i) h->fx_gains[i] = f32(p->fx_gains[i]);
        } else {
            for (s32 i = 0; i < 8; ++i) h->fx_gains[i] = 0.0f;
        }
        if (mask & 0x1e000) {
            if (mask & 0x2000) {
                copy_vec3(h->vec[0], p->vec[0]);
                h->flags_3d = u32(h->flags_3d) | 1;
            }
            if (mask & 0x4000) {
                copy_vec3(h->vec[1], p->vec[1]);
                h->flags_3d = u32(h->flags_3d) | 2;
            }
            if (mask & 0x8000) {
                copy_vec3(h->vec[2], p->vec[2]);
                h->flags_3d = u32(h->flags_3d) | 4;
            }
            if (mask & 0x10000) {
                copy_vec3(h->vec[3], p->vec[3]);
                h->flags_3d = u32(h->flags_3d) | 8;
            }
            mask = u32(p->mask);
        }
        if (mask & 0x20000) {
            h->range[0] = f32(p->range[0]);
            h->range[1] = f32(p->range[1]);
            h->range_mode = u32(p->range_mode);
            h->flags_3d = u32(h->flags_3d) | 0x10;
            mask = u32(p->mask);
        }
        if (mask & 0x80) {
            h->_8c = u32(p->_14);
            h->_90[0] = f32(p->_18[0]);
            h->_90[1] = f32(p->_18[1]);
            h->_90[2] = f32(p->_18[2]);
        } else {
            h->_8c = 0;
        }
    }
    s->skip_mc_vol_atten = 0;
    s->quit = 0;
    s->seek_aligned = 0;
    s->read_pos = 0;
    s->write_pos = 0;
    s->byte_pos = 0;
    for (be<s32>& v : s->voices) v = -1;
    s->sync_handle = u32(p->queue_handle);
    s->sync_flags = u32(p->_fc);
    s->sync_align = u32(p->_100);
    if (p->queue_mark) h->flags = u8(h->flags | 2);
    s->_1c0 = 1;
}

// @gow1 003f3450 @gow2 0045d720  g_8126ac snd_StartStreamEx: buffer onto sync stream, or alloc a free slot
u32 start_stream(StreamParams* p) {
    const bool has_name = p->filename.get() != nullptr;
    const bool has_bin = u32(p->bin_off) != 0;
    if (has_name == has_bin) return 0;   // exactly one of path / binary
    if (u32(p->queue_handle) != 0) {
        Handler* qh = get_handler(u32(p->queue_handle));
        if (u32(p->sync_handle) == u32(p->queue_handle)) return 0;
        if (qh == nullptr) {
            p->queue_handle = 0;
        } else {
            auto* qs = reinterpret_cast<Stream*>(qh);
            if (qs->files[u32(qs->file_sel)].flag_300 == 0) {
                stop_sound(u32(p->queue_handle));
                p->queue_handle = 0;
            } else {
                p->queue_mark = 1;
            }
        }
    }
    if (u32(p->sync_handle) != 0) {
        Handler* sh = get_handler(u32(p->sync_handle));
        if (sh != nullptr) {
            auto* ss = reinterpret_cast<Stream*>(sh);
            if (u32(ss->sync_handle) != 0) {
                p->queue_handle = u32(ss->sync_handle);
                p->_fc = s32(u32(ss->sync_flags));
                p->_100 = s32(u32(ss->sync_align));
            }
            return u32(buffer_looping(ss, p));
        }
        if (u32(p->flags) & 4) return 0;
    }
    const s32 count = s32(g_stream.stream_count);
    if (count < 1) return 0;
    Stream* streams = g_stream.streams.get();
    Handler* allocated = nullptr;
    for (s32 i = 0; i < count; ++i) {
        Stream* cand = streams + i;
        if (u32(cand->_1c0) != 0) continue;
        bool busy = false;
        for (s32 v = 0; v < 8; ++v) {
            if (s32(cand->voices[v]) > -1) {
                busy = true;
                break;
            }
        }
        if (busy) continue;
        allocated = alloc_handler_in(streams, i, i + 1, kHandlerVagStream, sizeof(Stream), 1);
        if (allocated != nullptr) break;
    }
    if (allocated == nullptr) return 0;
    auto* s = reinterpret_cast<Stream*>(allocated);
    s->current_file = 0;
    setup_stream_file(s, p);
    const s32 lr = sys_lwmutex_lock(&s->lock, 10000000);
    if (lr != 0) {
        log(2, "Fail: SndStream snd_StartStreamEx after PrepStreamController, requestQueueMutex acquire mutex returned %d\n",
            lr);
        as_handler(s)->flags = u8(as_handler(s)->flags & ~4);
        return 0;
    }
    s->pending = 1;
    const s32 sr = sys_lwcond_signal(&s->wake);
    if (sr != 0) {
        log(2, "Fail: SndStream snd_StartStreamEx, requestQueueCond sys_lwcond_signal returned %d\n", sr);
    }
    const s32 ur = sys_lwmutex_unlock(&s->lock);
    if (ur != 0) {
        log(2, "Fail: SndStream snd_StartStreamEx, requestQueueMutex release mutex returned %d\n", ur);
    }
    activate_handler(as_handler(s));
    return u32(as_handler(s)->handle);
}

namespace {

void fill_start_source(StreamParams* p, u32 a, u32 b, u32 flags) {
    if (flags & 2) {
        p->bin_off = a;
        p->bin_len = b;
    } else {
        p->filename = reinterpret_cast<char*>(static_cast<std::uintptr_t>(a));
        p->_d0 = b;
    }
}

}  // namespace

// @gow1 003f3828 @gow2 0045daf8  default_stream_params + vol/pan/group/e4/flags/sync; a/b path or binary
u32 start_args(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 e4, u32 flags, u32 sync) {
    StreamParams p{};
    default_stream_params(&p);
    if (flags & 2) {
        p.bin_off = a;
        p.bin_len = b;
    } else {
        p.filename = reinterpret_cast<char*>(static_cast<std::uintptr_t>(a));
        p._d0 = b;
    }
    p.vol_base = vol;
    p.pan_base = pan;
    p.vol_group = vol_group;
    p._e4 = e4;
    p.flags = flags;
    p.sync_handle = sync;
    return start_stream(&p);
}

// @gow1 003f3900 @gow2 0045dbd0
u32 start_args_sync(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 flags, u32 sync) {
    return start_args(a, b, vol, pan, vol_group, 0, flags, sync);
}

// @gow1 003f3910 @gow2 0045dbe0
u32 start_args_nosync(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 e4, u32 flags) {
    StreamParams p{};
    default_stream_params(&p);
    fill_start_source(&p, a, b, flags);
    p.vol_base = vol;
    p.pan_base = pan;
    p.vol_group = vol_group;
    p._e4 = e4;
    p.flags = flags;
    return start_stream(&p);
}

// @gow1 003f39d8 @gow2 0045dca8
u32 start_args_nosync_e0(u32 a, u32 b, s32 vol, s32 pan, s32 vol_group, u32 flags) {
    return start_args_nosync(a, b, vol, pan, vol_group, 0, flags);
}

// @gow1 003f39e8 @gow2 0045dcb8  like nosync but queue_mark=1 and sets _ec
u32 start_args_marked(u32 a, u32 b, s32 ec, s32 vol, s32 pan, s32 vol_group, u32 e4, u32 flags) {
    StreamParams p{};
    default_stream_params(&p);
    fill_start_source(&p, a, b, flags);
    p.vol_base = vol;
    p.pan_base = pan;
    p.vol_group = vol_group;
    p._e4 = e4;
    p.flags = flags;
    p.queue_mark = 1;
    p._ec = ec;
    return start_stream(&p);
}

// @gow1 003f3ac8 @gow2 0045dd98
u32 start_args_marked_e0(u32 a, u32 b, s32 ec, s32 vol, s32 pan, s32 vol_group, u32 flags) {
    return start_args_marked(a, b, ec, vol, pan, vol_group, 0, flags);
}

// @gow1 003f4278 @gow2 0045e548  copy n bytes from src[n-1]..src[0] into dst[0..]
void copy_bytes_rev(const void* src, void* dst, s32 n) {
    if (n < 1) return;
    const u8* s = static_cast<const u8*>(src) + n;
    u8* d = static_cast<u8*>(dst);
    do {
        --s;
        *d++ = *s;
        --n;
    } while (n != 0);
}

// @gow1 003f42b8 @gow2 0045e588
u32 bswap_u32(u32 v) {
    u32 tmp = v;
    u32 out = 0;
    copy_bytes_rev(&tmp, &out, 4);
    return out;
}

// @gow1 003f4300 @gow2 0045e5d0
u32 bswap_u32_alt(u32 v) { return bswap_u32(v); }

// @gow1 003f4348 @gow2 0045e618
u16 bswap_u16(u16 v) {
    u16 tmp = v;
    u16 out = 0;
    copy_bytes_rev(&tmp, &out, 2);
    return out;
}

// @gow1 003f4390 @gow2 0045e660
s16 bswap_s16(s16 v) { return s16(bswap_u16(u16(v))); }

// @gow1 003f43d8 @gow2 0045e6a8
s32 fourcc_eq(const void* a, const void* b) {
    const char* pa = static_cast<const char*>(a);
    const char* pb = static_cast<const char*>(b);
    for (s32 i = 0; i < 4; ++i) {
        if (pa[i] != pb[i]) return 0;
    }
    return 1;
}

// @gow1 003f4430 @gow2 0045e700  scan RIFF chunks via FileIo fn[5]=read, fn[4]=seek until fourcc matches
s32 find_riff_chunk(const char* fourcc, u32 fd, FileIo* io, u32 user) {
    using ReadFn = s32(u32, void*, s32, s32*, s32, s32, u32);
    using SeekFn = s64(u32, s64, s32, u32);   // (offset: a 64-bit register on the PS3)
    auto* read_fn = reinterpret_cast<ReadFn*>(static_cast<std::uintptr_t>(u32(io->fn[5])));
    auto* seek_fn = reinterpret_cast<SeekFn*>(static_cast<std::uintptr_t>(u32(io->fn[4])));
    for (;;) {
        char hdr[8];
        s32 got = 0;
        const s32 rr = read_fn(fd, hdr, 8, &got, 0, -4, user);
        if (rr < 0 || got != 8) return 0;
        if (fourcc_eq(hdr, fourcc)) {
            const s64 sr = seek_fn(fd, -8, 1, user);
            return sr < 0 ? 0 : 1;
        }
        u32 size = load_u32(reinterpret_cast<const u8*>(hdr) + 4);   // (lwz)
        size = bswap_u32(size);
        if (size & 1) size += 1;
        const s64 sr = seek_fn(fd, s32(size), 1, user);
        if (sr < 0) return 0;
    }
}

namespace {

void fill_channel_bases(u8** dest, u8* base, u32 pos, u32 span, u32 channels) {
    u8* p = base + pos;
    for (u32 i = 0; i < channels; ++i) {
        dest[i] = p;
        p += span;
    }
}

}  // namespace

// @gow1 003f45c0 @gow2 0045e890  deinterleave PCM16 into planar ring with endian swap; wraps at buf_span
void decode_pcm16(Stream* s, QueuedFile* qf, u32 nbytes) {
    const u32 channels = u32(qf->channels);
    const u32 span = u32(s->buf_span);
    u32 pos = u32(s->read_pos);
    u8* src = s->decode_src.get();
    u8* dest[8]{};
    if (channels != 0) fill_channel_bases(dest, s->buffer.get(), pos, span, channels);

    const u32 sample_bytes = u32(qf->sample_bytes);
    u32 frames = (sample_bytes != 0 && channels != 0) ? (nbytes / sample_bytes) / channels : 0;
    if (sample_bytes != 0 && span / sample_bytes < pos / sample_bytes + frames) {
        const u32 first = (span / sample_bytes) - (pos / sample_bytes);
        for (u32 f = 0; f < first; ++f) {
            for (u32 ch = 0; ch < channels; ++ch) {
                u16 smp = 0;
                std::memcpy(&smp, src + (f * channels + ch) * 2, 2);
                smp = u16((smp >> 8) | (smp << 8));
                std::memcpy(dest[ch] + f * 2, &smp, 2);
            }
        }
        if (channels != 0) fill_channel_bases(dest, s->buffer.get(), 0, span, channels);
        frames -= first;
        src += first * channels * 2;
    }
    for (u32 f = 0; f < frames; ++f) {
        for (u32 ch = 0; ch < channels; ++ch) {
            u16 smp = 0;
            std::memcpy(&smp, src + (f * channels + ch) * 2, 2);
            smp = u16((smp >> 8) | (smp << 8));
            std::memcpy(dest[ch] + f * 2, &smp, 2);
        }
    }
    if (channels != 0) {
        u32 next = pos + nbytes / channels;
        s->read_pos = next - (next / span) * span;
        s->decode_pos = u32(s->decode_pos) + nbytes / channels;
        qf->_118 = u32(qf->_118) + (sample_bytes != 0 ? (nbytes / sample_bytes) / channels : 0);
    }
}

// @gow1 003f4860 @gow2 0045eb30  deinterleave raw bytes (block_bytes per sample group) into the planar ring
void decode_bytes(Stream* s, QueuedFile* qf, u32 nbytes) {
    const u32 channels = u32(qf->channels);
    const u32 span = u32(s->buf_span);
    const u32 bps = u32(qf->block_bytes);
    u32 pos = u32(s->read_pos);
    u8* src = s->decode_src.get();
    u8* dest[8]{};
    if (channels != 0) fill_channel_bases(dest, s->buffer.get(), pos, span, channels);

    u32 frames = channels != 0 ? nbytes / channels : 0;
    if (span < pos + frames) {
        const u32 first = span - pos;
        for (u32 f = 0; f < first;) {
            for (u32 ch = 0; ch < channels; ++ch) {
                for (u32 b = 0; b < bps; ++b) {
                    dest[ch][f + b] = src[ch * bps + b + f * channels];
                }
            }
            f += bps;
        }
        if (channels != 0) fill_channel_bases(dest, s->buffer.get(), 0, span, channels);
        frames -= first;
        src += first * channels;
    }
    for (u32 f = 0; f < frames;) {
        for (u32 ch = 0; ch < channels; ++ch) {
            for (u32 b = 0; b < bps; ++b) {
                dest[ch][f + b] = src[ch * bps + b + f * channels];
            }
        }
        f += bps;
    }
    if (channels != 0) {
        u32 next = pos + nbytes / channels;
        s->read_pos = next - (next / span) * span;
        s->decode_pos = u32(s->decode_pos) + nbytes / channels;
        qf->_118 = u32(qf->_118) + nbytes / channels;
    }
}

// @gow1 003f4ac0 @gow2 0045ed90  seek a PCM16 file to `sec` (clamped / loop-aware)
void seek_pcm(f32 sec, QueuedFile* qf) {
    if (sec < 0.0f) sec = 0.0f;
    const f32 rate = f32(qf->sample_rate_f);
    u32 samples = u32(s32(sec * rate));
    f32 tb_samples = f32(samples);
    if (samples > u32(qf->byte_length)) {
        samples = u32(qf->byte_length);
        tb_samples = f32(samples);
        const s32 loops = s32(qf->loop_count);
        if (loops != 0) {
            tb_samples = 0.0f;
            samples = 0;
            if (loops > 0) qf->loop_count = loops - 1;
        }
    }
    qf->_11c = samples;
    qf->_118 = samples;
    qf->time_base = tb_samples / rate;
    const u32 bytes = samples * 2 * u32(qf->channels);
    using SeekFn = s64(u32, s64, s32, u32);
    auto* seek_fn =
        reinterpret_cast<SeekFn*>(static_cast<std::uintptr_t>(u32(qf->io.get()->fn[4])));
    seek_fn(u32(qf->fd), s64(bytes) + s64(u64(qf->file_base)), 0, u32(qf->_304));
    qf->file_pos = bytes;
}

// @gow1 003f4bf0 @gow2 0045eec0  seek a VAG file to `sec` (28 samples / 16 bytes, aligned to block_bytes)
void seek_vag(f32 sec, QueuedFile* qf) {
    if (sec < 0.0f) sec = 0.0f;
    const f32 rate = f32(qf->sample_rate_f);
    const u32 block = u32(qf->block_bytes);
    u32 samples = u32(s32(sec * rate));
    // samples → VAG frames (28) → bytes (16), then align down to block_bytes
    u32 frames = samples / 28;
    u32 bytes = (frames * 16 / block) * block;
    f32 tb_samples = f32((bytes >> 4) * 28);
    if (bytes > u32(qf->byte_length)) {
        bytes = u32(qf->byte_length);
        tb_samples = f32((bytes >> 4) * 28);
        const s32 loops = s32(qf->loop_count);
        if (loops != 0) {
            tb_samples = 0.0f;
            bytes = 0;
            if (loops > 0) qf->loop_count = loops - 1;
        }
    }
    qf->_118 = bytes;
    qf->_11c = bytes;
    qf->time_base = tb_samples / rate;
    const u32 off = bytes * u32(qf->channels);
    using SeekFn = s64(u32, s64, s32, u32);
    auto* seek_fn =
        reinterpret_cast<SeekFn*>(static_cast<std::uintptr_t>(u32(qf->io.get()->fn[4])));
    seek_fn(u32(qf->fd), s64(off) + s64(u64(qf->file_base)), 0, u32(qf->_304));
    qf->file_pos = off;
}

// @gow1 003f4d60 @gow2 0045f030
s32 dec_open_nop() { return -1; }

// @gow1 003f4d68 @gow2 0045f038
s32 dec_open_nop2() { return -1; }

// @gow1 003f4df0 @gow2 0045f0c0
s32 dec_read_nop() { return -1; }

// @gow1 003f4ea0 @gow2 0045f170
s32 dec_tell_nop() { return -1; }

// (issue #78) a mem-range slot's handle is its address as 32 bits, as on the PS3: the four decoder functions are
// called through the file table with the file functions' arguments (s32* fd out, u32 fd). Storing the 64-bit
// pointer into the caller's 4-byte fd (open_queued_file) wrote 4 bytes past it: the stack check on Linux stopped
// the game at the first sound from memory (a blade swing). (g_9491e0 lies below 4 GiB, as fn_addr needs.)
static u32* dec_slot(u32 h) { return reinterpret_cast<u32*>(static_cast<std::uintptr_t>(h)); }

// @gow1 003f4d70 @gow2 0045f040  allocate a 0x10-byte mem-range slot from g_9491e0 (32 slots)
s32 dec_open_mem(u32 base, s32* out) {
    for (s32 i = 0; i < 0x20; ++i) {
        u32* slot = reinterpret_cast<u32*>(g_9491e0 + i * 0x10);
        if (slot[0] == 0) {
            *out = s32(u32(reinterpret_cast<std::uintptr_t>(slot)));
            slot[0] = base;
            slot[1] = base;
            *reinterpret_cast<u64*>(slot + 2) = 0;
            return 0;
        }
    }
    *out = 0;
    return -2;
}

// @gow1 003f4df8 @gow2 0045f0c8  seek within a mem-range slot; returns offset from base, or -3
// (PC: s64, as the PS3 returns it in a 64-bit register (li r3,-3 / extsw): the callers take slot 4 as a 64-bit seek
// (SeekFn, FileSeekFn), and an s32 -3 read there as 64 bits was 0xfffffffd, so a failed seek looked like success.)
s64 dec_seek_mem(u32 h, s64 off, s32 whence) {
    u32* slot = dec_slot(h);
    const u32 base = slot[0];
    if (base == 0) return -3;
    const u64 size = *reinterpret_cast<u64*>(slot + 2);
    u32 pos = 0;
    if (whence == 1) {
        const u64 next = u64(slot[1]) + u64(off);
        if (u64(base) <= next && next <= u64(base) + size) pos = u32(next);
        else return -3;
    } else if (whence == 0) {
        if (off < 0) return -3;
        const u64 next = u64(base) + u64(off);
        if (next <= u64(base) + size) pos = u32(next);
        else return -3;
    } else if (whence == 2) {
        if (off > 0) return -3;
        const u64 next = u64(base) + size + u64(off);
        if (u64(base) <= next) pos = u32(next);
        else return -3;
    } else {
        return -3;
    }
    slot[1] = pos;
    return s64(s32(pos - base));   // (extsw)
}

// @gow1 003f4ea8 @gow2 0045f178
s32 dec_close_mem(u32 h) {
    u32* slot = dec_slot(h);
    if (*slot == 0) return -5;
    *slot = 0;
    return 0;
}

// @gow1 003f4ed0 @gow2 0045f1a0
s32 dec_ok() { return 0; }

// @gow1 003f6c48 @gow2 00460f18  mem-decoder read: memcpy from [pos, base+size), advance pos; -4 if closed
s32 dec_read_mem(u32 h, void* dst, u32 nbytes, s32* got) {
    u32* slot = dec_slot(h);
    if (slot[0] == 0) return -4;
    const u32 pos = slot[1];
    const u64 end = u64(slot[0]) + *reinterpret_cast<u64*>(slot + 2);
    u32 n = nbytes;
    if (u64(pos) + u64(n) > end) n = u32(end - u64(pos));
    std::memcpy(dst, reinterpret_cast<void*>(static_cast<std::uintptr_t>(pos)), n);
    slot[1] = pos + n;
    if (got) *got = s32(n);
    return 0;
}

namespace {

using FileReadFn = s32(u32 fd, void* buf, s32 size, s32* got, s32 a, s32 b, u32 user);
using FileSeekFn = s64(u32 fd, s64 off, s32 whence, u32 user);
using FileOpenFn = s32(const char* path, s32* fd, s32 mode, s32 flags, u32 user);
using FileCloseFn = s32(u32 fd, u32 user);

FileReadFn* file_read(FileIo* io) {
    return reinterpret_cast<FileReadFn*>(static_cast<std::uintptr_t>(u32(io->fn[5])));
}
FileSeekFn* file_seek(FileIo* io) {
    return reinterpret_cast<FileSeekFn*>(static_cast<std::uintptr_t>(u32(io->fn[4])));
}
FileOpenFn* file_open(FileIo* io) {
    return reinterpret_cast<FileOpenFn*>(static_cast<std::uintptr_t>(u32(io->fn[2])));
}
FileCloseFn* file_close(FileIo* io) {
    return reinterpret_cast<FileCloseFn*>(static_cast<std::uintptr_t>(u32(io->fn[7])));
}


u32 bswap_inplace_u32(u8* p) {
    const u32 v = bswap_u32(load_u32(p));
    store_u32(p, v);
    return v;
}

// skip leftover chunk bytes, 4-aligned (shared by open_xvag_chunks)
s32 skip_chunk_rest(FileIo* io, u32 fd, u32 user, s32 remain) {
    while (remain & 3) ++remain;
    if (remain == 0) return 0;
    const s64 sr = file_seek(io)(fd, remain, 1, user);
    return sr < 0 ? -1 : 0;
}

be<u32> g_xvag_chunk_plugin;   // @gow1 00924a68 @gow2 0094dfe8 fnp*
be<u32> g_xvag_chunk_plugin_arg;  // @gow1 00924a6c @gow2 0094dfec
char g_xvag_plugin_fourcc[4]{};   // @gow1 005346b8 @gow2 0056f968

}  // namespace

// @gow1 003f4f00 @gow2 0045f1d0  read XVAG header into qf+0x160, set format=3
s32 open_xvag(Stream* s, QueuedFile* qf) {
    FileIo* io = qf->io.get();
    s32 got = 0;
    const s32 rr = file_read(io)(u32(qf->fd), qf->_160, 0x118, &got, 0, -4, u32(qf->_304));
    if (rr < 0 || got != 0x118) {
        log(2, "snd_stream: read error\n");
        return 0;
    }

    bswap_inplace_u32(qf->_160 + 4);   // size → byte_length
    bswap_inplace_u32(qf->_160 + 8);   // data offset
    bswap_inplace_u32(qf->_160 + 0xc); // interleave
    bswap_inplace_u32(qf->_160 + 0x10); // sample rate
    const u32 channels = bswap_inplace_u32(qf->_160 + 0x14);
    if (channels != 0) {
        u8* p = qf->_160 + 0x1a;  // 0x17a
        for (u32 i = 0; i < channels && i < 0x40; ++i) {
            const u16 v = bswap_u16(load_u16(p));   // (lhz / sth)
            p[0] = u8(v >> 8);
            p[1] = u8(v);
            p += 4;
        }
    }

    const u32 data_off = load_u32(qf->_160 + 8);
    const s64 sr = file_seek(io)(u32(qf->fd), s32(data_off) - 0x118, 1, u32(qf->_304));
    if (sr < 0) {
        log(2, "snd_stream: seek error\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    const u32 byte_length = load_u32(qf->_160 + 4);
    const u32 interleave = load_u32(qf->_160 + 0xc);
    const u32 rate = load_u32(qf->_160 + 0x10);
    const u32 half_i = interleave >> 1;
    qf->byte_length = byte_length;
    qf->sample_rate = rate;
    qf->channels = channels;
    qf->sample_bytes = 1;
    qf->sample_rate_f = f32(rate);
    // ceil(byte_length / half_i) * half_i * channels
    qf->_134 = ((byte_length + half_i - 1) / half_i) * half_i * channels;

    u32 buf = u32(s->buffer_size);
    const u32 plane = half_i * (channels - 1);
    u32 need = plane + buf / 3 + 0x10;
    if (need > buf) {
        buf += 0x40;
        need = plane + 0x10 + buf / 3;
        while (need > buf) {
            buf += 0x40;
            need = plane + 0x10 + buf / 3;
        }
        log(2, "snd_stream: Read buffer size must be at least %d for %d channels at %d interleave\n",
            buf, channels, half_i);
        return 0;
    }

    const s64 tell = file_seek(io)(u32(qf->fd), 0, 1, u32(qf->_304));
    qf->file_base = u64(u32(tell));
    qf->block_bytes = s32(half_i);
    qf->_11c = 0;
    if (f32(qf->time_base) > 0.0f) seek_vag(f32(qf->time_base), qf);
    qf->timing_ready = 1;
    qf->format = 3;
    return 1;
}

// @gow1 003f5200 @gow2 0045f4d0  VAGp 0x30 header → format=2, mono, block_bytes=1
s32 open_vag(Stream* s, QueuedFile* qf) {
    FileIo* io = qf->io.get();
    u8 hdr[0x30];
    s32 got = 0;
    const s32 rr = file_read(io)(u32(qf->fd), hdr, 0x30, &got, 0, -4, u32(qf->_304));
    if (rr < 0 || got != 0x30) {
        log(2, "snd_stream: read error\n");
        return 0;
    }

    u32 size = load_u32(hdr + 0xc);
    u32 rate = load_u32(hdr + 0x10);
    // LE on disk reads as 'pGAV' under a BE lwz
    if (load_u32(hdr) == 0x70474156u) {
        size = bswap_u32_alt(size);
        rate = bswap_u32_alt(rate);
    }
    if (u32(s->state) == 1) return 0;

    qf->sample_rate = rate;
    qf->byte_length = size;
    qf->channels = 1;
    qf->sample_bytes = 1;
    qf->_134 = size;
    qf->sample_rate_f = f32(rate);

    const s64 tell = file_seek(io)(u32(qf->fd), 0, 1, u32(qf->_304));
    qf->file_base = u64(u32(tell));
    qf->_11c = 0;
    if (f32(qf->time_base) > 0.0f) seek_vag(f32(qf->time_base), qf);
    qf->timing_ready = 1;
    qf->format = 2;
    qf->file_pos = u32(qf->file_pos) + 0x10;
    qf->block_bytes = 1;
    return 1;
}

// @gow1 003f53c8 @gow2 0045f698  RIFF/WAVE PCM16 → format=1, block_bytes=2
s32 open_wav(Stream* s, QueuedFile* qf) {
    FileIo* io = qf->io.get();
    if (!find_riff_chunk("fmt ", u32(qf->fd), io, u32(qf->_304))) {
        log(2, "snd_stream: Missing format chunk\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    u8 fmt[0x18];
    s32 got = 0;
    const s32 rr = file_read(io)(u32(qf->fd), fmt, 0x18, &got, 0, -4, u32(qf->_304));
    if (rr < 0 || got != 0x18) {
        log(2, "snd_stream: read error\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    u32 chunk_size = bswap_u32(load_u32(fmt + 4));
    u32 extra = chunk_size - 0x10;
    if ((extra & 0xff) != 0) {
        if (extra & 1) extra = chunk_size - 0xf;
        file_seek(io)(u32(qf->fd), s32(extra & 0xff), 1, u32(qf->_304));
    }

    u16 audio_fmt = 0;
    audio_fmt = load_u16(fmt + 8);
    audio_fmt = bswap_u16(audio_fmt);
    if (audio_fmt != 1) {
        log(2, "snd_stream: Unsupported wave format\n");
        return 0;
    }

    u16 bits = 0;
    bits = load_u16(fmt + 0x16);
    bits = bswap_u16(bits);
    if (bits != 0x10) {
        log(2, "snd_stream: Unsupported bitsPerSample\n");
        return 0;
    }

    if (!find_riff_chunk("data", u32(qf->fd), io, u32(qf->_304))) {
        log(2, "snd_stream: Missing data chunk\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    u8 data_hdr[8];
    got = 0;
    const s32 rr2 = file_read(io)(u32(qf->fd), data_hdr, 8, &got, 0, -4, u32(qf->_304));
    if (rr2 < 0 || got != 8) {
        log(2, "snd_stream: read error\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    u16 ch = 0;
    ch = load_u16(fmt + 0xa);
    ch = bswap_u16(ch);
    if (u32(ch) > 8) {
        log(2, "snd_stream: Unsupported number of channels\n");
        return 0;
    }

    const u32 rate = bswap_u32(load_u32(fmt + 0xc));
    qf->sample_rate = rate;
    qf->sample_rate_f = f32(rate);
    qf->channels = u32(ch);

    const u32 data_size = bswap_u32(load_u32(data_hdr + 4));
    qf->_134 = data_size;

    u16 bits2 = 0;
    bits2 = load_u16(fmt + 0x16);
    bits2 = bswap_u16(bits2);
    const u32 sample_bytes = u32(bits2) >> 3;
    qf->sample_bytes = sample_bytes;
    qf->byte_length = (sample_bytes != 0 && ch != 0) ? (data_size / sample_bytes) / u32(ch) : 0;

    const s64 tell = file_seek(io)(u32(qf->fd), 0, 1, u32(qf->_304));
    qf->file_base = u64(u32(tell));
    qf->block_bytes = 2;
    qf->_11c = 0;
    if (f32(qf->time_base) > 0.0f) seek_pcm(f32(qf->time_base), qf);
    qf->timing_ready = 1;
    qf->format = 1;
    return 1;
}

// @gow1 003f5780 @gow2 0045fa50  format1: in-place bswap16 of playback samples; else bump _118
void decode_playback_buf(Stream* s, QueuedFile* qf, u32 buf_off, u32 nbytes) {
    const u32 format = u32(qf->format);
    if (format == 1) {
        const u32 sample_bytes = u32(qf->sample_bytes);
        u32 frames = sample_bytes != 0 ? nbytes / sample_bytes : 0;
        u8* p = s->buffer.get() + buf_off;
        for (u32 i = 0; i < frames; ++i) {
            u16 smp = 0;
            std::memcpy(&smp, p + i * 2, 2);
            smp = u16((smp >> 8) | (smp << 8));
            std::memcpy(p + i * 2, &smp, 2);
        }
        qf->_118 = u32(qf->_118) + frames;
        return;
    }
    if (format - 2 <= 2) {
        qf->_118 = u32(qf->_118) + nbytes;
        return;
    }
    log(2, "snd_DecodePlaybackBufferData: unknown file type ID %d\n", format);
}

// @gow1 003f5840 @gow2 0045fb10  claim a free 0x68-byte extra slot (byte[4]==0 → 1); nullptr if none
u8* alloc_extra_slot(Stream* s) {
    mutex_lock(&s->lock);
    const u32 count = u32(g_stream.extra_count);
    if (count == 0) {
        mutex_unlock(&s->lock);
        return nullptr;
    }
    u8* slots = g_stream.extra_slots.get();
    for (u32 i = 0; i < count; ++i) {
        u8* slot = slots + i * 0x68;
        if (slot[4] == 0) {
            slot[4] = 1;
            mutex_unlock(&s->lock);
            return slot;
        }
    }
    mutex_unlock(&s->lock);
    return nullptr;
}

// @gow1 003f5948 @gow2 0045fc18  on loop: bump loop_base, maybe dec loop_count, seek to file_base
s32 loop_seek(Stream* s, QueuedFile* qf) {
    if (mutex_lock(&s->lock2) != 0) return 0;
    const s32 loops = s32(qf->loop_count);
    if (loops == 0) {
        mutex_unlock(&s->lock2);
        return 0;
    }
    qf->loop_base = s32(qf->loop_base) + 1;
    if (loops > 0) qf->loop_count = loops - 1;
    mutex_unlock(&s->lock2);

    FileIo* io = qf->io.get();
    const s64 base = s64(u64(qf->file_base));
    const s64 got = file_seek(io)(u32(qf->fd), base, 0, u32(qf->_304));
    if (got != base) {
        log(2, "snd_stream: seek error in loop\n");
        return -1;
    }
    qf->_118 = 0;
    qf->file_pos = 0;
    s->decode_pos = 0;
    return 1;
}

// @gow1 003f5a78 @gow2 0045fd48  open sibling "%s.mid" into an extra slot; sets info + flag_300
s32 open_mid(Stream* s, QueuedFile* qf) {
    qf->flag_300 = 0;
    u8* slot = alloc_extra_slot(s);
    if (!slot) return 0;

    char path[0x110];
    std::snprintf(path, sizeof(path), "%s.mid", qf->name);

    FileIo* io = qf->io.get();
    s32 fd = 0;
    if (file_open(io)(path, &fd, 0, -7, u32(qf->_304)) < 0) {
        slot[4] = 0;
        return 0;
    }

    const s64 size = file_seek(io)(u32(fd), 0, 2, u32(qf->_304));
    if (size < 0 || size > s64(u32(g_stream.extra_size))) {
        file_close(io)(u32(fd), u32(qf->_304));
        slot[4] = 0;
        return 0;
    }

    file_seek(io)(u32(fd), 0, 0, u32(qf->_304));
    u8* buf = reinterpret_cast<bep<u8>*>(slot)->get();
    s32 got = 0;
    const s32 rr =
        file_read(io)(u32(fd), buf, s32(size), &got, 0, -8, u32(qf->_304));
    file_close(io)(u32(fd), u32(qf->_304));
    if (rr < 0 || u32(got) != u32(size)) {
        slot[4] = 0;
        return 0;
    }

    qf->flag_300 = 1;
    qf->info = slot;
    return 1;
}

// @gow1 003f5c78 @gow2 0045ff48  chunked XVAG (endian bit, fmat/pmod/cpan/0000) → format=4
s32 open_xvag_chunks(Stream* s, QueuedFile* qf) {
    FileIo* io = qf->io.get();
    const u32 fd = u32(qf->fd);
    const u32 user = u32(qf->_304);

    const s64 origin = file_seek(io)(fd, 0, 1, user);
    if (origin < 0) {
        log(2, "snd_stream: seek error\n");
        return 0;
    }

    u8 hdr[0x20];
    s32 got = 0;
    if (file_read(io)(fd, hdr, 0x20, &got, 0, -4, user) < 0 || got != 0x20) {
        log(2, "snd_stream: read error\n");
        return 0;
    }
    if ((hdr[8] & 1) == 0) {
        log(2, "snd_stream: xvag endian mismatch.\n");
        return 0;
    }

    u32 fmat_len = 0;
    u32 fmat_channels = 0;
    u32 fmat_encode = 0;
    u32 fmat_interleave = 0;
    u32 fmat_rate = 0;
    u32 fmat_size = 0;
    const u32 data_off = load_u32(hdr + 4);

    for (;;) {
        if (u32(s->state) == 1) return 0;

        u8 chunk[8]{};
        got = 0;
        if (file_read(io)(fd, chunk, 8, &got, 0, -4, user) < 0 || got != 8) {
            log(2, "snd_stream: read error\n");
            return 0;
        }
        const u32 chunk_size = load_u32(chunk + 4);

        if (fourcc_eq(chunk, "0000")) {
            if (u32(s->state) == 1) return 0;
            const s64 sr = file_seek(io)(fd, origin + s64(data_off), 0, user);
            if (sr < 0) {
                log(2, "snd_stream: seek error\n");
                return 0;
            }
            if (fmat_len == 0) {
                log(2, "snd_stream: missing fmt chunk\n");
                return 0;
            }
            if (fmat_channels > 8) {
                log(2, "snd_stream: Unsupported number of channels\n");
                return 0;
            }
            if (fmat_encode != 6) {
                log(2, "snd_stream: unsupported xvag encode type.\n");
                return 0;
            }

            qf->_134 = fmat_size;
            qf->_11c = 0;
            qf->file_base = u64(u32(origin) + data_off);
            qf->sample_bytes = 1;
            qf->sample_rate = fmat_rate;
            qf->channels = fmat_channels;
            qf->byte_length = fmat_channels != 0 ? fmat_size / fmat_channels : 0;
            qf->sample_rate_f = f32(fmat_rate);
            if (fmat_channels == 1) qf->block_bytes = 0x10;
            else qf->block_bytes = s32(fmat_interleave << 4);

            u32 buf = u32(s->buffer_size);
            const u32 stride = u32(fmat_interleave << 4);
            const u32 plane = (fmat_channels - 1) * stride;
            u32 need = plane + buf / 3 + 0x10;
            if (need > buf) {
                buf += 0x40;
                need = plane + 0x10 + buf / 3;
                while (need > buf) {
                    buf += 0x40;
                    need = plane + 0x10 + buf / 3;
                }
                log(2,
                    "snd_stream: Read buffer size must be at least %d for %d channels at %d "
                    "interleave\n",
                    buf, fmat_channels, stride & ~0xfu);
                return 0;
            }
            if (f32(qf->time_base) > 0.0f) seek_vag(f32(qf->time_base), qf);
            qf->timing_ready = 1;
            qf->format = 4;
            return 1;
        }

        if (fourcc_eq(chunk, "fmat")) {
            u8 body[0x20]{};
            u32 n = chunk_size;
            if (n > 0x1b) n = 0x1c;
            fmat_len = n;
            got = 0;
            if (file_read(io)(fd, body, s32(n), &got, 0, -4, user) < 0 || u32(got) != n) {
                log(2, "snd_stream: read error\n");
                return 0;
            }
            fmat_channels = load_u32(body + 0);
            fmat_encode = load_u32(body + 4);
            fmat_interleave = load_u32(body + 0x10);
            fmat_rate = load_u32(body + 0x14);
            fmat_size = load_u32(body + 0x18);
            if (skip_chunk_rest(io, fd, user, s32(chunk_size) - s32(n)) < 0) {
                log(2, "snd_stream: seek error\n");
                return 0;
            }
            continue;
        }

        if (fourcc_eq(chunk, "pmod")) {
            u8 body[0x18]{};
            u32 n = chunk_size;
            if (n > 0xf) n = 0x10;
            got = 0;
            if (file_read(io)(fd, body, s32(n), &got, 0, -4, user) < 0 || u32(got) != n) {
                log(2, "snd_stream: read error\n");
                return 0;
            }
            if (skip_chunk_rest(io, fd, user, s32(chunk_size) - s32(n)) < 0) {
                log(2, "snd_stream: seek error\n");
                return 0;
            }
            continue;
        }

        if (fourcc_eq(chunk, "cpan")) {
            u8 head[0x10]{};
            got = 0;
            if (file_read(io)(fd, head, 0x10, &got, 0, -4, user) < 0 || got != 0x10) {
                log(2, "snd_stream: read error\n");
                return 0;
            }
            const u32 ch = load_u32(head);
            if (ch > 8) {
                log(2, "snd_stream: Unsupported number of channels\n");
                return 0;
            }
            const u32 bytes = ch << 4;
            got = 0;
            if (file_read(io)(fd, qf->_160 + 0x118, s32(bytes), &got, 0, -4, user) < 0 ||
                u32(got) != bytes) {
                log(2, "snd_stream: read error\n");
                return 0;
            }
            qf->_160[0x198] = 1;  // 0x2f8
            s->skip_mc_vol_atten = 1;
            if (ch != 0) {
                for (u32 i = 0; i < ch; ++i) {
                    const u32 bits = load_u32(qf->_160 + 0x118 + i * 0x10);
                    if (bits + 0x7fffffffu > 1u) {
                        s->skip_mc_vol_atten = 0;
                        break;
                    }
                }
            }
            const s32 remain = s32(chunk_size) - 0x10 - s32(bytes);
            if (skip_chunk_rest(io, fd, user, remain) < 0) {
                log(2, "snd_stream: seek error\n");
                return 0;
            }
            continue;
        }

        // optional plugin chunk, else skip
        if (u32(g_xvag_chunk_plugin) != 0 && fourcc_eq(chunk, g_xvag_plugin_fourcc)) {
            using PluginFn = void(u32, u32, u32, void*, u32, u32);
            auto* desc = reinterpret_cast<u32*>(static_cast<std::uintptr_t>(u32(g_xvag_chunk_plugin)));
            auto* plugin = reinterpret_cast<PluginFn*>(static_cast<std::uintptr_t>(desc[0]));
            const u32 arg = u32(g_xvag_chunk_plugin_arg);
            const u32 stream_word = load_u32(reinterpret_cast<u8*>(s));
            u32 off = 0;
            u8 tmp[0x100];
            while (off < chunk_size) {
                u32 n = chunk_size - off;
                if (n > 0x100) n = 0x100;
                got = 0;
                if (file_read(io)(fd, tmp, s32(n), &got, 0, -4, user) < 0 || u32(got) != n) {
                    log(2, "snd_stream: read error\n");
                    return 0;
                }
                plugin(stream_word, chunk_size, off, tmp, n, arg);
                off += n;
            }
            continue;
        }

        if (skip_chunk_rest(io, fd, user, s32(chunk_size)) < 0) {
            log(2, "snd_stream: seek error\n");
            return 0;
        }
    }
}

// @gow1 003f6498 @gow2 00460768  sniff 12-byte header → open_wav / open_xvag / open_xvag_chunks / open_vag
s32 open_by_magic(Stream* s, QueuedFile* qf) {
    if (u32(s->state) == 1) return 0;

    FileIo* io = qf->io.get();
    u8 hdr[0xc];
    s32 got = 0;
    if (file_read(io)(u32(qf->fd), hdr, 0xc, &got, 0, -4, u32(qf->_304)) < 0 || got != 0xc) {
        log(2, "snd_stream: read error\n");
        return 0;
    }
    if (u32(s->state) == 1) return 0;

    if (fourcc_eq(hdr, "RIFF") && fourcc_eq(hdr + 8, "WAVE")) return open_wav(s, qf);

    auto rewind_and = [&](auto* open_fn) -> s32 {
        const s64 sr = file_seek(io)(u32(qf->fd), -0xc, 1, u32(qf->_304));
        if (sr < 0) {
            log(2, "snd_stream: seek error\n");
            return 0;
        }
        return open_fn(s, qf);
    };

    // binary stores the VPK fourcc as bytes ' ','K','P','V'
    if (fourcc_eq(hdr, " KPV")) return rewind_and(open_xvag);
    if (fourcc_eq(hdr, "XVAG")) return rewind_and(open_xvag_chunks);
    if (fourcc_eq(hdr, "VAGp") || fourcc_eq(hdr, "pGAV")) return rewind_and(open_vag);

    log(2, "snd_stream: Not a valid snd_stream file\n");
    return 0;
}

// @gow1 003f6740 @gow2 00460a10  zero `nbytes` in each channel plane from read_pos (wraps); advance read_pos
void zero_ring(Stream* s, QueuedFile* qf, u32 nbytes) {
    const u32 channels = u32(qf->channels);
    const u32 span = u32(s->buf_span);
    u32 advanced = 0;
    if (channels != 0) {
        for (u32 ch = 0; ch < channels; ++ch) {
            const u32 pos = u32(s->read_pos);
            u8* base = s->buffer.get() + ch * span;
            if (pos + nbytes <= span) {
                std::memset(base + pos, 0, nbytes);
                advanced = pos + nbytes;
            } else {
                const u32 first = span - pos;
                std::memset(base + pos, 0, first);
                const u32 rest = nbytes - first;
                std::memset(base, 0, rest);
                advanced = rest;
            }
        }
    }
    s->read_pos = span != 0 ? advanced % span : 0;
}

// @gow1 003f6878 @gow2 00460b48  open files[file_count] (path or binary), sniff, set ring layout; 0 / -1
s32 open_queued_file(Stream* s) {
    QueuedFile* qf = &s->files[u32(s->file_count)];
    qf->file_pos = 0;
    qf->_118 = 0;

    // open mode: -2 on the first file (prev_format==0), else -3
    const s32 open_flags = u32(s->prev_format) == 0 ? -2 : -3;
    s32 fd_out = -1;

    auto fail_close = [&]() -> s32 {
        FileIo* io = qf->io.get();
        if (io) file_close(io)(u32(qf->fd), u32(qf->_304));
        qf->fd = -1;
        return -1;
    };

    if ((u32(qf->_110) & 2) == 0) {
        qf->io = g_stream.io.get();
        FileIo* io = qf->io.get();
        if (file_open(io)(qf->name, &fd_out, 0, open_flags, u32(qf->_304)) < 0) {
            log(2, "snd_stream: couldn't open file %s\n", qf->name);
            return -1;
        }
        qf->fd = fd_out;
    } else {
        qf->io = &g_decoders;
        FileIo* io = qf->io.get();
        // decoder open: first arg is the binary base (fn[2] == dec_open_mem)
        if (file_open(io)(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(u32(qf->_108))),
                          &fd_out, 0, open_flags, u32(qf->_304)) < 0) {
            log(2, "snd_stream: couldn't open file %s\n", qf->name);
            return -1;
        }
        qf->fd = fd_out;
        qf->_108 = 0;
        u32* slot = dec_slot(u32(fd_out));
        *reinterpret_cast<u64*>(slot + 2) = u64(u32(qf->_10c));
    }

    if (u32(qf->_108) != 0) {
        FileIo* io = qf->io.get();
        const s64 sr = file_seek(io)(u32(qf->fd), s64(u32(qf->_108)), 0, u32(qf->_304));
        if (sr != s64(u32(qf->_108))) {
            log(2, "snd_stream: seek error\n");
            return fail_close();
        }
    }

    if (!open_by_magic(s, qf)) return fail_close();

    if (u32(s->flags) & 0x80) open_mid(s, qf);

    if (u32(s->prev_format) == 0) {
        const u32 ch = u32(qf->channels);
        u32 span = ch != 0 ? u32(s->buffer_size) / ch : 0;
        span &= ~0x7fu;  // align down to 0x80
        s->buf_span = span;

        const u32 format = u32(qf->format);
        if (format - 5u > 1u && ch > 1) {
            u8* mc = alloc_multichannel();
            s->decode_src = mc;
            if (!mc) {
                log(2, "snd_stream: unable to get handle for read buffer.\n");
                return fail_close();
            }
        }

        s->file_sel = u32(s->file_count);
        s->file_end[u32(s->file_count)] = 0;
        const u32 block = u32(qf->block_bytes);
        u32 burst = block != 0 ? (span / 3 / block) * block : 0;
        s->read_pos = 0;
        s->prev_write = 0;
        s->byte_pos = 0;
        s->_1b8 = 0;
        s->write_pos = 0;
        s->burst_bytes = burst * ch;
    } else {
        if (u32(qf->format) != u32(s->prev_format) || u32(qf->channels) != u32(s->prev_channels) ||
            f32(u32(s->prev_rate)) != f32(qf->sample_rate_f)) {
            log(2, "snd_stream: queued file type does not match previous file type.\n");
            return fail_close();
        }
        if (u32(qf->channels) > 1 && !s->decode_src.get() && u32(s->prev_format) - 5u > 1u) {
            log(2, "snd_stream: queued multichannel file cancelled due to missing read buffer.\n");
            return fail_close();
        }
        s->file_end[u32(s->file_count)] = 0;
    }

    const u32 block = u32(qf->block_bytes);
    const u32 span = u32(s->buf_span);
    const u32 need = block << 1;
    if (span < need || (block != 0 && span % block != 0)) {
        log(2, "snd_stream: buffer size needs to be at least %d.\n",
            (need * u32(qf->channels)) & ~1u);
        return fail_close();
    }
    return 0;
}

// @gow1 003f6d10 @gow2 00460fe0  copy block_bytes×channels from decode_src into the planar ring (wrap-aware)
void copy_blocks_to_ring(Stream* s, QueuedFile* qf, u32 nbytes) {
    const u32 channels = u32(qf->channels);
    if (nbytes == 0) {
        if (channels != 0) qf->_118 = u32(qf->_118) + nbytes / channels;
        return;
    }

    u8* src = s->decode_src.get();
    u32 done = 0;
    while (done < nbytes) {
        const u32 block = u32(qf->block_bytes);
        const u32 span = u32(s->buf_span);
        const u32 limit = load_u32(qf->_160 + 4);  // XVAG size @qf+0x164
        const u32 dpos0 = u32(s->decode_pos);
        u32 n = block;
        if (dpos0 + block > limit) n = limit - dpos0;

        u32 rpos = u32(s->read_pos);
        u32 advanced_n = n;
        for (u32 ch = 0; ch < channels; ++ch) {
            u8* plane = s->buffer.get() + ch * span;
            u32 copy_n = n;
            u32 src_off = 0;
            u32 ring_off = rpos;
            if (rpos + copy_n > span) {
                const u32 first = span - rpos;
                std::memcpy(plane + rpos, src + src_off, first);
                copy_n -= first;
                src_off = first;
                ring_off = 0;
                advanced_n = copy_n;
                rpos = 0;
                if (ch == channels - 1) s->decode_pos = u32(s->decode_pos) + first;
            }
            std::memcpy(plane + ring_off, src + src_off, copy_n);
            src += block;
        }

        const u32 new_pos = rpos + advanced_n;
        s->decode_pos = u32(s->decode_pos) + advanced_n;
        s->read_pos = span != 0 ? new_pos - (new_pos / span) * span : 0;
        done += block * channels;
    }
    if (channels != 0) qf->_118 = u32(qf->_118) + nbytes / channels;
}

// @gow1 003f6f18 @gow2 004611e8  install optional XVAG chunk plugin (fourcc + fnp + arg)
void set_xvag_chunk_plugin(const char* fourcc, u32 fnp, u32 arg) {
    g_xvag_chunk_plugin = fnp;
    g_xvag_chunk_plugin_arg = arg;
    if (!fourcc) return;
    g_xvag_plugin_fourcc[0] = fourcc[0];
    g_xvag_plugin_fourcc[1] = fourcc[1];
    g_xvag_plugin_fourcc[2] = fourcc[2];
    g_xvag_plugin_fourcc[3] = fourcc[3];
}

// @gow1 003f6f58 @gow2 00461228  unreserve voices[0..7] and clear their handler occupancy bits
void release_stream_voices(Stream* s) {
    tick_lock();
    for (s32 i = 0; i < 8; ++i) {
        const s32 v = s32(s->voices[i]);
        if (v != -1) {
            unreserve_voice(v);
            const s32 word = v >> 5;  // toward -∞ for negatives
            s->voices[i] = -1;
            // handler voice mask at +0x24 + word*4 (Handler::voices: big-endian words; a host-order clear took
            // off the wrong bit and left the voice in the set, then the volume update read its null owner)
            auto* mask = reinterpret_cast<be<u32>*>(s->handler + 0x24 + word * 4);
            *mask = u32(*mask) & ~(1u << (u32(v) & 31));
        }
    }
    tick_unlock();
}

// @gow1 003f7028 @gow2 004612f8  close current queued file; if pending, advance queue, else full reset
void close_or_advance_file(Stream* s) {
    QueuedFile* qf = &s->files[u32(s->file_count)];
    if (u32(s->state) == 1) release_stream_voices(s);

    if (s32(qf->fd) != -1) {
        FileIo* io = qf->io.get();
        file_close(io)(u32(qf->fd), u32(qf->_304));
        qf->fd = -1;
    }

    if (u32(s->state) != 1) {
        if (u32(s->pending) != 0) {
            const u32 cur = u32(s->file_count);
            const u32 next = (cur + 1) % 17;
            s->file_end[cur] = u32(qf->byte_length);
            s->file_count = next;
            s->prev_format = u32(qf->format);
            s->read_pos = u32(s->_144);
            s->prev_channels = u32(qf->channels);
            s->prev_rate = u32(s32(f32(qf->sample_rate_f)));
            return;
        }
        release_stream_voices(s);
    }

    if (s->decode_src.get()) {
        free_multichannel(s->decode_src.get());
        s->decode_src = nullptr;
    }
    for (u32 i = 0; i < 17; ++i) s->files[i].timing_ready = 0;

    s->_1c0 = 0;
    s->current_file = 0;
    s->handler[0x22] = u8(s->handler[0x22] & ~0x04);  // clear bit 2
    s->file_count = 0;
    s->file_sel = 0;
    s->pending = 0;
    s->prev_format = 0;
    s->thread_running = 1;
    s->state = 1;
}

// @gow1 003f17f8 @gow2 0045bac8
s32 default_params(Params* p) {
    if (u32(p->size) != 0x34) return -7;
    p->priority = 0x191;
    p->tick_rate = 60.0f;
    p->_10 = 0x193;
    p->_0c = 0x192;
    p->extra_size = 0x800;
    p->log_level = 3;
    p->extra_count = 0;
    p->flags = 0;
    p->_04 = 0;
    p->_14 = 0;
    p->multichannel_count = 0;
    p->mp3_count = 0;
    return 0;
}

// @gow1 003f2170 @gow2 0045c440
void log(s32 level, const char* fmt, ...) {
    if (s32(g_log_level) < level) return;
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(g_log_buffer, sizeof(g_log_buffer), fmt, ap);
    va_end(ap);
    print("%s", g_log_buffer);
}

// @gow1 003f3fd8 @gow2 0045e2a8  0, or -7 (bad arguments), -5 (started already), -3 (no memory), -4 (no threads)
s32 init(s32 handle_count, u32 buffer_size, Params* p) {
    if (handle_count <= 0) {
        log(2, "Can't initialize; handleCount must be > 0\n");
        return -7;
    }
    if (buffer_size == 0) {
        log(2, "Can't initialize; buffer size must be > 0\n");
        return -7;
    }
    g_log_level = p->log_level;
    log(1, "snd_stream v%d.%d.%d", 4, 2, 0);
    log(1, ", built %s at %s\n", "Jun 24 2008", "22:57:58");
    const u32 v = get_scream_version();
    log(1, "Compiled against Scream v%d.%d.%d\n", (v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff);
    g_stream.io = &g_default_file_io;
    if (s32(g_stream.stream_count) != 0) return -5;
    if (u32(p->size) != 0x34) return -7;
    if (!allocate(handle_count, buffer_size, p)) return -3;
    const u32 flags = p->flags;
    g_stream.single_thread = 0;
    g_stream.flag_2 = 0;
    if (flags & 1) g_stream.single_thread = 1;
    if (flags & 2) g_stream.flag_2 = 2;
    if (flags & 4) g_stream.flag_4 = 1;
    if (f32(p->tick_rate) <= 0.0f) p->tick_rate = 60.0f;
    const f32 us = 1000000.0f / f32(p->tick_rate);
    g_tick_us = us >= 9.2233720e18f ? u64(s64(us - 9.2233720e18f)) ^ 0x8000000000000000ull : u64(s64(us));
    if (!start_threads(handle_count, p)) {
        release_memory();
        return -4;
    }
    init_handler_pool(reinterpret_cast<Handler*>(g_stream.streams.get()), handle_count, 4, 0x35a8);
    register_handler_type(&g_handler_type);
    g_8126ac.addr = fn_addr(start_stream);
    g_8126b0.addr = fn_addr(default_stream_params);
    g_8126b4.addr = fn_addr(set_track_gains);
    g_8126b8.addr = fn_addr(copy_gains);
    g_812618.addr = fn_addr(file_flag_300);
    g_81261c.addr = fn_addr(service_update);
    g_812620.addr = fn_addr(query_file_info);
    return 0;
}

// @gow1 003fa5f8 @gow2 004648c8  the sys_timer_usleep stub
s32 timer_usleep(u64 us) { return sys_timer_usleep(us); }
// @gow1 003fa718 @gow2 004649e8
s32 mutex_destroy(sys_lwmutex_t* m) { return sys_lwmutex_destroy(m); }

// the lwcond wrappers of snd_stream's OS layer; nothing calls them in this build (the service code calls
// sys_lwcond_* itself)
// @gow1 003fa618 @gow2 004648e8
s32 cond_wait(sys_lwcond_t* c, u64 timeout_us) { return sys_lwcond_wait(c, timeout_us); }
// @gow1 003fa640 @gow2 00464910
s32 cond_signal(sys_lwcond_t* c) { return sys_lwcond_signal(c); }
// @gow1 003fa668 @gow2 00464938
s32 cond_destroy(sys_lwcond_t* c) { return sys_lwcond_destroy(c); }
// @gow1 003fa690 @gow2 00464960  unnamed
s32 cond_create(sys_lwcond_t* c, sys_lwmutex_t* m) {
    sys_lwcond_attribute_t attr{};
    attr.name[0] = 0;
    return sys_lwcond_create(c, m, &attr);
}

// @gow1 003f7208 @gow2 004614d8  one fill pass of the ring. A pending seek (rate != 0) first seeks the file and resets the
// ring and the voices. While the voices play, their playhead (write_pos) is followed: what they consumed
// moves byte_pos on and retires the files they finished (file_end). Then as much of the file as fits in the
// free part of the ring is read (whole blocks; a short burst waits unless the stream is between files or
// flag_2 is 2) with a deadline of the buffered play time in ms, decoded into the planar ring; at the file's
// end loop_seek rewinds (looped: the rest is filled at once) or the stream is done (1). Free space left
// once the file has ended is zeroed (counted in pad_accum; done when the whole ring is padding). Returns
// thread_running (1 = between files), 1 when done, or the reader's negative error.
s32 fill_stream(Stream* s) {
    s32 ret = s32(u32(s->thread_running));
    if (u32(s->_1b8) != 0 && (s->handler[0x22] & 2) != 0) return ret;
    QueuedFile* qf = &s->files[u32(s->file_count)];

    mutex_lock(&s->lock2);
    if (f32(s->rate) != 0.0f) {
        const f32 sec = s->rate;
        const u32 fmt = qf->format;
        if (fmt == 1) {
            seek_pcm(sec, qf);
        } else if (fmt >= 1 && fmt <= 4) {
            seek_vag(sec, qf);
        }
        release_stream_voices(s);
        s->prev_write = 0;
        s->_144 = 0;
        s->byte_pos = 0;
        s->file_end[u32(s->file_sel)] = 0;
        s->rate = 0.0f;
        s->_1b8 = 0;
        s->read_pos = 0;
        s->write_pos = 0;
        s->decode_pos = 0;
    }
    mutex_unlock(&s->lock2);

    if (u32(s->_1b8) != 0) {
        // follow the voices' playhead
        const u32 played = synth_voice_position(u32(s32(s->voices[0])));
        s->write_pos = played;
        if (u32(qf->format) == 1) s->write_pos = played * u32(qf->sample_bytes);
        const u32 wp = s->write_pos;
        const u32 prev = s->prev_write;
        const u32 moved = wp < prev ? wp + (u32(s->buf_span) - prev) : wp - prev;
        if (moved != 0) {
            s->prev_write = wp;
            mutex_lock(&s->lock);
            u32 pos = moved / u32(qf->sample_bytes) + u32(s->byte_pos);
            s->byte_pos = pos;
            u32 sel = s->file_sel;
            u32 end = s->file_end[sel];
            if (end == 0) {
                // NB: checks the decoding file (files[file_count]), not files[file_sel]
                const u32 left = u32(qf->byte_length) - u32(qf->_11c);
                if (pos >= left) {
                    s->byte_pos = pos - left;
                    qf->time_base = 0.0f;
                    qf->_11c = 0;
                }
            } else {
                // retire every file the playhead has passed
                while (end <= pos) {
                    s->file_end[sel] = 0;
                    s->byte_pos = pos - end;
                    s->files[sel].timing_ready = 0;
                    QueuedFile& done = s->files[u32(s->file_sel)];
                    if (done.flag_300 != 0) {
                        done.flag_300 = 0;
                        if (auto* seq = reinterpret_cast<Sequence*>(done.info.get())) {
                            seq->in_use = 0;   // the .mid slot is free again
                            seq->flags = 0;
                            seq->quantize = 0;
                            done.info = nullptr;
                        }
                    }
                    sel = u32(s32(u32(s->file_sel) + 1) % 17);
                    s->file_sel = sel;
                    end = s->file_end[sel];
                    if (end == 0) break;
                    pos = s->byte_pos;
                }
            }
            mutex_unlock(&s->lock);
        }
    }

    const u32 wp = s->write_pos;
    const u32 rp = s->read_pos;
    const u32 free_bytes = rp < wp ? wp - rp : wp + (u32(s->buf_span) - rp);   // per channel plane
    if (u32(s->_1b8) != 0 && rp == wp) return ret;
    const u32 buffered = u32(s->buf_span) - free_bytes;
    u32 frames;   // buffered samples
    if (u32(qf->format) - 2u <= 2u) {
        frames = u32((s32(buffered) / 16) * 28);
    } else {
        frames = buffered / u32(qf->sample_bytes);
    }
    const f32 rate = qf->sample_rate_f;
    const u32 block = qf->block_bytes;
    if (u32(qf->file_pos) >= u32(qf->_134)) {
        qf->file_pos = u32(qf->_134);
        if (u32(s->pending) != 0 && s32(qf->loop_count) == 0) return 1;   // done: the next file waits
    }

    const u32 channels = qf->channels;
    u32 pad = block * (free_bytes / block);   // what is still to fill (per plane)
    u32 plane = pad;                          // per plane bytes this burst reads
    u32 total = pad * channels;               // bytes this burst reads
    bool do_read = false;
    if (total != 0) {
        const u32 left = u32(qf->_134) - u32(qf->file_pos);
        if (total < left) {
            do_read = u32(s->burst_bytes) <= total;
        } else {
            // the file's last burst
            plane = block * (left / channels / block);
            if (s32(channels * plane) != s32(left)) {
                log(2, "snd_stream: Error file data size is not a multiple of the interleave size.\n");
            }
            total = 0;
            if (left != 0) {
                total = left;
                s->burst_bytes = left;
                do_read = true;
            }
        }
    }
    if (!do_read) {
        if (u32(g_stream.flag_2) == 2 && total != 0) {
            do_read = true;
        } else if (ret == 0 && total != 0) {
            return ret;   // wait for a whole burst
        }
    }

    s32 rr = 0;   // the reader's result
    if (do_read) {
        s32 deadline_ms = s32(f32(s32(frames)) / rate * 1000.0f);
        const s32 prio = u32(s->_1b8) == 0 ? -5 : -6;
        FileIo* io = qf->io.get();
        s32 got = 0;
        auto read_error = [&] {
            qf->file_pos = u32(qf->_134);
            pad = 0;
            got = 0;
            log(3, "snd_stream: Error returned from ReadFile\n");
        };
        if (u8* src = s->decode_src.get()) {
            // interleaved source: decode into the planes
            rr = file_read(io)(u32(qf->fd), src, s32(total), &got, deadline_ms, prio, u32(qf->_304));
            if (rr == 0 && s32(total) == got) {
                const u32 fmt = qf->format;
                qf->file_pos = u32(qf->file_pos) + total;
                if (fmt == 1) {
                    decode_pcm16(s, qf, total);
                } else if (fmt == 3) {
                    copy_blocks_to_ring(s, qf, total);
                } else if (fmt == 4) {
                    decode_bytes(s, qf, total);
                }
                s->_144 = u32(s->read_pos);
                pad -= plane;
            } else if (rr == 1) {
                pad = 0;
            } else {
                read_error();
            }
        } else {
            // planar data straight into the ring: up to its end first, then on from read_pos
            u32 at = s->read_pos;
            bool failed = false;
            if (total + at > u32(s->buf_span)) {
                rr = file_read(io)(u32(qf->fd), s->buffer.get() + at, s32(u32(s->buf_span) - at), &got,
                                   deadline_ms, prio, u32(qf->_304));
                if (rr == 0) {
                    const u32 first = u32(s->buf_span) - u32(s->read_pos);
                    if (s32(first) == got) {
                        decode_playback_buf(s, qf, s->read_pos, first);
                        const u32 n = u32(got);
                        qf->file_pos = u32(qf->file_pos) + n;
                        s->read_pos = 0;
                        const u32 samples = u32(qf->format) == 1 ? n / u32(qf->sample_bytes) : (n >> 4) * 28;
                        plane -= n;
                        total -= n;
                        pad -= n;
                        at = s->read_pos;
                        deadline_ms += s32(f32(samples) / f32(qf->sample_rate_f) * 1000.0f);
                    } else {
                        failed = true;
                    }
                } else if (rr == 1) {
                    pad = 0;
                    at = s->read_pos;
                } else {
                    failed = true;
                }
            }
            if (failed) {
                read_error();
                s->_144 = u32(s->read_pos);
            } else if (total == 0 || rr == 1) {
                s->_144 = at;
            } else {
                rr = file_read(io)(u32(qf->fd), s->buffer.get() + at, s32(total), &got, deadline_ms, prio,
                                   u32(qf->_304));
                if (rr == 0 && s32(total) == got) {
                    pad -= plane;
                    decode_playback_buf(s, qf, s->read_pos, total);
                    qf->file_pos = u32(qf->file_pos) + u32(got);
                    const u32 np = (plane + u32(s->read_pos)) % u32(s->buf_span);
                    s->decode_pos = u32(s->decode_pos) + plane;
                    s->read_pos = np;
                    s->_144 = np;
                } else if (rr == 1) {
                    pad = 0;
                    s->_144 = u32(s->read_pos);
                } else {
                    read_error();
                    s->_144 = u32(s->read_pos);
                }
            }
        }
        if (rr >= 0 && u32(qf->file_pos) >= u32(qf->_134)) {
            // the file's end: loop or finish
            qf->file_pos = u32(qf->_134);
            const s32 looped = loop_seek(s, qf);
            if (looped < 0) {
                ret = 1;
            } else if (looped != 0) {
                if (pad != 0) fill_stream(s);   // fill the rest from the loop start (result not used)
                return ret;
            } else if (u32(s->pending) != 0) {
                ret = 1;
            }
        }
    }

    if (pad != 0 && ret == 0) {
        // nothing more to read: silence (the PS3 also passes read_pos, which zero_ring does not use)
        zero_ring(s, qf, pad);
        s->pad_accum = pad + u32(s->pad_accum);
        if (u32(s->pad_accum) >= u32(s->buf_span)) ret = 1;
    }
    if (rr < 0) ret = rr;
    return ret;
}

namespace {

// output positions of the channels when the file gives none (low halves of the words): PCM16 / VAG files
// (formats 1, 2) and format 4 without a "cpan" chunk. -20000 - n are the fixed speaker positions of
// compute_volume_pan (see volume.cpp).
const be<s32> g_channel_pan_default[8] = {   // @gow1 00534658 @gow2 0056f908
    s32(0xffffb1e0), s32(0xffffb1df), s32(0xffffb1dc), s32(0xffffb1db),
    s32(0xffffb1dd), s32(0xffffb1de), s32(0xffffb1da), s32(0xffffb1d9),
};
const be<s32> g_channel_pan_format4[8] = {   // @gow1 00534678 @gow2 0056f928
    s32(0xffffb1e0), s32(0xffffb1df), s32(0xffffb1dd), s32(0xffffb1de),
    s32(0xffffb1dc), s32(0xffffb1db), s32(0xffffb1da), s32(0xffffb1d9),
};

// format 3: a channel's angle in the file header (degrees) to a speaker position; 0 is -20004, other angles
// stay as they are
s32 angle_to_speaker(s16 angle) {
    switch (angle) {
    case 0: return -20004;
    case 0x10e: case 0x14a: return -20000;
    case 0x1e: case 0x5a: return -20001;
    case 0xff: case 0xf0: return -20003;
    case 0x69: case 0x78: return -20002;
    case 0xd2: return -20006;
    case 0x96: return -20007;
    default: return angle;
    }
}

// format 4 "cpan" entry: bit 31 set = a speaker mask (one bit) to a speaker position, else an angle
// (reduced below 360)
s32 cpan_to_speaker(s32 v) {
    if (v < 0) {
        switch (u32(v) & 0x7fffffffu) {
        case 0x10: return -20003;
        case 0x2: return -20001;
        case 0x8: return -20005;
        case 0x1: return -20000;
        case 0x200: return -20006;
        case 0x400: return -20007;
        case 0x20: return -20002;
        default: return -20004;
        }
    }
    if (v > 0x167) v %= 360;
    return v;
}

}  // namespace

// @gow1 003f7c90 @gow2 00461f60  starts one voice per channel of the decoding file (under the tick lock): reserved
// (allocated when the stream's flags have bit 31) in the handler's range, owned by the stream (state 4,
// callback detach_from_parent_locked), playing its channel's plane of the ring looped (PCM16 for format 1,
// else ADPCM) at sample_rate/48000; volume from gains[] (times the header's channel volume for format 3),
// position by format; neutral filter bands / gain, the handler's ADSR (default 0x80ff / 0xdfe0), pitch
// modifier, filters and gain; multi-channel files are attenuated by 0.73 for the volume update unless the
// file says otherwise. Then keys them on together and gives a .mid sequence its start tick. 0, or -1
// (format 0 or > 4, no voice).
s32 start_stream_voices(Stream* s) {
    QueuedFile* qf = &s->files[u32(s->file_count)];
    Handler* h = as_handler(s);
    const f32 pitch_scale = f32(qf->sample_rate_f) / 48000.0f;
    const u32 fmt = qf->format;
    s32 pcm = 0;
    if (fmt == 1) {
        pcm = 1;
    } else if (fmt < 1 || fmt > 4) {
        return -1;
    }
    tick_lock();
    if (u32(qf->channels) != 0) {
        u8* const hdr = reinterpret_cast<u8*>(qf);
        u32 i = 0;
        do {
            s32 v;
            if (s32(u32(s->flags)) < 0) {
                v = alloc_voice(h->vol_group, 0x7f, 0x20);
            } else {
                v = reserve_voice(h->vol_group, 0x7f);
            }
            if (v == -1) {
                tick_unlock();
                return -1;
            }
            const s32 word = v / 32;
            h->voices.bits[word] = u32(h->voices.bits[word]) | (1u << u32(v - word * 32));
            Voice& voice = g_voices[v];
            voice.callback.addr = fn_addr(detach_from_parent_locked);
            voice.owner = h;
            voice._50 = nullptr;
            voice.tone = nullptr;
            voice.flags = 1;
            voice.base_pitch() = pitch_scale;
            voice.priority = 0x7f;
            voice.state = kVoiceStream;
            voice.vol_group = h->vol_group;
            s->voices[i] = v;

            s32 pan = 0;
            f32 vol;
            if (fmt == 3) {
                // per channel: s8 volume at +0x178, s16 angle at +0x17a (4 bytes each)
                if (u32(qf->channels) > 1) {
                    pan = angle_to_speaker(s16(*reinterpret_cast<const be<u16>*>(hdr + 0x17a + i * 4)));
                }
                vol = f32(s8(hdr[0x178 + i * 4])) * f32(s->gains[i]);
            } else {
                if (fmt == 4) {
                    if (hdr[0x2f8] == 0) {
                        if (u32(qf->channels) > 1) pan = u16(u32(g_channel_pan_format4[i]));
                    } else {
                        // the "cpan" entries (0x10 bytes each, first word) at +0x278
                        pan = cpan_to_speaker(s32(*reinterpret_cast<const be<u32>*>(hdr + 0x278 + i * 0x10)));
                    }
                } else if (u32(qf->channels) > 1) {
                    pan = u16(u32(g_channel_pan_default[i]));
                }
                vol = f32(s->gains[i]) * 127.0f;
            }
            voice.stream_vol = s8(s32(vol));
            voice.stream_pan = s16(pan);
            compute_volume_pan(s16(u16(stream_u16(s, 0xdc))), s16(u16(stream_u16(s, 0xde))), voice.stream_vol,
                               s16(pan), 0, &voice.vol, 3);

            const u32 sv = u32(s32(s->voices[i]));
            synth_voice_stop(sv);
            synth_start_voice_sample_looped(sv, u32(s->buf_span) * i + addr_of(s->buffer.get()),
                                            u32(s->buf_span), pcm);
            SynthFilter flat{};
            flat.type = 0;
            flat.p0 = 0.0f;
            flat.p1 = 1000.0f;
            flat.p2 = 0.0f;
            for (s32 band = 0; band <= 3; ++band) synth_set_voice_filter_band(u32(s32(s->voices[i])), band, &flat);
            synth_set_voice_filter_unused(u32(s32(s->voices[i])), &flat);
            SynthGainParams unity{};
            unity.mode = 0;
            unity.gain = 1.0f;
            unity._04 = 1.0f;
            synth_set_voice_gain_params(u32(s32(s->voices[i])), &unity);

            const u16 adsr1 = stream_u16(s, 0xd8);
            const u16 adsr2 = stream_u16(s, 0xda);
            if (adsr1 != 0 || adsr2 != 0) {
                synth_set_voice_adsr(u32(s32(s->voices[i])), adsr1, adsr2);
            } else {
                synth_set_voice_adsr(u32(s32(s->voices[i])), 0x80ff, 0xdfe0);
            }
            const f32 bend = f32(ps3std::pow_d(2.0f, f32(s16(h->pitch_mod)) / 1536.0f));
            synth_set_voice_pitch(u32(s32(s->voices[i])), s32(pitch_scale * bend * 4096.0f));
            if ((h->flags & 2) != 0) synth_silence_voice(u32(s32(s->voices[i])));

            const s16 saved_vol = h->vol;
            const s32 mode = get_playback_mode();
            if ((mode & 0x8003) != 0 && u32(qf->channels) > 2 && s->skip_mc_vol_atten == 0) {
                h->vol = s16(s32(f32(saved_vol) * 0.730000019f));
            }
            synth_set_voice_filter(u32(v), reinterpret_cast<const SynthFilter*>(s->handler + 0x8c));
            if (u32(h->flags_3d) & 1) synth_set_voice_filter_band(u32(v), 0, reinterpret_cast<const SynthFilter*>(&h->vec[0]));
            if (u32(h->flags_3d) & 2) synth_set_voice_filter_band(u32(v), 1, reinterpret_cast<const SynthFilter*>(&h->vec[1]));
            if (u32(h->flags_3d) & 4) synth_set_voice_filter_band(u32(v), 2, reinterpret_cast<const SynthFilter*>(&h->vec[2]));
            if (u32(h->flags_3d) & 8) synth_set_voice_filter_band(u32(v), 3, reinterpret_cast<const SynthFilter*>(&h->vec[3]));
            if (u32(h->flags_3d) & 0x10) {
                synth_set_voice_gain_params(u32(v), reinterpret_cast<const SynthGainParams*>(&h->range[0]));
            }
            ++i;
            update_voice_volume(v, 1);
            h->vol = saved_vol;
        } while (u32(qf->channels) > i);
    }
    start_voices(&h->voices);
    if (file_flag_300(u32(h->handle)) != 0) service_update(u32(h->handle), 0x1046);
    tick_unlock();
    return 0;
}

// @gow1 003f7c40 @gow2 00461f10  keys off the handler's voices (under the tick lock)
void key_off_stream_voices(Stream* s) {
    tick_lock();
    key_off_voices(reinterpret_cast<const VoiceFlags*>(s->handler + 0x24), 0);
    tick_unlock();
}

// @gow1 003f8588 @gow2 00462858  one service pass. A stream between files (thread_running set) takes the next queued file
// (pending - 1) and opens it; then it reads / decodes until the ring is full: quit or state 1 closes the file,
// state 2 waits for the first voice to stop, state 3 keys the voices off first (then 2). The voices start
// with the first full ring. The single service thread does one pass; a stream's own thread sleeps the tick
// and goes on.
void service_stream(Stream* s) {
    if (u32(s->thread_running) != 0) {
        if (mutex_lock(&s->lock) == 0) {
            if (u32(s->pending) == 0) {
                mutex_unlock(&s->lock);
                return;
            }
            s->pending = u32(s->pending) - 1;
            mutex_unlock(&s->lock);
            if (open_queued_file(s) < 0 || u32(s->state) == 1) {
                close_or_advance_file(s);
                return;
            }
            s->decode_pos = 0;
            s->rate = 0.0f;
            s->thread_running = 0;
            s->pad_accum = 0;
        }
    }
    for (;;) {
        if (u32(s->quit) != 0) s->state = 1;
        const s32 active = synth_voice_active(u32(s->voices[0]));
        const u32 st = s->state;
        if (st == 2) {
            if (active == 0) {
                s->state = 1;
                close_or_advance_file(s);
                return;
            }
        } else if (st == 1) {
            close_or_advance_file(s);
            return;
        } else if (st == 3) {
            if (active == 0) {
                s->state = 1;
                close_or_advance_file(s);
                return;
            }
            key_off_stream_voices(s);
            s->state = 2;
        }
        const s32 r = fill_stream(s);
        s->thread_running = r;
        if (r < 0) {
            s->state = 1;
            close_or_advance_file(s);
            return;
        }
        if (r != 0) {
            close_or_advance_file(s);
            return;
        }
        if (u32(s->_1b8) == 0) {
            if (start_stream_voices(s) < 0) {
                s->state = 1;
                close_or_advance_file(s);
                log(2, "snd_stream: unable to start stream voice(s).\n");
                return;
            }
            s->_1b8 = 1;
        }
        if (u32(g_stream.single_thread) != 0) return;
        timer_usleep(u64(g_tick_us));
        if (u32(g_stream.single_thread) != 0) return;
    }
}

// @gow1 003f8990 @gow2 00462c60  the shared service thread (start-up flag 1): every stream in turn, one tick apart, until
// the first stream's quit
void shared_service_thread(u64) {
    Stream* ss = g_stream.streams.get();
    for (s32 i = 0; i < s32(g_stream.stream_count); ++i) {
        ss[i].thread_running = 1;
        ss[i].prev_format = 0;
    }
    while (u32(g_stream.streams.get()->quit) == 0) {
        for (s32 i = 0; i < s32(g_stream.stream_count); ++i) service_stream(g_stream.streams.get() + i);
        timer_usleep(u64(g_tick_us));
    }
    ss = g_stream.streams.get();
    for (s32 i = 0; i < s32(g_stream.stream_count); ++i) {
        ss[i].quit = 0;
        ss[i]._1c0 = 0;
    }
    sys_ppu_thread_exit(1);
}

// @gow1 003f8b10 @gow2 00462de0  stops the service threads (each stream waits until idle; the shared thread stops by the
// first stream), joins them, closes every queued file and destroys the locks (retrying while busy)
void stop_threads() {
    for (s32 i = 0; i < s32(g_stream.stream_count); ++i) {
        if (s64(u64(g_stream.streams.get()[i].thread)) == -1) continue;
        wait_index_idle(i);
        if (u32(g_stream.single_thread) == 0) g_stream.streams.get()[i].quit = 1;
    }
    if (u32(g_stream.single_thread) != 0) g_stream.streams.get()->quit = 1;
    for (s32 i = 0; i < s32(g_stream.stream_count); ++i) {
        if (s64(u64(g_stream.streams.get()[i].thread)) != -1) {
            if (u32(g_stream.single_thread) == 0 || i == 0) {
                be<u64> code;
                sys_ppu_thread_join(u64(g_stream.streams.get()[i].thread), &code);
            }
            Stream* s = g_stream.streams.get() + i;
            s->thread = ~u64(0);
            s->file_count = u32(s32(u32(s->file_count)) % 17);
            for (;;) {
                s = g_stream.streams.get() + i;
                if (u32(s->current_file) == u32(s->file_count)) break;
                QueuedFile* qf = &s->files[u32(s->file_count)];
                if (s32(qf->fd) != -1) {
                    file_close(qf->io.get())(u32(qf->fd), u32(qf->_304));
                    qf->fd = -1;
                }
                s = g_stream.streams.get() + i;
                s->file_count = u32(s->file_count) + 1;
                if (s32(u32(s->file_count)) > 0x10) s->file_count = 0;
            }
        }
        while (sys_lwcond_destroy(&g_stream.streams.get()[i].wake) == s32(0x8001000a)) timer_usleep(10000);
        while (mutex_destroy(&g_stream.streams.get()[i].lock) == s32(0x8001000a)) timer_usleep(10000);
        while (mutex_destroy(&g_stream.streams.get()[i].lock2) == s32(0x8001000a)) timer_usleep(10000);
    }
}

}  // namespace gowc::snd::stream
