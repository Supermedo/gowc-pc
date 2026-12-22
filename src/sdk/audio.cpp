// SuperMedo God of War Collection PC - cellAudio and cellAudioOut: the PS3 audio ports, played through the
// Windows default render device (WASAPI shared mode; waveOut when WASAPI cannot be opened).
//
// (PC feature) The output follows Windows' default device while the game runs (DeviceWatch).
//
// A PS3 port is a ring of nBlock blocks of 256 frames (float, nChannel interleaved). The system reads one
// block every 256/48000 s and advances the port's read index (a u64 the game polls: the block being read, 0..nBlock-1). Here a host thread does
// the same: it takes the block at the read index, mixes it down to stereo and hands it to the device, paced
// by the device: WASAPI wakes the thread through its event and takes whole blocks while its 40 ms buffer has
// room; waveOut keeps eight 16-bit blocks queued. With GOWC_HEADLESS set there is no device; the thread keeps
// the pace with the clock.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <objbase.h>
#include <mmreg.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#else
#include "platform/linux_compat.h"
#include "platform/linux_sdl3.h"
#endif

#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>

#include "gowc/arena.h"
#include "sdk/ps3_api.h"
#include "platform/harness/harness.h"
#include "platform/pc_sound.h"
#include "platform/settings.h"
#include "platform/window.h"

#pragma comment(lib, "winmm.lib")

using namespace gowc;
using namespace gowc::ps3;

