// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: the movie player (GOW1 0x1d2298-0x1d36fc, its state
// at 0x6d0cd0; GOW2 0x2bf3d4-0x2c090c, 0x822958). A movie is "/_movies/<name>.m2v" (MPEG-2 video, read through the
// media File in 768 KB pieces into a 4 MB buffer) and "/_movies/<name>.wav" (GOW2: .vpk; a SCREAM stream, the clock
// the pictures follow). Moved from src/gow1/platform/movie.cpp: the state's layout is per game
// (movie.h); the decoder callback, the read, the split, play, the sound time and stop are the same code in both games;
// GOW1's start and frame hook are below under GOWC_GAME == 1, GOW2's own are in src/gow2/platform/movie2.cpp.
//
// movie_start (0x1d33c4) opens both and puts movie_frame (0x1d2a04) on the engine's frame end hook. The
// hook walks the stages: 1 the file opened, 3 the sound buffered, 4 the decoder opened, 10 the first access
// units fed until the game says play (movie_play 0x1d2828), 11 playing. With movie_play(1) the whole movie
// plays inside one hook call: the player draws and flips its own frames (a 640x480 texture filled by
// cellVdecGetPicture, drawn with the movie shader) until the sound or the pictures run out, a button ends
// it (when skippable) or the disc is taken out; then movie_stop (0x1d28b0) frees everything.
//
// Access units: movie_split (0x1d25d4) cuts the buffer at MPEG-2 start codes (a unit starts at a sequence
// header, a picture or a sequence end and runs to the next one after its picture) and copies each into a
// 1 MB ring for the decoder; the decoder's callback (0x1d2298) frees ring space as units are taken.
#include <cstdio>
#include <cstring>

#include "gow1/core/ps2clock.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/font.h"
#include "gow1/render/gfx.h"
#include "gow1/render/view.h"
#include "gow1/scream/play.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/stream.h"
#include "gow1/sound/sound_init.h"
#include "platform/input_bindings.h"
#include "platform/pc_overlay.h"
#include "platform/pc_wide.h"
#if GOWC_GAME == 2
namespace gowc::snd { void sound_groups_fade2(s32 in, u32 mask); }   // 0x2a7b90 (src/gow2/sound/sound_banks.cpp)
#endif
#include "sdk/libc.h"
#include "sdk/ps3_api.h"
#include "engine/platform/movie.h"

extern "C" {
extern gowc::u8 g_006cfe0c[0x194];   // the sound settings (level_sets.cpp): +0x34 the class 24 manager
extern gowc::u8 g_006d074c[];        // the pads (pad_state.cpp)
extern gowc::bep<void> g_00810340;   // the SPURS manager (spurs_manager.cpp): +4 the SPURS instance
}
namespace gowc::game {
u8 movie_cancel_check();   // game_flow.cpp 0xa2ad0 (always 0)
}

namespace gowc::engine {
bfn<void()> set_frame_end_hook(bfn<void()> hook);   // system_class.cpp 0x1bd2ac
void sound_groups_fade(s32 in, u32 mask);           // level_sets.cpp 0x1b40fc
}
namespace gowc::render {
void draw_quad(Shader* shader, const be<f32>* pos, const be<f32>* uv, const be<f32>* color);   // draw_system.cpp 0x1508a4
Texture* texture_create(s32 width, s32 height, u32 unused, u32 format_index, u32 kind, u32 aa, u32 location,
                        const struct ZcullOptions* zcull);   // texture.cpp 0x1fc38c
}

