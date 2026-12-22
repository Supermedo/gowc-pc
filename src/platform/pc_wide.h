// SuperMedo God of War Collection PC - PC aspect handling (requests #31, #48, #116; our own code).
// "16:9 (game)" presents the complete game image at its display aspect, uniformly fitted and letterboxed as needed.
// "Fill the screen" adapts only the 3D view to the client area's aspect; fixed-aspect game elements, movies and the
// PC overlay stay proportionally scaled in a centered display-aspect region.
#pragma once

namespace gowc::platform::wide {

// 1, or (WideScreen on) the client area's aspect against the display aspect.
float factor();

}  // namespace gowc::platform::wide
