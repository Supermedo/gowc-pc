// SuperMedo God of War Collection PC - texture dumps and texture packs (PC feature, request #19; tex_pack.h)
#include "platform/rsx/tex_pack.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <zlib.h>

#include "gowc/arena.h"
#include "platform/data_dir.h"
#include "platform/settings.h"
#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#endif

namespace gowc::rsx {
namespace {

namespace fs = std::filesystem;

constexpr uint32_t kFmtBc7 = 98;   // DXGI_FORMAT_BC7_UNORM (not in the Linux enum of tex.h)

fs::path exe_path() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
    return n ? fs::path(std::wstring(buf, n)) : fs::current_path() / "gow.exe";
#else
    char buf[4096];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof buf - 1);
    return n > 0 ? fs::path(std::string(buf, size_t(n))) : fs::current_path() / "gow";
#endif
}

// "gow1" / "gow2" from the exe's name (gow2.exe, a test copy gow2_k22.exe), else "gow"
std::string game_folder() {
    std::string s = exe_path().stem().string();
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    if (s.size() >= 4 && s.compare(0, 3, "gow") == 0 && (s[3] == '1' || s[3] == '2')) return s.substr(0, 4);
    return "gow";
}

uint64_t hash64(const std::vector<uint8_t>& d, uint64_t seed) {
    uint64_t h = seed ^ 0x9e3779b97f4a7c15ull ^ (uint64_t(d.size()) * 0xff51afd7ed558ccdull);
    size_t i = 0;
    for (; i + 8 <= d.size(); i += 8) {
        uint64_t v;
        std::memcpy(&v, d.data() + i, 8);
        h ^= v * 0x87c37b91114253d5ull;
        h = (h << 31 | h >> 33) * 0x4cf5ad432745937full;
    }
    for (; i < d.size(); ++i) h = (h ^ d[i]) * 0x100000001b3ull;
    h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33;
    return h;
}

bool is_bc(uint32_t f) { return f == DXGI_FORMAT_BC1_UNORM || f == DXGI_FORMAT_BC2_UNORM || f == DXGI_FORMAT_BC3_UNORM || f == kFmtBc7; }
uint32_t bc_block(uint32_t f) { return f == DXGI_FORMAT_BC1_UNORM ? 8 : 16; }

// bytes a pixel of an uncompressed format the decoder makes
uint32_t px_bytes(uint32_t f) {
    switch (f) {
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return 16;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16G16B16A16_UNORM: return 8;
    case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_R16G16_FLOAT: case DXGI_FORMAT_R16G16_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM: return 4;
    case DXGI_FORMAT_R8G8_UNORM: case DXGI_FORMAT_R8G8_SNORM: case DXGI_FORMAT_R16_FLOAT: case DXGI_FORMAT_R16_UNORM:
    case DXGI_FORMAT_B5G6R5_UNORM: case DXGI_FORMAT_B5G5R5A1_UNORM: case DXGI_FORMAT_B4G4R4A4_UNORM: return 2;
    case DXGI_FORMAT_R8_UNORM: return 1;
    default: return 0;
    }
}

void put32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(uint8_t(v >> (8 * i))); }
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
constexpr uint32_t fourcc(const char* s) { return uint32_t(uint8_t(s[0])) | uint32_t(uint8_t(s[1])) << 8 | uint32_t(uint8_t(s[2])) << 16 | uint32_t(uint8_t(s[3])) << 24; }