namespace gowc::media {

void pads_update();   // pad_state.cpp 0x1c10c0

MoviePlayer g_movie;   // @gow1 006d0cd0 @gow2 00822958

bool movie_cross_skip_hold(u32 held, u32 previous, u32 stale, u64 now, u64& hold_started, u64& prompt_expires) {
    constexpr u32 kCross = 0x40;
    if (stale & kCross) {
        hold_started = 0;
        return false;
    }
    if (!(held & kCross)) {
        hold_started = 0;
        return false;
    }
    const u64 frequency = sys_time_get_timebase_frequency();
    if (!(previous & kCross)) {
        hold_started = now;
        prompt_expires = now + frequency * 3;
    }
    if (hold_started && now - hold_started >= frequency * 1.25) {
        hold_started = 0;
        prompt_expires = 0;
        return true;
    }
    return false;
}

void movie_draw_skip_hint(u64 prompt_expires) {
    const u64 now = ps2clock::timebase();
    if (prompt_expires <= now) return;
    const u64 frequency = sys_time_get_timebase_frequency();
    const u64 fade_duration = frequency * 3 / 4;
    const u64 remaining = prompt_expires - now;
    const float alpha = remaining >= fade_duration ? 1.0f : float(remaining) / float(fade_duration);
    platform::overlay::add_action_text("hold ", platform::bindings::kCross, " to skip", 0.5f, 0.93f, 0.0225f, alpha,
                                       true);
}

void movie_fit_quad(be<f32>* corners, u16 width, u16 height, u8 aspect_ratio_information) {
    f32 frame_aspect = 0.0f;
    switch (aspect_ratio_information) {
    case 2: frame_aspect = 4.0f / 3.0f; break;
    case 3: frame_aspect = 16.0f / 9.0f; break;
    case 4: frame_aspect = 2.21f; break;
    default:
        if (width && height) frame_aspect = f32(width) / f32(height);
        break;
    }

    const f32 window_aspect = render::gfx_aspect(render::g_gfx.get());
    if (!(frame_aspect > 0.0f) || !(window_aspect > 0.0f)) return;

    f32 scale_x = 1.0f, scale_y = 1.0f;
    if (frame_aspect < window_aspect) scale_x = frame_aspect / window_aspect;
    else scale_y = window_aspect / frame_aspect;
    for (int i = 0; i < 8; i += 2) {
        corners[i] = f32(corners[i]) * scale_x;
        corners[i + 1] = f32(corners[i + 1]) * scale_y;
    }
    // PC feature: fit the movie back into the fixed 16:9 area after the gameplay image fills the window.
    const f32 wide = platform::wide::factor();
    if (wide < 1.0f) {
        for (int i = 1; i < 8; i += 2) corners[i] = f32(corners[i]) * wide;
    } else if (wide > 1.0f) {
        for (int i = 0; i < 8; i += 2) corners[i] = f32(corners[i]) / wide;
    }
}

namespace {

constexpr u32 kSmpd = 0x534d5044;   // 'SMPD': SMPD function 0x1c, a movie plays (1) or not (0)

#if GOWC_GAME == 1
// the frame rates by MPEG-2 frame_rate_code (0x47829c), the quad's corners (+0x24) and its texture
// coordinates (0x4782e0: the picture's top 448 of 480 rows)
const be<f32> kFrameRates[9] = {0.0f, 23.976f, 24.0f, 25.0f, 29.97f, 30.0f, 50.0f, 59.9401f, 60.0f};   // @gow1 0047829c
const be<f32> kQuadCorners[8] = {-1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f};
const be<f32> kQuadUv[8] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.933333f, 1.0f, 0.933333f};             // @gow1 004782e0

// movies that fade other sound groups than the default (0x5316dc)
struct MovieGroups {
    bep<const char> name;
    be<u32> groups;
};
const MovieGroups kMovieGroups[3] = {   // @gow1 005316dc
    {"A01MP05", 0x7cfd}, {"A01MP02", 0x7eff}, {"A01MP03", 0x7eff},
};

// movies carrying the original player's legacy narrow flag (0x4d08dc)
const bep<const char> kBonusMovies[14] = {   // @gow1 004d08dc
    "bonus03", "bonus06", "bonus10", "bonus12", "bonus14", "bonus16", "bonus17",
    "bonus18", "bonus24", "bonus25", "bonus21", "bonus20", "bonus19", "bonus01",
};

#endif  // GOWC_GAME == 1

MoviePlayer& M() { return g_movie; }

}  // namespace

