// SuperMedo God of War Collection PC - decompiled GOW1: next-synth's set-up, locks, speaker layout and the
// tick thread (see next_synth.h).
#include <xmmintrin.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "gow1/scream/next_synth.h"

#include <cstring>

#include "sdk/libc.h"
#include "sdk/ps3_api.h"

// not decompiled yet
extern "C" {
extern gowc::be<gowc::s32> g_005329a0;   // the cellAudio port (-1: none)
extern gowc::be<gowc::s32> g_005329a4;   // tick thread wake-ups per second
extern gowc::be<gowc::u32> g_005329a8;   // the block being mixed
}

namespace gowc::snd::nsynth {

using namespace gowc::ps3;

State g_state;     // @gow1 00812700 @gow2 0083bc80
Panner g_panner;   // @gow1 00812810 @gow2 0083bd90

namespace {

// the port (0x812900..)
bep<f32> g_port_buffer;        // @gow1 00812900 @gow2 0083be80
bep<be<u64>> g_read_index;     // @gow1 00812904 @gow2 0083be84
be<u64> g_tick_thread;         // @gow1 00812908 @gow2 0083be88
be<u32> g_tick_running;        // @gow1 00812910 @gow2 0083be90
be<u32> g_mutex;               // @gow1 0081291c @gow2 0083be9c the mixer's lv2 mutex
be<u32> g_cond;                // @gow1 00812920 @gow2 0083bea0
sys_mutex_attribute_t g_mutex_attr;   // @gow1 00812928 @gow2 0083bea8
sys_cond_attribute_t g_cond_attr;     // @gow1 00812950 @gow2 0083bed0
be<u32> g_blocks_mixed;        // @gow1 00812914 @gow2 0083be94 blocks mixed (atomic)
be<u32> g_write_block;         // @gow1 00812968 @gow2 0083bee8
// the 8 fx buses (256 floats each) every block's voices send into: the tick hands its address to the mixer
// (the PS3 loads it from the TOC; the earlier reading of a word here was wrong: 0x812980..0x814980 is this)
alignas(128) f32 g_fx_bus[8 * 256];   // @gow1 00812980 @gow2 0083bf00
be<u32> g_in_init;             // @gow1 00814980 @gow2 0083df00

// the lightweight mutexes (0x814988: {used, pad, sys_lwmutex_t} x 8, 0x20 apart)
struct LockSlot {
    be<u32> used;
    u8 _04[4];
    sys_lwmutex_t mutex;
};
LockSlot g_locks[8];           // @gow1 00814988 @gow2 0083df08
be<u32> g_locks_ready;         // @gow1 00814a88 @gow2 0083e008

// @gow1 003ea6f8 @gow2 004549c8  128-aligned, the malloc'd block's address kept in the word before
void* aligned_alloc(u32 size) {
    auto* raw = static_cast<u8*>(sdk::malloc(size + 0x83));
    const u32 at = (u32(uintptr_t(raw)) + 0x83) & ~0x7fu;
    auto* p = reinterpret_cast<u8*>(uintptr_t(at));
    *reinterpret_cast<bep<u8>*>(p - 4) = raw;
    return p;
}
// @gow1 003ea6c8 @gow2 00454998
void aligned_free(void* p) { sdk::free(reinterpret_cast<bep<u8>*>(static_cast<u8*>(p) - 4)->get()); }

// @gow1 003ea9d4 @gow2 00454ca4
u64 create_thread(const char* name, sys_ppu_thread_entry entry, s32 priority, u32 stack_size) {
    be<u64> id = 0;
    if (sys_ppu_thread_create(&id, entry, 0, priority, stack_size, 1, name) != 0) return 0;
    return id;
}

// @gow1 003e9be0 @gow2 00453eb0  the mixer's mutex and condition variable
void create_sync() {
    g_mutex_attr.protocol = 2;           // SYS_SYNC_PRIORITY
    g_mutex_attr.recursive = 0x20;       // not recursive
    g_mutex_attr.pshared = 0x200;
    g_mutex_attr.adaptive = 0x2000;
    g_mutex_attr.ipc_key = 0;
    g_mutex_attr.flags = 0;
    std::memset(g_mutex_attr.name, 0, sizeof(g_mutex_attr.name));
    g_cond_attr.pshared = 0x200;
    g_cond_attr.flags = 0;
    g_cond_attr.ipc_key = 0;
    std::memset(g_cond_attr.name, 0, sizeof(g_cond_attr.name));
    sys_mutex_create(&g_mutex, &g_mutex_attr);
    sys_cond_create(&g_cond, g_mutex, &g_cond_attr);
}

// @gow1 003e9bd8 @gow2 00453ea8  unused stub next to create_sync
s32 sync_nop() { return 0; }

// @gow1 003e9c74 @gow2 00453f44
u32 destroy_sync() {
    sys_cond_destroy(g_cond);
    sys_mutex_destroy(g_mutex);
    return g_mutex;
}

// Wake the mixer tick: lock, signal the cond, unlock.
// @gow1 003e9cb0 @gow2 00453f80
void sync_signal() {
    sys_mutex_lock(g_mutex, 0);
    sys_cond_signal(g_cond);
    sys_mutex_unlock(g_mutex);
}

// Wait on the mixer cond (caller is woken by sync_signal).
// @gow1 003ea570 @gow2 00454840
void sync_wait() {
    sys_mutex_lock(g_mutex, 0);
    sys_cond_wait(g_cond, 0);
    sys_mutex_unlock(g_mutex);
}

// Port / DMA size words for a speaker mode: 0 = stereo-ish defaults, 1/2 = surround variants.
// @gow1 003ea670 @gow2 00454940
void fill_port_format(s32 mode, be<u32>* out) {
    if (mode == 1 || mode == 2) {
        const u32 n = mode == 1 ? 0x10u : 0x20u;
        out[0] = 0;
        out[1] = 0x80;
        out[2] = n;
        out[3] = n;
        return;
    }
    if (mode != 0) return;
    out[0] = 0x10;
    out[1] = 0x80;
    out[2] = 0x10;
    out[3] = 0x10;
}

// @gow1 003e9d34 @gow2 00454004  an 8-channel port of 8 blocks
s32 open_port() {
    CellAudioPortParam param{};
    param.nChannel = 8;
    param.nBlock = 8;
    param.attr = 0;
    be<u32> port = 0;
    s32 r = cellAudioPortOpen(&param, &port);
    g_005329a0 = s32(u32(port));
    if (r != 0) {
        g_005329a0 = -1;
        cellAudioQuit();
        return -1;
    }
    CellAudioPortConfig config{};
    if (cellAudioGetPortConfig(u32(s32(g_005329a0)), &config) != 0) {
        g_005329a0 = -1;
        cellAudioQuit();
        return -1;
    }
    g_read_index = reinterpret_cast<be<u64>*>(uintptr_t(u32(config.readIndexAddr)));
    g_port_buffer = reinterpret_cast<f32*>(uintptr_t(u32(config.portAddr)));
    return 1;
}

// @gow1 003e9d04 @gow2 00453fd4
s32 close_port() { return cellAudioPortClose(u32(s32(g_005329a0))); }

// @gow1 003ea200 @gow2 004544d0  mixes the blocks between the one the port plays and the one written last; the frames made
// ahead by each slot's generator are kept in step
s32 tick(s32) {
    g_005329a8 = u32(u64(*g_read_index));
    s32 mixed = 0;
    if (!mixer_sync() || g_tick_running == 0) {
        g_005329a4 = 0xf0;
        return 0;
    }
    voice_lock(0, 1);
    u64 time = 0;
    while (u32(g_write_block) != u32(g_005329a8) && mixer_has_room()) {
        State& s = g_state;
        for (u32 i = 0; i < 8; ++i) {
            if (s.generate[i] == nullptr) continue;
            while (s32(s.generated[i]) < s32(s.block_frames)) {
                const s32 at = s.generated[i];
                s.generated[i] = at + s.generate[i]();
            }
            if (s.post[i] != nullptr) s.post[i]();
            s.generated[i] = s32(s.generated[i]) - s32(s.block_frames);
        }
        mixer_mix_block(g_port_buffer.get() + u32(g_write_block) * 0x800, addr_of(g_fx_bus), time);
        const u32 next = u32(g_write_block) + 1;
        g_write_block = next > 7 ? 0 : next;
        time += 0x14d5;
        ++mixed;
    }
    mixer_kick();
    voice_unlock(0);
    // an atomic add on the PS3 (lwarx/stwcx.); only this thread writes it
    g_blocks_mixed = u32(g_blocks_mixed) + u32(mixed);
    g_005329a4 = 0x3c;
    return mixed;
}

// @gow1 003ea5c8 @gow2 00454898  "syn_tick_timer_thread": keeps the port fed
void tick_thread(u64 arg) {
    // PC: the mixing runs on this thread with denormals flushed to zero, as the SPU's single precision
    // does (it has none): a fading reverb tail or filter otherwise ends in denormal floats, each operation on them
    // many times slower on x86, and the mix never reaches true silence
    static const bool keep_denormals = [] { const char* e = std::getenv("GOWC_AUDIO_DENORMALS"); return e && *e == '1'; }();
    if (!keep_denormals) _mm_setcsr(_mm_getcsr() | 0x8040);   // FTZ | DAZ (test aid GOWC_AUDIO_DENORMALS=1: left off)
    s32 a = s32(arg);
    while (g_tick_running) {
        static const bool tl = std::getenv("GOWC_TICKLOG") != nullptr;   // (PC test aid: the tick's timing)
        const auto tk = std::chrono::steady_clock::now();
        tick(a);
        a = 1000000 / s32(g_005329a4);
        const auto t0 = std::chrono::steady_clock::now();
        sys_timer_usleep(u64(u32(a)));
        if (tl) {
            // every 120 ticks: the real sleep and the tick's own time (the voice lock's wait and the mixing); at once:
            // a tick that came late
            using ms = std::chrono::duration<double, std::milli>;
            static auto last = tk;
            static double sum = 0, most = 0, tsum = 0, tmost = 0, last_sleep = 0;
            static u32 n = 0, mixed0 = 0;
            const double gap = ms(tk - last).count(), took = ms(t0 - tk).count();
            if (gap > 30.0 || took > 15.0)
                std::fprintf(stderr, "[ticklog] t %lld late tick: %.1f ms since the last, slept %.1f ms before it, tick took %.1f ms\n",
                             (long long)std::chrono::duration_cast<std::chrono::milliseconds>(tk.time_since_epoch()).count(), gap,
                             last_sleep, took);
            last = tk;
            last_sleep = ms(std::chrono::steady_clock::now() - t0).count();
            sum += last_sleep;
            most = std::max(most, last_sleep);
            tsum += took;
            tmost = std::max(tmost, took);
            if (++n % 120 == 0) {
                std::fprintf(stderr, "[ticklog] 120 ticks: asked %d us, slept %.2f ms avg, %.2f most, blocks mixed %u, tick %.3f ms avg, %.2f most\n",
                             a, sum / 120, most, u32(g_blocks_mixed) - mixed0, tsum / 120, tmost);
                mixed0 = u32(g_blocks_mixed);
                sum = most = tsum = tmost = 0;
            }
        }
    }
    sys_ppu_thread_exit(1);
}

// ---- the hooks init installs
// @gow1 003ea4d4 @gow2 004547a4
s32 init_hook() {
    mixer_init(g_state.dsp_arg, (u32(g_state.flags) >> 16) & 0xff);
    create_sync();
    g_005329a8 = 0;
    g_write_block = 4;
    open_port();
    g_in_init = 1;
    g_tick_running = 1;
    tick(0);
    g_tick_running = 0;
    g_in_init = 0;
    return 1;
}

// @gow1 003e9f30 @gow2 00454200
s32 start_hook() {
    if (!(u32(g_state.flags) & 8)) {
        g_tick_running = 1;
        g_tick_thread = create_thread("syn_tick_timer_thread", tick_thread, g_state.priority, g_state.stack_size);
    }
    cellAudioPortStart(u32(s32(g_005329a0)));
    return 1;
}

// @gow1 003ea650 @gow2 00454920
s32 join_thread(u64 id) {
    be<u64> exit_value;
    return sys_ppu_thread_join(id, &exit_value);
}

// @gow1 003e9e80 @gow2 00454150
s32 stop_hook() {
    g_tick_running = 0;
    cellAudioPortStop(u32(s32(g_005329a0)));
    if (!(u32(g_state.flags) & 8)) join_thread(g_tick_thread);
    while (mixer_busy()) sys_timer_usleep(0x411a);
    return 1;
}

// @gow1 003e9e1c @gow2 004540ec
s32 shutdown_hook() {
    close_port();
    g_005329a0 = -1;
    g_port_buffer = nullptr;
    g_read_index = nullptr;
    destroy_sync();
    mutex_destroy(g_state.lock);
    mixer_shutdown();
    return 1;
}

// @gow1 003ed0cc @gow2 0045739c  the arc from speaker 'prev' to speaker 'i'
void panner_arc(Panner* p, u32 i, u32 prev) {
    if (prev == 0xffffffffu) return;
    f32 d = f32(p->angle[i]) - f32(p->angle[prev]);
    if (prev > i) d += 6.2831855f;
    p->arc_before[i] = d;
    p->arc_after[prev] = d;
    p->inv_before[i] = 16.0f / d;
    p->inv_after[prev] = 16.0f / d;
}

}  // namespace

// @gow1 003e8738 @gow2 00452a08
s32 set_alloc(AllocFn f) {
    g_state.alloc = f;
    return 1;
}
// @gow1 003e874c @gow2 00452a1c
s32 set_free(FreeFn f) {
    g_state.free = f;
    return 1;
}
// @gow1 003e8760 @gow2 00452a30
s32 set_init_hook(Hook f) {
    g_state.init_hook = f;
    return 0;
}
// @gow1 003e8774 @gow2 00452a44
s32 set_start_hook(Hook f) {
    g_state.start_hook = f;
    return 0;
}
// @gow1 003e8788 @gow2 00452a58
s32 set_stop_hook(Hook f) {
    g_state.stop_hook = f;
    return 0;
}
// @gow1 003e879c @gow2 00452a6c
s32 set_shutdown_hook(Hook f) {
    g_state.shutdown_hook = f;
    return 0;
}

// @gow1 003e8618 @gow2 004528e8  a fixed pointer the PS3 binary exposes (0x10500 in the ELF image)
void* build_stamp() { return reinterpret_cast<void*>(uintptr_t(0x10500)); }

// @gow1 003e8624 @gow2 004528f4
s32 start() {
    if (g_state.start_hook) g_state.start_hook();
    g_state.running = 1;
    return 0;
}
// @gow1 003e8680 @gow2 00452950
s32 stop() {
    if (g_state.stop_hook) g_state.stop_hook();
    g_state.running = 0;
    return 0;
}
// @gow1 003e86dc @gow2 004529ac
s32 shutdown() {
    if (g_state.shutdown_hook) g_state.shutdown_hook();
    g_state.initialized = 0;
    return 0;
}
// @gow1 003e8830 @gow2 00452b00  empty stub between shutdown hooks and boot
void boot_nop() {}

// @gow1 003e8834 @gow2 00452b04
s32 boot(u32) {
    if (g_state.init_hook) g_state.init_hook();
    g_state.initialized = 1;
    g_state.running = 0;
    return 0;
}

// @gow1 003e87b0 @gow2 00452a80
s32 get_output(be<f32>* rate, be<s32>* a0, be<u32>* channels, be<s32>* a8) {
    *rate = g_state.sample_rate;
    *a0 = g_state._a0;
    *channels = g_state.channels;
    *a8 = g_state._a8;
    return 0;
}

// @gow1 003e87dc @gow2 00452aac
s32 speaker_mode() {
    switch (u32(g_state.speakers)) {
    case 2: return 0;
    case 4: return 1;
    case 6: return 2;
    case 8: return 3;
    default: return -1;
    }
}

// @gow1 003e8898 @gow2 00452b68
s32 set_speaker_mode(s32 mode) {
    constexpr f32 kPi = 3.14159265f;
    be<f32> angles[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    u32 mask;
    const u32 channels = g_state.channels;
    switch (mode) {
    case 0:   // stereo: left and right
        if (channels < 2) return -1;
        g_state.speakers = 2;
        angles[1] = kPi / 2;            // 0x5020e4
        angles[6] = kPi * 3 / 2;        // 0x5020e8
        mask = 0x42;
        break;
    case 1:   // quad
        if (channels < 4) return -1;
        g_state.speakers = 4;
        angles[1] = kPi / 4;
        angles[2] = kPi * 3 / 4;
        angles[5] = kPi * 5 / 4;
        angles[6] = kPi * 7 / 4;
        mask = 0x66;
        break;
    case 2:   // 5.1
        if (channels < 6) return -1;
        g_state.speakers = 6;
        angles[0] = 0;
        angles[1] = kPi / 3;
        angles[2] = kPi * 3 / 4;
        angles[5] = kPi * 5 / 4;
        angles[6] = kPi * 5 / 3;
        mask = 0xe7;
        break;
    case 3:   // 7.1
        if (channels < 8) return -1;
        g_state.speakers = 8;
        angles[0] = 0;
        angles[1] = kPi / 4;
        angles[2] = 1.9198622f;          // 110 degrees
        angles[3] = 2.6179938f;          // 150
        angles[4] = 3.6651914f;          // 210
        angles[5] = 4.2760568f;          // 245
        angles[6] = kPi * 7 / 4;
        angles[7] = 0;
        mask = 0xff;
        break;
    default: return -1;
    }
    panner_layout(&g_panner, angles, mask);
    return 0;
}

// @gow1 003e8a18 @gow2 00452ce8  odd or zero channel counts become stereo, more than 8 become 8
s32 set_output(f32 rate, s32 a0, u32 channels, s32 a8) {
    g_state._a0 = a0;
    g_state._a8 = a8;
    if (channels == 0 || (channels & 1)) channels = 2;
    else if (channels > 8) channels = 8;
    g_state.channels = channels;
    g_state.sample_rate = rate;
    switch (channels) {
    case 2: set_speaker_mode(0); break;
    case 4: set_speaker_mode(1); break;
    case 6: set_speaker_mode(2); break;
    case 8: set_speaker_mode(3); break;
    default: break;
    }
    return 0;
}

// @gow1 003e8b00 @gow2 00452dd0
s32 set_post(s32 slot, Hook f) {
    voice_lock(0, 1);
    g_state.post[slot] = f;
    voice_unlock(0);
    return 0;
}
// @gow1 003e8b6c @gow2 00452e3c
s32 set_generate(s32 slot, SlotFn f) {
    voice_lock(0, 1);
    g_state.generate[slot] = f;
    voice_unlock(0);
    return 0;
}

// @gow1 003e9fac @gow2 0045427c
s32 init(Config* c) {
    if (u32(c->version) != 2) return -1;
    g_state.flags = c->flags;
    g_state.priority = c->priority;
    if (u32(c->stack_size) == 0) c->stack_size = 0x1000;
    g_state.stack_size = c->stack_size;
    g_state.dsp_arg = c->dsp_arg;
    set_alloc(aligned_alloc);
    set_free(aligned_free);
    set_init_hook(init_hook);
    set_start_hook(start_hook);
    set_stop_hook(stop_hook);
    set_shutdown_hook(shutdown_hook);
    g_state.block_frames = 0x100;
    g_state.lock = mutex_create("nextsynth_voice_lock");
    g_state.lock_depth = 0;
    g_state.lock_owner = 0;
    set_output(48000.0f, 0x20, c->channels, 0);
    return 1;
}

// @gow1 003ed14c @gow2 0045741c @gow1 003ed240  angles clamped to [0, 2pi]; the arcs recomputed when the layout changes
// (0x3ed240 is mid-function; Ghidra split the loop)
void panner_layout(Panner* p, const be<f32>* angles, u32 mask) {
    for (int i = 0; i < 7; ++i) {
        f32 a = angles[i];
        if (6.2831855f - a < 0.0f) a = 6.2831855f;
        if (a < 0.0f) a = 0.0f;
        p->angle[i] = a;
    }
    p->new_mask = mask;
    p->magic = 0xbeefbeefu;
    if (u32(p->mask) == mask) return;
    u32 count = 0, prev = 0xffffffffu, first = 0xffffffffu;
    for (u32 i = 0; i < 7; ++i) {
        if (!((1u << i) & mask)) {
            p->arc_after[i] = 0;
            p->arc_before[i] = 0;
            p->inv_after[i] = 0;
            p->inv_before[i] = 0;
            continue;
        }
        panner_arc(p, i, prev);
        ++count;
        prev = i;
        if (first == 0xffffffffu) first = i;
    }
    if (count > 1) panner_arc(p, first, prev);
    p->mask = mask;
    p->speakers = count;
    p->outputs = count + ((mask >> 7) & 1);
}

// @gow1 003ea894 @gow2 00454b64
s32 mutex_create(const char*) {
    if (!g_locks_ready) {
        for (LockSlot& l : g_locks) l.used = 0;
        g_locks_ready = 1;
    }
    for (s32 i = 0; i < 8; ++i) {
        if (g_locks[i].used) continue;
        sys_lwmutex_attribute_t attr{};
        attr.protocol = 2;       // SYS_SYNC_PRIORITY
        attr.recursive = 0x20;   // not recursive
        if (sys_lwmutex_create(&g_locks[i].mutex, &attr) != 0) return -1;
        g_locks[i].used = 1;
        return i;
    }
    return -1;
}
// @gow1 003ea814 @gow2 00454ae4
void mutex_destroy(s32 i) {
    if (g_locks[i].used && sys_lwmutex_destroy(&g_locks[i].mutex) == 0) g_locks[i].used = 0;
}
// @gow1 003ea778 @gow2 00454a48
void mutex_lock(s32 i) { sys_lwmutex_lock(&g_locks[i].mutex, 0); }
// @gow1 003ea7b4 @gow2 00454a84
s32 mutex_trylock(s32 i) { return sys_lwmutex_trylock(&g_locks[i].mutex) == 0 ? 0 : s32(0x8001000a); }
// @gow1 003ea740 @gow2 00454a10
void mutex_unlock(s32 i) { sys_lwmutex_unlock(&g_locks[i].mutex); }

// @gow1 003ea998 @gow2 00454c68
u64 thread_id() {
    be<u64> id = 0;
    if (sys_ppu_thread_get_id(&id) != 0) id = 0;
    return id;
}

// @gow1 003ea154 @gow2 00454424  recursive for the owning thread
s32 voice_lock(s32, s32 wait) {
    if (thread_id() != u64(g_state.lock_owner)) {
        if (wait == 0) {
            if (mutex_trylock(g_state.lock) == s32(0x8001000a)) return 0;
        } else {
            mutex_lock(g_state.lock);
        }
        g_state.lock_owner = thread_id();
    }
    g_state.lock_depth = s32(g_state.lock_depth) + 1;
    return 1;
}

// @gow1 003ea0d0 @gow2 004543a0
s32 voice_unlock(s32) {
    if (thread_id() == u64(g_state.lock_owner)) {
        g_state.lock_depth = s32(g_state.lock_depth) - 1;
        if (s32(g_state.lock_depth) == 0) {
            g_state.lock_owner = 0;
            mutex_unlock(g_state.lock);
            return 1;
        }
    }
    return 0;
}

}  // namespace gowc::snd::nsynth
