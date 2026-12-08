// SuperMedo God of War Collection PC - the native MPEG-2 video decoder (see mpeg2_video.h). Written from
// ISO/IEC 13818-2: the syntax of clause 6, the VLC tables of annex B, inverse scan / quantisation /
// mismatch control of 7.2-7.4, a separable IDCT computed in double precision (the reference transform
// of annex A, rounded once at the end), and frame-based motion compensation of 7.6.
#include "sdk/mpeg2/mpeg2_video.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "gowc/arena.h"

namespace gowc::sdk::mpeg2 {

namespace {

// ---- bit reader ----------------------------------------------------------------------------------

struct Bits {
    const u8* p = nullptr;
    const u8* end = nullptr;
    u64 cache = 0;   // the next bits, left aligned
    int count = 0;   // valid bits in cache
    u32 fake = 0;    // zero bytes read past the end

    void init(const u8* b, const u8* e) {
        p = b;
        end = e;
        cache = 0;
        count = 0;
        fake = 0;
        fill();
    }
    void fill() {
        while (count <= 56) {
            u64 byte = 0;
            if (p < end) byte = *p++;
            else ++fake;
            cache |= byte << (56 - count);
            count += 8;
        }
    }
    u32 peek(int n) const { return u32(cache >> (64 - n)); }   // 1 <= n <= 32
    void skip(int n) {
        cache <<= n;
        count -= n;
        fill();
    }
    u32 get(int n) {
        const u32 v = peek(n);
        skip(n);
        return v;
    }
    bool get1() { return get(1) != 0; }
    // past the end of the data (the zero bytes made up behind it were reached)
    bool overrun() const { return s64(fake) * 8 - count > 0; }
};

// ---- VLC tables (annex B) ------------------------------------------------------------------------

struct VlcCode {
    const char* bits;   // '0' / '1', blanks ignored
    s16 a, b;
};

struct VlcEntry {
    u8 len;   // 0: not a valid code
    s16 a, b;
};

struct Vlc {
    int bits = 0;
    std::vector<VlcEntry> table;

