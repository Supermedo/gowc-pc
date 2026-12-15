// SuperMedo RSX: fragment program (NV40-class microcode) -> HLSL pixel shader.
// Instructions are 16 bytes (4 words, 16-bit halves swapped). An instruction that reads a
// constant is followed by 16 bytes of inline constant data; those values are fed through a constant buffer
// at draw time so one compiled shader serves every set of constants.
#include "platform/rsx/shaders.h"
#include <algorithm>
#include <cstdlib>
#include <set>

namespace gowc::rsx {
namespace {

uint32_t word(const uint8_t* p) {
    uint32_t v = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    return (v << 16) | (v >> 16);
}

enum {
    F_NOP, F_MOV, F_MUL, F_ADD, F_MAD, F_DP3, F_DP4, F_DST, F_MIN, F_MAX, F_SLT, F_SGE, F_SLE, F_SGT, F_SNE, F_SEQ,
    F_FRC, F_FLR, F_KIL, F_PK4, F_UP4, F_DDX, F_DDY, F_TEX, F_TXP, F_TXD, F_RCP, F_RSQ, F_EX2, F_LG2, F_LIT, F_LRP,
    F_STR, F_SFL, F_COS, F_SIN, F_PK2, F_UP2, F_POW, F_PKB, F_UPB, F_PK16, F_UP16, F_BEM, F_PKG, F_UPG, F_DP2A, F_TXL,
    F_TXB = 0x31, F_TEXBEM = 0x33, F_TXPBEM, F_BEMLUM, F_REFL, F_TIMESWTEX, F_DP2, F_NRM, F_DIV, F_DIVSQ, F_LIF,
    F_FENCT, F_FENCB, F_BRK = 0x40, F_CAL, F_IFE, F_LOOP, F_REP, F_RET
};

const char SW[] = "xyzw";

bool is_branch(uint32_t op) { return op >= 0x40; }

struct Inst { uint32_t dst, s0, s1, s2; uint32_t op() const { return ((dst >> 24) & 0x3f) | ((s1 >> 31) << 6); } };

bool reads_const(const Inst& in) {
    if (is_branch(in.op())) return false;
    return (in.s0 & 3) == 2 || (in.s1 & 3) == 2 || (in.s2 & 3) == 2;
}

struct Gen {
    const uint8_t* p;
    FpKey key;
    std::string out;
    std::set<int> rregs, hregs;
    std::vector<uint32_t> consts;
    uint32_t tex_used = 0;
    int indent = 1;
    int loops = 0;

    void line(const std::string& s) { out += std::string(4 * indent, ' ') + s + "\n"; }

    std::string reg(uint32_t idx, bool fp16) {
        if (fp16) { hregs.insert(int(idx)); return "h" + std::to_string(idx); }
        rregs.insert(int(idx)); return "r" + std::to_string(idx);
    }

    std::string input(uint32_t i) {
        static const char* names[15] = {"in_wpos", "in_col0", "in_col1", "in_fogc", "i.tc0", "i.tc1", "i.tc2", "i.tc3", "i.tc4",
                                        "i.tc5", "i.tc6", "i.tc7", "i.tc8", "i.tc9", "in_ssa"};
        return i < 15 ? names[i] : "float4(0, 0, 0, 0)";
    }

