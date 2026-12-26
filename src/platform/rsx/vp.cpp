// SuperMedo RSX: vertex program (NV40-class transform microcode) -> HLSL vertex shader.
// Each instruction issues one vector and one scalar operation in parallel. Vertex attributes are
// pulled from a raw copy of PS3 memory (big-endian) so every RSX vertex format is decoded exactly.
#include "platform/rsx/shaders.h"
#include <cstdio>
#include <map>
#include <set>

namespace gowc::rsx {

const char* const HLSL_V2P = R"(
struct V2P {
    float4 pos : SV_Position;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol0 : COLOR2;
    float4 bcol1 : COLOR3;
    float4 fog : FOG;
    float4 tc0 : TEXCOORD0; float4 tc1 : TEXCOORD1; float4 tc2 : TEXCOORD2; float4 tc3 : TEXCOORD3; float4 tc4 : TEXCOORD4;
    float4 tc5 : TEXCOORD5; float4 tc6 : TEXCOORD6; float4 tc7 : TEXCOORD7; float4 tc8 : TEXCOORD8; float4 tc9 : TEXCOORD9;
    float3 clip0 : SV_ClipDistance0;
    float3 clip1 : SV_ClipDistance1;
};
cbuffer DrawCB : register(b1) {
    uint4 attr[16];           // x: byte offset of element 0 in vbuf (int), y: stride, z: type | size << 4 | enabled << 8, w: frequency | modulo << 16
    float4 attr_default[16];
    float4 vp_scale;
    float4 vp_offset;
    float4 surf;              // targets width, height (samples), 1/width, 1/height of the clip (pixels)
    uint4 misc;               // x: flags (1 origin bottom, 2 two-sided color, 4 pixel center half, 8 fragment position counts up, 16 sRGB output), y: alpha func, z: branch bits, w: user clip modes (4 bits per plane)
    float4 misc_f;            // x: alpha ref, y: fog p0, z: fog p1, w: fog mode
    float4 tex_scale[16];
    uint4 tex_info[16];       // x: remap, y: signed/gamma bits, z: compare func, w: flags (1 unnormalized)
    float4 pc_scale;          // PC render resolution: x 1 / the targets' scale (the fragment position in game pixels)
};
)";

static const char* VS_HEADER = R"(
cbuffer VpConst : register(b0) { float4 vc[468]; };
ByteAddressBuffer vbuf : register(t0, space1);
Texture2D vtex0 : register(t16); Texture2D vtex1 : register(t17); Texture2D vtex2 : register(t18); Texture2D vtex3 : register(t19);
SamplerState vsmp0 : register(s16); SamplerState vsmp1 : register(s17); SamplerState vsmp2 : register(s18); SamplerState vsmp3 : register(s19);

uint ld8(int a) { return (vbuf.Load(a & ~3) >> ((a & 3) * 8)) & 0xff; }
uint ld16(int a) { return (ld8(a) << 8) | ld8(a + 1); }
uint ld32(int a) {
    if ((a & 3) == 0) { uint v = vbuf.Load(a); return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }
    return (ld16(a) << 16) | ld16(a + 2);
}
float s16f(uint v) { return float(int(v << 16) >> 16); }
float4 fetch(uint i, uint vid) {
    uint4 a = attr[i];
    if (((a.z >> 8) & 1) == 0) return attr_default[i];
    uint type = a.z & 15, size = (a.z >> 4) & 15, freq = a.w & 0xffff;
    uint idx = vid;
    if (freq > 1) idx = (a.w >> 16) ? (vid % freq) : (vid / freq);
    int base = int(a.x) + int(idx * a.y);
    // (a real loop over an array, not an unrolled one: FXC compiles big vertex programs ~2.4x faster this way)
    float c4[4] = {0, 0, 0, 1};
    [loop] for (uint k = 0; k < size && k < 4; k++) {
        float v = 0;
        [branch] if (type == 1) v = (s16f(ld16(base + 2 * k)) * 2.0 + 1.0) / 65535.0;          // S1: signed normalized 16
        else if (type == 2) v = asfloat(ld32(base + 4 * k));                         // F
        else if (type == 3) v = f16tof32(ld16(base + 2 * k));                        // SF
        else if (type == 4) v = ld8(base + k) / 255.0;                               // UB
        else if (type == 5) v = s16f(ld16(base + 2 * k));                            // S32K
        else if (type == 7) v = ld8(base + k);                                       // UB256
        c4[k] = v;
    }
    float4 r = float4(c4[0], c4[1], c4[2], c4[3]);
    if (type == 6) {   // CMP: 11/11/10 signed normalized
        uint p = ld32(base);
        r = float4(float(int(p << 21) >> 21) / 1023.0, float(int(p << 10) >> 21) / 1023.0, float(int(p) >> 22) / 511.0, 1.0);
    }
    return r;
}
float4 cnst(int i) { return (i >= 0 && i < 468) ? vc[i] : float4(0, 0, 0, 0); }
)";