// a DDS file of a 2D texture (layer 0 of `t`, all its mips)
std::vector<uint8_t> make_dds(const DecodedTex& t) {
    std::vector<uint8_t> o;
    const uint32_t f = t.fmt;
    const bool bc = is_bc(f);
    put32(o, fourcc("DDS "));
    put32(o, 124);
    put32(o, 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | (bc ? 0x80000 : 0x8));   // caps height width pixelformat mips size
    put32(o, t.h);
    put32(o, t.w);
    put32(o, t.row_pitch.empty() ? 0 : (bc ? uint32_t(t.sub[0].size()) : t.row_pitch[0]));
    put32(o, 0);
    put32(o, t.mips);
    for (int i = 0; i < 11; ++i) put32(o, 0);
    // the pixel format: DXT1/3/5 and BGRA8 / RGBA8 the usual way, the rest with the DX10 header
    put32(o, 32);
    bool dx10 = false;
    if (f == DXGI_FORMAT_BC1_UNORM || f == DXGI_FORMAT_BC2_UNORM || f == DXGI_FORMAT_BC3_UNORM) {
        put32(o, 0x4);
        put32(o, fourcc(f == DXGI_FORMAT_BC1_UNORM ? "DXT1" : f == DXGI_FORMAT_BC2_UNORM ? "DXT3" : "DXT5"));
        for (int i = 0; i < 5; ++i) put32(o, 0);
    } else if (f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM) {
        const bool bgra = f == DXGI_FORMAT_B8G8R8A8_UNORM;
        put32(o, 0x40 | 0x1);
        put32(o, 0);
        put32(o, 32);
        put32(o, bgra ? 0x00ff0000u : 0x000000ffu);
        put32(o, 0x0000ff00u);
        put32(o, bgra ? 0x000000ffu : 0x00ff0000u);
        put32(o, 0xff000000u);
    } else {
        dx10 = true;
        put32(o, 0x4);
        put32(o, fourcc("DX10"));
        for (int i = 0; i < 5; ++i) put32(o, 0);
    }
    put32(o, 0x1000 | (t.mips > 1 ? 0x400000 | 0x8 : 0));   // texture (mipmap, complex)
    for (int i = 0; i < 4; ++i) put32(o, 0);
    if (dx10) {
        put32(o, f);
        put32(o, 3);   // a 2D texture
        put32(o, 0);
        put32(o, 1);
        put32(o, 0);
    }
    for (uint32_t m = 0; m < t.mips && m < t.sub.size(); ++m) o.insert(o.end(), t.sub[m].begin(), t.sub[m].end());
    return o;
}