// @gow1 001d2298 @gow2 002bf3d4  the decoder's callback: a unit taken frees the ring up to its end; pictures are counted
u32 movie_vdec_message(u32 /*handle*/, u32 type, s32 data, void* /*arg*/) {
    MoviePlayer& m = M();
    switch (type) {
    case ps3::CELL_VDEC_MSG_TYPE_AUDONE: {
        const u32 n = m.aus_done;
        m.aus_done = n + 1;
        m.ring_free_end = u32(m.aus[n & 0x7f].end);
        break;
    }
    case ps3::CELL_VDEC_MSG_TYPE_PICOUT: m.pictures_out = u32(m.pictures_out) + 1; break;
    case ps3::CELL_VDEC_MSG_TYPE_SEQDONE: m.seq_done = 1; break;
    case ps3::CELL_VDEC_MSG_TYPE_ERROR: m.error = data; break;
    default: m.error = 0x2a; break;
    }
    return 0;
}

// @gow1 001d2340 @gow2 002bf48c  the file is being read at the start (stage 10 and something read)
u32 movie_reading() {
    if (s32(M().stage) != 10) return 0;
    return u32(M().read_total) != 0 ? 1 : 0;
}

// @gow1 001d23b8 @gow2 002be728 @gow2 002be7f0 @gow2 002bf504
void movie_nop() {}

// @gow1 001d2460 @gow2 002bf5ac  the file's reading: a finished read counted; past 768 KB split the buffer moves down by
// 768 KB; while the buffer holds at most 2.25 MB and the file has more, the next piece (768 KB at most)
void movie_read() {
    MoviePlayer& m = M();
    if (m.read_pending && file_poll_read(&m.file)) {
        m.read_total = u32(m.read_total) + u32(m.read_size);
        m.read_pending = 0;
        m.buf_fill = u32(m.buf_fill) + u32(m.read_size);
    }
    if (u32(m.read_total) >= u32(m.file_size)) return;
    if (m.read_pending) return;
    if (u32(m.parse_pos) > 0xc0000) {
        std::memmove(m.buf.get(), m.buf.get() + 0xc0000, u32(m.buf_fill) - 0xc0000);
        m.buf_fill = u32(m.buf_fill) - 0xc0000;
        m.parse_pos = u32(m.parse_pos) - 0xc0000;
    }
    if (u32(m.buf_fill) > 0x23ffff) return;
    u32 n = u32(m.file_size) - u32(m.read_total);
    if (n > 0xbffff) n = 0xc0000;
    m.read_size = n;
    m.read_size = file_read(&m.file, m.buf.get() + u32(m.buf_fill), n);
    m.read_pending = 1;
}

// @gow1 001d25d4 @gow2 002bf720  the read data cut into access units for the decoder (see the top); stops when no whole
// unit is in the buffer, the ring has no room or the decoder refuses one
void movie_split() {
    MoviePlayer& m = M();
    for (;;) {
        const u32 avail = u32(m.buf_fill) - u32(m.parse_pos);
        const u8* p = m.buf.get() + u32(m.parse_pos);
        u32 i = 0;
        bool picture = false;   // the unit has its picture
        const u8* start = nullptr;
        u32 start_at = 0;
        u32 end = 0;
        for (;;) {
            if (avail < i + 4) return;
            const u8* q = p + i;
            if (q[0] != 0 || q[1] != 0 || q[2] != 1) {
                ++i;
                continue;
            }
            const u8 code = q[3];
            // a sequence end / error (0xb7 / 0xb8), a picture (0x00) or a sequence header (0xb3)
            if (!(u8(code + 0x49) <= 1 || code == 0x00 || code == 0xb3)) {
                i += 4;
                continue;
            }
            if (!picture) {
                picture = code == 0x00;
                if (start) {
                    i += 4;
                    continue;
                }
                start_at = i;
                start = q;
                i += 4;
                continue;
            }
            end = code == 0xb7 ? i + 4 : i;   // a sequence end belongs to the unit
            break;
        }
        if (end == 0) return;
        const u32 size = end - start_at;
        if (u32(m.ring_pos) + size > 0x100000) m.ring_pos = 0;
        const u32 at = m.ring_pos;
        const u32 free_end = m.ring_free_end;
        if (at < free_end) {
            if (!(at + size < free_end)) return;
        } else if (at > 0xfffff) {
            return;
        }
        std::memcpy(m.ring.get() + at, start, size);
        const s32 count = s32(u32(m.au_count));
        MovieAu& au = m.aus[count % 128];   // (a signed remainder, as the PS3's)
        au.end = at + size;
        au.addr = addr_of(m.ring.get() + at);
        au.size = size;
        ps3::CellVdecAuInfo info;
        info.startAddr = addr_of(m.ring.get() + at);
        info.size = size;
        info.pts = {0xffffffffu, 0xffffffffu};
        info.dts = {0xffffffffu, 0xffffffffu};
        info.userData = 0;
        info.codecSpecificData = 0;
        if (cellVdecDecodeAu(m.vdec, 0, &info) != 0) return;
        m.ring_pos = u32(m.ring_pos) + size;
        m.au_count = u32(m.au_count) + 1;
        m.parse_pos = end + u32(m.parse_pos);
        m.consumed = end + u32(m.consumed);
    }
}