    Vlc(const VlcCode* codes, size_t n, int max_bits) : bits(max_bits), table(size_t(1) << max_bits) {
        for (size_t i = 0; i < n; ++i) {
            u32 code = 0;
            int len = 0;
            for (const char* c = codes[i].bits; *c; ++c) {
                if (*c == ' ') continue;
                code = (code << 1) | u32(*c == '1');
                ++len;
            }
            if (len > max_bits) fatal("mpeg2: VLC code %s longer than %d bits", codes[i].bits, max_bits);
            const u32 first = code << (max_bits - len), last = first + (1u << (max_bits - len));
            for (u32 k = first; k < last; ++k) {
                if (table[k].len) fatal("mpeg2: VLC code %s is not prefix free", codes[i].bits);
                table[k] = {u8(len), codes[i].a, codes[i].b};
            }
        }
    }
    // the entry the next bits start (len 0: no code; nothing is consumed then)
    const VlcEntry& read(Bits& br) const {
        const VlcEntry& e = table[br.peek(bits)];
        if (e.len) br.skip(e.len);
        return e;
    }
};

// macroblock_type flags
enum : int { kQuant = 1, kFwd = 2, kBwd = 4, kPattern = 8, kIntra = 16 };

const VlcCode kMbaCodes[] = {   // B-1 (value = increment); 0000 0001 000 escape and 0000 0001 111 stuffing apart
    {"1", 1, 0},            {"011", 2, 0},          {"010", 3, 0},          {"0011", 4, 0},
    {"0010", 5, 0},         {"00011", 6, 0},        {"00010", 7, 0},        {"0000111", 8, 0},
    {"0000110", 9, 0},      {"00001011", 10, 0},    {"00001010", 11, 0},    {"00001001", 12, 0},
    {"00001000", 13, 0},    {"00000111", 14, 0},    {"00000110", 15, 0},    {"0000010111", 16, 0},
    {"0000010110", 17, 0},  {"0000010101", 18, 0},  {"0000010100", 19, 0},  {"0000010011", 20, 0},
    {"0000010010", 21, 0},  {"00000100011", 22, 0}, {"00000100010", 23, 0}, {"00000100001", 24, 0},
    {"00000100000", 25, 0}, {"00000011111", 26, 0}, {"00000011110", 27, 0}, {"00000011101", 28, 0},
    {"00000011100", 29, 0}, {"00000011011", 30, 0}, {"00000011010", 31, 0}, {"00000011001", 32, 0},
    {"00000011000", 33, 0},
};
const VlcCode kMbTypeI[] = {{"1", kIntra, 0}, {"01", kQuant | kIntra, 0}};   // B-2
const VlcCode kMbTypeP[] = {                                                // B-3
    {"1", kFwd | kPattern, 0},           {"01", kPattern, 0},         {"001", kFwd, 0},
    {"00011", kIntra, 0},                {"00010", kQuant | kFwd | kPattern, 0},
    {"00001", kQuant | kPattern, 0},     {"000001", kQuant | kIntra, 0},
};
const VlcCode kMbTypeB[] = {   // B-4
    {"10", kFwd | kBwd, 0},          {"11", kFwd | kBwd | kPattern, 0},   {"010", kBwd, 0},
    {"011", kBwd | kPattern, 0},     {"0010", kFwd, 0},                   {"0011", kFwd | kPattern, 0},
    {"00011", kIntra, 0},            {"00010", kQuant | kFwd | kBwd | kPattern, 0},
    {"000011", kQuant | kFwd | kPattern, 0}, {"000010", kQuant | kBwd | kPattern, 0},
    {"000001", kQuant | kIntra, 0},
};
const VlcCode kCbpCodes[] = {   // B-9
    {"111", 60, 0},       {"1101", 4, 0},       {"1100", 8, 0},       {"1011", 16, 0},      {"1010", 32, 0},
    {"10011", 12, 0},     {"10010", 48, 0},     {"10001", 20, 0},     {"10000", 40, 0},     {"01111", 28, 0},
    {"01110", 44, 0},     {"01101", 52, 0},     {"01100", 56, 0},     {"01011", 1, 0},      {"01010", 61, 0},
    {"01001", 2, 0},      {"01000", 62, 0},     {"001111", 24, 0},    {"001110", 36, 0},    {"001101", 3, 0},
    {"001100", 63, 0},    {"0010111", 5, 0},    {"0010110", 9, 0},    {"0010101", 17, 0},   {"0010100", 33, 0},
    {"0010011", 6, 0},    {"0010010", 10, 0},   {"0010001", 18, 0},   {"0010000", 34, 0},   {"00011111", 7, 0},
    {"00011110", 11, 0},  {"00011101", 19, 0},  {"00011100", 35, 0},  {"00011011", 13, 0},  {"00011010", 49, 0},
    {"00011001", 21, 0},  {"00011000", 41, 0},  {"00010111", 14, 0},  {"00010110", 50, 0},  {"00010101", 22, 0},
    {"00010100", 42, 0},  {"00010011", 15, 0},  {"00010010", 51, 0},  {"00010001", 23, 0},  {"00010000", 43, 0},
    {"00001111", 25, 0},  {"00001110", 37, 0},  {"00001101", 26, 0},  {"00001100", 38, 0},  {"00001011", 29, 0},
    {"00001010", 45, 0},  {"00001001", 53, 0},  {"00001000", 57, 0},  {"00000111", 30, 0},  {"00000110", 46, 0},
    {"00000101", 54, 0},  {"00000100", 58, 0},  {"000000111", 31, 0}, {"000000110", 47, 0}, {"000000101", 55, 0},
    {"000000100", 59, 0}, {"000000011", 27, 0}, {"000000010", 39, 0}, {"000000001", 0, 0},
};
const VlcCode kMotionCodes[] = {   // B-10, magnitude only (the sign bit follows a non-zero code)
    {"1", 0, 0},            {"01", 1, 0},           {"001", 2, 0},          {"0001", 3, 0},
    {"000011", 4, 0},       {"0000101", 5, 0},      {"0000100", 6, 0},      {"0000011", 7, 0},
    {"000001011", 8, 0},    {"000001010", 9, 0},    {"000001001", 10, 0},   {"0000010001", 11, 0},
    {"0000010000", 12, 0},  {"0000001111", 13, 0},  {"0000001110", 14, 0},  {"0000001101", 15, 0},
    {"0000001100", 16, 0},
};
const VlcCode kDcLumCodes[] = {   // B-12
    {"100", 0, 0},  {"00", 1, 0},    {"01", 2, 0},     {"101", 3, 0},     {"110", 4, 0},       {"1110", 5, 0},
    {"11110", 6, 0}, {"111110", 7, 0}, {"1111110", 8, 0}, {"11111110", 9, 0}, {"111111110", 10, 0},
    {"111111111", 11, 0},
};
const VlcCode kDcChromCodes[] = {   // B-13
    {"00", 0, 0},      {"01", 1, 0},       {"10", 2, 0},        {"110", 3, 0},        {"1110", 4, 0},
    {"11110", 5, 0},   {"111110", 6, 0},   {"1111110", 7, 0},   {"11111110", 8, 0},   {"111111110", 9, 0},
    {"1111111110", 10, 0}, {"1111111111", 11, 0},
};

constexpr s16 kEob = 64, kEsc = 65;   // run values standing for end of block / escape

// B-14 (a = run, b = level; the sign bit follows). "1s" for the first coefficient of a non-intra block
// is handled apart; here "11s" is run 0 level 1 and "10" end of block.
const VlcCode kDct0Codes[] = {
    {"10", kEob, 0},           {"11", 0, 1},              {"011", 1, 1},             {"0100", 0, 2},
    {"0101", 2, 1},            {"00101", 0, 3},           {"00111", 3, 1},           {"00110", 4, 1},
    {"000110", 1, 2},          {"000111", 5, 1},          {"000101", 6, 1},          {"000100", 7, 1},
    {"0000110", 0, 4},         {"0000100", 2, 2},         {"0000111", 8, 1},         {"0000101", 9, 1},
    {"000001", kEsc, 0},       {"00100110", 0, 5},        {"00100001", 0, 6},        {"00100101", 1, 3},
    {"00100100", 3, 2},        {"00100111", 10, 1},       {"00100011", 11, 1},       {"00100010", 12, 1},
    {"00100000", 13, 1},       {"0000001010", 0, 7},      {"0000001100", 1, 4},      {"0000001011", 2, 3},
    {"0000001111", 4, 2},      {"0000001001", 5, 2},      {"0000001110", 14, 1},     {"0000001101", 15, 1},
    {"0000001000", 16, 1},
};
// B-15 (intra_vlc_format = 1), its codes shorter than 12 bits
const VlcCode kDct1Codes[] = {
    {"0110", kEob, 0},         {"10", 0, 1},              {"010", 1, 1},             {"110", 0, 2},
    {"00101", 2, 1},           {"0111", 0, 3},            {"00111", 3, 1},           {"000110", 4, 1},
    {"00110", 1, 2},           {"000111", 5, 1},          {"0000110", 6, 1},         {"0000100", 7, 1},
    {"11100", 0, 4},           {"0000111", 2, 2},         {"0000101", 8, 1},         {"1111000", 9, 1},
    {"000001", kEsc, 0},       {"11101", 0, 5},           {"000101", 0, 6},          {"1111001", 1, 3},
    {"00100110", 3, 2},        {"1111010", 10, 1},        {"00100001", 11, 1},       {"00100101", 12, 1},
    {"00100100", 13, 1},       {"000100", 0, 7},          {"00100111", 1, 4},        {"11111100", 2, 3},
    {"11111101", 4, 2},        {"000000100", 5, 2},       {"000000101", 14, 1},      {"000000111", 15, 1},
    {"0000001101", 16, 1},     {"1111011", 0, 8},         {"1111100", 0, 9},         {"00100011", 0, 10},
    {"00100010", 0, 11},       {"00100000", 1, 5},        {"0000001100", 2, 4},      {"11111010", 0, 12},
    {"11111011", 0, 13},       {"11111110", 0, 14},       {"11111111", 0, 15},
};
// the codes from 12 bits up (0000 0001 ... and 0000 0000 ...): B-14's; B-15 shares the ones it uses
// (its 0000 0001 group lacks B-14's 0/8..0/11, 1/5, 2/4 and its 0000 0000 1 group 0/12..0/15, which
// B-15 codes shorter; those codes are left decoding as in B-14, as no encoder writes them)
const VlcCode kDctLongCodes[] = {
    {"000000011101", 0, 8},    {"000000011000", 0, 9},    {"000000010011", 0, 10},   {"000000010000", 0, 11},
    {"000000011011", 1, 5},    {"000000010100", 2, 4},    {"000000011100", 3, 3},    {"000000010010", 4, 3},
    {"000000011110", 6, 2},    {"000000010101", 7, 2},    {"000000010001", 8, 2},    {"000000011111", 17, 1},
    {"000000011010", 18, 1},   {"000000011001", 19, 1},   {"000000010111", 20, 1},   {"000000010110", 21, 1},
    {"0000000011010", 0, 12},  {"0000000011001", 0, 13},  {"0000000011000", 0, 14},  {"0000000010111", 0, 15},
    {"0000000010110", 1, 6},   {"0000000010101", 1, 7},   {"0000000010100", 2, 5},   {"0000000010011", 3, 4},
    {"0000000010010", 5, 3},   {"0000000010001", 9, 2},   {"0000000010000", 10, 2},  {"0000000011111", 22, 1},
    {"0000000011110", 23, 1},  {"0000000011101", 24, 1},  {"0000000011100", 25, 1},  {"0000000011011", 26, 1},
    {"00000000011111", 0, 16}, {"00000000011110", 0, 17}, {"00000000011101", 0, 18}, {"00000000011100", 0, 19},
    {"00000000011011", 0, 20}, {"00000000011010", 0, 21}, {"00000000011001", 0, 22}, {"00000000011000", 0, 23},
    {"00000000010111", 0, 24}, {"00000000010110", 0, 25}, {"00000000010101", 0, 26}, {"00000000010100", 0, 27},
    {"00000000010011", 0, 28}, {"00000000010010", 0, 29}, {"00000000010001", 0, 30}, {"00000000010000", 0, 31},
    {"000000000011000", 0, 32}, {"000000000010111", 0, 33}, {"000000000010110", 0, 34}, {"000000000010101", 0, 35},
    {"000000000010100", 0, 36}, {"000000000010011", 0, 37}, {"000000000010010", 0, 38}, {"000000000010001", 0, 39},
    {"000000000010000", 0, 40}, {"000000000011111", 1, 8},  {"000000000011110", 1, 9},  {"000000000011101", 1, 10},
    {"000000000011100", 1, 11}, {"000000000011011", 1, 12}, {"000000000011010", 1, 13}, {"000000000011001", 1, 14},
    {"0000000000010011", 1, 15}, {"0000000000010010", 1, 16}, {"0000000000010001", 1, 17}, {"0000000000010000", 1, 18},
    {"0000000000010100", 6, 3},  {"0000000000011010", 11, 2}, {"0000000000011001", 12, 2}, {"0000000000011000", 13, 2},
    {"0000000000010111", 14, 2}, {"0000000000010110", 15, 2}, {"0000000000010101", 16, 2}, {"0000000000011111", 27, 1},
    {"0000000000011110", 28, 1}, {"0000000000011101", 29, 1}, {"0000000000011100", 30, 1}, {"0000000000011011", 31, 1},
};

template <size_t N, size_t M>
std::vector<VlcCode> join(const VlcCode (&a)[N], const VlcCode (&b)[M]) {
    std::vector<VlcCode> v(a, a + N);
    v.insert(v.end(), b, b + M);
    return v;
}

struct Tables {
    Vlc mba{kMbaCodes, std::size(kMbaCodes), 11};
    Vlc mbtype_i{kMbTypeI, std::size(kMbTypeI), 6};
    Vlc mbtype_p{kMbTypeP, std::size(kMbTypeP), 6};
    Vlc mbtype_b{kMbTypeB, std::size(kMbTypeB), 6};
    Vlc cbp{kCbpCodes, std::size(kCbpCodes), 9};
    Vlc motion{kMotionCodes, std::size(kMotionCodes), 10};
    Vlc dc_lum{kDcLumCodes, std::size(kDcLumCodes), 9};
    Vlc dc_chrom{kDcChromCodes, std::size(kDcChromCodes), 10};
    std::vector<VlcCode> dct0_all = join(kDct0Codes, kDctLongCodes);
    std::vector<VlcCode> dct1_all = join(kDct1Codes, kDctLongCodes);
    Vlc dct0{dct0_all.data(), dct0_all.size(), 16};
    Vlc dct1{dct1_all.data(), dct1_all.size(), 16};
    double idct_cos[8][8];   // C(u)/2 * cos((2x+1) u pi / 16)  [x][u]

