// SuperMedo God of War Collection PC - decompiled GOW1: the game's sound start-up (see sound_init.h).
#include "gow1/sound/sound_init.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/scream/bank.h"
#include "gow1/scream/effects.h"
#include "gow1/scream/lr1_reverb.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/stream.h"
#include "gow1/scream/system.h"
#include "gow1/scream/volume.h"
#include "sdk/ps3_api.h"

// not decompiled yet
extern "C" {
extern gowc::bep<gowc::u8> g_00810340;   // the SPURS manager (spurs_manager.cpp): +4 the "BP_Misc" instance
}

namespace gowc::snd::stream {
s32 shutdown();   // 0x3f2008 snd_stream shut-down
}

namespace gowc::sound {

using namespace gowc::ps3;

SoundPlatform g_platform;   // @gow1 00810370 @gow2 00839be8
SmpdShared g_smpd_shared;   // @gow1 00698980 @gow2 007eef40

extern snd::Plugin& g_smpd_plugin;   // smpd.cpp

namespace {

// the files snd_stream reads go through the game's media layer
const snd::stream::FileIo g_stream_file_io = [] {   // @gow1 005316ac @gow2 0056ca60
    snd::stream::FileIo io{};
    io.fn[2] = snd::fnp<void()>::to_addr(reinterpret_cast<void (*)()>(media::stream_file_open));
    io.fn[4] = snd::fnp<void()>::to_addr(reinterpret_cast<void (*)()>(media::stream_file_seek));
    io.fn[5] = snd::fnp<void()>::to_addr(reinterpret_cast<void (*)()>(media::stream_file_read));
    io.fn[7] = snd::fnp<void()>::to_addr(reinterpret_cast<void (*)()>(media::stream_file_close));
    return io;
}();

// SCREAM's memory comes from the BP heap; the third argument, when set, receives the size
// @gow1 001662f0 @gow2 0025c01c
void* scream_alloc(u32 size, u32, u32 size_out) {
    if (size_out != 0) *reinterpret_cast<be<u32>*>(uintptr_t(size_out)) = size;
    return mem::heap_alloc(mem::g_heaps.bp, size, 0x10);
}
// @gow1 00166294 @gow2 0025bfc0
void scream_free(void* p) { mem::free(p); }
// @gow1 001662b8 @gow2 0025bfe4
void* fx_alloc(u32 size, u32 align) { return mem::heap_alloc(mem::g_heaps.bp, size, align); }
// @gow1 00166270 @gow2-open 000f9300 @gow2-open 000f97cc @gow2-open 000fac2c @gow2 0025bf9c
void fx_free(void* p) { mem::free(p); }

}  // namespace

// @gow1 001c0550 @gow2 002b4fc4
void boot_init() { init(0); }

// @gow1 001661a0 @gow2 0025becc  the platform, then the SMPD plugin with its two buffers
s32 init(s32 arg) {
    platform_init(scream_alloc, scream_free, fx_alloc, fx_free);
    SmpdShared& m = g_smpd_shared;
    m.status_size = 0x40;
    m.status_buf = m.status;
    m.state_size = GOWC_PICK(0x560, 0x5c0);
    m.state_buf = m.state;
    m.status_ptr = m.status;
    m.state_ptr = m.state;
    m.arg = arg;
    snd::register_plugin(&g_smpd_plugin);
    const s32 r = snd::plugin_call(0x534d5044, 1, 0x20, addr_of(&m));   // 'SMPD' init
    std::memset(m.status_ptr.get(), 0, 0x40);
    std::memset(m.state_ptr.get(), 0, GOWC_PICK(0x560, 0x5c0));
    return r;
}

// @gow1 00166140 @gow2 0025be6c
s32 smpd_arg() { return g_smpd_shared.arg; }

// @gow1 0016614c @gow2 0025be78
void smpd_update() {
    if (g_smpd_shared.status_ptr != nullptr) snd::plugin_call5(0x534d5044, 9, 0, 0, 0, 0, 0);
}

// @gow1 00274ff8 @gow2 00329220  stereo output, SCREAM, snd_stream, and the LR1 reverb on bus 0
void platform_init(void* (*mem_alloc)(u32, u32, u32), void (*mem_free)(void*), void* (*alloc)(u32, u32),
                   void (*free)(void*)) {
    CellAudioOutConfiguration config{};
    config.channel = 2;
    config.encoder = 0;
    config.downMixer = 0;
    cellAudioOutConfigure(0, &config, nullptr, 0);
    cellAudioInit();
    s32 mode;
    switch (config.channel) {
    case 6: mode = 0x20; break;     // 5.1
    case 8: mode = 0x40; break;     // 7.1
    default: mode = 0x8008; break;  // stereo
    }
    g_platform.spurs = reinterpret_cast<bep<void>*>(g_00810340.get() + 4)->get();
    snd::snd_RegisterMainMemAllocator(mem_alloc, mem_free);
    snd::start_sound_system(0x10000, 100, 0, 2);
    snd::set_playback_mode(mode);

    snd::stream::Params params{};
    params.size = sizeof(params);
    snd::stream::default_params(&params);
    params.multichannel_count = 8;
    params.flags = 0;
    snd::stream::init(8, 0x40000, &params);
    snd::stream::set_file_io(&g_stream_file_io);

    g_platform.fx_alloc = snd::fnp<void*(u32, u32)>::to_addr(alloc);
    g_platform.fx_free = snd::fnp<void(void*)>::to_addr(free);
    snd::lr1_register(reinterpret_cast<snd::FxAllocator*>(&g_platform.fx_alloc));
    snd::Lr1Reverb* reverb = snd::lr1_create_default();
    g_platform.reverb = reverb;
    snd::lr1_set_preset(reverb, 12);
    snd::set_bus_effect(0, g_platform.reverb);
    snd::lr1_set_placement(static_cast<snd::Lr1Reverb*>(g_platform.reverb.get()), 0.0f, 0.0f, 0.0f, 360.0f, 2, -1);
}

// @gow1 00274f60 @gow2 00329188
void platform_shutdown() {
    snd::stream::shutdown();
    snd::lr1_destroy(static_cast<snd::Lr1Reverb*>(g_platform.reverb.get()));
    snd::stop_sound_system();
}

// @gow1 00274f9c @gow2 003291c4
void set_reverb_level(s64 level) {
    const f32 v = f32(level) / 32767.0f;
    snd::lr1_set_placement(static_cast<snd::Lr1Reverb*>(g_platform.reverb.get()), v, v, 0.0f, 360.0f, 2, -1);
}

}  // namespace gowc::sound
