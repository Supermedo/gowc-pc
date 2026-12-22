// SuperMedo God of War Collection PC - PC feature (requests #31, #48, #116; our own code): wide screens filled.
// With settings.ini WideScreen=1 (PC Settings "Aspect ratio": Fill the screen) a window wider than 16:9 shows a
// wider view instead of black bars at its sides ("Hor+": the height seen stays the game's):
//   - each game's 3D views are widened by factor() (view_set_projection: the frustum's tan_x, so the sides are not
//     culled; gs_draw_projection: the matrix the draws use, x scale divided by it). The 16:9 picture the game
//     draws then holds the wider view pressed together sideways;
//   - the renderer stretches that picture back over the window's whole width (rsx/d3d12.cpp, rsx/vulkan.cpp
//     present: the picture's shape 16:9 x factor());
//   - what is drawn through gs_draw_projection with the HUD's camera (the flash HUD, its texts, the rage emblem)
//     is pressed by the same factor, so after the stretch it keeps its 16:9 shape, centred; the movies' quad is
//     made narrower the same way (movie.cpp); the PC overlay (PC Settings, the button icons, the FPS counter) stays
//     in the centred 16:9 rectangle. Full-screen passes (fades, blur, the post effects) fill the whole width.
// The picture keeps the render resolution's pixels: for a sharp picture its 16:9 width should reach the screen's
// (a 3440 x 1440 screen: Resolution 2160p, or settings.ini RenderHeight=1935).
#pragma once

namespace gowc::platform::wide {

// 1, or (WideScreen on) the window's shape against 16:9 when it is wider, at most 4 (64:9)
float factor();

}  // namespace gowc::platform::wide
