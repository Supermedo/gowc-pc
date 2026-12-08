// SuperMedo God of War Collection PC - decompiled GOW1: pieces next to main_loop.cpp that
// nothing in GOW1 calls: a texture drawn with the pass shader R+0x30200 at a scale, the current colour target
// saved to / restored from the spare target R+0x3077c, the range of a sorted 16-byte key table whose keys
// match (with or without a level window), and a debug text line queued in the renderer state.
#include <cstring>

#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gowc/game.h"

namespace gowc::render {

extern u8 g_renderer_state[0x134980];
void pass_downsample(f32 sx, f32 sy, u32 src, u32 dst);   // render_passes.cpp 0x14e764
void pass_copy(u32 src, u32 dst);                         // render_passes.cpp 0x14e6d4

namespace {
u8* R(u32 off) { return g_renderer_state + 0x30000 + off; }
template <class T>
T& at(u32 off) { return *reinterpret_cast<T*>(R(off)); }

// a key's fields: bit 63, bits 60..62, bits 55..58
u32 key_top(u64 k) { return u32(k >> 63); }
u32 key_group(u64 k) { return u32(k >> 60) & 7; }
s32 key_level(u64 k) { return s32(u32(k >> 55) & 0xf); }
u64 key_at(const u8* table, s32 i) { return *reinterpret_cast<const be<u64>*>(table + 16 * i); }
s32 key_count(const u8* table) { return *reinterpret_cast<const be<s32>*>(table + 0x40000); }
}  // namespace

// @gow1 0014fe60  `tex` drawn into `dst` with the pass shader R+0x30200, its texel steps (1 / width,
// 1 / height) times `scale` in R+0x34630 / R+0x34634
void pass_draw_scaled(Texture* tex, u32 dst, f32 scale) {
    at<be<u32>>(0x462c) = addr_of(tex);
    const s32 w = texture_width(tex);
    const s32 h = texture_height(tex);
    at<be<f32>>(0x4630) = (1.0f / f32(w)) * scale;
    at<be<f32>>(0x4634) = (1.0f / f32(h)) * scale;
    RenderTargets t{};
    t.color[0] = ptr<Texture>(dst);
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(R(0x200)));
}

// @gow1 0014ff74 @gow2 0024295c  the spare target R+0x3077c copied back into the current colour target
void spare_target_restore() {
    const RenderTargets cur = g_gfx->targets;
    pass_copy(at<be<u32>>(0x77c), addr_of(cur.color[0].get()));
}

// @gow1 0014ffb8 @gow2 002429a0  the current colour target saved to the spare target R+0x3077c (scale 1), the targets bound
// again
void spare_target_save() {
    const RenderTargets cur = g_gfx->targets;
    pass_downsample(1.0f, 1.0f, addr_of(cur.color[0].get()), at<be<u32>>(0x77c));
    gfx_set_targets(g_gfx.get(), &cur);
}

// @gow1 00150038 @gow2 00242ce4  the run of keys with top bit `top`, group `group` and level `min_level`..`max_level`:
// *begin = the first key with that top / group and a level >= min_level, *end = the first key after it that
// leaves the run (both the key count when there is none)
void key_range_levels(const u8* table, s32 top, s32 group, s32 min_level, s32 max_level, be<s32>* begin,
                      be<s32>* end) {
    const s32 n = key_count(table);
    *end = n;
    *begin = n;
    s32 i = 0;
    for (;; i++) {
        if (i >= n) return;
        const u64 k = key_at(table, i);
        if (s32(key_top(k)) == top && group == s32(key_group(k)) && key_level(k) >= min_level) break;
    }
    *begin = i;
    for (s32 j = i; j < n; j++) {
        const u64 k = key_at(table, j);
        if (s32(key_top(k)) != top || s32(key_group(k)) != group || key_level(k) > max_level) {
            *end = j;
            return;
        }
    }
}

// @gow1 00150158 @gow2 00242e04  ... the run with top bit `top` and group `group`, any level
void key_range(const u8* table, s32 top, s32 group, be<s32>* begin, be<s32>* end) {
    const s32 n = key_count(table);
    *end = n;
    *begin = n;
    s32 i = 0;
    for (;; i++) {
        if (i >= n) return;
        const u64 k = key_at(table, i);
        if (s32(key_top(k)) == top && s32(key_group(k)) == group) break;
    }
    *begin = i;
    for (s32 j = i; j < n; j++) {
        const u64 k = key_at(table, j);
        if (s32(key_top(k)) != top || s32(key_group(k)) != group) {
            *end = j;
            return;
        }
    }
}

// the debug table sits 0x38 bytes further on in GOW2 (count R+0xd3c, entries +0xd40, text +0x2540, offset +0x4540)
constexpr u32 kDbg = GOWC_PICK(0u, 0x38u);

// @gow1 0015024c @gow2 002430e0  a debug text line queued: entry R+0x30d08 + 0x18 * count = {the text's offset in the text
// buffer R+0x32508, x, y, w, h, colour 0xAARRGGBB (alpha doubled, at most 0xff)}, the text copied after the
// previous ones (nothing is bounds checked)
void debug_text_add(const char* text, u32 x, u32 y, u32 w, u32 h, u32 r, u32 g, u32 b, s32 a) {
    const u32 len = u32(std::strlen(text));
    auto* e = reinterpret_cast<be<u32>*>(R(0xd08 + kDbg) + 0x18 * u32(at<be<u32>>(0xd04 + kDbg)));
    const u32 offset = at<be<u32>>(0x4508 + kDbg);
    e[0] = offset;
    e[1] = x;
    e[2] = y;
    e[3] = w;
    e[4] = h;
    s32 alpha = a * 2;
    if (alpha > 0xff) alpha = 0xff;
    e[5] = (u32(alpha) << 24) | (b & 0xff) | ((r << 16) & 0xff0000) | ((g << 8) & 0xff00);
    std::strcpy(reinterpret_cast<char*>(R(0x2508 + kDbg) + offset), text);
    at<be<u32>>(0xd04 + kDbg) = u32(at<be<u32>>(0xd04 + kDbg)) + 1;
    at<be<u32>>(0x4508 + kDbg) = offset + len + 1;
}

// @gow1 00150820 @gow2 0024305c  a debug box queued in the same table (its text offset -1: no text)
void debug_box_add(u32 x, u32 y, u32 w, u32 h, u32 r, u32 g, u32 b, s32 a) {
    auto* e = reinterpret_cast<be<u32>*>(R(0xd08 + kDbg) + 0x18 * u32(at<be<u32>>(0xd04 + kDbg)));
    e[0] = 0xffffffffu;
    e[1] = x;
    e[2] = y;
    e[3] = w;
    e[4] = h;
    s32 alpha = a * 2;
    if (alpha > 0xff) alpha = 0xff;
    e[5] = (u32(alpha) << 24) | (b & 0xff) | ((r << 16) & 0xff0000) | ((g << 8) & 0xff00);
    at<be<u32>>(0xd04 + kDbg) = u32(at<be<u32>>(0xd04 + kDbg)) + 1;
}

}  // namespace gowc::render