namespace {

struct Ins {
    uint32_t d0, d1, d2, d3;
    uint32_t src(int n) const {
        if (n == 0) return (d2 >> 23) | ((d1 & 0xff) << 9);
        if (n == 1) return (d2 >> 6) & 0x1ffff;
        return (d3 >> 21) | ((d2 & 0x3f) << 11);
    }
    uint32_t vec_op() const { return (d1 >> 22) & 0x1f; }
    uint32_t sca_op() const { return (d1 >> 27) & 0x1f; }
    bool end() const { return d3 & 1; }
    uint32_t addr() const { return (((d0 >> 23) & 1) << 9) | ((d2 & 0x3f) << 3) | (d3 >> 29); }
};

enum { V_NOP, V_MOV, V_MUL, V_ADD, V_MAD, V_DP3, V_DPH, V_DP4, V_DST, V_MIN, V_MAX, V_SLT, V_SGE, V_ARL, V_FRC, V_FLR,
       V_SEQ, V_SFL, V_SGT, V_SLE, V_SNE, V_STR, V_SSG, V_TXL = 0x19 };
enum { S_NOP, S_MOV, S_RCP, S_RCC, S_RSQ, S_EXP, S_LOG, S_LIT, S_BRA, S_BRI, S_CAL, S_CLI, S_RET, S_LG2, S_EX2, S_SIN,
       S_COS, S_BRB, S_CLB, S_PSH, S_POP };

const char SW[] = "xyzw";

bool is_flow(uint32_t s) { return s == S_BRA || s == S_BRI || s == S_CAL || s == S_CLI || s == S_RET || s == S_BRB || s == S_CLB; }

struct Gen {
    const uint32_t* uc;
    std::string out;
    std::set<int> temps;
    uint32_t inputs = 0;
    bool vtex = false;

    Ins at(uint32_t pc) const { const uint32_t* w = uc + 4 * (pc & 511); return Ins{w[0], w[1], w[2], w[3]}; }

    std::string src(const Ins& in, int n) {
        uint32_t s = in.src(n);
        uint32_t type = s & 3, tmp = (s >> 2) & 0x3f;
        std::string v;
        if (type == 1) { temps.insert(int(tmp)); v = "r" + std::to_string(tmp); }
        else if (type == 2) { uint32_t i = (in.d1 >> 8) & 0xf; inputs |= 1u << i; v = "in" + std::to_string(i); }
        else if (type == 3) {
            uint32_t c = (in.d1 >> 12) & 0x3ff;
            if (in.d3 & 2) {   // indexed by the address register
                uint32_t a = (in.d0 >> 24) & 1, sw = in.d0 & 3;
                v = "cnst((a" + std::to_string(a) + "." + SW[sw] + " + " + std::to_string(c) + ") & 511)";
            } else v = "cnst(" + std::to_string(c) + ")";
        } else v = "float4(0, 0, 0, 0)";
        uint32_t sx = (s >> 14) & 3, sy = (s >> 12) & 3, sz = (s >> 10) & 3, sw = (s >> 8) & 3;
        if (!(sx == 0 && sy == 1 && sz == 2 && sw == 3)) { v += "."; v += SW[sx]; v += SW[sy]; v += SW[sz]; v += SW[sw]; }
        if ((in.d0 >> (21 + n)) & 1) v = "abs(" + v + ")";
        if ((s >> 16) & 1) v = "-(" + v + ")";
        return v;
    }