// @gow1 001d2828 @gow2 002bf974  the movie plays (run_now: all of it inside the next hook call)
void movie_play(u8 run_now) {
    MoviePlayer& m = M();
    m.run_now = run_now;
    m.skip_requested = 0;
    m.go = 1;
    snd::plugin_call5(kSmpd, 0x1c, 1, 0, 0, 0, 0);
}

// @gow1 001d2884 @gow2 002bf9d0  the movie sound's play time (s)
f32 movie_sound_time() { return snd::stream::play_time_sec(M().sound); }

// @gow1 001d28b0 @gow2 002bf9fc  the movie stopped and everything freed (the hook off, the decoder closed, the file closed,
// the buffers freed, the sound stopped); playing (11) the sound groups fade back in first
void movie_stop() {
    MoviePlayer& m = M();
    const s32 stage = m.stage;
    if (stage >= 1 && stage <= 11) {
#if GOWC_GAME == 2
        if (stage == 11) snd::sound_groups_fade2(0, s32(u32(m.fade_groups)));
#else
        if (stage == 11) engine::sound_groups_fade(0, s32(u32(m.fade_groups)));
#endif
        engine::set_frame_end_hook(nullptr);
        cellVdecClose(m.vdec);
        file_close(&m.file);
        if (m.buf_block) {
            mem::free(m.buf_block.get());
            m.buf_block = nullptr;
        }
        if (m.vdec_mem) {
            mem::free(m.vdec_mem.get());
            m.vdec_mem = nullptr;
        }
        if (m.ring_block) {
            mem::free(m.ring_block.get());
            m.ring_block = nullptr;
        }
        snd::stop_sound(m.sound);
        m.sound = 0;
    }
    m.stage = 0;
    snd::plugin_call5(kSmpd, 0x1c, 0, 0, 0, 0, 0);
}

// @gow1 0021f8f8 @gow2 001812f0  the movie's picture texture: linear RGBA in VRAM (location 1), the remap 0xaa93 (the
// decoder's bytes R, G, B, A to the shader's A, R, G, B order)
render::Texture* movie_texture_create(s32 width, s32 height) {
    render::Texture* t = render::texture_create(width, height, 1, 0, 0, 0, 1, nullptr);
    t->tex.remap = 0xaa93;
    return t;
}

#if GOWC_GAME == 1

