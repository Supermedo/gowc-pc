// SuperMedo God of War Collection PC - gameplay aspect handling (pc_wide.h)
#include "platform/pc_wide.h"

#include <cstdint>

#include "platform/rsx/gcm_state.h"
#include "platform/settings.h"
#include "platform/window.h"

namespace gowc::platform::wide {

namespace {

float window_factor(float display_aspect) {
    uint32_t width = 0, height = 0;
    window::client_size(width, height);
    if (width < 32 || height < 32 || display_aspect <= 0.0f) return 1.0f;
    return (float(width) / float(height)) / display_aspect;
}

}  // namespace

float factor() {
    if (settings::get(settings::kWideScreen) == 0) return 1.0f;
    const float k = window_factor(rsx::g.display_aspect.load());
    return k < 0.25f ? 0.25f : k > 4.0f ? 4.0f : k;
}

}  // namespace gowc::platform::wide
