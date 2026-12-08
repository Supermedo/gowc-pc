// SuperMedo God of War Collection PC - decompiled GOW1: bitmap fonts ('cfon' assets). A font file holds
// the glyph tables and the name of its ctxr texture page; the font draws through its own shader.
#pragma once
#include "gowc/types.h"
#include "gow1/assets/asset_handle.h"
#include "gow1/assets/embedded_asset.h"
#include "gow1/render/shader.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/vector.h"

namespace gowc::core {
struct Reader;
}

namespace gowc::render {

// the shader a font draws with (0xa0, vtable 0x4d8128)
struct FontShader : Shader {
    bep<assets::AssetObject> texture;   // +0x78 the font's texture page
    u8 has_7c, _7d[3];                  // +0x7c the constant colour (+0x80) is set
    be<f32> color[4];                   // +0x80 the constant colour (RGBA)
    u8 has_90, _91[3];                  // +0x90 an optional value is set
    be<u32> _94;                        // +0x94 1 for a font
    u8 _98;                             // +0x98
    u8 _99;                             // +0x99 1 after construction
    u8 _9a[6];                          // +0x9a
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(FontShader, texture, 0x78);
GOWC_OFFSET(FontShader, _94, 0x94);
#pragma clang diagnostic pop
GOWC_SIZE(FontShader, 0xa0);

void font_shader_construct(FontShader* s);   // 0x214898
void font_shader_destruct(Shader* s);        // 0x21484c
void font_shader_bind(Shader* self, u32 entry);   // 0x214a40
// the movie shader (vtable 0x4d8160): the font shader's layout, Movie.fx, IS448 in byte +0x91
void movie_shader_construct(FontShader* s, u8 is_448);   // 0x215438 / 0x215058
// {g_ColorTexture, g_Color} (the font's and the movie shader's static hash pairs)
void textured_shader_hashes_construct(be<u32>* out);     // 0x2145ec / 0x214634 / 0x21518c / 0x2151d4
struct ShaderPath;
// a function-local static shader path's atexit destructor
void static_shader_path_destruct(ShaderPath* path);      // 0x2138e0 / 0x213934 / 0x214428 / 0x214fb8

struct Font;
struct FontVt {
    void (*dtor)(Font* self);
    void (*destroy)(Font* self);
};
struct Font {
    bep<const FontVt> vt;                 // 0x00
    be<u32> _04;                          // 0x04
    be<u32> _08;                          // 0x08
    be<f32> _0c;                          // 0x0c
    ps3std::vector<be<f32>> _10;          // 0x10
    ps3std::vector<be<u16>> _20;          // 0x20
    ps3std::vector<be<u16>> _30;          // 0x30
    ps3std::vector<be<u16>> _40;          // 0x40
    ps3std::vector<be<u16>> _50;          // 0x50
    ps3std::vector<be<u16>> _60;          // 0x60
    ps3std::vector<be<u32>> _70;          // 0x70
    ps3std::vector<be<u16>> _80;          // 0x80
    ps3std::vector<be<u32>> _90;          // 0x90
    ps3std::vector<be<u16>> _a0;          // 0xa0
    assets::AssetHandle texture;          // 0xb0 the texture page (ctxr)
    be<u32> texture_width;                // 0xbc
    be<u32> texture_height;               // 0xc0
    SharedPtr<FontShader> shader;         // 0xc4
};
GOWC_OFFSET(Font, texture, 0xb0);
GOWC_OFFSET(Font, shader, 0xc4);
GOWC_SIZE(Font, 0xcc);

// a string written as a 7-bit length (LEB128) and its characters
void read_string(game::StdString* out, core::Reader* r);   // 0x105044

void font_construct(Font* f, core::Reader* r);   // 0x21e56c / 0x21dcc4
void font_destruct(Font* f);                     // 0x21d9b8
void font_destroy(Font* f);                      // 0x21d6a0 dtor + free
// the next glyph: 0 and *code / *advance, or 1 at the end. ASCII through _30; UTF-8 through the
// sorted tables; #f/#w/#x tags as 0xa000/0xa100/0xa200 plus the number
u8 font_next_code(Font* font, const char* text, be<u16>* code, be<u32>* advance);   // 0x21bbcc
// the string at (x, y) in surface pixels; flags bit 0 centre-x, bit 1 centre-y. Returns 1
s32 font_draw_text(Font* font, f32 x, f32 y, u32 color, const char* text, u32 flags);   // 0x21c460
// world-space XZ quads (Y=0); scale percents / 100, pixels / 10. flags: 0x04 right-align (add
// measured width), 0x10 centre in 128 world units, 0x14 measure first, 0x20 line-height advance.
// r5 is unused. #f/#w/#x tags switch font / width-scale / height-scale.
void font_draw_scaled(const char* text, const f32* pos, u32 unused, Font** fonts, u32 flags, s32 scale_x_pct,
                     s32 scale_y_pct);   // 0x21cd48
// the text style the measure/draw helpers carry: font index and scales (0x18 bytes on the stack)
struct FontTextStyle {
    be<u32> font;           // 0x00 index into the font array
    be<f32> scale;          // 0x04 base width scale (#w multiplies it)
    be<f32> width;          // 0x08 current width scale
    be<f32> x_scale;        // 0x0c #x scale (1.0)
    be<f32> line;           // 0x10 line-height scale
    be<u16> _14;            // 0x14 0
    u8 _16[2];
};
GOWC_SIZE(FontTextStyle, 0x18);
// font 0, scale = width = scale_pct / 100, x_scale 1, line = line_pct / 100
void font_style_init(FontTextStyle* s, s32 scale_pct, u32 line_pct);   // 0x21bb64
// the string's size: size[0] the widest line, size[1] the lines' heights. Returns 0 for a null text, else 1
s32 font_measure_text(const char* text, be<f32>* size, bep<Font>* fonts, const FontTextStyle* style);   // 0x21c058
// font_measure_text in world units (pixels / 10): flags bit 0 out[0] half width, bit 1 out[1] half height
// (negated), else bit 3 out[1] height, else 0
void font_measure_world(const char* text, be<f32>* out, be<f32>* size, bep<Font>* fonts, u32 flags, s32 scale_pct,
                        u32 line_pct);   // 0x21c2f8
// the asset manager's cfon factory
void font_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result);   // 0x21efac

}  // namespace gowc::render
