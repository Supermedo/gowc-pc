// SuperMedo God of War Collection PC - Linux PC feature (no PS3 counterpart):
// Font rasterizer for pc_ui.cpp and pc_icons.cpp using stb_truetype (replaces Win32 GDI).
#pragma once
#ifndef _WIN32

#include <cstdint>
#include <string>
#include <vector>

namespace gowc::platform::linux_font {

// Rasterize a single Unicode codepoint at pixel height `em` into a padded 8-bit coverage mask
// matching pc_ui.cpp's GDI Glyph layout (ox = left pad, base = baseline row, adv = advance width).
bool rasterize_glyph(int codepoint, int em, int& w, int& h, int& ox, int& base, float& adv,
                     std::vector<uint8_t>& cov);

// Rasterize a UTF-8/ASCII string with capital height `cap` samples into an 8-bit coverage mask
// matching pc_icons.cpp's GDI text_mask() layout, returning the ink bounding box [x0..x1, y0..y1].
bool rasterize_text(const std::string& s, float cap, int& w, int& h, int& x0, int& y0, int& x1, int& y1,
                    std::vector<uint8_t>& cov);

}  // namespace gowc::platform::linux_font

#endif
