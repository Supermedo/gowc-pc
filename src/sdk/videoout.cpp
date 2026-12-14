// SuperMedo God of War Collection PC - cellVideoOut (cellSysutil): the video output the game renders for.
//
// The PC reports one display: 720p (1280x720) progressive, 16:9, 59.94 Hz, RGB. GOWC_VIDEOOUT=1080 / 720 /
// 576 / 480 picks another mode (GOW1 answers 1080p by rendering 960x1080, which the PS3 scaled to 1920; the
// renderer letterboxes every flip to the output's aspect ratio, so that shows correctly too).
#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "gowc/arena.h"
#include "platform/rsx/gcm_state.h"
#include "platform/settings.h"
#include "platform/window.h"
#include "sdk/ps3_api.h"

using namespace gowc;
using namespace gowc::ps3;

namespace {

enum : u32 {
    CELL_VIDEO_OUT_ERROR_ILLEGAL_CONFIGURATION = 0x8002b221,
    CELL_VIDEO_OUT_ERROR_ILLEGAL_PARAMETER = 0x8002b222,
    CELL_VIDEO_OUT_ERROR_DEVICE_NOT_FOUND = 0x8002b224,
    CELL_VIDEO_OUT_ERROR_UNSUPPORTED_VIDEO_OUT = 0x8002b225,
};
constexpr u32 CELL_VIDEO_OUT_PRIMARY = 0, CELL_VIDEO_OUT_SECONDARY = 1;

struct Mode { u8 id; u16 width, height; };
constexpr Mode kModes[] = {{1, 1920, 1080}, {2, 1280, 720}, {4, 720, 480}, {5, 720, 576},
                           {0xa, 1600, 1080}, {0xb, 1440, 1080}, {0xc, 1280, 1080}, {0xd, 960, 1080}};

u8 output_mode() {
    static const u8 id = [] {
        const char* e = std::getenv("GOWC_VIDEOOUT");
        if (!e) return u8(2);
        int v = std::atoi(e);
        return u8(v == 1080 ? 1 : v == 480 ? 4 : v == 576 ? 5 : 2);
    }();
    return id;
}

CellVideoOutConfiguration g_config{};

}  // namespace

namespace gowc::rsx {

float compute_display_aspect(uint32_t win_w, uint32_t win_h) {
    const float base = g.base_aspect.load(std::memory_order_relaxed);
    if (!g.video_configured.load(std::memory_order_relaxed)) return base;
    const int mode = platform::settings::get(platform::settings::kAspectRatio);
    if (mode == 1) return kAspect4x3;
    if (mode == 2) return kAspect16x10;
    if (mode == 3) return base;
    if (mode == 4) return 21.0f / 9.0f;
    if (mode == 5) return 32.0f / 9.0f;
    if (win_w > 0 && win_h > 0) {
        const float wa = float(win_w) / float(win_h);
        // Snap near-16:9 resolutions (e.g. 1366x768 = 1.7786) to base_aspect so they stay on the exact 16:9 path.
        if (wa <= base * 1.01f) return base;
        return std::clamp(wa, base, 4.0f);
    }
    return base;
}

float compute_hud_scale_x(float aspect) {
    if (!g.video_configured.load(std::memory_order_relaxed) || !(aspect > 0.0f)) return 1.0f;
    const int hud_mode = platform::settings::get(platform::settings::kHudAspect);
    if (hud_mode == 4) return 1.0f;   // Stretch
    const float target = (hud_mode == 1 || hud_mode == 3) ? kAspect4x3 : kAspect16x9;
    return aspect > target + 1e-3f ? (target / aspect) : 1.0f;
}

bool compute_hud_anchor(float aspect) {
    if (!g.video_configured.load(std::memory_order_relaxed) || !(aspect > 0.0f)) return false;
    const int hud_mode = platform::settings::get(platform::settings::kHudAspect);
    return (hud_mode == 0 || hud_mode == 1) && compute_hud_scale_x(aspect) < 1.0f - 1e-3f;
}

void latch_game_aspect() {
    const float a = g.display_aspect.load(std::memory_order_relaxed);
    g.game_aspect.store(a, std::memory_order_relaxed);
    g.game_hud_scale_x.store(compute_hud_scale_x(a), std::memory_order_relaxed);
    g.game_hud_anchor.store(compute_hud_anchor(a), std::memory_order_relaxed);
}

}  // namespace gowc::rsx