    std::string src(const Inst& in, int n, uint32_t const_off) {
        uint32_t s = n == 0 ? in.s0 : n == 1 ? in.s1 : in.s2;
        uint32_t type = s & 3, idx = (s >> 2) & 0x3f;
        bool fp16 = (s >> 8) & 1;
        std::string v;
        if (type == 0) v = reg(idx, fp16);
        else if (type == 1) {
            uint32_t a = (in.dst >> 13) & 0xf;
            if ((in.s2 >> 30) & 1) a = ((in.s2 >> 19) & 0x7ff) + 4;   // indexed input (rare): treated as a direct index
            v = input(a);
        } else if (type == 2) {
            uint32_t k;
            auto it = std::find(consts.begin(), consts.end(), const_off);
            if (it == consts.end()) { k = uint32_t(consts.size()); consts.push_back(const_off); } else k = uint32_t(it - consts.begin());
            v = "fc[" + std::to_string(k) + "]";
        } else v = "float4(0, 0, 0, 0)";
        uint32_t sx = (s >> 9) & 3, sy = (s >> 11) & 3, sz = (s >> 13) & 3, sw = (s >> 15) & 3;
        if (!(sx == 0 && sy == 1 && sz == 2 && sw == 3)) { v += "."; v += SW[sx]; v += SW[sy]; v += SW[sz]; v += SW[sw]; }
        // source precision modifier (in SRC1), applied before abs (saturate) or after (clamps)
        uint32_t pm = (in.s1 >> (19 + 3 * n)) & 7;
        bool abs_ = n == 0 ? (in.s0 >> 29) & 1 : (s >> 18) & 1;
        if (pm == 4) v = "saturate(" + v + ")";
        if (abs_) v = "abs(" + v + ")";
        if (pm == 1) v = "clamp16(" + v + ")";
        else if (pm == 2) v = "clamp(" + v + ", -2.0, 2.0)";
        else if (pm == 3) v = "clamp(" + v + ", -1.0, 1.0)";
        if ((s >> 17) & 1) v = "-(" + v + ")";
        return v;
    }

    // per-component execution condition from SRC0 (or "" = always, "false" = never)
    std::string cond(const Inst& in) {
        bool lt = (in.s0 >> 18) & 1, eq = (in.s0 >> 19) & 1, gt = (in.s0 >> 20) & 1;
        if (lt && eq && gt) return "";
        if (!lt && !eq && !gt) return "false";
        const char* op = lt && eq ? "<=" : gt && eq ? ">=" : lt && gt ? "!=" : lt ? "<" : gt ? ">" : "==";
        uint32_t reg = (in.s0 >> 31) & 1;
        std::string sw = std::string(".") + SW[(in.s0 >> 21) & 3] + SW[(in.s0 >> 23) & 3] + SW[(in.s0 >> 25) & 3] + SW[(in.s0 >> 27) & 3];
        return "(cc" + std::to_string(reg) + sw + " " + op + " 0)";
    }

    std::string tex(const Inst& in, uint32_t op, uint32_t off) {
        uint32_t t = (in.dst >> 17) & 0xf;
        tex_used |= 1u << t;
        uint32_t dim = key.tex_dim[t] ? key.tex_dim[t] : 2;
        bool shadow = (key.shadow_mask >> t) & 1;
        std::string c = src(in, 0, off);
        std::string T = "tex" + std::to_string(t), S = "smp" + std::to_string(t), ts = "tex_scale[" + std::to_string(t) + "]";
        std::string coord = dim == 1 ? "(c_.x * " + ts + ".x)" : dim == 2 ? "(c_.xy * " + ts + ".xy)" : dim == 3 ? "(c_.xyz * " + ts + ".xyz)" : "c_.xyz";
        // (PC, issue #75) a texture with the RSX convolution filter (min CONVOLUTION_MIN / mag CONVOLUTION_MAG: the
        // quincunx AA resolve, sampling the 2x-wide multisampled scene twice, QUINCUNX and QUINCUNX_ALT) is read at
        // the pixel's own place. The games give the ALT lookup coordinates one 720p row up, for the hardware's
        // kernel to gather around the pixel; read as a plain texture that was a second copy of the picture a row
        // higher, half strength: Kratos and every edge "ghosted" (more the lower the resolution). The port's
        // multisampled scene keeps both samples of a pixel side by side on the same row, so the pixel's own place
        // is the right resolve (the two samples averaged).
        if (dim == 2 && ((key.conv_mask >> t) & 1)) coord = "(i.pos.xy / surf.xy * " + ts + ".xy)";
        std::string pre = "float4 c_ = " + c + ";";
        if (op == F_TXP || op == F_TXPBEM) pre += dim == 4 ? "" : " c_.xyz /= c_.w;";
        std::string fetch;
        if (shadow) {
            std::string cmpz = dim == 2 ? "c_.z" : "c_.w";
            fetch = T + ".SampleCmpLevelZero(cmp" + std::to_string(t) + ", " + coord + ", " + cmpz + ").xxxx";
        } else if (op == F_TXB) fetch = T + ".SampleBias(" + S + ", " + coord + ", c_.w)";
        else if (op == F_TXL) fetch = T + ".SampleLevel(" + S + ", " + coord + ", c_.w)";
        else if (op == F_TXD) {
            std::string gx = src(in, 1, off), gy = src(in, 2, off);
            std::string sel = dim == 1 ? ".x" : dim == 2 ? ".xy" : ".xyz";
            fetch = T + ".SampleGrad(" + S + ", " + coord + ", (" + gx + ")" + sel + ", (" + gy + ")" + sel + ")";
        } else fetch = T + ".Sample(" + S + ", " + coord + ")";
        std::string r = "texfix(" + fetch + ", " + std::to_string(t) + ")";
        if ((in.dst >> 21) & 1) r = "(" + r + " * 2.0 - 1.0)";   // expand (_bx2)
        return "texop_(" + std::to_string(t) + ")" + pre + " r_ = " + r + ";";
    }