    Tables() {
        for (int x = 0; x < 8; ++x)
            for (int u = 0; u < 8; ++u)
                idct_cos[x][u] = (u == 0 ? std::sqrt(0.5) : 1.0) * 0.5 * std::cos((2 * x + 1) * u * 3.14159265358979323846 / 16.0);
    }
};

const Tables& tables() {
    static const Tables t;
    return t;
}

const u8 kZigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};
const u8 kAlternate[64] = {
    0,  8,  16, 24, 1,  9,  2,  10, 17, 25, 32, 40, 48, 56, 57, 49, 41, 33, 26, 18, 3,  11,
    4,  12, 19, 27, 34, 42, 50, 58, 35, 43, 51, 59, 20, 28, 5,  13, 6,  14, 21, 29, 36, 44,
    52, 60, 37, 45, 53, 61, 22, 30, 7,  15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63,
};
const u8 kDefaultIntra[64] = {   // raster order
    8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34,
    34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32,
    35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83,
};
const u8 kNonLinearQ[32] = {
    0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20, 22,
    24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112,
};

inline u8 clamp255(int v) { return u8(v < 0 ? 0 : (v > 255 ? 255 : v)); }

// the 8x8 inverse DCT (annex A), in place, results rounded to integers and clipped to -256..255
void idct(s32 blk[64]) {
    const auto& c = tables().idct_cos;
    bool ac = false;
    for (int i = 1; i < 64 && !ac; ++i) ac = blk[i] != 0;
    if (!ac) {   // a DC-only block: every sample F/8
        const int v = int(std::floor(blk[0] / 8.0 + 0.5));
        const int cl = v < -256 ? -256 : (v > 255 ? 255 : v);
        for (int i = 0; i < 64; ++i) blk[i] = cl;
        return;
    }
    double tmp[64];
    for (int v = 0; v < 8; ++v) {   // rows: the horizontal transform of row v
        const s32* in = blk + v * 8;
        for (int x = 0; x < 8; ++x) {
            double s = 0;
            for (int u = 0; u < 8; ++u) s += c[x][u] * in[u];
            tmp[v * 8 + x] = s;
        }
    }
    for (int x = 0; x < 8; ++x) {
        for (int y = 0; y < 8; ++y) {
            double s = 0;
            for (int v = 0; v < 8; ++v) s += c[y][v] * tmp[v * 8 + x];
            int r = int(std::floor(s + 0.5));
            blk[y * 8 + x] = r < -256 ? -256 : (r > 255 ? 255 : r);
        }
    }
}

// one prediction block: w x h samples of ref at (x, y) in half samples (hx, hy) into dst (pitch dp);
// coordinates are clamped into the plane (a conforming stream never points outside)
void predict(u8* dst, int dp, const u8* ref, int rp, int rw, int rh, int x, int y, int hx, int hy, int w, int h) {
    auto at = [&](int xx, int yy) -> int {
        xx = xx < 0 ? 0 : (xx >= rw ? rw - 1 : xx);
        yy = yy < 0 ? 0 : (yy >= rh ? rh - 1 : yy);
        return ref[yy * rp + xx];
    };
    const bool inside = x >= 0 && y >= 0 && x + w + hx <= rw && y + h + hy <= rh;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            int v;
            if (inside) {
                const u8* s = ref + (y + j) * rp + (x + i);
                if (!hx && !hy) v = s[0];
                else if (hx && !hy) v = (s[0] + s[1] + 1) >> 1;
                else if (!hx && hy) v = (s[0] + s[rp] + 1) >> 1;
                else v = (s[0] + s[1] + s[rp] + s[rp + 1] + 2) >> 2;
            } else {
                const int a = at(x + i, y + j), b = at(x + i + hx, y + j), cc = at(x + i, y + j + hy),
                          d = at(x + i + hx, y + j + hy);
                if (!hx && !hy) v = a;
                else if (hx && !hy) v = (a + b + 1) >> 1;
                else if (!hx && hy) v = (a + cc + 1) >> 1;
                else v = (a + b + cc + d + 2) >> 2;
            }
            dst[j * dp + i] = u8(v);
        }
    }
}

}  // namespace

