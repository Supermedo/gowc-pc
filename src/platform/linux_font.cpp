// SuperMedo God of War Collection PC - Linux PC feature (no PS3 counterpart):
// Font rasterizer for pc_ui.cpp and pc_icons.cpp using stb_truetype (replaces Win32 GDI).
#ifndef _WIN32

#include "platform/linux_font.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include <unistd.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../../launcher/third_party/stb_truetype.h"

namespace gowc::platform::linux_font {
namespace {

namespace fs = std::filesystem;

struct FontData {
    std::vector<uint8_t> bytes;
    stbtt_fontinfo info{};
    bool ok = false;
    int ascent = 0, descent = 0, line_gap = 0;
};

bool load_ttf_file(const fs::path& p, FontData& out) {
    std::error_code ec;
    if (!fs::is_regular_file(p, ec)) return false;
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto sz = f.tellg();
    if (sz < 256 || sz > (32 << 20)) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(buf.data()), sz)) return false;
    const int off = stbtt_GetFontOffsetForIndex(buf.data(), 0);
    if (off < 0) return false;
    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, buf.data(), off)) return false;
    out.bytes = std::move(buf);
    // Re-init info against the moved buffer's data pointer
    stbtt_InitFont(&out.info, out.bytes.data(), off);
    stbtt_GetFontVMetrics(&out.info, &out.ascent, &out.descent, &out.line_gap);
    out.ok = true;
    return true;
}

fs::path exe_dir() {
    char buf[4096]{};
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return {};
    buf[n] = '\0';
    return fs::path(buf).parent_path();
}

const FontData& font() {
    static FontData fd = [] {
        FontData d;
        const fs::path ed = exe_dir();
        std::vector<fs::path> cands;
        if (!ed.empty()) {
            cands.push_back(ed / "Cinzel.ttf");
            cands.push_back(ed / "fonts" / "Cinzel.ttf");
        }
        const char* sys[] = {
            "/usr/share/fonts/google-noto/NotoSerif-Bold.ttf",
            "/usr/share/fonts/noto/NotoSerif-Bold.ttf",
            "/usr/share/fonts/truetype/noto/NotoSerif-Bold.ttf",
            "/usr/share/fonts/liberation-serif/LiberationSerif-Bold.ttf",
            "/usr/share/fonts/liberation/LiberationSerif-Bold.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSerif-Bold.ttf",
            "/usr/share/fonts/dejavu-serif-fonts/DejaVuSerif-Bold.ttf",
            "/usr/share/fonts/TTF/DejaVuSerif-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf",
            "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
            "/usr/share/fonts/noto/NotoSans-Bold.ttf",
            "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        };
        for (const char* s : sys) cands.emplace_back(s);
        for (const auto& p : cands) {
            if (load_ttf_file(p, d)) return d;
        }
        // Fallback scan of /usr/share/fonts for any Bold TTF
        std::error_code ec;
        if (fs::is_directory("/usr/share/fonts", ec)) {
            fs::path any_bold, any_ttf;
            for (const auto& entry : fs::recursive_directory_iterator("/usr/share/fonts", ec)) {
                if (!entry.is_regular_file(ec)) continue;
                const auto ext = entry.path().extension().string();
                if (ext != ".ttf" && ext != ".TTF") continue;
                const auto name = entry.path().filename().string();
                if (name.find("Serif") != std::string::npos && name.find("Bold") != std::string::npos) {
                    if (load_ttf_file(entry.path(), d)) return d;
                }
                if (any_bold.empty() && name.find("Bold") != std::string::npos) any_bold = entry.path();
                if (any_ttf.empty()) any_ttf = entry.path();
            }
            if (!any_bold.empty() && load_ttf_file(any_bold, d)) return d;
            if (!any_ttf.empty() && load_ttf_file(any_ttf, d)) return d;
        }
        return d;
    }();
    return fd;
}

std::mutex g_stb_lock;

}  // namespace