namespace {

// the end of a movie (0x1d31c4): the hook's loop ends, the sound groups back, everything freed
void movie_end() {
    MoviePlayer& m = M();
    m.run_now = 0;
    engine::sound_groups_fade(0, s32(u32(m.fade_groups)));
    movie_stop();
}

// the movie's clock (0x1d2d40): the time since playing started; with sound, the sound's time when the two
// are more than a quarter second apart
void movie_clock() {
    MoviePlayer& m = M();
    m.last_wanted = u32(m.wanted);
    const u64 freq = sys_time_get_timebase_frequency();
    const u64 elapsed = ps2clock::timebase() - u64(m.start_time);
    if (m.no_sound) {
        m.sound_time = 0.0f;
        m.time = f32(f64(elapsed) / f64(freq));
    } else {
        const f32 sound = movie_sound_time();
        m.sound_time = sound;
        const f32 t = f32(f64(elapsed) / f64(freq));
        m.time = t;
        if (t + 0.25f < sound || t - 0.25f > sound) m.time = sound;
    }
    m.wanted = u32(s32(f32(m.time) * f32(m.fps)));
}

// the pictures the clock has reached drawn (0x1d2dec), each in its own frame
void movie_draw_pictures(u64 prompt_expires) {
    MoviePlayer& m = M();
    const u32 wanted = m.wanted;
    bep<const ps3::CellVdecPicItem> item = nullptr;   // (the PS3 keeps the last one on its stack)
    while (u32(m.shown) < u32(m.pictures_out) && u32(m.shown) <= wanted) {
        if (cellVdecGetPicItem(m.vdec, &item) == 0) m.fps = f32(kFrameRates[item->picInfo->frame_rate_code]);
        ps3::CellVdecPicFormat format;
        format.formatType = ps3::CELL_VDEC_PICFMT_RGBA32_ILV;
        format.colorMatrixType = 1;
        format.alpha = 0xff;
        mem::heap_push(mem::g_heaps.bp.get());
        render::Texture* tex = movie_texture_create(0x280, 0x1e0);
        bep<u8> data;
        be<u32> pitch = 0;
        tex->vt->lock(tex, &data, &pitch);
        mem::heap_pop();
        if (cellVdecGetPicture(m.vdec, &format, data.get()) != 0) return;   // (the texture is left, as on the PS3)
        m.shown = u32(m.shown) + 1;
        mem::heap_push(mem::g_heaps.bp.get());
        tex->vt->unlock(tex);
        render::draw_context_begin_frame(render::g_draw_context.get());
        render::RenderTargets targets;
        for (auto& c : targets.color) c = nullptr;
        targets.depth = nullptr;
        targets.zmin = 0.0f;
        targets.zmax = 1.0f;
        targets.viewport_mode = 2;
        targets.scissor_inset = 0;
        render::gfx_set_targets(render::g_gfx.get(), &targets);
        render::gfx_clear(render::g_gfx.get(), 1, 0xff000000u, 1.0f, 0, 0);
        const u8 is_448 = item ? (u16(item->picInfo->vertical_size) == 0x1c0 ? 1 : 0) : 0;
        render::FontShader shader;
        render::movie_shader_construct(&shader, is_448);
        *reinterpret_cast<bep<render::Texture>*>(&shader.texture) = tex;   // the movie shader's +0x78 is a texture
        shader._94 = 0;
        shader._98 = 0;
        shader._99 = 0;
        if (!m.color_set) {
            m.color[3] = 1.0f;
            m.color[0] = 1.0f;
            m.color[1] = 1.0f;
            m.color[2] = 1.0f;
            m.color_set = 1;
        }
        be<f32> quad[8];
        for (int i = 0; i < 8; ++i) quad[i] = f32(kQuadCorners[i]);
        movie_fit_quad(quad, item ? u16(item->picInfo->horizontal_size) : 0,
                       item ? u16(item->picInfo->vertical_size) : 0,
                       item ? u8(item->picInfo->aspect_ratio_information) : 0);
        render::draw_quad(&shader, quad, kQuadUv, m.color);
        if (tex) tex->vt->destroy(tex);   // 0x21f620
        render::draw_context_end_frame(render::g_draw_context.get());
        movie_draw_skip_hint(prompt_expires);
        render::draw_context_flip(render::g_draw_context.get());
        mem::heap_pop();
        shader.vt->destruct(&shader);   // movie_shader_destruct 0x2153ec
    }
}

// stage 11 (0x1d2cb8): the movie played to its end inside this call
void movie_run() {
    MoviePlayer& m = M();
    if (!m.no_sound) snd::continue_sound(m.sound);
    m.start_time = ps2clock::timebase();
    s32 skip_wait = 15;   // frames before a button may end it
    u64 skip_prompt_expires = 0;
    u64 skip_hold_started = 0;
    // PC: a button held since before the movie began does not end it when it is let go. The PS3 took a while to
    // start a movie, so the press that asked for it (Treasures: "press X to play") was over by then; a PC starts
    // at once, the button is still down, and its release ended the movie as soon as the 15 frames were over
    // (a quarter second at 60 FPS, far less with an unlocked frame rate): the movie only played while the
    // button stayed held (issue #17)
    u32 stale = u32(*reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x28));
    m._6e4 = 3;
    for (;;) {
        platform::sysutil_poll(platform::g_sysutil.get());
        if (m.no_video || platform::g_sysutil->exit_requested) {
            return movie_end();
        }
        movie_read();
        movie_split();
        if (u32(m.pictures_out) == 0) continue;
        if (s32(u32(m.consumed)) == s32(u32(m.file_size)) && u32(m.pictures_out) == u32(m.shown)) {
            cellVdecEndSeq(m.vdec);
            return movie_end();
        }
        movie_clock();
        movie_draw_pictures(skip_prompt_expires);
        const auto* pad = reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x28);   // pad 0: held, held before
        const u32 held = pad[0];
        const u32 released = (held ^ u32(pad[1])) & ~held & ~stale;
        if (movie_cross_skip_hold(held, u32(pad[1]), stale, ps2clock::timebase(), skip_hold_started,
                                  skip_prompt_expires))
            return movie_end();
        if (m.skippable) {
            if (--skip_wait < 0 && (released & (0x20 | 0x80))) {   // circle, square
                if (released & 0x10) m.skip_requested = 1;
                return movie_end();
            }
            if (skip_wait < 0 && (released & 0x10)) {   // triangle
                m.skip_requested = 1;
                return movie_end();
            }
        }
        stale &= u32(*reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x28));   // (PC) let go: a new press counts
        if (u32(*reinterpret_cast<const be<u32>*>(sound::g_smpd_shared.state_ptr.get() + 0x54c)) == 2) {   // the disc is out
            return movie_end();
        }
        pads_update();
        auto* sound_class = ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(g_006cfe0c + 0x34)));
        sound_class->vt->update_all(sound_class);
        if (game::movie_cancel_check()) {
            return movie_end();
        }
        if (!m.no_sound && snd::sound_is_still_playing(m.sound) == 0) {
            return movie_end();
        }
        if (m.seq_done) {
            return movie_end();
        }
    }
}

}  // namespace

