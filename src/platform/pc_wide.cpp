// SuperMedo God of War Collection PC - PC aspect handling (requests #31, #48, #116; pc_wide.h)
#include "platform/pc_wide.h"

#include <cstdint>

#include "platform/rsx/gcm_state.h"
#include "platform/settings.h"
#include "platform/window.h"

namespace gowc::platform::wide {

namespace {

float window_factor(float display_aspect) {
    uint32_t w = 0, h = 0;
    window::client_size(w, h);
    if (w < 32 || h < 32) return 1.0f;   // minimized: the client area is 0 (or 1 x 1)
    return (float(w) / float(h)) / display_aspect;
}

}  // namespace

float factor() {
    if (settings::get(settings::kWideScreen) == 0) return 1.0f;
    const float k = window_factor(rsx::g.display_aspect.load());
    return k < 0.25f ? 0.25f : k > 4.0f ? 4.0f : k;
}

}  // namespace gowc::platform::wide