// a PNG file (8-bit grey, grey + alpha, RGB, RGBA or palette, not interlaced) read into `out` as one level of 8-bit
// RGBA (straight alpha); the mips are made by the caller
uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
bool read_png_bytes(const std::vector<uint8_t>& f, DecodedTex& out) {
    static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    const uint8_t* p = f.data();
    const size_t n = f.size();
    if (n < 33 || std::memcmp(p, kSig, 8) != 0) return false;
    uint32_t w = 0, h = 0;
    int depth = 0, type = -1, interlace = 0;
    std::vector<uint8_t> z, pal, trns;
    for (size_t at = 8; at + 12 <= n;) {
        const uint32_t len = be32(p + at);
        if (len > n - at - 12) return false;
        const uint8_t* t = p + at + 4;
        const uint8_t* d = p + at + 8;
        if (std::memcmp(t, "IHDR", 4) == 0 && len >= 13) {
            w = be32(d); h = be32(d + 4); depth = d[8]; type = d[9]; interlace = d[12];
        } else if (std::memcmp(t, "PLTE", 4) == 0) {
            pal.assign(d, d + len);
        } else if (std::memcmp(t, "tRNS", 4) == 0) {
            trns.assign(d, d + len);
        } else if (std::memcmp(t, "IDAT", 4) == 0) {
            z.insert(z.end(), d, d + len);
        } else if (std::memcmp(t, "IEND", 4) == 0) {
            break;
        }
        at += 12 + size_t(len);
    }
    const size_t bpp = type == 0 ? 1 : type == 4 ? 2 : type == 2 ? 3 : type == 6 ? 4 : type == 3 ? 1 : 0;
    if (!w || !h || w > 16384 || h > 16384 || depth != 8 || !bpp || interlace || (type == 3 && pal.size() < 3)) return false;
    const size_t stride = size_t(w) * bpp;
    std::vector<uint8_t> raw((stride + 1) * size_t(h));
    uLongf got = uLongf(raw.size());
    if (uncompress(raw.data(), &got, z.data(), uLong(z.size())) != Z_OK || got != raw.size()) return false;
    std::vector<uint8_t> prev(stride, 0), cur(stride, 0), px(size_t(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t* s = &raw[size_t(y) * (stride + 1)];
        const uint8_t flt = *s++;
        for (size_t i = 0; i < stride; ++i) {
            const int a = i >= bpp ? cur[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
            int v = s[i];
            switch (flt) {
            case 0: break;
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) >> 1; break;
            case 4: {
                const int q = a + b - c, pa = std::abs(q - a), pb = std::abs(q - b), pc = std::abs(q - c);
                v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                break;
            }
            default: return false;
            }
            cur[i] = uint8_t(v);
        }
        for (uint32_t x = 0; x < w; ++x) {
            const uint8_t* q = &cur[size_t(x) * bpp];
            uint8_t* o = &px[(size_t(y) * w + x) * 4];
            switch (type) {
            case 0: o[0] = o[1] = o[2] = q[0]; o[3] = 255; break;
            case 4: o[0] = o[1] = o[2] = q[0]; o[3] = q[1]; break;
            case 2: o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; o[3] = 255; break;
            case 6: std::memcpy(o, q, 4); break;
            default: {   // 3: palette
                const size_t k = q[0];
                if (k * 3 + 2 < pal.size()) { o[0] = pal[k * 3]; o[1] = pal[k * 3 + 1]; o[2] = pal[k * 3 + 2]; }
                else o[0] = o[1] = o[2] = 0;
                o[3] = k < trns.size() ? trns[k] : 255;
                break;
            }
            }
        }
        std::swap(prev, cur);
    }
    out.fmt = DXGI_FORMAT_R8G8B8A8_UNORM;
    out.w = w; out.h = h; out.d = 1; out.layers = 1; out.mips = 1;
    out.sub.clear(); out.row_pitch.clear(); out.rows.clear();
    out.sub.push_back(std::move(px));
    out.row_pitch.push_back(w * 4);
    out.rows.push_back(h);
    return true;
}

// a DDS or PNG file read into `out` (2D, one layer); false: not one the renderer can take
bool read_dds(const fs::path& p, DecodedTex& out) {
#ifdef _WIN32
    FILE* fp = _wfopen(p.c_str(), L"rb");
#else
    FILE* fp = std::fopen(p.c_str(), "rb");
#endif
    if (!fp) return false;
    std::vector<uint8_t> d;
    std::fseek(fp, 0, SEEK_END);
    const long n = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    if (n > 32 && n < (512l << 20)) {
        d.resize(size_t(n));
        if (std::fread(d.data(), 1, d.size(), fp) != d.size()) d.clear();
    }
    std::fclose(fp);
    const bool png = d.size() >= 8 && d[0] == 0x89 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G';
    if (png && !read_png_bytes(d, out)) return false;
    if (png) goto mips;
    {
    if (d.size() < 128 || get32(d.data()) != fourcc("DDS ") || get32(d.data() + 4) != 124) return false;
    const uint8_t* h = d.data() + 4;
    const uint32_t hh = get32(h + 8), ww = get32(h + 12), caps2 = get32(h + 108);
    uint32_t mips = std::max(1u, get32(h + 24));
    const uint8_t* pf = h + 72;
    const uint32_t pflags = get32(pf + 4), cc = get32(pf + 8), bits = get32(pf + 12);
    size_t at = 128;
    uint32_t f = 0;
    if (pflags & 0x4) {
        if (cc == fourcc("DXT1")) f = DXGI_FORMAT_BC1_UNORM;
        else if (cc == fourcc("DXT2") || cc == fourcc("DXT3")) f = DXGI_FORMAT_BC2_UNORM;
        else if (cc == fourcc("DXT4") || cc == fourcc("DXT5")) f = DXGI_FORMAT_BC3_UNORM;
        else if (cc == fourcc("DX10")) {
            if (d.size() < 148) return false;
            const uint32_t x = get32(d.data() + 128), dim = get32(d.data() + 132), arr = get32(d.data() + 140);
            if (dim != 3 || arr > 1) return false;
            switch (x) {
            case 70: case 71: case 72: f = DXGI_FORMAT_BC1_UNORM; break;   // (sRGB read as stored: the game's
            case 73: case 74: case 75: f = DXGI_FORMAT_BC2_UNORM; break;   //  textures hold their values as is)
            case 76: case 77: case 78: f = DXGI_FORMAT_BC3_UNORM; break;
            case 97: case 98: case 99: f = kFmtBc7; break;
            case 27: case 28: case 29: f = DXGI_FORMAT_R8G8B8A8_UNORM; break;
            case 87: case 90: case 91: f = DXGI_FORMAT_B8G8R8A8_UNORM; break;
            default: return false;
            }
            at = 148;
        }
    } else if ((pflags & 0x40) && bits == 32) {
        const uint32_t rm = get32(pf + 16), bm = get32(pf + 24);
        if (rm == 0x00ff0000u && bm == 0x000000ffu) f = DXGI_FORMAT_B8G8R8A8_UNORM;
        else if (rm == 0x000000ffu && bm == 0x00ff0000u) f = DXGI_FORMAT_R8G8B8A8_UNORM;
    }
    if (!f || !ww || !hh || ww > 16384 || hh > 16384 || (caps2 & 0x200)) return false;   // (0x200: a cube map)
    out.fmt = DXGI_FORMAT(f);
    out.w = ww; out.h = hh; out.d = 1; out.layers = 1;
    out.sub.clear(); out.row_pitch.clear(); out.rows.clear();
    mips = std::min(mips, 16u);
    for (uint32_t m = 0; m < mips; ++m) {
        const uint32_t w = std::max(1u, ww >> m), hm = std::max(1u, hh >> m);
        uint32_t row, rows;
        if (is_bc(f)) { row = std::max(1u, (w + 3) / 4) * bc_block(f); rows = std::max(1u, (hm + 3) / 4); }
        else { row = w * 4; rows = hm; }
        const size_t size = size_t(row) * rows;
        if (at + size > d.size()) break;
        out.sub.emplace_back(d.begin() + std::ptrdiff_t(at), d.begin() + std::ptrdiff_t(at + size));
        out.row_pitch.push_back(row);
        out.rows.push_back(rows);
        at += size;
    }
    out.mips = uint32_t(out.sub.size());
    if (!out.mips) return false;
    }
mips:
    // one level of 8-bit RGBA: the mips made here (a box filter), as the game's own textures have them
    if (out.mips == 1 && !is_bc(out.fmt)) {
        uint32_t w = out.w, hm = out.h;
        while ((w > 1 || hm > 1) && out.sub.size() < 16) {
            const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, hm / 2);
            const std::vector<uint8_t>& s = out.sub.back();
            std::vector<uint8_t> n2(size_t(nw) * nh * 4);
            for (uint32_t y = 0; y < nh; ++y)
                for (uint32_t x = 0; x < nw; ++x)
                    for (uint32_t c = 0; c < 4; ++c) {
                        const uint32_t x0 = std::min(w - 1, x * 2), x1 = std::min(w - 1, x * 2 + 1);
                        const uint32_t y0 = std::min(hm - 1, y * 2), y1 = std::min(hm - 1, y * 2 + 1);
                        const uint32_t sum = s[(size_t(y0) * w + x0) * 4 + c] + s[(size_t(y0) * w + x1) * 4 + c] +
                                             s[(size_t(y1) * w + x0) * 4 + c] + s[(size_t(y1) * w + x1) * 4 + c];
                        n2[(size_t(y) * nw + x) * 4 + c] = uint8_t((sum + 2) / 4);
                    }
            out.sub.push_back(std::move(n2));
            out.row_pitch.push_back(nw * 4);
            out.rows.push_back(nh);
            w = nw; hm = nh;
        }
        out.mips = uint32_t(out.sub.size());
    }
    return true;
}

