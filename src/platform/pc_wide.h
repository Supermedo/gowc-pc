// SuperMedo God of War Collection PC - the game output stays 16:9 in both PC Settings aspect modes and is uniformly
// fitted to the client area by the renderer. The mode selector is retained for now; neither option changes the ratio.
#pragma once

namespace gowc::platform::wide {

// Kept for existing projection call sites; the PC game output is fixed at 16:9 for now.
float factor();

}  // namespace gowc::platform::wide