    void emit(const Inst& in, uint32_t off) {
        uint32_t op = in.op();
        uint32_t coff = off + 16;   // inline constant follows the instruction
        std::string c = cond(in);
        auto s0 = [&] { return src(in, 0, coff); };
        auto s1 = [&] { return src(in, 1, coff); };
        auto s2 = [&] { return src(in, 2, coff); };
        std::string e;
        switch (op) {
        case F_NOP: case F_FENCT: case F_FENCB: return;
        case F_MOV: e = s0(); break;
        case F_MUL: e = "(" + s0() + " * " + s1() + ")"; break;
        case F_ADD: e = "(" + s0() + " + " + s1() + ")"; break;
        case F_MAD: e = "(" + s0() + " * " + s1() + " + " + s2() + ")"; break;
        case F_DP3: e = "dot((" + s0() + ").xyz, (" + s1() + ").xyz).xxxx"; break;
        case F_DP4: e = "dot(" + s0() + ", " + s1() + ").xxxx"; break;
        case F_DP2: e = "dot((" + s0() + ").xy, (" + s1() + ").xy).xxxx"; break;
        case F_DP2A: e = "(dot((" + s0() + ").xy, (" + s1() + ").xy) + (" + s2() + ").x).xxxx"; break;
        case F_DST: { std::string a = s0(), b = s1(); e = "float4(1.0, (" + a + ").y * (" + b + ").y, (" + a + ").z, (" + b + ").w)"; break; }
        case F_MIN: e = "min(" + s0() + ", " + s1() + ")"; break;
        case F_MAX: e = "max(" + s0() + ", " + s1() + ")"; break;
        case F_SLT: e = "(float4)(" + s0() + " < " + s1() + ")"; break;
        case F_SGE: e = "(float4)(" + s0() + " >= " + s1() + ")"; break;
        case F_SLE: e = "(float4)(" + s0() + " <= " + s1() + ")"; break;
        case F_SGT: e = "(float4)(" + s0() + " > " + s1() + ")"; break;
        case F_SNE: e = "(float4)(" + s0() + " != " + s1() + ")"; break;
        case F_SEQ: e = "(float4)(" + s0() + " == " + s1() + ")"; break;
        case F_STR: e = "float4(1, 1, 1, 1)"; break;
        case F_SFL: e = "float4(0, 0, 0, 0)"; break;
        case F_FRC: { std::string a = s0(); e = "(" + a + " - floor(" + a + "))"; break; }
        case F_FLR: e = "floor(" + s0() + ")"; break;
        case F_DDX: e = "ddx(" + s0() + ")"; break;
        case F_DDY: e = "ddy(" + s0() + ")"; break;
        case F_RCP: e = "(1.0 / (" + s0() + ").x).xxxx"; break;
        case F_RSQ: e = "rsqrt(abs((" + s0() + ").x)).xxxx"; break;
        case F_EX2: e = "exp2((" + s0() + ").x).xxxx"; break;
        case F_LG2: e = "log2((" + s0() + ").x).xxxx"; break;
        case F_COS: e = "cos((" + s0() + ").x).xxxx"; break;
        case F_SIN: e = "sin((" + s0() + ").x).xxxx"; break;
        case F_POW: e = "pow_((" + s0() + ").x, (" + s1() + ").x).xxxx"; break;
        case F_LIT: e = "lit_(" + s0() + ")"; break;
        case F_LIF: e = "lif_(" + s0() + ")"; break;
        case F_LRP: e = "lerp(" + s2() + ", " + s1() + ", " + s0() + ")"; break;
        case F_DIV: e = "(" + s0() + " / (" + s1() + ").x)"; break;
        case F_DIVSQ: e = "(" + s0() + " / sqrt((" + s1() + ").x))"; break;
        case F_NRM: { std::string a = s0(); e = "float4(normalize((" + a + ").xyz), (" + a + ").w)"; break; }
        case F_REFL: { std::string a = s0(), b = s1(); e = "(" + a + " - 2.0 * dot(" + b + ", " + a + ") * " + b + ")"; break; }
        case F_PK2: e = "asfloat(f32tof16((" + s0() + ").x) | (f32tof16((" + s0() + ").y) << 16)).xxxx"; break;
        case F_UP2: { std::string a = s0(); e = "up2_(asuint((" + a + ").x))"; break; }
        case F_PK16: e = "asfloat(pk16_(" + s0() + ")).xxxx"; break;
        case F_UP16: e = "up16_(asuint((" + s0() + ").x))"; break;
        case F_PK4: e = "asfloat(pk4_(" + s0() + ")).xxxx"; break;
        case F_UP4: e = "up4_(asuint((" + s0() + ").x))"; break;
        case F_PKB: e = "asfloat(pkb_(" + s0() + ")).xxxx"; break;
        case F_UPB: e = "upb_(asuint((" + s0() + ").x))"; break;
        case F_PKG: e = "asfloat(pkb_(lin2srgb_(" + s0() + "))).xxxx"; break;
        case F_UPG: e = "srgb2lin_(upb_(asuint((" + s0() + ").x)))"; break;
        case F_BEM: { std::string a = s0(), b = s1(), d = s2(); e = "((" + a + ").xyxy + (" + b + ").xxxx * (" + d + ").xzxz + (" + b + ").yyyy * (" + d + ").ywyw)"; break; }
        case F_KIL: {
            if (c == "false") return;
            line(c.empty() ? "discard;" : "if (any(" + c + ")) discard;");
            return;
        }
        case F_TEX: case F_TXP: case F_TXB: case F_TXL: case F_TXD: {
            std::string code = tex(in, op, coff);
            line("{ float4 r_; " + code.substr(code.find(')') + 1));
            store(in, "r_", c);
            line("}");
            return;
        }
        case F_TEXBEM: case F_TXPBEM: case F_BEMLUM: case F_TIMESWTEX:
            out += "    // unsupported fragment op " + std::to_string(op) + "\n";
            e = "float4(0, 0, 0, 0)"; break;
        default:
            out += "    // unknown fragment op " + std::to_string(op) + "\n";
            return;
        }
        line("{ float4 r_ = " + e + ";");
        store(in, "r_", c);
        line("}");
    }