struct Pack {
    std::mutex lock;
    bool scanned = false;
    fs::path root, dump_dir;
    std::unordered_map<uint64_t, fs::path> files;            // the pack's files by hash
    std::unordered_set<uint64_t> dumped;
    std::unordered_map<uint32_t, uint32_t> dumps_at;         // versions dumped per address
    bool dump_ready = false;
};
Pack& P() { static Pack p; return p; }

void scan_files(Pack& p);
void scan(Pack& p) {
    p.scanned = true;
    try { scan_files(p); } catch (...) { gowc::log("[textures] the textures folder could not be read\n"); }
}
void scan_files(Pack& p) {
    p.root = data_dir::path() / "textures" / game_folder();
    p.dump_dir = data_dir::path() / "textures" / "dump" / game_folder();
    std::error_code ec;
    if (!fs::is_directory(p.root, ec)) return;
    for (fs::recursive_directory_iterator it(p.root, fs::directory_options::skip_permission_denied, ec), end; it != end;
         it.increment(ec)) {
        if (ec) break;
        if (it->is_directory(ec)) continue;
        std::string ext = it->path().extension().string();
        for (char& c : ext) c = char(std::tolower(uint8_t(c)));
        if (ext != ".dds" && ext != ".png") continue;
        const std::string stem = it->path().stem().string();
        if (stem.size() < 16) continue;
        uint64_t v = 0;
        bool ok = true;
        for (size_t i = stem.size() - 16; i < stem.size(); ++i) {
            const char c = char(std::tolower(uint8_t(stem[i])));
            const int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (x < 0) { ok = false; break; }
            v = v << 4 | uint64_t(x);
        }
        if (ok) p.files.emplace(v, it->path());
    }
    if (!p.files.empty()) gowc::log("[textures] %zu pack files in textures/%s\n", p.files.size(), game_folder().c_str());
}

}  // namespace