// ---- decoder state -------------------------------------------------------------------------------

struct Decoder::State {
    // sequence
    bool have_seq = false;
    u16 width = 0, height = 0, mb_width = 0, mb_height = 0;
    u8 aspect = 0, frame_rate_code = 0, progressive_seq = 1, chroma_format = 1;
    u32 bit_rate = 0;
    u8 intra_q[64], non_intra_q[64];   // raster order

    // picture
    u16 temporal_reference = 0;
    u8 pct = 0;                 // picture_coding_type
    u8 f_code[2][2] = {{15, 15}, {15, 15}};
    u8 intra_dc_precision = 0, picture_structure = 3, top_field_first = 0, frame_pred_frame_dct = 1;
    u8 concealment_mvs = 0, q_scale_type = 0, intra_vlc_format = 0, alternate_scan = 0;
    u8 repeat_first_field = 0, progressive_frame = 1;
    bool mpeg2 = false;         // a sequence extension was seen
    bool in_picture = false;    // a picture header was read and its picture not finished
    u64 picture_tag = 0;

    std::shared_ptr<Picture> cur, fwd, bwd;   // the picture being decoded, the forward / backward references
    bool bwd_held = false;                    // bwd has not been output yet

    // slice / macroblock
    int qscale = 0;
    int dc_pred[3] = {};
    int pmv[2][2][2] = {};   // [r][s][t]
    int mv[2][2] = {};       // the vectors used by the last macroblock [s][t]
    int last_motion = 0;     // the last macroblock's kFwd / kBwd
    u32 warned = 0;
    u32 errors = 0;            // slices that broke off on a bad code (counted, not reported per slice)

    alignas(16) s32 blk[64];

    State() { std::memset(non_intra_q, 16, sizeof non_intra_q), std::memcpy(intra_q, kDefaultIntra, 64); }

    int quant_scale() const { return q_scale_type ? kNonLinearQ[qscale] : qscale * 2; }

    void warn_once(u32 bit, const char* what) {
        if (warned & bit) return;
        warned |= bit;
        log("mpeg2: %s not implemented (decoded as frame prediction / frame DCT)", what);
    }