extern "C" {

// @sdk cellVideoOutGetState
s32 cellVideoOutGetState(u32 videoOut, u32 deviceIndex, CellVideoOutState* state) {
    if (!state) return s32(CELL_VIDEO_OUT_ERROR_ILLEGAL_PARAMETER);
    if (videoOut != CELL_VIDEO_OUT_PRIMARY && videoOut != CELL_VIDEO_OUT_SECONDARY) return s32(CELL_VIDEO_OUT_ERROR_UNSUPPORTED_VIDEO_OUT);
    if (deviceIndex != 0) return s32(CELL_VIDEO_OUT_ERROR_DEVICE_NOT_FOUND);
    std::memset(state, 0, sizeof *state);
    if (videoOut == CELL_VIDEO_OUT_SECONDARY) {
        state->state = 1;   // CELL_VIDEO_OUT_OUTPUT_STATE_DISABLED
        return 0;
    }
    state->state = 0;        // CELL_VIDEO_OUT_OUTPUT_STATE_ENABLED
    state->colorSpace = 1;   // CELL_VIDEO_OUT_COLOR_SPACE_RGB
    state->displayMode.resolutionId = output_mode();
    state->displayMode.scanMode = 1;        // progressive
    state->displayMode.conversion = 0;      // none
    state->displayMode.aspect = 2;          // 16:9
    state->displayMode.refreshRates = 1;    // 59.94 Hz
    return 0;
}

// @sdk cellVideoOutGetResolution
s32 cellVideoOutGetResolution(u32 resolutionId, CellVideoOutResolution* resolution) {
    if (!resolution) return s32(CELL_VIDEO_OUT_ERROR_ILLEGAL_PARAMETER);
    for (const Mode& m : kModes) {
        if (m.id != resolutionId) continue;
        resolution->width = m.width;
        resolution->height = m.height;
        return 0;
    }
    return s32(CELL_VIDEO_OUT_ERROR_ILLEGAL_PARAMETER);
}

// @sdk cellVideoOutConfigure
s32 cellVideoOutConfigure(u32 videoOut, CellVideoOutConfiguration* config, const void* option, u32 waitForEvent) {
    (void)option;
    (void)waitForEvent;
    if (!config) return s32(CELL_VIDEO_OUT_ERROR_ILLEGAL_PARAMETER);
    if (videoOut != CELL_VIDEO_OUT_PRIMARY) return s32(CELL_VIDEO_OUT_ERROR_UNSUPPORTED_VIDEO_OUT);
    bool known = false;
    for (const Mode& m : kModes) known |= m.id == config->resolutionId;
    if (!known) return s32(CELL_VIDEO_OUT_ERROR_ILLEGAL_CONFIGURATION);
    g_config = *config;
    gowc::rsx::g.base_aspect.store(config->aspect == 1 ? 4.0f / 3.0f : 16.0f / 9.0f, std::memory_order_relaxed);   // 0 (auto) = the state's 16:9
    gowc::rsx::g.video_configured.store(true, std::memory_order_relaxed);
    uint32_t ww = 0, wh = 0;
    if (gowc::platform::window::exists()) gowc::platform::window::client_size(ww, wh);
    const float eff = gowc::rsx::compute_display_aspect(ww, wh);
    gowc::rsx::g.display_aspect.store(eff, std::memory_order_relaxed);
    gowc::rsx::latch_game_aspect();
    gowc::log("[videoout] configured: resolution %u, format %u, aspect %u, pitch %u (display aspect %.4f)\n", config->resolutionId,
              config->format, config->aspect, u32(config->pitch), eff);
    return 0;
}

}  // extern "C"