    void store(const Inst& in, const std::string& val, const std::string& c) {
        if (c == "false") return;
        uint32_t d = in.dst;
        uint32_t scale = (in.s1 >> 28) & 7;
        std::string v = val;
        static const char* sc[8] = {"", " * 2.0", " * 4.0", " * 8.0", "", " * 0.5", " * 0.25", " * 0.125"};
        if (scale) line("    " + v + " = " + v + sc[scale] + ";");
        bool sat = (d >> 31) & 1;
        uint32_t prec = (d >> 22) & 3;
        if (sat) line("    " + v + " = saturate(" + v + ");");
        else if (prec == 1) line("    " + v + " = clamp16(" + v + ");");
        else if (prec == 2) line("    " + v + " = clamp(" + v + ", -2.0, 2.0);");
        else if (prec == 3) line("    " + v + " = clamp(" + v + ", -1.0, 1.0);");
        uint32_t mask = (d >> 9) & 15;   // bit0 x .. bit3 w
        auto put = [&](const std::string& dst) {
            std::string s = "   ";
            for (int k = 0; k < 4; k++) {
                if (!((mask >> k) & 1)) continue;
                std::string comp(1, SW[k]);
                if (c.empty()) s += " " + dst + "." + comp + " = " + v + "." + comp + ";";
                else s += " if (" + c + "." + comp + ") " + dst + "." + comp + " = " + v + "." + comp + ";";
            }
            line(s);
        };
        if (!((d >> 30) & 1)) put(reg((d >> 1) & 0x3f, (d >> 7) & 1));
        if ((d >> 8) & 1) put("cc" + std::to_string((in.s0 >> 30) & 1));
    }

