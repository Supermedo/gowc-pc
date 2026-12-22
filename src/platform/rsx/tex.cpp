// SuperMedo RSX: texture decoding. RSX textures are big-endian, optionally swizzled (Morton order),
// with mip levels packed back to back and cube faces aligned to 128 bytes.
#include "platform/rsx/tex.h"

#include <algorithm>
#include <cstring>

#include "gowc/arena.h"
#include "platform/rsx/gcm_state.h"
#include "platform/rsx/tex_pack.h"

namespace gowc::rsx {
namespace {

enum Conv { C_COPY, C_SWAP16, C_SWAP32, C_REV32, C_B8, C_G8B8, C_R6G5B5, C_R5G5B5A1, C_D1R5G5B5, C_ARGB_OPAQUE,
            C_A4R4G4B4, C_DEPTH24, C_422, C_A1R5G5B5 };

// SRV component mapping (r, g, b, a) giving the texel the RSX feeds into the ARGB remap crossbar; 0-3 = R..A, 4 = 0, 5 = 1
constexpr uint32_t MAP(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return r | g << 3 | b << 6 | a << 9 | 1u << 12; }
constexpr uint32_t M_RGBA = MAP(0, 1, 2, 3), M_RRRR = MAP(0, 0, 0, 0);
struct Fmt { uint32_t code; uint32_t bpp; uint32_t block; Conv conv; DXGI_FORMAT dx; uint32_t out_bpp; uint32_t map = M_RGBA; };
// block: 0 = texels, else bytes per 4x4 block
const Fmt FORMATS[] = {
    {0x81, 1, 0, C_B8, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x82, 2, 0, C_A1R5G5B5, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x83, 2, 0, C_A4R4G4B4, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x84, 2, 0, C_SWAP16, DXGI_FORMAT_B5G6R5_UNORM, 2},
    {0x85, 4, 0, C_REV32, DXGI_FORMAT_B8G8R8A8_UNORM, 4},
    {0x86, 0, 8, C_COPY, DXGI_FORMAT_BC1_UNORM, 0},
    {0x87, 0, 16, C_COPY, DXGI_FORMAT_BC2_UNORM, 0},
    {0x88, 0, 16, C_COPY, DXGI_FORMAT_BC3_UNORM, 0},
    {0x8B, 2, 0, C_G8B8, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x8F, 2, 0, C_R6G5B5, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x90, 4, 0, C_DEPTH24, DXGI_FORMAT_R32_FLOAT, 4, M_RRRR},
    {0x91, 4, 0, C_DEPTH24, DXGI_FORMAT_R32_FLOAT, 4, M_RRRR},
    {0x92, 2, 0, C_SWAP16, DXGI_FORMAT_R16_UNORM, 2, M_RRRR},
    {0x93, 2, 0, C_SWAP16, DXGI_FORMAT_R16_FLOAT, 2, M_RRRR},
    {0x94, 2, 0, C_SWAP16, DXGI_FORMAT_R16_UNORM, 2, MAP(5, 0, 5, 0)},
    {0x95, 4, 0, C_REV32, DXGI_FORMAT_R16G16_UNORM, 4, MAP(1, 0, 1, 0)},
    {0x97, 2, 0, C_R5G5B5A1, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x98, 2, 0, C_COPY, DXGI_FORMAT_R8G8_UNORM, 2, MAP(1, 0, 1, 0)},
    {0x99, 2, 0, C_COPY, DXGI_FORMAT_R8G8_SNORM, 2, MAP(1, 0, 1, 0)},
    {0x9A, 8, 0, C_SWAP16, DXGI_FORMAT_R16G16B16A16_FLOAT, 8},
    {0x9B, 16, 0, C_SWAP32, DXGI_FORMAT_R32G32B32A32_FLOAT, 16},
    {0x9C, 4, 0, C_SWAP32, DXGI_FORMAT_R32_FLOAT, 4, M_RRRR},
    {0x9D, 2, 0, C_D1R5G5B5, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0x9E, 4, 0, C_ARGB_OPAQUE, DXGI_FORMAT_B8G8R8A8_UNORM, 4},
    {0x9F, 4, 0, C_REV32, DXGI_FORMAT_R16G16_FLOAT, 4, MAP(0, 1, 0, 1)},
    {0xAD, 2, 0, C_422, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
    {0xAE, 2, 0, C_422, DXGI_FORMAT_R8G8B8A8_UNORM, 4},
};

const Fmt* find(uint32_t code) {
    for (auto& f : FORMATS) if (f.code == code) return &f;
    return nullptr;
}

uint32_t log2u(uint32_t v) { uint32_t r = 0; while ((1u << r) < v) r++; return r; }

uint32_t swizzle(uint32_t x, uint32_t y, uint32_t z, uint32_t lw, uint32_t lh, uint32_t ld) {
    uint32_t off = 0, bit = 0, n = std::max(lw, std::max(lh, ld));
    for (uint32_t i = 0; i < n; i++) {
        if (i < lw) off |= ((x >> i) & 1) << bit++;
        if (i < lh) off |= ((y >> i) & 1) << bit++;
        if (i < ld) off |= ((z >> i) & 1) << bit++;
    }
    return off;
}

uint8_t x5to8(uint32_t v) { return uint8_t((v << 3) | (v >> 2)); }
uint8_t x6to8(uint32_t v) { return uint8_t((v << 2) | (v >> 4)); }
uint8_t x4to8(uint32_t v) { return uint8_t(v * 17); }

// convert one texel from its guest bytes to the output format
void convert(const Fmt& f, const uint8_t* s, uint8_t* d) {
    switch (f.conv) {
    case C_COPY: memcpy(d, s, f.out_bpp); break;
    case C_SWAP16: for (uint32_t i = 0; i < f.bpp; i += 2) { d[i] = s[i + 1]; d[i + 1] = s[i]; } break;
    case C_SWAP32: for (uint32_t i = 0; i < f.bpp; i += 4) { d[i] = s[i + 3]; d[i + 1] = s[i + 2]; d[i + 2] = s[i + 1]; d[i + 3] = s[i]; } break;
    case C_REV32: d[0] = s[3]; d[1] = s[2]; d[2] = s[1]; d[3] = s[0]; break;
    case C_ARGB_OPAQUE: d[0] = s[3]; d[1] = s[2]; d[2] = s[1]; d[3] = 255; break;
    case C_B8: d[0] = d[1] = d[2] = d[3] = s[0]; break;
    case C_G8B8: d[0] = s[0]; d[1] = s[1]; d[2] = s[0]; d[3] = s[1]; break;
    case C_A1R5G5B5: { uint32_t v = uint32_t(s[0]) << 8 | s[1];
        d[0] = x5to8((v >> 10) & 31); d[1] = x5to8((v >> 5) & 31); d[2] = x5to8(v & 31); d[3] = (v & 0x8000) ? 255 : 0; break; }
    case C_D1R5G5B5: { uint32_t v = uint32_t(s[0]) << 8 | s[1];
        d[0] = x5to8((v >> 10) & 31); d[1] = x5to8((v >> 5) & 31); d[2] = x5to8(v & 31); d[3] = 255; break; }
    case C_R5G5B5A1: { uint32_t v = uint32_t(s[0]) << 8 | s[1];
        d[0] = x5to8((v >> 11) & 31); d[1] = x5to8((v >> 6) & 31); d[2] = x5to8((v >> 1) & 31); d[3] = (v & 1) ? 255 : 0; break; }
    case C_A4R4G4B4: { uint32_t v = uint32_t(s[0]) << 8 | s[1];
        d[0] = x4to8((v >> 8) & 15); d[1] = x4to8((v >> 4) & 15); d[2] = x4to8(v & 15); d[3] = x4to8(v >> 12); break; }
    case C_R6G5B5: { uint32_t v = uint32_t(s[0]) << 8 | s[1];
        d[0] = x6to8(v >> 10); d[1] = x5to8((v >> 5) & 31); d[2] = x5to8(v & 31); d[3] = 255; break; }
    case C_DEPTH24: { uint32_t v = uint32_t(s[0]) << 16 | uint32_t(s[1]) << 8 | s[2]; float fz = float(v) / 16777215.0f; memcpy(d, &fz, 4); break; }
    case C_422: d[0] = s[0]; d[1] = s[1]; d[2] = s[0]; d[3] = 255; break;
    }
}

struct Layout { uint32_t level_off[16]; uint32_t level_pitch[16]; uint32_t level_rows[16]; uint32_t face_size; };

Layout layout(const TexDesc& t, const Fmt& f) {
    Layout L{};
    uint32_t off = 0;
    for (uint32_t l = 0; l < t.mips && l < 16; l++) {
        uint32_t w = std::max(1u, t.w >> l), h = std::max(1u, t.h >> l), d = std::max(1u, t.d >> l);
        uint32_t pitch, rows;
        if (f.block) {
            uint32_t bw = (w + 3) / 4;
            rows = (h + 3) / 4;
            pitch = (t.linear && t.pitch) ? t.pitch : bw * f.block;
        } else {
            rows = h;
            pitch = (t.linear && t.pitch) ? t.pitch : w * f.bpp;
        }
        L.level_off[l] = off;
        L.level_pitch[l] = pitch;
        L.level_rows[l] = rows;
        off += pitch * rows * d;
    }
    L.face_size = t.cube ? (off + 127) & ~127u : off;
    return L;
}

} // namespace

bool is_depth_format(uint32_t f) { return f >= 0x90 && f <= 0x93; }

uint32_t texture_memory_size(const TexDesc& t) {
    const Fmt* f = find(t.format);
    if (!f) return t.pitch * t.h;
    Layout L = layout(t, *f);
    return L.face_size * (t.cube ? 6 : 1);
}

bool decode_texture(const TexDesc& t, DecodedTex& out) {
    const Fmt* f = find(t.format);
    if (!f) { gowc::log("[rsx] unsupported texture format %02x\n", t.format); return false; }
    Layout L = layout(t, *f);
    uint32_t mips = std::min(t.mips ? t.mips : 1u, 16u);
    out.fmt = f->dx; out.map = f->map;
    out.w = t.w; out.h = t.h; out.d = t.dim == 3 ? t.d : 1; out.mips = mips; out.layers = t.cube ? 6 : 1;
    out.sub.clear(); out.row_pitch.clear(); out.rows.clear();
    for (uint32_t face = 0; face < out.layers; face++) {
        for (uint32_t l = 0; l < mips; l++) {
            uint32_t w = std::max(1u, t.w >> l), h = std::max(1u, t.h >> l), d = t.dim == 3 ? std::max(1u, t.d >> l) : 1;
            const uint8_t* src = mem(t.addr + face * L.face_size + L.level_off[l]);
            std::vector<uint8_t> dst;
            if (f->block) {
                uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4, row = bw * f->block;
                dst.resize(size_t(row) * bh * d);
                for (uint32_t z = 0; z < d; z++)
                    for (uint32_t y = 0; y < bh; y++)
                        memcpy(&dst[(size_t(z) * bh + y) * row], src + (size_t(z) * bh + y) * L.level_pitch[l], row);
                out.row_pitch.push_back(row); out.rows.push_back(bh);
            } else {
                uint32_t row = w * f->out_bpp;
                dst.resize(size_t(row) * h * d);
                bool swz = !t.linear;
                uint32_t lw = log2u(w), lh = log2u(h), ld = log2u(d);
                for (uint32_t z = 0; z < d; z++)
                    for (uint32_t y = 0; y < h; y++) {
                        uint8_t* drow = &dst[(size_t(z) * h + y) * row];
                        for (uint32_t x = 0; x < w; x++) {
                            size_t so = swz ? size_t(swizzle(x, y, z, lw, lh, ld)) * f->bpp
                                            : (size_t(z) * h + y) * L.level_pitch[l] + size_t(x) * f->bpp;
                            convert(*f, src + so, drow + size_t(x) * f->out_bpp);
                        }
                    }
                out.row_pitch.push_back(row); out.rows.push_back(h);
            }
            out.sub.push_back(std::move(dst));
        }
    }
    tex_pack_apply(t, out);   // PC feature (request #19): texture dumps and packs (tex_pack.h)
    return true;
}

}  // namespace gowc::rsx
