// SuperMedo God of War Collection PC - decompiled GOW2: the movie player's start (0x2bfb50) and its frame end hook
// (0x2bfeec). The rest of the player (the decoder callback, the read, the split, play, the sound time, stop) is the
// same code as GOW1's: src/engine/platform/movie.cpp, the state's layout in movie.h.
//
// What GOW2 does differently from GOW1's movie_start / movie_frame (src/engine/platform/movie.cpp, GOWC_GAME == 1):
// - the sound is "/_movies/<name>.vpk" at volume 0x2d3; no movie goes without sound; "bonuscredits" sets a legacy narrow flag;
//   the decoder is asked for 640 x 448 pictures and the whole picture is drawn (no 448-of-480 crop);
// - the global object's movie list (hash of the name) says how the subtitles show (+0x704, +0x708, +0x6f4);
// - the movie's sound groups are not faded back separately when it ends (stop does that at stage 11);
// - while playing, the step of the movie's clock is added to the play time (movie_tick2 0xb4594), the disc flag is
//   SMPD state +0x5ac, the sound class manager is the sound settings' +0xb8;
// - when a movie ends and another's name is waiting (+0x730; nothing sets one in GOW2), that one starts and plays.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/platform/movie.h"
#include "gow1/core/ps2clock.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/font.h"
#include "gow1/render/gfx.h"
#include "gow1/scream/play.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/stream.h"
#include "gow2/harness/harness_gow2.h"
#include "gow1/sound/sound_init.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"

extern "C" {
extern gowc::u8 g_00821cd4[0x180];          // the sound settings (GOW1 0x6cfe0c): +0xb8 the sound class manager
extern gowc::u8 g_00822544[];               // the pads (GOW1 0x6d074c + 8): pad 0 held +0x28, held before +0x2c
extern gowc::bep<void> g_006b8724;          // the SPURS manager (GOW1 0x810340): +4 the SPURS instance
extern const gowc::be<gowc::u32> g_0056b8b8[];   // a subtitle value per language (SMPD shared +0x1c)
}

namespace gowc::engine {
bfn<void()> set_frame_end_hook(bfn<void()> hook);   // 0x2b1db4 (src/engine/engine/system_base.cpp)
}
namespace gowc::snd {
void sound_groups_fade2(s32 in, u32 mask);   // 0x2a7b90 (src/gow2/sound/sound_banks.cpp)
}
namespace gowc::game {
u8 movie_tick2(f32 step);   // 0xb4594 (src/gow2/game/game_flow2.cpp)
}
namespace gowc::render {
void draw_quad2(Shader* shader, const be<f32>* pos, const be<f32>* uv, const be<f32>* color);   // 0x243220 (draw_system.cpp)
}

namespace gowc::media {

void pads_update();   // 0x2b5994 (src/engine/platform/pads.cpp; GOW2 passes 1, not read)
void movie_play(u8 run_now);   // 0x2bf974 (src/engine/platform/movie.cpp)
void movie_stop();             // 0x2bf9fc
f32 movie_sound_time();        // 0x2bf9d0

void movie_frame2();

namespace {

constexpr u32 kSmpd = 0x534d5044;   // 'SMPD'

// the frame rates by MPEG-2 frame_rate_code, then the quad's corners (+0x24), and its texture coordinates (the whole
// 640 x 448 picture)
const be<f32> kFrameRates2[9] = {0.0f, 23.976f, 24.0f, 25.0f, 29.97f, 30.0f, 50.0f, 59.9401f, 60.0f};   // @gow2 004be720
const be<f32> kQuadCorners2[8] = {-1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f};
const be<f32> kQuadUv2[8] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f};   // @gow2 004be764

MoviePlayer& M() { return g_movie; }

}  // namespace

void movie_start2(const char* name, u32 heap, u32 groups, u32 widescreen, u32 unused);

namespace {

// the movie's end: the hook's loop ends and everything is freed; a waiting movie starts and plays at once
void movie_end2() {
    MoviePlayer& m = M();
    m.run_now = 0;
    movie_stop();
    if (m.next_name[0] == 0) return;
    movie_start2(m.next_name, addr_of(m.heap.get()), u32(m.fade_groups), u32(m.open_flags) & 0x80, 0);
    movie_play(1);
}

// (PC test aid GOWC_MOVIETIME: where a playing movie's time goes, printed every 60 pictures)
struct MovieTimes {
    double part[8] = {};
    u32 pictures = 0, loops = 0;
};
MovieTimes g_mt;
const bool g_mt_on = std::getenv("GOWC_MOVIETIME") != nullptr;
double mt_now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void mt_add(int k, double& t) {
    const double n = mt_now();
    g_mt.part[k] += n - t;
    t = n;
}
void mt_picture() {
    if (++g_mt.pictures % 60) return;
    const char* nm[8] = {"read+split", "getpic", "tex", "draw", "flip", "destroy", "sound+pads", "other"};
    const f64 real = f64(ps2clock::timebase() - u64(M().start_time)) / f64(sys_time_get_timebase_frequency());
    std::fprintf(stderr, "[movietime] 60 pictures (movie %.2f fps; real %.2f s, clock %.2f, sound %.2f, no_sound %u), %u loops, ms per picture:",
                 f32(M().fps), real, f32(M().time), f32(M().sound_time), u32(M().no_sound), g_mt.loops);
    for (int i = 0; i < 8; ++i) std::fprintf(stderr, " %s %.2f", nm[i], g_mt.part[i] / 60);
    std::fprintf(stderr, "\n");
    g_mt = MovieTimes{};
}

// the clock: the time since playing started; with sound, the sound's time when the two are more than a quarter
// second apart. The picture the clock is at.
void movie_clock2() {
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
        if (!m.no_sound && (t + 0.25f < sound || !(t - 0.25f <= sound))) m.time = sound;
    }
    m.wanted = u32(s32(f32(m.time) * f32(m.fps)));
}

