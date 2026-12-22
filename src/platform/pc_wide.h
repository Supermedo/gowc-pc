// SuperMedo God of War Collection PC - Fill the screen expands the gameplay view to the client aspect. The renderer
// scales the complete output to that aspect while projection call sites preserve fixed-element proportions.
#pragma once

namespace gowc::platform::wide {

// Window aspect relative to the game's fixed 16:9 aspect.
float factor();

}  // namespace gowc::platform::wide
