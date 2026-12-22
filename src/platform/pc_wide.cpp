// SuperMedo God of War Collection PC - wide screens filled (PC feature, requests #31, #48, #116; pc_wide.h)
#include "platform/pc_wide.h"

#include <cstdint>

#include "platform/settings.h"
#include "platform/window.h"

namespace gowc::platform::wide {

float factor() {
    if (settings::get(settings::kWideScreen) == 0) return 1.0f;
    uint32_t w = 0, h = 0;
    window::client_size(w, h);
    if (w < 32 || h < 32) return 1.0f;   // minimized: the client area is 0 (or 1 x 1)
    const float k = (float(w) / float(h)) / (16.0f / 9.0f);
    return k <= 1.0f ? 1.0f : k >= 4.0f ? 4.0f : k;
}

}  // namespace gowc::platform::wide