    void sequence_header(Bits& b);
    void extension(Bits& b);
    void picture_header(Bits& b);
    void begin_picture();
    void finish_picture(std::vector<PicturePtr>& out);
    void slice(Bits& b, int vpos);
    bool macroblock(Bits& b, int addr);
    void skipped(int addr);
    void motion_vector(Bits& b, int s);
    bool block_intra(Bits& b, int cc);
    bool block_non_intra(Bits& b);
    void form_prediction(int addr, int motion, u8* py, u8* pcb, u8* pcr);
    void put_block(int addr, int i, bool add);
};

void Decoder::State::sequence_header(Bits& b) {
    width = u16(b.get(12));
    height = u16(b.get(12));
    aspect = u8(b.get(4));
    frame_rate_code = u8(b.get(4));
    bit_rate = b.get(18);
    b.skip(1);    // marker
    b.skip(10);   // vbv_buffer_size_value
    b.skip(1);    // constrained_parameters_flag
    if (b.get1()) {
        for (int i = 0; i < 64; ++i) intra_q[kZigzag[i]] = u8(b.get(8));
    } else {
        std::memcpy(intra_q, kDefaultIntra, 64);
    }
    if (b.get1()) {
        for (int i = 0; i < 64; ++i) non_intra_q[kZigzag[i]] = u8(b.get(8));
    } else {
        std::memset(non_intra_q, 16, 64);
    }
    mb_width = u16((width + 15) / 16);
    mb_height = u16((height + 15) / 16);
    have_seq = true;
}

void Decoder::State::extension(Bits& b) {
    const u32 id = b.get(4);
    if (id == 1) {   // sequence extension
        b.skip(8);   // profile_and_level_indication
        progressive_seq = u8(b.get(1));
        chroma_format = u8(b.get(2));
        width = u16((width & 0xfff) | (b.get(2) << 12));
        height = u16((height & 0xfff) | (b.get(2) << 12));
        bit_rate = (bit_rate & 0x3ffff) | (b.get(12) << 18);
        mpeg2 = true;
        if (progressive_seq == 1) {
            mb_width = u16((width + 15) / 16);
            mb_height = u16((height + 15) / 16);
        } else {   // interlaced: frame height in multiples of 32
            mb_width = u16((width + 15) / 16);
            mb_height = u16(2 * ((height + 31) / 32));
        }
        if (chroma_format != 1) warn_once(1, "4:2:2 / 4:4:4 chroma");
    } else if (id == 3) {   // quant matrix extension
        if (b.get1())
            for (int i = 0; i < 64; ++i) intra_q[kZigzag[i]] = u8(b.get(8));
        if (b.get1())
            for (int i = 0; i < 64; ++i) non_intra_q[kZigzag[i]] = u8(b.get(8));
        // the chroma matrices follow for 4:2:2 / 4:4:4 only
    } else if (id == 8) {   // picture coding extension
        f_code[0][0] = u8(b.get(4));
        f_code[0][1] = u8(b.get(4));
        f_code[1][0] = u8(b.get(4));
        f_code[1][1] = u8(b.get(4));
        intra_dc_precision = u8(b.get(2));
        picture_structure = u8(b.get(2));
        top_field_first = u8(b.get(1));
        frame_pred_frame_dct = u8(b.get(1));
        concealment_mvs = u8(b.get(1));
        q_scale_type = u8(b.get(1));
        intra_vlc_format = u8(b.get(1));
        alternate_scan = u8(b.get(1));
        repeat_first_field = u8(b.get(1));
        b.skip(1);   // chroma_420_type
        progressive_frame = u8(b.get(1));
        if (picture_structure != 3) warn_once(2, "field pictures");
        if (!frame_pred_frame_dct) warn_once(4, "field prediction / field DCT (frame_pred_frame_dct 0)");
    }
    // 2 sequence display, 5 sequence scalable, 7 picture display, ...: not needed
}

void Decoder::State::picture_header(Bits& b) {
    temporal_reference = u16(b.get(10));
    pct = u8(b.get(3));
    b.skip(16);   // vbv_delay
    if (pct == 2 || pct == 3) {
        b.skip(1);   // full_pel_forward_vector (MPEG-1)
        f_code[0][0] = f_code[0][1] = u8(b.get(3));
    }
    if (pct == 3) {
        b.skip(1);
        f_code[1][0] = f_code[1][1] = u8(b.get(3));
    }
    // MPEG-1 defaults; a picture coding extension overrides them
    if (!mpeg2) {
        intra_dc_precision = 0;
        picture_structure = 3;
        frame_pred_frame_dct = 1;
        concealment_mvs = 0;
        q_scale_type = 0;
        intra_vlc_format = 0;
        alternate_scan = 0;
        progressive_frame = 1;
    }
    in_picture = true;
    cur.reset();
}

void Decoder::State::begin_picture() {
    auto p = std::make_shared<Picture>();
    p->width = width;
    p->height = height;
    p->mb_width = mb_width;
    p->mb_height = mb_height;
    p->aspect_ratio = aspect;
    p->frame_rate_code = frame_rate_code;
    p->progressive_sequence = progressive_seq;
    p->picture_coding_type = pct;
    p->top_field_first = top_field_first;
    p->repeat_first_field = repeat_first_field;
    p->progressive_frame = progressive_frame;
    p->temporal_reference = temporal_reference;
    p->bit_rate = bit_rate;
    p->tag = picture_tag;
    const size_t luma = size_t(mb_width) * 16 * mb_height * 16;
    p->y.assign(luma, 0);
    p->cb.assign(luma / 4, 128);
    p->cr.assign(luma / 4, 128);
    cur = std::move(p);
}

void Decoder::State::finish_picture(std::vector<PicturePtr>& out) {
    in_picture = false;
    if (!cur) return;   // a picture header without slices
    if (cur->picture_coding_type == 3) {
        out.push_back(cur);
    } else {
        if (bwd && bwd_held) out.push_back(bwd);
        fwd = bwd;
        bwd = cur;
        bwd_held = true;
    }
    cur.reset();
}