namespace {

constexpr s32 CELL_AUDIO_ERROR_ALREADY_INIT = s32(0x80310701), CELL_AUDIO_ERROR_AUDIOSYSTEM = s32(0x80310702),
              CELL_AUDIO_ERROR_NOT_INIT = s32(0x80310703), CELL_AUDIO_ERROR_PARAM = s32(0x80310704),
              CELL_AUDIO_ERROR_PORT_FULL = s32(0x80310705), CELL_AUDIO_ERROR_PORT_ALREADY_RUN = s32(0x80310706),
              CELL_AUDIO_ERROR_PORT_NOT_OPEN = s32(0x80310707), CELL_AUDIO_ERROR_PORT_NOT_RUN = s32(0x80310708);

constexpr u32 kFrames = 256;   // per block
constexpr u32 kPorts = 8;
constexpr u32 kQueued = 8;     // device buffers

enum : u32 { kPortClosed = 0, kPortOpen = 1, kPortRunning = 2 };

struct Port {
    std::atomic<u32> state{kPortClosed};
    u32 channels = 0, blocks = 0;
    f32 level = 1.0f;
    f32* buffer = nullptr;      // arena: blocks * kFrames * channels floats
    be<u64>* read_index = nullptr;   // arena
};

std::mutex g_lock;
bool g_init = false;
std::atomic<bool> g_quit{false};
Port g_ports[kPorts];
be<u64>* g_indices = nullptr;   // the ports' read indices (arena, 16 x u64 like the PS3's)
std::thread g_thread;

// the next block of every running port, mixed to stereo float, then kHeadroom and the limiter. Both games write
// their stereo mix to the first two channels of an 8-channel port (the other six stay 0) and it is hot: in long
// fights its peaks reach 1.95 (+5.8 dBFS; 166 s of GOW1 and 218 s of GOW2 gameplay, 0.06-0.12% of the
// samples over 1.0). kHeadroom (-4.4 dB, the level the PC port has played at) leaves the limiter
// only the loudest hits: about 1% of the time, at most 1.6 dB.
constexpr f32 kHeadroom = 0.6f;

// a linked stereo peak limiter in place of the old tanh knee (which bent every sample over 0.75: a
// distorted wave on the loud hits). Below kLimit it changes nothing; a peak over it brings the gain down over the
// kLook frames before it (the output is kLook frames, 1 ms, late) and the gain comes back with a 60 ms release.
// A gain that moves, never a bent wave.
struct Limiter {
    static constexpr u32 kLook = 48;
    static constexpr u32 kSpan = kLook + 1;
    static constexpr f32 kLimit = 0.97f;
    f32 delay[kSpan][2] = {};   // the input of the last kSpan frames
    f32 need[kSpan];            // each frame's gain to stay under kLimit
    f32 held[kSpan];            // the least `need` over the look-ahead, per frame
    u32 at = 0;
    f32 reduction = 0.0f;       // 1 - the gain (kept as the reduction: it fades to exactly 0, the gain to exactly 1)
    f32 keep = 0.0f;            // the release: the share of the reduction kept per frame
    u32 active = 0;             // (GOWC_AUDIOLOG) frames with the gain under 1, and the least gain
    f32 least = 1.0f;
    Limiter() {
        for (u32 i = 0; i < kSpan; ++i) need[i] = held[i] = 1.0f;
        keep = std::exp(-1.0f / (0.060f * 48000.0f));
    }
    void run(f32* lr, u32 frames) {
        for (u32 f = 0; f < frames; ++f) {
            const f32 l = lr[f * 2], r = lr[f * 2 + 1];
            const f32 peak = std::max(l < 0 ? -l : l, r < 0 ? -r : r);
            need[at] = peak > kLimit ? kLimit / peak : 1.0f;
            f32 m = 1.0f;
            for (u32 i = 0; i < kSpan; ++i) m = std::min(m, need[i]);
            held[at] = m;
            // the box average of the held minimum over the look-ahead: every value it spans is at or under the gain
            // the frame coming out of the delay needs, so that frame stays under kLimit
            f32 sum = 0.0f;
            for (u32 i = 0; i < kSpan; ++i) sum += held[i];
            const f32 want = 1.0f - sum / f32(kSpan);   // (all 1: exactly 0)
            reduction = want > reduction ? want : want + (reduction - want) * keep;
            if (reduction < 1e-9f) reduction = 0.0f;
            const f32 gain = 1.0f - reduction;
            const u32 out = (at + 1) % kSpan;   // the oldest frame, kLook back
            const f32 dl = delay[out][0], dr = delay[out][1];
            delay[at][0] = l;
            delay[at][1] = r;
            at = out;
            lr[f * 2] = dl * gain;
            lr[f * 2 + 1] = dr * gain;
            if (gain < 0.9999f) ++active;
            least = std::min(least, gain);
        }
    }
};
Limiter g_limiter;
f32 g_focus_gain = 1.0f;   // (Background Audio Off) 0 while the window is in the background, faded over a block

// ---- (test aids) GOWC_WAVDUMP=<path prefix>: <prefix>_port.wav, the first running port's blocks as
// the game wrote them (all its channels), and <prefix>_mix.wav, the stereo mix as handed to the device (float
// WAVs, 48 kHz; the headers are kept current about once a second, so a run stopped by its PID leaves whole files).
// GOWC_AUDIOLOG also counts stale blocks: a block taken again with the same contents it had one ring earlier
// (not refilled by the game in time: the PS3's underrun, heard as a repeated block)
struct WavOut {
    FILE* f = nullptr;
    u32 channels = 0, bytes = 0;
    void open(const char* path, u32 ch) {
        f = std::fopen(path, "wb");
        if (!f) return;
        std::setvbuf(f, nullptr, _IOFBF, 1 << 20);
        channels = ch;
        header();
    }
    void header() {
        const u32 rate = 48000, align = channels * 4;
        u8 h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 3, 0};
        const auto put = [&](u32 at, u32 v, u32 n) {
            for (u32 i = 0; i < n; ++i) h[at + i] = u8(v >> (8 * i));
        };
        put(4, 36 + bytes, 4);
        put(22, channels, 2);
        put(24, rate, 4);
        put(28, rate * align, 4);
        put(32, align, 2);
        put(34, 32, 2);
        std::memcpy(h + 36, "data", 4);
        put(40, bytes, 4);
        std::fseek(f, 0, SEEK_SET);
        std::fwrite(h, 1, sizeof h, f);
        std::fseek(f, 0, SEEK_END);
    }
    void write(const f32* v, u32 frames) {
        if (f) bytes += u32(std::fwrite(v, 4, size_t(frames) * channels, f)) * 4;
    }
    void sync() {
        if (!f) return;
        header();
        std::fflush(f);
    }
};