    // condition per component, or "" if unconditional; "false" if never
    std::string cond(const Ins& in) {
        uint32_t c = (in.d0 >> 10) & 7;
        if (!((in.d0 >> 13) & 1) || c == 7) return "";
        if (c == 0) return "false";
        uint32_t reg = (in.d0 >> 25) & 1;
        std::string sw = std::string(".") + SW[(in.d0 >> 8) & 3] + SW[(in.d0 >> 6) & 3] + SW[(in.d0 >> 4) & 3] + SW[(in.d0 >> 2) & 3];
        static const char* ops[8] = {"", "<", "==", "<=", ">", "!=", ">=", ""};
        return "(cc" + std::to_string(reg) + sw + " " + ops[c] + " 0)";
    }

    void write(const std::string& dst, const std::string& val, uint32_t mask /*bit3 x .. bit0 w*/, const std::string& cnd, bool sat) {
        std::string v = sat ? "saturate(" + val + ")" : val;
        out += "    { float4 t_ = " + v + ";";
        for (int k = 0; k < 4; k++) {
            if (!((mask >> (3 - k)) & 1)) continue;
            std::string comp = std::string(1, SW[k]);
            if (cnd.empty()) out += " " + dst + "." + comp + " = t_." + comp + ";";
            else out += " if (" + cnd + "." + comp + ") " + dst + "." + comp + " = t_." + comp + ";";
        }
        out += " }\n";
    }

    std::string vec_expr(const Ins& in, uint32_t op) {
        auto s0 = [&] { return src(in, 0); };
        auto s1 = [&] { return src(in, 1); };
        auto s2 = [&] { return src(in, 2); };
        switch (op) {
        case V_MOV: return s0();
        case V_MUL: return "(" + s0() + " * " + s1() + ")";
        case V_ADD: return "(" + s0() + " + " + s2() + ")";
        case V_MAD: return "(" + s0() + " * " + s1() + " + " + s2() + ")";
        case V_DP3: return "dot((" + s0() + ").xyz, (" + s1() + ").xyz).xxxx";
        case V_DPH: { std::string b = s1(); return "(dot((" + s0() + ").xyz, (" + b + ").xyz) + (" + b + ").w).xxxx"; }
        case V_DP4: return "dot(" + s0() + ", " + s1() + ").xxxx";
        case V_DST: { std::string a = s0(), b = s1(); return "float4(1.0, (" + a + ").y * (" + b + ").y, (" + a + ").z, (" + b + ").w)"; }
        case V_MIN: return "min(" + s0() + ", " + s1() + ")";
        case V_MAX: return "max(" + s0() + ", " + s1() + ")";
        case V_SLT: return "(float4)(" + s0() + " < " + s1() + ")";
        case V_SGE: return "(float4)(" + s0() + " >= " + s1() + ")";
        case V_SEQ: return "(float4)(" + s0() + " == " + s1() + ")";
        case V_SGT: return "(float4)(" + s0() + " > " + s1() + ")";
        case V_SLE: return "(float4)(" + s0() + " <= " + s1() + ")";
        case V_SNE: return "(float4)(" + s0() + " != " + s1() + ")";
        case V_SFL: return "float4(0, 0, 0, 0)";
        case V_STR: return "float4(1, 1, 1, 1)";
        case V_SSG: return "sign(" + s0() + ")";
        case V_FRC: { std::string a = s0(); return "(" + a + " - floor(" + a + "))"; }
        case V_FLR: case V_ARL: return "floor(" + s0() + ")";
        case V_TXL: {
            uint32_t t = (in.d2 >> 8) & 3;
            vtex = true;
            std::string a = s0();
            return "vtex" + std::to_string(t) + ".SampleLevel(vsmp" + std::to_string(t) + ", (" + a + ").xy, (" + a + ").w)";
        }
        }
        return "float4(0, 0, 0, 0)";
    }