    std::string branch_cond(const Inst& in) {
        std::string c = cond(in);
        if (c.empty()) return "true";
        if (c == "false") return "false";
        return "any(" + c + ")";
    }
};

// walk the program: returns size in bytes, collects inline-constant offsets
uint32_t scan(const uint8_t* p, std::vector<uint32_t>* consts, uint64_t* hash) {
    uint64_t h = 0xcbf29ce484222325ull;
    uint32_t off = 0;
    for (int n = 0; n < 4096; n++) {
        Inst in{word(p + off), word(p + off + 4), word(p + off + 8), word(p + off + 12)};
        h ^= in.dst; h *= 0x100000001b3ull; h ^= in.s0; h *= 0x100000001b3ull;
        h ^= in.s1; h *= 0x100000001b3ull; h ^= in.s2; h *= 0x100000001b3ull;
        bool c = reads_const(in);
        off += 16;
        if (c) { if (consts) consts->push_back(off); off += 16; }
        if (in.dst & 1) break;
    }
    if (hash) *hash = h;
    return off;
}

const char* PS_HEADER = R"(
cbuffer FpConst : register(b2) { float4 fc[256]; };
float4 clamp16(float4 v) { return clamp(v, -65504.0, 65504.0); }
float4 lit_(float4 v) { float4 r = float4(1, 0, 0, 1); r.y = max(v.x, 0); r.z = v.x > 0 ? exp2(clamp(v.w, -128, 128) * log2(max(v.y, 1e-30))) : 0; return r; }
float4 lif_(float4 v) { float4 r = float4(1, v.y, v.y > 0 ? exp2(v.w) : 0, 1); return r; }
float pow_(float a, float b) { return (a == 0 && b == 0) ? 1.0 : pow(abs(a), b); }
float4 up2_(uint u) { float2 v = float2(f16tof32(u & 0xffff), f16tof32(u >> 16)); return v.xyxy; }
uint pk16_(float4 v) { uint2 u = uint2(round(saturate(v.xy) * 65535.0)); return u.x | (u.y << 16); }
float4 up16_(uint u) { float2 v = float2(u & 0xffff, u >> 16) / 65535.0; return v.xyxy; }
uint pk4_(float4 v) { int4 i = int4(round(clamp(v, -1.0, 1.0) * 127.0)); uint4 u = uint4(i) & 0xff; return u.x | (u.y << 8) | (u.z << 16) | (u.w << 24); }
float4 up4_(uint u) { int4 i = int4(u << 24, u << 16, u << 8, u) >> 24; return clamp(float4(i) / 127.0, -1.0, 1.0); }
uint pkb_(float4 v) { uint4 u = uint4(round(saturate(v) * 255.0)); return u.x | (u.y << 8) | (u.z << 16) | (u.w << 24); }
float4 upb_(uint u) { return float4(u & 0xff, (u >> 8) & 0xff, (u >> 16) & 0xff, u >> 24) / 255.0; }
float4 srgb2lin_(float4 c) { float3 x = c.rgb; x = x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); return float4(x, c.a); }
float4 lin2srgb_(float4 c) { float3 x = saturate(c.rgb); x = x <= 0.0031308 ? x * 12.92 : 1.055 * pow(x, 1.0 / 2.4) - 0.055; return float4(x, c.a); }
float srgb1_(float x) { return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); }
float3 srgb_out_(float3 c) { c = saturate(c); return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055; }
// RSX texture output: gamma (per channel), then the ARGB crossbar remap
float4 texfix(float4 v, uint t) {
    uint g = tex_info[t].y;
    if (g & 1) v.r = srgb1_(v.r);
    if (g & 2) v.g = srgb1_(v.g);
    if (g & 4) v.b = srgb1_(v.b);
    if (g & 8) v.a = srgb1_(v.a);
    uint rm = tex_info[t].x;
    float4 argb = float4(v.a, v.r, v.g, v.b);
    float4 o;
    [unroll] for (uint k = 0; k < 4; k++) {
        uint sel = (rm >> (2 * k)) & 3, opk = (rm >> (8 + 2 * k)) & 3;
        o[k] = opk == 0 ? 0.0 : opk == 1 ? 1.0 : argb[sel];
    }
    return float4(o.y, o.z, o.w, o.x);   // back to rgba
}
)";

} // namespace