struct Diag {
    bool dump = false, log = false;
    WavOut port, mix;
    f32 raw[kFrames * 8];                // the dumped port's block, native floats
    u32 raw_channels = 0;
    f32 last[kPorts][32][kFrames * 8];   // (GOWC_AUDIOLOG) each port block as last taken: the stale check
    u32 stale = 0, stale_total = 0;
};
Diag* const g_diag = [] {
    const char* dump = std::getenv("GOWC_WAVDUMP");
    const bool log = std::getenv("GOWC_AUDIOLOG") != nullptr;
    if (!(dump && *dump) && !log) return static_cast<Diag*>(nullptr);
    Diag* d = new Diag{};
    d->dump = dump && *dump;
    d->log = log;
    return d;
}();

// (the test aids) a running port's block as it is taken
void diag_port(const Port& p, u32 index, const f32* in, bool& dumped) {
    const u32 n = kFrames * p.channels;
    if (g_diag->dump && !dumped) {
        for (u32 i = 0; i < n; ++i) g_diag->raw[i] = f32(*reinterpret_cast<const be<f32>*>(in + i));
        g_diag->raw_channels = p.channels;
        dumped = true;
    }
    if (g_diag->log && p.blocks <= 32) {
        f32* last = g_diag->last[&p - g_ports][index];
        bool silent = true;   // (a block of zeros or of denormal dust repeats without anyone hearing it)
        for (u32 i = 0; i < n && silent; ++i) silent = std::fabs(f32(*reinterpret_cast<const be<f32>*>(in + i))) < 1e-6f;
        if (!silent && std::memcmp(last, in, n * sizeof(f32)) == 0) {
            static auto prev = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - prev > std::chrono::milliseconds(200))   // (the first of a run of them, timed like [ticklog])
                std::fprintf(stderr, "[audio] t %lld stale port block\n",
                             (long long)std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
            prev = now;
            ++g_diag->stale, ++g_diag->stale_total;
        }
        std::memcpy(last, in, n * sizeof(f32));
    }
}

// (the test aids) the block's mix as handed to the device
void diag_mix(const f32* mix, bool dumped) {
    if (!g_diag->dump) return;
    static bool opened = false;
    if (!opened && dumped) {
        opened = true;
        char path[512];
        std::snprintf(path, sizeof path, "%s_port.wav", std::getenv("GOWC_WAVDUMP"));
        g_diag->port.open(path, g_diag->raw_channels);
        std::snprintf(path, sizeof path, "%s_mix.wav", std::getenv("GOWC_WAVDUMP"));
        g_diag->mix.open(path, 2);
    }
    if (!opened) return;
    static const f32 zero[kFrames * 8] = {};
    g_diag->port.write(dumped && g_diag->raw_channels == g_diag->port.channels ? g_diag->raw : zero, kFrames);
    g_diag->mix.write(mix, kFrames);
    static u32 n = 0;
    if (++n % 188 == 0) {
        g_diag->port.sync();
        g_diag->mix.sync();
    }
}