// the pictures the clock has reached drawn, each in its own frame (a 640 x 448 texture)
void movie_draw_pictures2(u64 prompt_expires) {
    MoviePlayer& m = M();
    const u32 wanted = m.wanted;
    bep<const ps3::CellVdecPicItem> item = nullptr;   // (the PS3 keeps the last one on its stack)
    while (u32(m.shown) < u32(m.pictures_out) && u32(m.shown) <= wanted) {
        double mt = g_mt_on ? mt_now() : 0.0;
        if (cellVdecGetPicItem(m.vdec, &item) == 0) m.fps = f32(kFrameRates2[item->picInfo->frame_rate_code]);
        ps3::CellVdecPicFormat format;
        format.formatType = ps3::CELL_VDEC_PICFMT_RGBA32_ILV;
        format.colorMatrixType = 1;
        format.alpha = 0xff;
        mem::heap_push(mem::g_heaps.bp.get());
        render::Texture* tex = movie_texture_create(0x280, 0x1c0);
        bep<u8> data;
        be<u32> pitch = 0;
        tex->vt->lock(tex, &data, &pitch);
        mem::heap_pop();
        if (g_mt_on) mt_add(2, mt);
        if (cellVdecGetPicture(m.vdec, &format, data.get()) != 0) return;   // (the texture is left, as on the PS3)
        if (g_mt_on) mt_add(1, mt);
        m.shown = u32(m.shown) + 1;
        mem::heap_push(mem::g_heaps.bp.get());
        tex->vt->unlock(tex);
        if (g_mt_on) mt_add(2, mt);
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
        for (int i = 0; i < 8; ++i) quad[i] = f32(kQuadCorners2[i]);
        movie_fit_quad(quad, item ? u16(item->picInfo->horizontal_size) : 0,
                       item ? u16(item->picInfo->vertical_size) : 0,
                       item ? u8(item->picInfo->aspect_ratio_information) : 0);
        render::draw_quad2(&shader, quad, kQuadUv2, m.color);
        if (g_mt_on) mt_add(3, mt);
        if (tex) tex->vt->destroy(tex);   // 0x181018
        if (g_mt_on) mt_add(5, mt);
        render::draw_context_end_frame(render::g_draw_context.get());
        movie_draw_skip_hint(prompt_expires);
        if (g_mt_on) mt_add(3, mt);
        render::draw_context_flip(render::g_draw_context.get());
        if (g_mt_on) mt_add(4, mt);
        mem::heap_pop();
        shader.vt->destruct(&shader);   // movie_shader_destruct 0x320194
        if (g_mt_on) {
            mt_add(3, mt);
            mt_picture();
        }
    }
}