void Decoder::State::motion_vector(Bits& b, int s) {
    for (int t = 0; t < 2; ++t) {
        const int fc = f_code[s][t];
        const int r_size = fc - 1;
        const VlcEntry& e = tables().motion.read(b);
        int code = e.len ? e.a : 0;
        if (code && b.get1()) code = -code;
        int delta;
        if (r_size <= 0 || code == 0) {
            delta = code;
        } else {
            const int residual = int(b.get(r_size));
            delta = ((std::abs(code) - 1) << r_size) + residual + 1;
            if (code < 0) delta = -delta;
        }
        const int f = 1 << (r_size < 0 ? 0 : r_size);
        const int high = 16 * f - 1, low = -16 * f, range = 32 * f;
        int v = pmv[0][s][t] + delta;
        if (v < low) v += range;
        if (v > high) v -= range;
        pmv[0][s][t] = pmv[1][s][t] = v;
        mv[s][t] = v;
    }
}

bool Decoder::State::block_intra(Bits& b, int cc) {
    const Tables& T = tables();
    std::memset(blk, 0, sizeof blk);
    const VlcEntry& de = (cc == 0 ? T.dc_lum : T.dc_chrom).read(b);
    if (!de.len) return false;
    const int size = de.a;
    int diff = 0;
    if (size) {
        const int v = int(b.get(size));
        diff = (v & (1 << (size - 1))) ? v : v + 1 - (1 << size);
    }
    dc_pred[cc] += diff;
    blk[0] = dc_pred[cc] * (8 >> intra_dc_precision);
    s32 sum = blk[0];
    const u8* scan = alternate_scan ? kAlternate : kZigzag;
    const Vlc& t = intra_vlc_format ? T.dct1 : T.dct0;
    const int qs = quant_scale();
    for (int i = 1;;) {
        const VlcEntry& e = t.read(b);
        if (!e.len) return false;
        int run, level;
        if (e.a == kEob) break;
        if (e.a == kEsc) {
            run = int(b.get(6));
            level = int(b.get(12));
            if (level & 0x800) level -= 0x1000;
        } else {
            run = e.a;
            level = b.get1() ? -e.b : e.b;
        }
        i += run;
        if (i > 63) return false;
        const int pos = scan[i];
        s32 f = (2 * level * intra_q[pos] * qs) / 32;
        f = f > 2047 ? 2047 : (f < -2048 ? -2048 : f);
        blk[pos] = f;
        sum += f;
        ++i;
    }
    if ((sum & 1) == 0) blk[63] ^= 1;   // mismatch control
    blk[0] = blk[0] > 2047 ? 2047 : blk[0];
    return true;
}

bool Decoder::State::block_non_intra(Bits& b) {
    const Tables& T = tables();
    std::memset(blk, 0, sizeof blk);
    const u8* scan = alternate_scan ? kAlternate : kZigzag;
    const int qs = quant_scale();
    s32 sum = 0;
    for (int i = 0;; ) {
        int run, level;
        if (i == 0 && b.peek(1) == 1) {   // the first coefficient: "1s" is run 0 level 1
            b.skip(1);
            run = 0;
            level = b.get1() ? -1 : 1;
        } else {
            const VlcEntry& e = T.dct0.read(b);
            if (!e.len) return false;
            if (e.a == kEob) break;
            if (e.a == kEsc) {
                run = int(b.get(6));
                level = int(b.get(12));
                if (level & 0x800) level -= 0x1000;
            } else {
                run = e.a;
                level = b.get1() ? -e.b : e.b;
            }
        }
        i += run;
        if (i > 63) return false;
        const int pos = scan[i];
        const int k = level > 0 ? 1 : -1;
        s32 f = ((2 * level + k) * non_intra_q[pos] * qs) / 32;
        f = f > 2047 ? 2047 : (f < -2048 ? -2048 : f);
        blk[pos] = f;
        sum += f;
        ++i;
    }
    if ((sum & 1) == 0) blk[63] ^= 1;
    return true;
}

// the prediction of macroblock addr (16x16 luma, two 8x8 chroma) from the references in motion
void Decoder::State::form_prediction(int addr, int motion, u8* py, u8* pcb, u8* pcr) {
    const int mbx = addr % mb_width, mby = addr / mb_width;
    const int lw = mb_width * 16, lh = mb_height * 16, cw = lw / 2, ch = lh / 2;
    u8 tmp[3][256];
    bool first = true;
    for (int s = 0; s < 2; ++s) {
        if (!(motion & (s == 0 ? kFwd : kBwd))) continue;
        // a P picture predicts from the latest reference (bwd until it is finished); a B picture from the
        // older one forward and the newer one backward (a missing one stands in for the other: the B
        // pictures of an open GOP at the start of a stream)
        const Picture* ref;
        if (pct == 2) ref = bwd.get();
        else if (s == 0) ref = fwd ? fwd.get() : bwd.get();
        else ref = bwd ? bwd.get() : fwd.get();
        u8* dy = first ? py : tmp[0];
        u8* db = first ? pcb : tmp[1];
        u8* dr = first ? pcr : tmp[2];
        if (!ref) {   // no reference picture at all (a stream starting on a P / B picture): mid grey
            std::memset(dy, 128, 256);
            std::memset(db, 128, 64);
            std::memset(dr, 128, 64);
        } else {
            const int vx = mv[s][0], vy = mv[s][1];
            predict(dy, 16, ref->y.data(), lw, lw, lh, mbx * 16 + (vx >> 1), mby * 16 + (vy >> 1), vx & 1, vy & 1, 16, 16);
            const int cx = vx / 2, cy = vy / 2;   // 4:2:0 chroma vectors (division truncating toward zero)
            predict(db, 8, ref->cb.data(), cw, cw, ch, mbx * 8 + (cx >> 1), mby * 8 + (cy >> 1), cx & 1, cy & 1, 8, 8);
            predict(dr, 8, ref->cr.data(), cw, cw, ch, mbx * 8 + (cx >> 1), mby * 8 + (cy >> 1), cx & 1, cy & 1, 8, 8);
        }
        if (!first) {   // bidirectional: the average of both
            for (int i = 0; i < 256; ++i) py[i] = u8((py[i] + tmp[0][i] + 1) >> 1);
            for (int i = 0; i < 64; ++i) pcb[i] = u8((pcb[i] + tmp[1][i] + 1) >> 1);
            for (int i = 0; i < 64; ++i) pcr[i] = u8((pcr[i] + tmp[2][i] + 1) >> 1);
        }
        first = false;
    }
}