// @gow1 001d2a04  the frame end hook while a movie is on: its stages (see the top); with run_now it goes
// on to the movie's end inside this call
void movie_frame() {
    MoviePlayer& m = M();
    do {
        switch (u32(s32(m.stage))) {
        case 1:
            if (!m.no_video) {
                if (!file_poll_open(&m.file)) break;
                m.file_size = u32(s32(m.file.size));
            }
            m.stage = 2;
            [[fallthrough]];
        case 2:
            m.stage = 3;
            [[fallthrough]];
        case 3:
            if (m.no_video) {
                m.stage = 4;
                m.stage = 5;
                break;
            }
            if (!m.no_sound && snd::stream::get_1b8(m.sound) == 0) break;   // the sound not buffered yet
            m.stage = 4;
            [[fallthrough]];
        case 4: {
            if (m.no_video) {
                m.stage = 5;
                break;
            }
            m.buf = m.buf_block.get();
            m.ring = m.ring_block.get();
            struct {
                be<u32> spurs;
                u8 priority[8];
                be<u32> max_contention;
            } spurs_info;
            spurs_info.spurs = u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(g_00810340.get()) + 4));
            for (u8& p : spurs_info.priority) p = 1;
            spurs_info.max_contention = 2;
            ps3::CellVdecResourceEx res;
            res.memAddr = addr_of(m.vdec_mem.get());
            res.memSize = u32(m.attr.memSize);
            res.ppuThreadPriority = 1000;
            res.ppuThreadStackSize = 0x2000;
            res.spuThreadPriority = 100;
            res.numOfSpus = 2;
            res.spursResource = addr_of(&spurs_info);
            ps3::CellVdecCb cb;
            cb.cbFunc = movie_vdec_message;
            cb.cbArg = nullptr;   // (left unset on the PS3)
            cellVdecOpenEx(&m.type, &res, &cb, &m.vdec);
            cellVdecStartSeq(m.vdec);
            m.stage = 5;
        }
            [[fallthrough]];
        case 5:
            m.stage = 6;
            [[fallthrough]];
        case 6:
            m.stage = 7;
            [[fallthrough]];
        case 7:
            m.stage = 8;
            [[fallthrough]];
        case 8:
            m.stage = 9;
            [[fallthrough]];
        case 9:
            m.stage = 10;
            [[fallthrough]];
        case 10:
            if (!m.no_video) {
                movie_read();
                movie_split();
            }
            if (u32(m.go) == 0) break;
            engine::sound_groups_fade(1, s32(u32(m.fade_groups)));
            m.stage = 11;
            break;
        case 11:
            movie_run();
            return;
        default:   // 0 and above 11
            break;
        }
    } while (m.run_now);
}