// stage 11: the movie played to its end inside this call
void movie_run2() {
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
    u32 stale = u32(*reinterpret_cast<const be<u32>*>(g_00822544 + 0x28));
    m._6e4 = 3;
    for (;;) {
        platform::sysutil_poll(platform::g_sysutil.get());
        if (m.no_video || platform::g_sysutil->exit_requested) return movie_end2();
        double mt = g_mt_on ? mt_now() : 0.0;
        if (g_mt_on) ++g_mt.loops;
        movie_read();
        movie_split();
        if (g_mt_on) mt_add(0, mt);
        if (u32(m.pictures_out) == 0) continue;
        if (s32(u32(m.consumed)) == s32(u32(m.file_size)) && s32(u32(m.pictures_out)) == s32(u32(m.shown))) {
            cellVdecEndSeq(m.vdec);
            return movie_end2();
        }
        const f32 before = m.time;
        movie_clock2();
        movie_draw_pictures2(skip_prompt_expires);
        if (g_mt_on) mt = mt_now();
        const auto* pad = reinterpret_cast<const be<u32>*>(g_00822544 + 0x28);   // pad 0: held, held before
        const u32 held = pad[0];
        // PC feature: hold Cross for 1.25 seconds to skip a movie, with the same prompt and stale-input guard as GOW1.
        if (movie_cross_skip_hold(held, u32(pad[1]), stale, ps2clock::timebase(), skip_hold_started,
                                  skip_prompt_expires))
            return movie_end2();
        // PC harness (no PS3 counterpart): also honour runtime var movie_skip (off by default, no PS3 change when 0).
        if ((m.skippable || bool(gowc::harness::g_var_movie_skip)) && --skip_wait < 0) {
            const u32 released = (held ^ u32(pad[1])) & ~held & ~stale;
            if (released & (0x40 | 0x20 | 0x80)) {   // cross, circle, square
                if (released & 0x10) m.skip_requested = 1;
                return movie_end2();
            }
            if (skip_wait < 0 && (released & 0x10)) {   // triangle
                m.skip_requested = 1;
                return movie_end2();
            }
        }
        stale &= u32(*reinterpret_cast<const be<u32>*>(g_00822544 + 0x28));   // (PC) let go: a new press counts
        if (u32(*reinterpret_cast<const be<u32>*>(sound::g_smpd_shared.state_ptr.get() + 0x5ac)) == 2) {   // the disc is out
            return movie_end2();
        }
        pads_update();
        auto* sound_class = ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(g_00821cd4 + 0xb8)));
        sound_class->vt->update_all(sound_class);
        if (g_mt_on) mt_add(6, mt);
        f32 step = f32(m.time) - before;
        if (step < 0.0f) step = 0.0f;
        if (game::movie_tick2(step)) return movie_end2();
        if (!m.no_sound && snd::sound_is_still_playing(m.sound) == 0) return movie_end2();
        if (m.seq_done) return movie_end2();
    }
}

}  // namespace

// @gow2 002bfeec  the frame end hook while a movie is on: the stages as GOW1's movie_frame; with run_now it goes on
// to the movie's end inside this call (and on through a movie started after it)
void movie_frame2() {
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
            spurs_info.spurs = u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(g_006b8724.get()) + 4));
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
            snd::sound_groups_fade2(1, s32(u32(m.fade_groups)));
            m.stage = 11;
            break;
        case 11:
            movie_run2();
            break;
        default:   // 0 and above 11
            break;
        }
    } while (m.run_now);
}

// @gow2 002bfb50  a movie started (stopped first if one is on): its subtitles from the global object's movie list,
// its sound stream (.vpk), its file, the decoder's memory; the hook goes on (stage 1). `groups`: the sound groups it
// fades out; widescreen: the file flag 0x80. (The script passes a fifth argument the start does not read.)
void movie_start2(const char* name, u32 heap, u32 groups, u32 widescreen, u32 /*unused*/) {
    MoviePlayer& m = M();
    if (s32(m.stage) != 0) movie_stop();
    std::strcpy(m.name, name);
    if (char* dot = std::strchr(m.name, '.')) *dot = 0;
    m._6ec = 2;
    const u32 hash = engine::name_hash(name, 0);
    const MovieListEntry2* found = nullptr;
    for (s32 i = 0; i < s32(u32(m.list_count)); ++i) {
        if (u32(m.list.get()[i].hash) == hash) {
            found = &m.list.get()[i];
            break;
        }
    }
    if (found && found->flag == 0) m._6ec = 3;
    m._6f0 = 1;
    m._6e8 = 0;
    m.next_name[0] = 0;
    m._700 = u32(g_0056b8b8[s32(u32(sound::g_smpd_shared.callback))]);
    const u8 mode = found ? found->mode : 0;
    if (mode == 0) {
        m._700 = 0;
        m._6fc = 1;
    } else if (mode == 1) {
        m._700 = 0;
        m._6fc = 2;
    } else if (mode == 2) {
        m._6fc = 2;
    }
    m.heap = ptr<mem::Heap>(heap);
    m.fade_groups = groups;
    m.open_flags = kFileMovie;
    m.go = 0;
    if (widescreen) m.open_flags = 0xa0;
    char vpk[0x80], m2v[0x80];
    std::sprintf(vpk, "/_movies/%s.vpk", name);
    std::sprintf(m2v, "/_movies/%s.m2v", name);   // (not used)
    m.no_video = 0;
    m.narrow = 0;
    m.no_sound = 0;
    if (sdk::stricmp(name, "bonuscredits") == 0) m.narrow = 1;
    snd::StreamParams params;
    snd::stream::default_stream_params(&params);
    params.queue_mark = 1;
    params.vol_base = 0x2d3;
    params.filename = vpk;
    params.vol_group = 8;
    params.mask = 8;
    m.sound = snd::stream::start_stream(&params);
    file_open_asset(&m.file, name, m.open_flags);
    m.mpeg2.thisSize = 8;   // (stored after the type's pointer; the order does not matter)
    m.type.codecSpecificInfo = addr_of(&m.mpeg2);
    m.type.profileLevel = 3;
    m.mpeg2.maxDecodedFrameHeight = 0x1c0;
    m.mpeg2.maxDecodedFrameWidth = 0x280;
    m.type.codecType = ps3::CELL_VDEC_CODEC_TYPE_MPEG2;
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
    engine::set_frame_end_hook(movie_frame2);
    m.stage = 1;
}

}  // namespace gowc::media