void mix_block(f32* mix) {
    std::memset(mix, 0, kFrames * 2 * sizeof(f32));
    bool dumped = false;
    for (Port& p : g_ports) {
        if (p.state.load() != kPortRunning) continue;
        const u32 index = u32(u64(*p.read_index)) % p.blocks;
        const f32* in = p.buffer + index * kFrames * p.channels;
        if (g_diag) diag_port(p, index, in, dumped);
        for (u32 f = 0; f < kFrames; ++f, in += p.channels) {
            const auto s = [&](u32 c) { return c < p.channels ? f32(*reinterpret_cast<const be<f32>*>(in + c)) : 0.0f; };
            f32 l = s(0), r = p.channels > 1 ? s(1) : l;
            if (p.channels >= 6) {   // L R C LFE Ls Rs (Lb Rb): the centre and surrounds folded in at -3 dB
                const f32 c = s(2) * 0.7071f;
                l += c + s(4) * 0.7071f + (p.channels >= 8 ? s(6) * 0.7071f : 0.0f);
                r += c + s(5) * 0.7071f + (p.channels >= 8 ? s(7) * 0.7071f : 0.0f);
            }
            mix[f * 2] += l * p.level;
            mix[f * 2 + 1] += r * p.level;
        }
        *p.read_index = u64((index + 1) % p.blocks);   // the block index (0..nBlock-1), as the PS3 keeps it
    }
    static f32 raw_peak = 0.0f, last_v = 0.0f;
    static u32 clipped = 0;
    for (u32 i = 0; i < kFrames * 2; ++i) {
        const f32 v = mix[i] * kHeadroom;
        const f32 a = v < 0 ? -v : v;
        if (a > raw_peak || a != a) raw_peak = a;
        if (a >= 1.0f || a != a) ++clipped;
        last_v = v;
        mix[i] = v != v ? 0.0f : v;   // (a NaN would mute the device)
    }
    platform::pc_sound::mix(mix, kFrames);   // PC feature: the port's own sounds (the trophy chime), before the limiter
    g_limiter.run(mix, kFrames);
    // PC setting (Options > Background Audio Off): silent while the window is in the background (faded
    // over one block, 5 ms, not cut: a cut mid-wave is a click)
    const f32 focus = !platform::settings::get(platform::settings::kBackgroundAudio) && platform::window::exists() &&
                              !platform::window::has_focus()
                          ? 0.0f
                          : 1.0f;
    if (focus != g_focus_gain || focus == 0.0f) {
        const f32 step = (focus - g_focus_gain) / f32(kFrames);
        for (u32 f = 0; f < kFrames; ++f) {
            const f32 g = g_focus_gain + step * f32(f + 1);
            mix[f * 2] *= g;
            mix[f * 2 + 1] *= g;
        }
        g_focus_gain = focus;
    }
    if (g_diag) diag_mix(mix, dumped);
    // (PC diagnostics GOWC_AUDIOLOG: about once a second, the running ports and the mix's peak)
    static const bool audiolog = std::getenv("GOWC_AUDIOLOG") != nullptr;
    if (audiolog) {
        static u32 n = 0;
        static f32 peak = 0.0f;
        for (u32 i = 0; i < kFrames * 2; ++i) peak = std::max(peak, mix[i] < 0 ? -mix[i] : mix[i]);
        if (++n % 188 == 0) {
            u32 running = 0, chans = 0;
            for (Port& p : g_ports)
                if (p.state.load() == kPortRunning) ++running, chans = p.channels;
            gowc::log("[audio] blocks %u, ports running %u (channels %u), peak %.4f raw %g clipped %u last %g stale %u (%u) "
                      "limited %u frames (least gain %.3f)\n",
                      n, running, chans, double(peak), double(raw_peak), clipped, double(last_v), g_diag->stale,
                      g_diag->stale_total, g_limiter.active, double(g_limiter.least));
            raw_peak = 0;
            clipped = 0;
            g_diag->stale = 0;
            g_limiter.active = 0;
            g_limiter.least = 1.0f;
            peak = 0.0f;
        }
    }
}

void mix_block_locked(f32* mix) {
    {
        std::lock_guard<std::mutex> g(g_lock);
        mix_block(mix);
    }
    if (gowc::harness::mute_now()) std::memset(mix, 0, kFrames * 2 * sizeof(f32));   // PC harness: silence while paused
}