void tex_pack_apply(const TexDesc& t, DecodedTex& out) {
    if (t.dim != 2 || t.cube || out.layers != 1 || out.sub.empty()) return;
    Pack& p = P();
    const bool dump = platform::settings::get(platform::settings::kTextureDump) != 0;
    std::lock_guard lk(p.lock);
    if (!p.scanned) scan(p);
    if (!dump && p.files.empty()) return;
    const uint64_t h = hash64(out.sub[0], uint64_t(out.fmt) << 40 ^ uint64_t(out.w) << 20 ^ out.h);
    if (dump && !p.dumped.count(h) && (is_bc(out.fmt) || px_bytes(out.fmt))) {
        p.dumped.insert(h);
        uint32_t& n = p.dumps_at[t.addr];
        if (n < 4) {   // (a texture that keeps changing: a movie, a font page)
            ++n;
            std::error_code ec;
            if (!p.dump_ready) { fs::create_directories(p.dump_dir, ec); p.dump_ready = true; }
            char name[64];
            std::snprintf(name, sizeof name, "%ux%u_%016llx.dds", out.w, out.h, static_cast<unsigned long long>(h));
            const fs::path file = p.dump_dir / name;
            if (!fs::exists(file, ec)) {
                const std::vector<uint8_t> dds = make_dds(out);
#ifdef _WIN32
                FILE* fp = _wfopen(file.c_str(), L"wb");
#else
                FILE* fp = std::fopen(file.c_str(), "wb");
#endif
                if (fp) { std::fwrite(dds.data(), 1, dds.size(), fp); std::fclose(fp); }
            }
        }
    }
    if (t.unnorm) return;
    const auto f = p.files.find(h);
    if (f == p.files.end()) return;
    DecodedTex r;   // (read each time the texture is decoded: a pack is not kept in memory)
    if (!read_dds(f->second, r)) {
        gowc::log("[textures] %016llx: not a file the game can use (DDS: 2D, DXT1/3/5, BC7, RGBA or BGRA 8-bit; PNG: 8-bit, not interlaced)\n",
                  static_cast<unsigned long long>(h));
        p.files.erase(f);
        return;
    }
    r.map = out.map;   // the texture's channel mapping stays
    out = std::move(r);
}

}  // namespace gowc::rsx