bool rasterize_glyph(int codepoint, int em, int& w, int& h, int& ox, int& base, float& adv,
                     std::vector<uint8_t>& cov) {
    std::lock_guard<std::mutex> lk(g_stb_lock);
    const FontData& fd = font();
    if (!fd.ok) return false;
    const float scale = stbtt_ScaleForMappingEmToPixels(&fd.info, float(std::max(4, em)));
    int adv_u = 0, lsb_u = 0;
    stbtt_GetCodepointHMetrics(&fd.info, codepoint, &adv_u, &lsb_u);
    int gx0 = 0, gy0 = 0, gx1 = 0, gy1 = 0;
    stbtt_GetCodepointBitmapBox(&fd.info, codepoint, scale, scale, &gx0, &gy0, &gx1, &gy1);

    const int pad = em / 4 + 2;
    const int asc_px = int(std::ceil(float(fd.ascent) * scale));
    const int desc_px = int(std::ceil(float(-fd.descent) * scale));
    const int adv_px = std::max(1, int(std::ceil(float(adv_u) * scale)));

    const int left_ext = std::max(0, -gx0);
    const int right_ext = std::max(adv_px, gx1);
    const int top_ext = std::max(asc_px, -gy0);
    const int bot_ext = std::max(desc_px, gy1);

    ox = pad + left_ext;
    base = pad + top_ext;
    w = ox + right_ext + pad;
    h = base + bot_ext + pad;
    adv = float(adv_u) * scale;
    cov.assign(size_t(w) * size_t(h), 0);

    const int bw = gx1 - gx0, bh = gy1 - gy0;
    if (bw > 0 && bh > 0) {
        const int dst_x = ox + gx0;
        const int dst_y = base + gy0;
        if (dst_x >= 0 && dst_y >= 0 && dst_x + bw <= w && dst_y + bh <= h) {
            stbtt_MakeCodepointBitmap(&fd.info, cov.data() + size_t(dst_y) * w + dst_x, bw, bh, w, scale, scale,
                                      codepoint);
        }
    }
    return true;
}

bool rasterize_text(const std::string& s, float cap, int& w, int& h, int& x0, int& y0, int& x1, int& y1,
                    std::vector<uint8_t>& cov) {
    if (s.empty()) return false;
    std::lock_guard<std::mutex> lk(g_stb_lock);
    const FontData& fd = font();
    if (!fd.ok) return false;
    const float em = std::max(8.0f, cap / 0.69f);
    const float scale = stbtt_ScaleForMappingEmToPixels(&fd.info, em);

    // Measure total run width and glyph boxes
    struct Item {
        int cp;
        float x;
        int gx0, gy0, gx1, gy1;
    };
    std::vector<Item> items;
    items.reserve(s.size());
    float pen = 0.0f;
    int min_x = 0, max_x = 1, min_y = -int(std::ceil(float(fd.ascent) * scale)),
        max_y = int(std::ceil(float(-fd.descent) * scale));
    int prev_cp = 0;
    for (unsigned char uc : s) {
        const int cp = int(uc);
        if (prev_cp) pen += float(stbtt_GetCodepointKernAdvance(&fd.info, prev_cp, cp)) * scale;
        int adv_u = 0, lsb_u = 0;
        stbtt_GetCodepointHMetrics(&fd.info, cp, &adv_u, &lsb_u);
        int gx0 = 0, gy0 = 0, gx1 = 0, gy1 = 0;
        stbtt_GetCodepointBitmapBox(&fd.info, cp, scale, scale, &gx0, &gy0, &gx1, &gy1);
        const int px = int(std::floor(pen));
        min_x = std::min(min_x, px + gx0);
        max_x = std::max(max_x, px + gx1);
        min_y = std::min(min_y, gy0);
        max_y = std::max(max_y, gy1);
        items.push_back({cp, pen, gx0, gy0, gx1, gy1});
        pen += float(adv_u) * scale;
        prev_cp = cp;
    }
    max_x = std::max(max_x, int(std::ceil(pen)));

    const int pad = int(em / 3.0f) + 4;
    const int ox = pad - min_x;
    const int oy = pad - min_y;
    w = (max_x - min_x) + pad * 2;
    h = (max_y - min_y) + pad * 2;
    cov.assign(size_t(w) * size_t(h), 0);

    std::vector<uint8_t> tmp;
    for (const auto& it : items) {
        const int bw = it.gx1 - it.gx0, bh = it.gy1 - it.gy0;
        if (bw <= 0 || bh <= 0) continue;
        tmp.assign(size_t(bw) * size_t(bh), 0);
        const float shift_x = it.x - std::floor(it.x);
        stbtt_MakeCodepointBitmapSubpixel(&fd.info, tmp.data(), bw, bh, bw, scale, scale, shift_x, 0.0f, it.cp);
        const int dx = ox + int(std::floor(it.x)) + it.gx0;
        const int dy = oy + it.gy0;
        for (int yy = 0; yy < bh; ++yy) {
            const int dst_y = dy + yy;
            if (dst_y < 0 || dst_y >= h) continue;
            for (int xx = 0; xx < bw; ++xx) {
                const int dst_x = dx + xx;
                if (dst_x < 0 || dst_x >= w) continue;
                uint8_t& d = cov[size_t(dst_y) * w + dst_x];
                d = std::max(d, tmp[size_t(yy) * bw + xx]);
            }
        }
    }

    x0 = w; y0 = h; x1 = -1; y1 = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (cov[size_t(y) * w + x] > 24) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
        }
    }
    return x1 >= x0;
}

}  // namespace gowc::platform::linux_font

#endif