    std::string sca_expr(const Ins& in, uint32_t op) {
        std::string v = src(in, 2), s = "(" + v + ").x";
        switch (op) {
        case S_MOV: return s + ".xxxx";
        case S_RCP: return "(1.0 / " + s + ").xxxx";
        case S_RCC: return "(sign(1.0 / " + s + ") * clamp(abs(1.0 / " + s + "), 5.42101e-20, 1.884467e19)).xxxx";
        case S_RSQ: return "rsqrt(abs(" + s + ")).xxxx";
        case S_EXP: return "float4(exp2(floor(" + s + ")), " + s + " - floor(" + s + "), exp2(" + s + "), 1.0)";
        case S_LOG: return "float4(floor(log2(abs(" + s + "))), abs(" + s + ") / exp2(floor(log2(abs(" + s + ")))), log2(abs(" + s + ")), 1.0)";
        case S_LIT: return "lit_(" + v + ")";
        case S_LG2: return "log2(" + s + ").xxxx";
        case S_EX2: return "exp2(" + s + ").xxxx";
        case S_SIN: return "sin(" + s + ").xxxx";
        case S_COS: return "cos(" + s + ").xxxx";
        }
        return "float4(0, 0, 0, 0)";
    }

    // straight-line body of one instruction (no flow control part)
    void body(const Ins& in) {
        uint32_t vop = in.vec_op(), sop = in.sca_op();
        bool vec_result = (in.d0 >> 30) & 1, sat = (in.d0 >> 26) & 1;
        bool upd0 = (in.d0 >> 14) & 1, upd1 = (in.d0 >> 29) & 1;
        uint32_t ccreg = (in.d0 >> 25) & 1;
        uint32_t dst = (in.d3 >> 2) & 0x1f, vtmp = (in.d0 >> 15) & 0x3f, stmp = (in.d3 >> 7) & 0x3f;
        uint32_t vmask = (in.d3 >> 13) & 15, smask = (in.d3 >> 17) & 15;   // bit0 w .. bit3 x
        std::string cnd = cond(in);
        if (cnd == "false") return;
        bool has_v = vop != V_NOP, has_s = sop != S_NOP && !is_flow(sop) && sop != S_PSH && sop != S_POP;
        if (!has_v && !has_s) return;
        out += "    {\n";
        if (has_v) out += "    float4 vr_ = " + vec_expr(in, vop) + ";\n";
        if (has_s) out += "    float4 sr_ = " + sca_expr(in, sop) + ";\n";
        if (has_v) {
            if (vop == V_ARL) {
                out += "    { int4 t_ = int4(vr_);";
                for (int k = 0; k < 4; k++) if ((vmask >> (3 - k)) & 1) out += std::string(" a") + std::to_string(vtmp & 1) + "." + SW[k] + " = t_." + SW[k] + ";";
                out += " }\n";
            } else {
                bool wrote = false;
                if (vtmp != 0x3f) { temps.insert(int(vtmp)); write("r" + std::to_string(vtmp), "vr_", vmask, cnd, sat); wrote = true; }
                if (vec_result && dst != 0x1f) { write("o" + std::to_string(dst & 15), "vr_", vmask, cnd, sat); wrote = true; }
                if (upd0 || (upd1 && !has_s) || !wrote) write("cc" + std::to_string(ccreg), "vr_", vmask, cnd, sat);
            }
        }
        if (has_s) {
            bool wrote = false;
            if (stmp != 0x3f) { temps.insert(int(stmp)); write("r" + std::to_string(stmp), "sr_", smask, cnd, sat); wrote = true; }
            else if (!vec_result && dst != 0x1f) { write("o" + std::to_string(dst & 15), "sr_", smask, cnd, sat); wrote = true; }
            if (upd1 || (upd0 && !has_v) || !wrote) write("cc" + std::to_string(ccreg), "sr_", smask, cnd, sat);
        }
        out += "    }\n";
    }