uint64_t hash_fp(const uint8_t* p, const FpKey& key, uint32_t* size_out, std::vector<uint32_t>* consts) {
    uint64_t h;
    uint32_t size = scan(p, consts, &h);
    if (size_out) *size_out = size;
    const uint8_t* k = reinterpret_cast<const uint8_t*>(&key);
    for (size_t i = 0; i < sizeof key; i++) { h ^= k[i]; h *= 0x100000001b3ull; }
    return h;
}

bool g_fp_debug_enable = true;

FpProgram translate_fp(const uint8_t* p, const FpKey& key) {
    Gen g{p, key};
    std::vector<uint32_t> close_else, close_end;   // pending byte offsets
    struct Pending { uint32_t off; int kind; };      // 0 = else, 1 = end if, 2 = end loop
    std::vector<Pending> pend;
    uint32_t off = 0;
    for (int n = 0; n < 4096; n++) {
        for (;;) {   // close / switch blocks that end here (innermost first)
            bool any = false;
            for (int i = int(pend.size()) - 1; i >= 0; i--) {
                if (pend[i].off != off) continue;
                if (pend[i].kind == 0) { g.indent--; g.line("} else {"); g.indent++; }
                else { g.indent--; g.line("}"); }
                pend.erase(pend.begin() + i);
                any = true;
                break;
            }
            if (!any) break;
        }
        Inst in{word(p + off), word(p + off + 4), word(p + off + 8), word(p + off + 12)};
        uint32_t op = in.op();
        if (op == F_IFE) {
            uint32_t else_off = (in.s1 & 0x7fffffff) * 4, end_off = in.s2 * 4;
            g.line("if (" + g.branch_cond(in) + ") {");
            g.indent++;
            pend.push_back({end_off, 1});
            if (else_off != end_off) pend.push_back({else_off, 0});
        } else if (op == F_LOOP || op == F_REP) {
            uint32_t end_off = in.s2 * 4;
            uint32_t count = (in.s1 >> 2) & 0xff, init = (in.s1 >> 10) & 0xff;
            int32_t inc = int8_t((in.s1 >> 19) & 0xff);
            std::string i = "l" + std::to_string(g.loops++);
            g.line("aL = " + std::to_string(init) + ";");
            g.line("[loop] for (int " + i + " = 0; " + i + " < " + std::to_string(count) + "; " + i + "++, aL += " + std::to_string(inc) + ") {");
            g.indent++;
            if (g.branch_cond(in) != "true") g.line("if (!(" + g.branch_cond(in) + ")) break;");
            pend.push_back({end_off, 2});
        } else if (op == F_BRK) {
            std::string c = g.branch_cond(in);
            if (c != "false") g.line(c == "true" ? "break;" : "if (" + c + ") break;");
        } else if (op == F_RET) {
            std::string c = g.branch_cond(in);
            if (c != "false") g.line(c == "true" ? "return;" : "if (" + c + ") return;");
        } else if (op == F_CAL) {
            g.line("// CAL (subroutine) not supported");
        } else g.emit(in, off);
        off += 16;
        if (reads_const(in)) off += 16;
        if (in.dst & 1) break;
    }
    while (!pend.empty()) { g.indent--; g.line("}"); pend.pop_back(); }

    FpProgram r;
    r.size = off;
    r.const_offsets = g.consts;
    r.tex_used = g.tex_used;
    r.hash = hash_fp(p, key, nullptr, nullptr);

    bool fp32_out = key.ctrl & 0x40;
    bool depth_out = key.ctrl & 0xe;
    std::string s = HLSL_V2P;
    s += PS_HEADER;
    for (int t = 0; t < 16; t++) {
        if (!((g.tex_used >> t) & 1)) continue;
        uint32_t dim = key.tex_dim[t] ? key.tex_dim[t] : 2;
        const char* ty = dim == 1 ? "Texture1D" : dim == 2 ? "Texture2D" : dim == 3 ? "Texture3D" : "TextureCube";
        s += std::string(ty) + " tex" + std::to_string(t) + " : register(t" + std::to_string(t) + ");\n";
        s += "SamplerState smp" + std::to_string(t) + " : register(s" + std::to_string(t) + ");\n";
        if ((key.shadow_mask >> t) & 1) s += "SamplerComparisonState cmp" + std::to_string(t) + " : register(s" + std::to_string(t + 20) + ");\n";
    }
    s += "static float4 in_wpos, in_col0, in_col1, in_fogc, in_ssa;\nstatic int aL;\nstatic float4 cc0, cc1;\n";
    for (int i : g.rregs) s += "static float4 r" + std::to_string(i) + ";\n";
    for (int i : g.hregs) s += "static float4 h" + std::to_string(i) + ";\n";
    s += "#define texop_(t)\nvoid prog(V2P i) {\n" + g.out + "}\n";
    s += "struct PSOut { float4 c0 : SV_Target0; float4 c1 : SV_Target1; float4 c2 : SV_Target2; float4 c3 : SV_Target3;";
    if (depth_out) s += " float depth : SV_Depth;";
    s += " };\n";
    s += R"(PSOut main(V2P i, uint prim_ : SV_PrimitiveID, bool ff : SV_IsFrontFace) {
    float y = (misc.x & 8) ? (surf.y - i.pos.y) : i.pos.y;
    float2 xy = float2(i.pos.x, y) * pc_scale.x - ((misc.x & 4) ? 0.0 : 0.5);
    in_wpos = float4(xy, i.pos.z, i.pos.w);
    bool back = (misc.x & 2) && !ff;
    in_col0 = saturate(back ? i.bcol0 : i.col0);
    in_col1 = saturate(back ? i.bcol1 : i.col1);
    in_fogc = (misc_f.y + i.fog.x * misc_f.z).xxxx;
    in_ssa = ff ? float4(1, 1, 1, 1) : float4(-1, -1, -1, -1);
    aL = 0; cc0 = float4(0, 0, 0, 0); cc1 = float4(0, 0, 0, 0);
)";
    for (int r2 : g.rregs) s += "    r" + std::to_string(r2) + " = float4(0, 0, 0, 0);\n";
    for (int h : g.hregs) s += "    h" + std::to_string(h) + " = float4(0, 0, 0, 0);\n";
    s += "    prog(i);\n    PSOut o;\n";
    auto outreg = [&](int idx32, int idx16) -> std::string {
        if (fp32_out) return g.rregs.count(idx32) ? "r" + std::to_string(idx32) : "float4(0, 0, 0, 0)";
        return g.hregs.count(idx16) ? "h" + std::to_string(idx16) : (g.rregs.count(idx32) && idx16 % 2 == 0 ? "r" + std::to_string(idx16 / 2) : "float4(0, 0, 0, 0)");
    };
    s += "    o.c0 = " + outreg(0, 0) + ";\n";
    s += "    o.c1 = " + outreg(2, 4) + ";\n";
    s += "    o.c2 = " + outreg(3, 6) + ";\n";
    s += "    o.c3 = " + outreg(4, 8) + ";\n";
    if (const char* dbg = getenv("GOWC_FP_DEBUG"); dbg && g_fp_debug_enable) {   // 1 solid, 2 tc0, 3 tc1, 4 tc5, 5 col0, 6 rgb, 7 alpha, 8 tex0, 9 tex0 lod
        static const char* dbg_out[] = {"float4(1, 0, 1, 1)", "float4(frac(i.tc0.xy), 0, 1)", "float4(abs(i.tc1.xyz), 1)",
                                        "float4(abs(i.tc5.xyz), 1)", "float4(in_col0.xyz, 1)", "float4(o.c0.xyz, 1)", "o.c0.wwww",
                                        // 8: unit 0 sampled at tc0; 9: its LOD / 8 (r) and frac(tc0) (gb) (programs with a tex0 only)
                                        "float4(texfix(tex0.Sample(smp0, i.tc0.xy * tex_scale[0].xy), 0).xyz, 1)",
                                        "float4(tex0.CalculateLevelOfDetail(smp0, i.tc0.xy * tex_scale[0].xy) / 8.0, frac(i.tc0.xy), 1)"};
        s += std::string("    o.c0 = ") + dbg_out[std::clamp(atoi(dbg), 1, 9) - 1] + "; o.c1 = o.c0;\n";
    }
    if (depth_out) s += std::string("    o.depth = ") + (g.rregs.count(1) ? "r1.z" : "i.pos.z") + ";\n";
    s += R"(    uint af = misc.y;   // alpha test (GL compare enums; 0 = off)
    if (af != 0) {
        float a = o.c0.a, ref = misc_f.x;
        bool keep_ = af == 0x200 ? false : af == 0x201 ? a < ref : af == 0x202 ? a == ref : af == 0x203 ? a <= ref
                  : af == 0x204 ? a > ref : af == 0x205 ? a != ref : af == 0x206 ? a >= ref : true;
        if (!keep_) discard;
    }
    if (misc.x & 32) {   // PC (issue #41): half a level of noise on a blend into an 8-bit target (d3d12.cpp, cb.misc[0])
        uint n_ = uint(i.pos.x) * 0x8da6b343u ^ uint(i.pos.y) * 0xd8163841u ^ prim_ * 0xcb1ab31fu ^ (misc.x >> 8) * 0x165667b1u;
        n_ ^= n_ >> 15; n_ *= 0x2c1b3c6du; n_ ^= n_ >> 12; n_ *= 0x297a2d39u; n_ ^= n_ >> 15;
        float d_ = (float(n_ >> 8) * (1.0 / 16777216.0) - 0.5) / 255.0;
        if (misc.x & 64) d_ /= max(saturate(o.c0.a), 1.0 / 16.0);   // (the source factor is its alpha)
        o.c0.rgb += d_;
    }
    if (misc.x & 16) {   // SHADER_PACKER sRGB output: colors are encoded as they leave the shader (before blending)
        o.c0.rgb = srgb_out_(o.c0.rgb); o.c1.rgb = srgb_out_(o.c1.rgb); o.c2.rgb = srgb_out_(o.c2.rgb); o.c3.rgb = srgb_out_(o.c3.rgb);
    }
    return o;
}
)";
    r.hlsl = s;
    return r;
}

}  // namespace gowc::rsx