// blk (after the IDCT) into block i (0-3 luma, 4 Cb, 5 Cr) of macroblock addr: stored, or added to the
// prediction already there
void Decoder::State::put_block(int addr, int i, bool add) {
    const int mbx = addr % mb_width, mby = addr / mb_width;
    u8* dst;
    int pitch;
    if (i < 4) {
        pitch = mb_width * 16;
        dst = cur->y.data() + (mby * 16 + (i >> 1) * 8) * pitch + mbx * 16 + (i & 1) * 8;
    } else {
        pitch = mb_width * 8;
        dst = (i == 4 ? cur->cb.data() : cur->cr.data()) + mby * 8 * pitch + mbx * 8;
    }
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            dst[y * pitch + x] = clamp255((add ? dst[y * pitch + x] : 0) + blk[y * 8 + x]);
}

void Decoder::State::skipped(int addr) {
    for (int k = 0; k < 3; ++k) dc_pred[k] = 1 << (intra_dc_precision + 7);
    int motion;
    if (pct == 2) {   // P: zero forward vector, the vector predictors reset
        std::memset(pmv, 0, sizeof pmv);
        mv[0][0] = mv[0][1] = 0;
        motion = kFwd;
        last_motion = kFwd;
    } else {   // B: the previous macroblock's prediction and vectors
        motion = last_motion ? last_motion : kFwd;
    }
    u8 py[256], pcb[64], pcr[64];
    form_prediction(addr, motion, py, pcb, pcr);
    const int mbx = addr % mb_width, mby = addr / mb_width;
    const int lp = mb_width * 16, cp = mb_width * 8;
    for (int y = 0; y < 16; ++y) std::memcpy(cur->y.data() + (mby * 16 + y) * lp + mbx * 16, py + y * 16, 16);
    for (int y = 0; y < 8; ++y) {
        std::memcpy(cur->cb.data() + (mby * 8 + y) * cp + mbx * 8, pcb + y * 8, 8);
        std::memcpy(cur->cr.data() + (mby * 8 + y) * cp + mbx * 8, pcr + y * 8, 8);
    }
}

bool Decoder::State::macroblock(Bits& b, int addr) {
    const Tables& T = tables();
    const Vlc& tv = pct == 1 ? T.mbtype_i : (pct == 2 ? T.mbtype_p : T.mbtype_b);
    const VlcEntry& te = tv.read(b);
    if (!te.len) return false;
    const int type = te.a;
    if (picture_structure == 3 && !frame_pred_frame_dct) {
        if (type & (kFwd | kBwd)) {
            if (b.get(2) != 2) warn_once(8, "field / dual prime motion");
        }
        if (type & (kIntra | kPattern)) {
            if (b.get1()) warn_once(16, "field DCT");
        }
    } else if (picture_structure != 3 && (type & (kFwd | kBwd))) {
        b.skip(2);   // field_motion_type
    }
    if (type & kQuant) qscale = int(b.get(5));

    const bool intra = (type & kIntra) != 0;
    if ((type & kFwd) || (intra && concealment_mvs)) motion_vector(b, 0);
    if (type & kBwd) motion_vector(b, 1);
    if (intra && concealment_mvs) b.skip(1);   // marker

    int cbp = 0;
    if (type & kPattern) {
        const VlcEntry& ce = T.cbp.read(b);
        if (!ce.len) return false;
        cbp = ce.a;
    } else if (intra) {
        cbp = 63;
    }

    if (intra) {
        if (!concealment_mvs) std::memset(pmv, 0, sizeof pmv);
        for (int i = 0; i < 6; ++i) {
            if (!block_intra(b, i < 4 ? 0 : i - 3)) return false;
            idct(blk);
            put_block(addr, i, false);
        }
        last_motion = 0;
        return true;
    }

    for (int k = 0; k < 3; ++k) dc_pred[k] = 1 << (intra_dc_precision + 7);
    int motion = type & (kFwd | kBwd);
    if (pct == 2 && !(type & kFwd)) {   // P without a vector: zero forward vector, predictors reset
        std::memset(pmv, 0, sizeof pmv);
        mv[0][0] = mv[0][1] = 0;
        motion = kFwd;
    }
    last_motion = motion;
    u8 py[256], pcb[64], pcr[64];
    form_prediction(addr, motion, py, pcb, pcr);
    const int mbx = addr % mb_width, mby = addr / mb_width;
    const int lp = mb_width * 16, cp = mb_width * 8;
    for (int y = 0; y < 16; ++y) std::memcpy(cur->y.data() + (mby * 16 + y) * lp + mbx * 16, py + y * 16, 16);
    for (int y = 0; y < 8; ++y) {
        std::memcpy(cur->cb.data() + (mby * 8 + y) * cp + mbx * 8, pcb + y * 8, 8);
        std::memcpy(cur->cr.data() + (mby * 8 + y) * cp + mbx * 8, pcr + y * 8, 8);
    }
    for (int i = 0; i < 6; ++i) {
        if (!(cbp & (32 >> i))) continue;
        if (!block_non_intra(b)) return false;
        idct(blk);
        put_block(addr, i, true);
    }
    return true;
}