#ifdef _WIN32
// the COM GUIDs (spelled out: the MinGW import libraries do not carry all of them)
constexpr GUID kClsidMMDeviceEnumerator = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
constexpr GUID kIidIMMDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
constexpr GUID kIidIAudioClient = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
constexpr GUID kIidIAudioRenderClient = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
constexpr GUID kSubtypeFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

template <class T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// (PC feature) the output follows Windows' default device: a change of the default (the player picks other
// speakers or a headset, or the one in use goes away) is noted here, and the audio thread opens the new one.
// (Called on a Windows thread: it only sets the flag.)
std::atomic<bool> g_device_changed{false};

constexpr GUID kIidIUnknown = {0x00000000, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
constexpr GUID kIidIMMNotificationClient = {0x7991eec9, 0x7e89, 0x4d85, {0x83, 0x90, 0x6c, 0x70, 0x3c, 0xec, 0x60, 0xc0}};

class DeviceWatch final : public IMMNotificationClient {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualGUID(iid, kIidIUnknown) || IsEqualGUID(iid, kIidIMMNotificationClient)) {
            *out = static_cast<IMMNotificationClient*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }    // (a static object)
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && role == eConsole) g_device_changed = true;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
DeviceWatch g_device_watch;

enum class Wasapi { kQuit, kReopen, kFailed };   // kReopen: it played, then the default changed or the device went

// WASAPI shared mode on the default console device (48 kHz float stereo; the audio engine converts to the
// device's mix format), until the game quits, the default device changes or the device goes away.
Wasapi run_wasapi(IMMDeviceEnumerator* en) {
    IMMDevice* dev = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    HANDLE event = nullptr;
    Wasapi result = Wasapi::kFailed;
    do {
        if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) break;
        if (FAILED(dev->Activate(kIidIAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client)))) break;
        WAVEFORMATEXTENSIBLE fmt{};
        fmt.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        fmt.Format.nChannels = 2;
        fmt.Format.nSamplesPerSec = 48000;
        fmt.Format.wBitsPerSample = 32;
        fmt.Format.nBlockAlign = 8;
        fmt.Format.nAvgBytesPerSec = 48000 * 8;
        fmt.Format.cbSize = sizeof(fmt) - sizeof(WAVEFORMATEX);
        fmt.Samples.wValidBitsPerSample = 32;
        fmt.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        fmt.SubFormat = kSubtypeFloat;
        const REFERENCE_TIME buffer_time = 400000;   // 40 ms in 100 ns units
        const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                            AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, buffer_time, 0,
                                      reinterpret_cast<WAVEFORMATEX*>(&fmt), nullptr)))
            break;
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event || FAILED(client->SetEventHandle(event))) break;
        UINT32 capacity = 0;
        if (FAILED(client->GetBufferSize(&capacity)) || capacity < kFrames) break;
        if (FAILED(client->GetService(kIidIAudioRenderClient, reinterpret_cast<void**>(&render)))) break;
        BYTE* data = nullptr;
        if (FAILED(client->Start())) break;
        {
            // (the device's own format: the audio engine converts the 48 kHz stereo to it)
            WAVEFORMATEX* mf = nullptr;
            if (SUCCEEDED(client->GetMixFormat(&mf)) && mf) {
                gowc::log("[audio] WASAPI open (buffer %u frames; device mix %u Hz, %u channels, %u bits)\n", capacity,
                          unsigned(mf->nSamplesPerSec), unsigned(mf->nChannels), unsigned(mf->wBitsPerSample));
                CoTaskMemFree(mf);
            } else {
                gowc::log("[audio] WASAPI open (buffer %u frames)\n", capacity);
            }
        }
        result = Wasapi::kQuit;
        f32 block[kFrames * 2];
        while (!g_quit.load()) {
            WaitForSingleObject(event, 50);
            if (g_device_changed.load()) {
                gowc::log("[audio] the default output device changed: opening it\n");
                result = Wasapi::kReopen;
                break;
            }
            UINT32 padding = 0;
            if (FAILED(client->GetCurrentPadding(&padding))) {   // the device went away
                gowc::log("[audio] the output device went away\n");
                result = Wasapi::kReopen;
                break;
            }
            // whole blocks while the buffer has room (the port's pace is the device's)
            while (capacity - padding >= kFrames && !g_quit.load()) {
                if (FAILED(render->GetBuffer(kFrames, &data))) break;
                mix_block_locked(block);
                std::memcpy(data, block, sizeof(block));
                render->ReleaseBuffer(kFrames, 0);
                padding += kFrames;
            }
        }
        client->Stop();
    } while (false);
    release(render);
    release(client);
    release(dev);
    if (event) CloseHandle(event);
    return result;
}