    std::string branch_cond(const Ins& in) {
        uint32_t c = (in.d0 >> 10) & 7;
        if (c == 7) return "true";
        if (c == 0) return "false";
        uint32_t reg = (in.d0 >> 25) & 1;
        std::string sw = std::string(".") + SW[(in.d0 >> 8) & 3] + SW[(in.d0 >> 6) & 3] + SW[(in.d0 >> 4) & 3] + SW[(in.d0 >> 2) & 3];
        static const char* ops[8] = {"", "<", "==", "<=", ">", "!=", ">=", ""};
        return "any(cc" + std::to_string(reg) + sw + " " + ops[c] + " 0)";
    }
};

std::set<uint32_t> reachable(const Gen& g, uint32_t start, std::set<uint32_t>& leaders, bool& dynamic) {
    std::set<uint32_t> seen;
    std::vector<uint32_t> work{start & 511};
    leaders.insert(start & 511);
    dynamic = false;
    while (!work.empty()) {
        uint32_t pc = work.back(); work.pop_back();
        while (pc < 512 && !seen.count(pc)) {
            seen.insert(pc);
            Ins in = g.at(pc);
            uint32_t s = in.sca_op();
            if (s == S_BRA) dynamic = true;
            if (s == S_BRI || s == S_BRB || s == S_CAL || s == S_CLI || s == S_CLB) {
                leaders.insert(in.addr() & 511); work.push_back(in.addr() & 511); leaders.insert(pc + 1);
            }
            if (s == S_RET) { leaders.insert(pc + 1); break; }
            if (in.end()) break;
            pc++;
        }
    }
    if (dynamic) for (uint32_t pc : seen) leaders.insert(pc);   // computed jumps: every instruction is a target
    return seen;
}

} // namespace

uint64_t hash_vp(const uint32_t* ucode, uint32_t start) {
    Gen g{ucode};
    std::set<uint32_t> leaders;
    bool dyn;
    std::set<uint32_t> code = reachable(g, start, leaders, dyn);
    uint64_t h = 0xcbf29ce484222325ull ^ start;
    for (uint32_t pc : code) {
        for (int k = 0; k < 4; k++) { h ^= ucode[4 * pc + k] + (uint64_t(pc) << 32); h *= 0x100000001b3ull; }
    }
    return h;
}