void Decoder::State::slice(Bits& b, int vpos) {
    if (!cur) return;
    qscale = int(b.get(5));
    if (b.peek(1)) b.skip(9);   // intra_slice_flag, intra_slice, reserved_bits
    while (b.get1()) b.skip(8);   // extra_information_slice
    for (int k = 0; k < 3; ++k) dc_pred[k] = 1 << (intra_dc_precision + 7);
    std::memset(pmv, 0, sizeof pmv);
    last_motion = 0;
    const int total = mb_width * mb_height;
    int addr = (vpos - 1) * mb_width - 1;
    bool first = true;
    const Tables& T = tables();
    for (;;) {
        int inc = 0;
        for (;;) {
            const u32 v = b.peek(11);
            if (v == 0x008) {   // macroblock_escape
                inc += 33;
                b.skip(11);
            } else if (v == 0x00f) {   // macroblock_stuffing (MPEG-1)
                b.skip(11);
            } else {
                break;
            }
        }
        const VlcEntry& e = T.mba.read(b);
        if (!e.len) {   // not a code: a broken slice (the rest of it is left as it is)
            ++errors;
            return;
        }
        inc += e.a;
        if (first) {
            addr += inc;
            first = false;
        } else {
            for (int k = 1; k < inc; ++k) {
                if (addr + k >= total) return;
                skipped(addr + k);
            }
            addr += inc;
        }
        if (addr < 0 || addr >= total) return;
        if (!macroblock(b, addr)) {
            ++errors;
            return;
        }
        if (b.overrun()) return;
        if (b.peek(23) == 0) return;   // the next start code (or the zero stuffing before it)
    }
}

// ---- Decoder ---------------------------------------------------------------------------------------

Decoder::Decoder() : s_(std::make_unique<State>()) { tables(); }
Decoder::~Decoder() = default;

void Decoder::reset() { s_ = std::make_unique<State>(); }

u16 Decoder::width() const { return s_->width; }
u16 Decoder::height() const { return s_->height; }
u8 Decoder::frame_rate_code() const { return s_->frame_rate_code; }
u32 Decoder::errors() const { return s_->errors; }

void Decoder::decode(const u8* data, size_t size, u64 tag, std::vector<PicturePtr>& out) {
    State& s = *s_;
    // the start codes in data: each one's payload runs to the next one (or the end)
    auto next_code = [&](size_t from) -> size_t {
        for (size_t i = from; i + 3 < size; ++i)
            if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) return i;
        return size;
    };
    size_t at = next_code(0);
    while (at < size) {
        const u8 code = data[at + 3];
        const size_t body = at + 4;
        size_t next = next_code(body);
        Bits b;
        b.init(data + body, data + next);
        if (code >= 0x01 && code <= 0xaf) {
            if (s.in_picture && s.have_seq) {
                if (!s.cur) s.begin_picture();
                s.slice(b, code);
            }
        } else {
            switch (code) {
            case 0x00:   // picture
                if (s.in_picture) s.finish_picture(out);
                s.picture_tag = tag;
                s.picture_header(b);
                break;
            case 0xb3:   // sequence header
                if (s.in_picture) s.finish_picture(out);
                s.sequence_header(b);
                break;
            case 0xb5:
                s.extension(b);
                break;
            case 0xb7:   // sequence end
                if (s.in_picture) s.finish_picture(out);
                break;
            case 0xb8:   // group of pictures
                if (s.in_picture) s.finish_picture(out);
                break;
            default:   // user data (0xb2), system codes: skipped
                break;
            }
        }
        at = next;
    }
    // the game's access units each end with their picture: it is complete now
    if (s.in_picture && s.cur) s.finish_picture(out);
}

void Decoder::flush(std::vector<PicturePtr>& out) {
    State& s = *s_;
    if (s.in_picture && s.cur) s.finish_picture(out);
    if (s.bwd && s.bwd_held) out.push_back(s.bwd);
    s.bwd_held = false;
    s.fwd.reset();
    s.bwd.reset();
}

void to_rgba32(const Picture& p, u8* out, u32 out_pitch, bool rgba_order, u8 alpha, ColorMatrix matrix) {
    // studio range: Y' 16..235, Cb / Cr 16..240 (fixed point, 16 fraction bits)
    const bool b709 = matrix == kBt709;
    const int ky = 76309;                                   // 1.164
    const int krv = b709 ? 117489 : 104597;                 // Cr -> R  1.793 / 1.596
    const int kgu = b709 ? 13954 : 25675;                   // Cb -> G  0.213 / 0.392
    const int kgv = b709 ? 34903 : 53279;                   // Cr -> G  0.533 / 0.813
    const int kbu = b709 ? 138438 : 132201;                 // Cb -> B  2.112 / 2.017
    const u32 yp = p.y_pitch(), cp = p.c_pitch();
    for (u32 y = 0; y < p.height; ++y) {
        const u8* ly = p.y.data() + y * yp;
        const u8* lu = p.cb.data() + (y >> 1) * cp;
        const u8* lv = p.cr.data() + (y >> 1) * cp;
        u8* o = out + y * out_pitch;
        for (u32 x = 0; x < p.width; ++x) {
            const int Y = (int(ly[x]) - 16) * ky;
            const int U = int(lu[x >> 1]) - 128, V = int(lv[x >> 1]) - 128;
            const u8 r = clamp255((Y + krv * V + 32768) >> 16);
            const u8 g = clamp255((Y - kgu * U - kgv * V + 32768) >> 16);
            const u8 bl = clamp255((Y + kbu * U + 32768) >> 16);
            if (rgba_order) {
                o[0] = r, o[1] = g, o[2] = bl, o[3] = alpha;
            } else {
                o[0] = alpha, o[1] = r, o[2] = g, o[3] = bl;
            }
            o += 4;
        }
    }
}

}  // namespace gowc::sdk::mpeg2