// waveOut (eight 16-bit blocks queued), or with no device the clock's pace. `retry`: (when WASAPI could not be
// opened) give WASAPI another try when the default device changes, and every 2 s while there is no device at all
void run_waveout(bool headless, bool retry) {
    HWAVEOUT dev = nullptr;
    if (!headless) {
        WAVEFORMATEX fmt{};
        fmt.wFormatTag = WAVE_FORMAT_PCM;
        fmt.nChannels = 2;
        fmt.nSamplesPerSec = 48000;
        fmt.wBitsPerSample = 16;
        fmt.nBlockAlign = 4;
        fmt.nAvgBytesPerSec = 48000 * 4;
        if (waveOutOpen(&dev, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) dev = nullptr;
    }
    static s16 samples[kQueued][kFrames * 2];
    f32 block[kFrames * 2];
    WAVEHDR hdr[kQueued] = {};
    for (u32 i = 0; i < kQueued; ++i) {
        hdr[i].lpData = reinterpret_cast<LPSTR>(samples[i]);
        hdr[i].dwBufferLength = sizeof(samples[i]);
        hdr[i].dwFlags = WHDR_DONE;
        if (dev) waveOutPrepareHeader(dev, &hdr[i], sizeof(WAVEHDR));
    }
    auto next = std::chrono::steady_clock::now();
    const auto give_up = next + std::chrono::seconds(2);
    const auto period = std::chrono::nanoseconds(1'000'000'000ull * kFrames / 48000);
    u32 slot = 0;
    while (!g_quit.load()) {
        if (retry && (g_device_changed.load() || (!dev && std::chrono::steady_clock::now() >= give_up))) break;
        if (dev) {
            if (!(hdr[slot].dwFlags & WHDR_DONE)) {
                Sleep(1);
                continue;
            }
        } else {
            std::this_thread::sleep_until(next);
            next += period;
        }
        mix_block_locked(block);
        for (u32 i = 0; i < kFrames * 2; ++i) samples[slot][i] = s16(block[i] * 32767.0f);
        if (dev) {
            hdr[slot].dwFlags &= ~WHDR_DONE;
            waveOutWrite(dev, &hdr[slot], sizeof(WAVEHDR));
        }
        slot = (slot + 1) % kQueued;
    }
    if (dev) {
        waveOutReset(dev);
        for (auto& h : hdr) waveOutUnprepareHeader(dev, &h, sizeof(WAVEHDR));
        waveOutClose(dev);
    }
}

void audio_thread() {
    // (PC test aid GOWC_MUTE=1: no device, as headless; the ports keep the clock's pace)
    const char* mute = std::getenv("GOWC_MUTE");
    const bool headless = std::getenv("GOWC_HEADLESS") != nullptr || (mute && *mute && *mute != '0');
    if (headless) {
        run_waveout(true, false);
        return;
    }
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    IMMDeviceEnumerator* en = nullptr;
    if (FAILED(CoCreateInstance(kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL, kIidIMMDeviceEnumerator,
                                reinterpret_cast<void**>(&en))))
        en = nullptr;
    const bool watching = en && SUCCEEDED(en->RegisterEndpointNotificationCallback(&g_device_watch));
    while (!g_quit.load()) {
        g_device_changed = false;   // (a change from here on is seen: the device is picked after this)
        const Wasapi r = en ? run_wasapi(en) : Wasapi::kFailed;
        if (r == Wasapi::kQuit) break;
        if (r == Wasapi::kReopen) {
            Sleep(100);   // (a device that went away: Windows picks the new default meanwhile)
            continue;
        }
        // WASAPI could not be opened (no output device, or none that takes a stream): waveOut or the clock keeps
        // the ports going; with the device watch WASAPI gets another try later
        run_waveout(false, watching);
    }
    if (watching) en->UnregisterEndpointNotificationCallback(&g_device_watch);
    release(en);
    if (com) CoUninitialize();
}
#else
void audio_thread() {
    gowc::linux_compat::set_thread_name("gowc audio");
    const char* mute = std::getenv("GOWC_MUTE");
    const bool silent = std::getenv("GOWC_HEADLESS") != nullptr || (mute && *mute && *mute != '0');
    namespace sdl3 = gowc::platform::sdl3;
    sdl3::SDL_AudioStream* stream = nullptr;
    const sdl3::Api& s = sdl3::api();
    if (!silent && sdl3::init_subsystem_locked(sdl3::kInitAudio)) {
        sdl3::SDL_AudioSpec spec{sdl3::kAudioF32LE, 2, 48000};
        stream = s.OpenAudioDeviceStream(sdl3::kAudioDefaultPlayback, &spec, nullptr, nullptr);
        if (stream) {
            s.ResumeAudioStreamDevice(stream);
            gowc::log("[audio] SDL3 playback started (48 kHz stereo float)\n");
        }
    }
    const auto period = std::chrono::nanoseconds(u64(kFrames) * 1000000000ull / 48000ull);
    auto next = std::chrono::steady_clock::now() + period;
    f32 block[kFrames * 2];
    constexpr int kBlockBytes = int(kFrames * 2 * sizeof(f32));
    while (!g_quit.load()) {
        // Always pace by the 48 kHz steady clock so PipeWire/sink suspension can never stall cellAudio events
        const auto now = std::chrono::steady_clock::now();
        if (next > now) {
            std::this_thread::sleep_until(next);
            next += period;
        } else if (now - next > period * 4) {
            next = now + period;
        } else {
            next += period;
        }
        mix_block_locked(block);
        if (stream) {
            const int queued = s.GetAudioStreamQueued(stream);
            if (queued >= 0 && queued < kBlockBytes * 8) {
                s.PutAudioStreamData(stream, block, kBlockBytes);
            }
        }
    }
    if (stream) s.DestroyAudioStream(stream);
}
#endif

}  // namespace

extern "C" {

// @sdk cellAudioInit
s32 cellAudioInit() {
    std::lock_guard<std::mutex> g(g_lock);
    if (g_init) return CELL_AUDIO_ERROR_ALREADY_INIT;
    if (!g_indices) g_indices = static_cast<be<u64>*>(arena::alloc_block(16 * 8, 128));
    std::memset(g_indices, 0, 16 * 8);
    g_init = true;
    g_quit = false;
    g_thread = std::thread(audio_thread);
    return 0;
}

// @sdk cellAudioQuit
s32 cellAudioQuit() {
    {
        std::lock_guard<std::mutex> g(g_lock);
        if (!g_init) return CELL_AUDIO_ERROR_NOT_INIT;
        g_init = false;
        g_quit = true;
    }
    if (g_thread.joinable()) g_thread.join();
    return 0;
}

// @sdk cellAudioPortOpen
s32 cellAudioPortOpen(const CellAudioPortParam* param, be<u32>* port) {
    std::lock_guard<std::mutex> g(g_lock);
    if (!g_init) return CELL_AUDIO_ERROR_NOT_INIT;
    if (!param || !port) return CELL_AUDIO_ERROR_PARAM;
    const u32 channels = u32(u64(param->nChannel)), blocks = u32(u64(param->nBlock));
    if ((channels != 2 && channels != 6 && channels != 8) || (blocks != 2 && blocks != 4 && blocks != 8 &&
                                                              blocks != 16 && blocks != 32))
        return CELL_AUDIO_ERROR_PARAM;
    for (u32 i = 0; i < kPorts; ++i) {
        Port& p = g_ports[i];
        if (p.state.load() != kPortClosed) continue;
        p.channels = channels;
        p.blocks = blocks;
        p.level = (u64(param->attr) & 0x1000) ? f32(param->level) : 1.0f;   // CELL_AUDIO_PORTATTR_INITLEVEL
        const u32 bytes = blocks * kFrames * channels * 4;
        p.buffer = static_cast<f32*>(arena::alloc_block(bytes, 128));
        std::memset(p.buffer, 0, bytes);
        p.read_index = &g_indices[i];
        *p.read_index = 0;
        p.state = kPortOpen;
        *port = i;
        return 0;
    }
    return CELL_AUDIO_ERROR_PORT_FULL;
}

// @sdk cellAudioGetPortConfig
s32 cellAudioGetPortConfig(u32 port, CellAudioPortConfig* config) {
    std::lock_guard<std::mutex> g(g_lock);
    if (!g_init) return CELL_AUDIO_ERROR_NOT_INIT;
    if (port >= kPorts || !config) return CELL_AUDIO_ERROR_PARAM;
    const Port& p = g_ports[port];
    config->readIndexAddr = u32(uintptr_t(p.read_index));
    config->status = p.state.load() == kPortRunning ? 2 : p.state.load() == kPortOpen ? 1 : 0;
    config->nChannel = p.channels;
    config->nBlock = p.blocks;
    config->portSize = p.blocks * kFrames * p.channels * 4;
    config->portAddr = u32(uintptr_t(p.buffer));
    return 0;
}

// @sdk cellAudioPortStart
s32 cellAudioPortStart(u32 port) {
    if (port >= kPorts) return CELL_AUDIO_ERROR_PARAM;
    u32 expect = kPortOpen;
    if (g_ports[port].state.compare_exchange_strong(expect, kPortRunning)) return 0;
    return expect == kPortRunning ? CELL_AUDIO_ERROR_PORT_ALREADY_RUN : CELL_AUDIO_ERROR_PORT_NOT_OPEN;
}

// @sdk cellAudioPortStop
s32 cellAudioPortStop(u32 port) {
    if (port >= kPorts) return CELL_AUDIO_ERROR_PARAM;
    u32 expect = kPortRunning;
    if (g_ports[port].state.compare_exchange_strong(expect, kPortOpen)) return 0;
    return expect == kPortOpen ? CELL_AUDIO_ERROR_PORT_NOT_RUN : CELL_AUDIO_ERROR_PORT_NOT_OPEN;
}

// @sdk cellAudioPortClose
s32 cellAudioPortClose(u32 port) {
    std::lock_guard<std::mutex> g(g_lock);
    if (port >= kPorts) return CELL_AUDIO_ERROR_PARAM;
    Port& p = g_ports[port];
    if (p.state.load() == kPortClosed) return CELL_AUDIO_ERROR_PORT_NOT_OPEN;
    p.state = kPortClosed;
    arena::free_block(p.buffer);
    p.buffer = nullptr;
    return 0;
}

// @sdk cellAudioOutConfigure: the PC output is whatever the device mixes; accepted as asked
s32 cellAudioOutConfigure(u32, const CellAudioOutConfiguration*, const void*, u32) { return 0; }

}  // extern "C"