VpProgram translate_vp(const uint32_t* ucode, uint32_t start) {
    Gen g{ucode};
    std::set<uint32_t> leaders;
    bool dynamic;
    std::set<uint32_t> code = reachable(g, start, leaders, dynamic);
    bool flow = dynamic;
    for (uint32_t pc : code) if (is_flow(g.at(pc).sca_op())) flow = true;

    std::string body;
    if (!flow) {
        for (uint32_t pc = start & 511; pc < 512; pc++) {
            Ins in = g.at(pc);
            g.out.clear();
            g.body(in);
            body += g.out;
            if (in.end()) break;
        }
    } else {
        body += "    int pc_ = " + std::to_string(start & 511) + "; int stk_[8]; int sp_ = 0;\n";
        body += "    [loop] for (int guard_ = 0; guard_ < 65536 && pc_ >= 0; guard_++) {\n";
        bool first = true;
        for (uint32_t L : leaders) {
            if (!code.count(L)) continue;
            body += first ? "    [branch] if (pc_ == " : "    else if (pc_ == ";
            first = false;
            body += std::to_string(L) + ") {\n";
            uint32_t pc = L;
            for (;;) {
                Ins in = g.at(pc);
                g.out.clear();
                g.body(in);
                body += g.out;
                uint32_t s = in.sca_op();
                std::string c = g.branch_cond(in);
                uint32_t t = in.addr() & 511;
                if (s == S_BRI) body += "    if (" + c + ") { pc_ = " + std::to_string(t) + "; continue; }\n";
                else if (s == S_BRA) {
                    uint32_t a = (in.d0 >> 24) & 1, sw = in.d0 & 3;
                    body += "    if (" + c + ") { pc_ = a" + std::to_string(a) + "." + SW[sw] + "; continue; }\n";
                } else if (s == S_BRB) {
                    uint32_t bit = (in.d3 >> 23) & 0x1f; bool t_on = (in.d3 >> 28) & 1;
                    body += std::string("    if (((misc.z >> ") + std::to_string(bit) + ") & 1) " + (t_on ? "!= 0" : "== 0") + ") { pc_ = " + std::to_string(t) + "; continue; }\n";
                } else if (s == S_CAL || s == S_CLI) {
                    body += "    if (" + c + ") { stk_[sp_ & 7] = " + std::to_string(pc + 1) + "; sp_++; pc_ = " + std::to_string(t) + "; continue; }\n";
                } else if (s == S_CLB) {
                    uint32_t bit = (in.d3 >> 23) & 0x1f; bool t_on = (in.d3 >> 28) & 1;
                    body += std::string("    if (((misc.z >> ") + std::to_string(bit) + ") & 1) " + (t_on ? "!= 0" : "== 0") + ") { stk_[sp_ & 7] = " + std::to_string(pc + 1) + "; sp_++; pc_ = " + std::to_string(t) + "; continue; }\n";
                } else if (s == S_RET) {
                    body += "    if (sp_ == 0) { pc_ = -1; continue; } sp_--; pc_ = stk_[sp_ & 7]; continue;\n";
                    break;
                }
                if (in.end()) { body += "    pc_ = -1; continue;\n"; break; }
                pc++;
                if (pc >= 512) { body += "    pc_ = -1; continue;\n"; break; }
                if (leaders.count(pc)) { body += "    pc_ = " + std::to_string(pc) + "; continue;\n"; break; }
            }
            body += "    }\n";
        }
        body += "    else break;\n    }\n";
    }

    VpProgram p;
    p.inputs_read = g.inputs;
    p.uses_vtex = g.vtex;
    p.hash = hash_vp(ucode, start);
    std::string s = HLSL_V2P;
    s += VS_HEADER;
    s += "float4 lit_(float4 v) { float4 r = float4(1, 0, 0, 1); r.y = max(v.x, 0); r.z = v.x > 0 ? exp2(clamp(v.w, -128, 128) * log2(max(v.y, 1e-30))) : 0; if (v.y <= 0 && v.x > 0) r.z = 0; return r; }\n";
    s += "V2P main(uint vid : SV_VertexID) {\n";
    for (int i = 0; i < 16; i++) if (g.inputs & (1u << i)) s += "    float4 in" + std::to_string(i) + " = fetch(" + std::to_string(i) + ", vid);\n";
    for (int t : g.temps) s += "    float4 r" + std::to_string(t) + " = float4(0, 0, 0, 0);\n";
    s += "    float4 o0 = float4(0, 0, 0, 1)";
    for (int i = 1; i < 16; i++) s += ", o" + std::to_string(i) + " = float4(0, 0, 0, 0)";
    s += ";\n    float4 cc0 = float4(0, 0, 0, 0), cc1 = float4(0, 0, 0, 0);\n    int4 a0 = int4(0, 0, 0, 0), a1 = int4(0, 0, 0, 0);\n";
    s += body;
    s += R"(    V2P r;
    // RSX viewport transform (window = pos / w * scale + offset) taken to D3D clip space keeping w, written as the one
    // linear map it is, with no division: D3D = pos * scale * 2 / size + w * (offset * 2 / size - 1). A vertex exactly
    // on the camera plane (w == 0 in float) keeps its place and is clipped as on the RSX. (PC: the division
    // form skipped w == 0 and put such a vertex at the clip-space origin; GOW2's chariot straps pass the camera, and in
    // that frame a few of their off-screen triangles became wedges across the picture.)
    float4 p = o0;
    float w = p.w;
    float wy = p.y * (vp_scale.y * surf.w * 2.0) + w * (vp_offset.y * surf.w * 2.0);
    float ny = (misc.x & 1) ? (wy - w) : (w - wy);
    r.pos = float4(p.x * (vp_scale.x * surf.z * 2.0) + w * (vp_offset.x * surf.z * 2.0 - 1.0), ny, p.z * vp_scale.z + w * vp_offset.z, w);
    r.col0 = o1; r.col1 = o2; r.bcol0 = o3; r.bcol1 = o4;
    r.fog = o5.xxxx;
    r.tc0 = o7; r.tc1 = o8; r.tc2 = o9; r.tc3 = o10; r.tc4 = o11; r.tc5 = o12; r.tc6 = o13; r.tc7 = o14; r.tc8 = o15; r.tc9 = o6;
    float uc[6] = { o5.y, o5.z, o5.w, o6.y, o6.z, o6.w };
    float d[6];
    [unroll] for (int k = 0; k < 6; k++) {
        uint m = (misc.w >> (4 * k)) & 15;   // 0 off, 1 keep >= 0, 2 keep < 0
        d[k] = m == 1 ? uc[k] : m == 2 ? -uc[k] : 1.0;
    }
    r.clip0 = float3(d[0], d[1], d[2]);
    r.clip1 = float3(d[3], d[4], d[5]);
    return r;
}
)";
    p.hlsl = s;
    return p;
}

}  // namespace gowc::rsx