// @gow1 001d33c4  a movie started (stopped first if one is on): its sound stream, its file, the decoder's
// memory; the hook goes on (stage 1). `groups`: the sound groups it fades out (some movies have their own),
// widescreen: the file flag 0x80
void movie_start(const char* name, mem::Heap* heap, u32 groups, u32 widescreen) {
    MoviePlayer& m = M();
    if (s32(m.stage) != 0) movie_stop();
    std::strcpy(m.name, name);
    if (char* dot = std::strchr(m.name, '.')) *dot = 0;
    for (const MovieGroups& g : kMovieGroups) {
        if (sdk::stricmp(m.name, g.name.get()) == 0) {
            groups = g.groups;
            break;
        }
    }
    m._6f0 = 1;
    m.heap = heap;
    m.fade_groups = groups;
    m.open_flags = kFileMovie;
    m._6e8 = 0;
    m._700 = 0;
    m.go = 0;
    if (widescreen) m.open_flags = 0xa0;
    char wav[0x80], m2v[0x80];
    std::sprintf(wav, "/_movies/%s.wav", name);
    std::sprintf(m2v, "/_movies/%s.m2v", name);   // (not used)
    m.no_sound = 0;
    m.no_video = 0;
    m.narrow = 0;
    for (const auto& b : kBonusMovies)
        if (sdk::stricmp(name, b.get()) == 0) m.narrow = 1;
    if (sdk::stricmp(name, "bonus20") == 0) {
        m.sound = 0;
        m.no_sound = 1;
    } else {
        snd::StreamParams params;
        snd::stream::default_stream_params(&params);
        params.vol_base = 0x400;
        params.mask = 8;
        params.filename = wav;
        params.queue_mark = 1;
        params.vol_group = 8;
        m.sound = snd::stream::start_stream(&params);
    }
    file_open_asset(&m.file, name, m.open_flags);
    m.type.codecType = ps3::CELL_VDEC_CODEC_TYPE_MPEG2;
    m.type.profileLevel = 3;
    m.type.codecSpecificInfo = addr_of(&m.mpeg2);
    m.mpeg2.thisSize = 8;
    m.mpeg2.maxDecodedFrameWidth = 0x280;
    m.mpeg2.maxDecodedFrameHeight = 0x1e0;
    cellVdecQueryAttrEx(&m.type, &m.attr);
    mem::Heap* bp = mem::g_heaps.bp.get();
    const u32 vdec_size = m.attr.memSize;
    m.buf_block = static_cast<u8*>(mem::heap_alloc(bp, 0x400000, 0x40));
    m.vdec_mem = static_cast<u8*>(mem::heap_alloc(bp, vdec_size, 0x40));
    m.ring_block = static_cast<u8*>(mem::heap_alloc(bp, 0x100000, 0x40));
    m.ring_free_end = 0x100000;
    m.shown = 0;
    m.read_pending = 0;
    m.read_total = 0;
    m.buf_fill = 0;
    m.parse_pos = 0;
    m.read_size = 0;
    m.ring_pos = 0;
    m.au_count = 0;
    m.pictures_out = 0;
    m.aus_done = 0;
    m.consumed = 0;
    m.wanted = 0;
    m.last_wanted = 0;
    m.seq_done = 0;
    m.fps = 0.0f;
    m.sound_time = 0.0f;
    m.time = 0.0f;
    engine::set_frame_end_hook(movie_frame);
    m.stage = 1;
}

#endif  // GOWC_GAME == 1

// @gow1 001d36fc @gow2 002c090c  past the word at p and the blanks after it (stops at the end or a newline)
const char* skip_word(const char* p) {
    char c = *p;
    if (c == 0 || c == '\n') return p;
    if (c != ' ' && c != '\t') {
        for (;;) {
            c = *++p;
            if (c == 0 || c == '\n') return p;
            if (c == ' ' || c == '\t') break;
        }
    }
    while (c == ' ' || c == '\t') {
        c = *++p;
        if (c == 0 || c == '\n') return p;
    }
    return p;
}

}  // namespace gowc::media