// SuperMedo God of War Collection PC - GOW1 renderer: the shader object classes (CGOWShader.cpp family).
//
// Every material/post-process shader the renderer draws with is an object of the Shader base class
// (vtable 0x4d7fd0, 0x78 bytes): a shared_ptr to the compiled effect it was made from, two parameter
// buffers from the C heap, two dirty flags and a 4x4 world transform. Derived classes:
//   CallbackShader (vtable 0x4d8008, 0xa8 bytes): three pointer-to-member delegates the post-process code fills in.
//   BasicShader    (vtable 0x4d8040, 0x80 bytes): one extra word (+0x78) it hands to the GPU state block.
//   GOWShader      (vtable 0x4d8078, 0x78 bytes): the game's own material shader ("GOWShader.fx").
// GOWShader is the game's name (CGOWShader.cpp); Shader, CallbackShader and BasicShader are descriptive
// names (the binary has no RTTI).
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/render/shared_count.h"

namespace gowc::render {

struct Shader;

// What a shader was built from (the compiled effect). The renderer's effect cache is keyed by the two
// 64-bit words at +0x08/+0x10 (0x1f24d8).
struct ShaderEffect {
    u8 unk_00[0x08];       // +0x00
    be<u64> key_high;      // +0x08
    be<u64> key_low;       // +0x10
};
GOWC_OFFSET(ShaderEffect, key_high, 0x08);
GOWC_OFFSET(ShaderEffect, key_low, 0x10);

struct ConstWriter;
struct DrawEntry;

// The vtable every Shader class shares. Slots not decompiled yet take u32 arguments (an integer or pointer
// whose meaning is not known yet), read from the PS3 functions.
struct ShaderVt {
    void (*destruct)(Shader* self);                                  // 0x00
    void (*destroy)(Shader* self);                                   // 0x04 deleting destructor
    void (*slot_08)(Shader* self, u32 a, u32 b);                     // 0x08
    // the parameter records of a draw: kind 0 the pass's (once per pass), 1 one item's; mode = gfx _0ac
    void (*set_constants)(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                          ConstWriter* w);                           // 0x0c
    void (*slot_10)(Shader* self);                                   // 0x10
    void (*slot_14)(Shader* self);                                   // 0x14
    void (*slot_18)(Shader* self);                                   // 0x18
#if GOWC_GAME == 2
    // GOW2 only: may `cur` join the batch `prev` began (draw_entries draws up to 16 at once)? GOW2 0x1c;
    // every later slot sits 4 bytes on (GOW1 ModelShader had it as its own slot 0x30)
    u32 (*can_batch)(Shader* self, const DrawEntry* prev, const DrawEntry* cur);
#endif
    void (*slot_1c)(Shader* self, u32 a);                            // 0x1c
    void (*begin_pass)(Shader* self, s32 pass, const DrawEntry* items);   // 0x20
    void (*end_pass)(Shader* self, s32 pass, const DrawEntry* items);     // 0x24
    void (*draw)(Shader* self, const DrawEntry* items, s32 count);   // 0x28
    u64 (*slot_2c)(Shader* self, u32 data, u64 value);               // 0x2c
};

struct Shader {
    bep<const ShaderVt> vt;           // +0x00
    u8 unk_04[0x04];                  // +0x04 not set by the constructors
    // the vertex attribute map (0x20e6ec): a u64 with the stream of each attribute (a nibble each), then the
    // u16 mask of the attributes the program reads (the PS3 stores the u64 at any 4-byte alignment)
    u8 vertex_map[0x0c];              // +0x08
    u8 unk_14[0x04];                  // +0x14
    SharedPtr<ShaderEffect> effect;   // +0x18 the compiled effect
    // the shader's parameter records ({hash, bytes, data}, C heap), one set per gfx parameter mode (+0xac)
    bep<u8> params[2];                // +0x20
    be<u32> params_size[2];           // +0x28
    be<s32> pass_count;               // +0x30 1 after construction
    be<u32> unk_34;                   // +0x34 1 after construction
    be<f32> world_view_projection[16];   // +0x38 the item being drawn's (set_constants), identity at first
};
GOWC_OFFSET(Shader, vertex_map, 0x08);
GOWC_OFFSET(Shader, effect, 0x18);
GOWC_OFFSET(Shader, params, 0x20);
GOWC_OFFSET(Shader, params_size, 0x28);
GOWC_OFFSET(Shader, pass_count, 0x30);
GOWC_OFFSET(Shader, world_view_projection, 0x38);
GOWC_SIZE(Shader, 0x78);

// A bound pointer-to-member function as GCC stores it: object, then the member pointer {ptr, adj}
// (ptr odd = a virtual function: vtable offset + 1).
struct MemberDelegate {
    be<u32> object;        // +0x00
    be<u32> function;      // +0x04
    be<s32> this_adjust;   // +0x08
};
GOWC_SIZE(MemberDelegate, 0x0c);

// Calls a delegate (no arguments but this): this = object + adjust; an odd function word is the PS3 vtable
// byte offset + 1 (slot n at 4n; the port's vtables are native pointers, slot n at index n), an even one
// the address of the function (on the PS3 its descriptor; in the port a cell holding the native function
// pointer).
inline void call_delegate(const MemberDelegate& d) {
    void* self = ptr<u8>(u32(d.object) + u32(s32(d.this_adjust)));
    const u32 fn = d.function;
    using Fn = void (*)(void*);
    Fn call;
    if (fn & 1) call = ptr<const Fn>(u32(*static_cast<be<u32>*>(self)))[(fn - 1) / 4];
    else call = *ptr<const Fn>(fn);
    call(self);
}

// A delegate called with arguments (the delegate is set when its object or its function word is nonzero).
template <class... A>
inline void call_delegate_with(const MemberDelegate& d, A... args) {
    void* self = ptr<u8>(u32(d.object) + u32(s32(d.this_adjust)));
    const u32 fn = d.function;
    using Fn = void (*)(void*, A...);
    Fn call;
    if (fn & 1) call = ptr<const Fn>(u32(*static_cast<be<u32>*>(self)))[(fn - 1) / 4];
    else call = *ptr<const Fn>(fn);
    call(self, args...);
}
inline bool delegate_set(const MemberDelegate& d) { return u32(d.object) != 0 || u32(d.function) != 0; }

struct CallbackShader : Shader {
    MemberDelegate on_bind;        // +0x78 slot 0x1c: (user_data, shader, entry)
    MemberDelegate on_write;       // +0x84 slot 0x08: (user_data, a, b), then the base's
    MemberDelegate on_constants;   // +0x90 slot 0x0c: (user_data, item, kind, mode, writer), then the base's
    u8 enabled;                // +0x9c
    u8 _pad_9d[3];             // +0x9d
    be<u32> user_data;         // +0xa0
    u8 unk_a4[4];              // +0xa4
};
GOWC_SIZE(CallbackShader, 0xa8);

struct BasicShader : Shader {
    be<u32> state;     // +0x78 copied into the renderer's GPU state block when the shader is applied
    u8 unk_7c[4];      // +0x7c
};
GOWC_SIZE(BasicShader, 0x80);

struct GOWShader : Shader {};   // the constructor adds no fields
GOWC_SIZE(GOWShader, 0x78);

extern const ShaderVt g_shader_vt;            // 0x4d7fd0
extern const ShaderVt g_callback_shader_vt;   // 0x4d8008
extern const ShaderVt g_basic_shader_vt;      // 0x4d8040
extern const ShaderVt g_gow_shader_vt;        // 0x4d8078

void construct(Shader* self);                                          // 0x20f7b0
void construct(Shader* self, const SharedPtr<ShaderEffect>& effect);   // 0x20fe28
void destruct(Shader* self);                                           // 0x2113d4 / 0x21127c
void destroy(Shader* self);                                            // 0x211100
// the device's shader cache entries under the shader's effect key that no longer hold a shader are erased
void gfx_drop_expired_shaders(struct Gfx* g, Shader* shader);          // 0x1f24d8

// (shader_draw.cpp) the draw slot every shader class shares: the passes of the shader's current technique
// over the items, each item through the Renderer_SPU job
void shader_draw(Shader* self, const DrawEntry* items, s32 count);   // 0x20fa30
// slot 0x14 / 0x18: one pass of the bound technique with no draw-list item (2D text and filled boxes)
void shader_begin_draw(Shader* self);   // 0x20f894
void shader_end_draw(Shader* self);     // 0x20f83c
void gs_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items);   // 0x3b47e8 / 0x3c3d60
void gs_shader_end_pass(Shader* self, s32 pass, const DrawEntry* items);     // 0x3b47ec / 0x3c3d64
// the shader-constant ring the draws' parameter records go to (read by the SPU)
void const_ring_begin_draw();                     // 0x20e388
void const_ring_end_draw();                       // 0x20e330
void const_writer_open(ConstWriter* w);           // 0x20e5bc
void const_writer_close(const ConstWriter* w);    // 0x20e218
// the base class's parameter records: kind 0 the view's (camera, projection, target), kind 1 the item's
// transforms and colours; mode = gfx +0xac
void shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                          ConstWriter* w);   // 0x21152c
// ModelShader set_constants (vt 0x4d80f4)
void model_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                               ConstWriter* w);   // 0x213988
// ModelShader slots 0x1c / 0x20 / 0x30 (shader.cpp)
void model_shader_bind(Shader* self, u32 entry);                                            // 0x2130e8
void model_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items);               // 0x21406c
u32 model_shader_can_merge(Shader* self, const DrawEntry* a, const DrawEntry* b);           // 0x213060
#if GOWC_GAME == 2
// the GOW2 ShaderVt slot 0x1c (src/gow2/render/shader_batch.cpp): never, BasicShader's, ModelShader's
u32 shader_never_batch(Shader* self, const DrawEntry* prev, const DrawEntry* cur);        // GOW2 0x3ce078
u32 basic_shader_can_batch(Shader* self, const DrawEntry* prev, const DrawEntry* cur);    // GOW2 0x17f628
// GOW2's BasicShader bind (slot 0x20, 0x17f9f0): GOW1's bind and begin_pass in one (src/gow2/render/shader_batch.cpp)
void basic_shader_bind2(Shader* self, u32 entry);
u32 model_shader_can_batch(Shader* self, const DrawEntry* prev, const DrawEntry* cur);    // GOW2 0x17f74c
u32 gow_view_shader_can_batch(Shader* self, const DrawEntry* prev, const DrawEntry* cur); // GOW2 0x17ea64
#define GOWC_SHADER_CAN_BATCH(f) f,
#else
#define GOWC_SHADER_CAN_BATCH(f)
#endif
void shader_free_parameters(Shader* self);                                                  // 0x20e704
// blend / depth / alpha for a material pass. blend_mode 1 FUNC_ADD, 2 FUNC_REVERSE_SUBTRACT, else
// ADD with dst ONE_MINUS_SRC_ALPHA. kind 4: depth off. subpass -1/0/1 select the depth/alpha combo.
void gcm_set_pass_state(u32 blend_mode, u32 kind, u32 unused, u32 depth_mask, u32 alpha_sel, u32 separate,
                        s32 subpass);   // 0x21ff14

void construct(CallbackShader* self);   // 0x2123b8
void destruct(CallbackShader* self);    // 0x212208
void destroy(CallbackShader* self);     // 0x2121c4

// slot 0x2c of the callback and font shaders: the value as given
u64 shader_value_passthrough(Shader* self, u32 data, u64 value);   // 0x211ec0 / 0x214420
void construct(BasicShader* self);      // 0x21254c
// BasicShader slots: set_constants (kind 1: the node's transform as g_Transforms[0], the mesh matrix,
// colour, texture), bind (pass count 1), begin_pass (technique from +0x78, shade mode, pass state), end_pass
void basic_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                                ConstWriter* w);                                     // 0x2131ec
void basic_shader_bind(Shader* self, u32 entry);                                     // 0x2131d0
void basic_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items);        // 0x2133b0
void basic_shader_end_pass(Shader* self, s32 pass, const DrawEntry* items);          // 0x213190
// GOWShader slots: set_constants (skin transforms and the mesh matrix), bind, begin_pass (GOWShader.fx)
void gow_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                              ConstWriter* w);                                       // 0x213758
void gow_shader_bind(Shader* self, u32 entry);                                       // 0x212514
void gow_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items);          // 0x213e90
// the GOWShader.fx technique of an option combination (b7 / b8 unused)
void gow_shader_use_combination(u32 b0, u32 b1, u32 b2, u32 b3, u32 b4, u32 b5, u32 b6, u32 b7, u32 b8,
                                u32 b9, u32 b10, u32 b11, u32 b12);                  // 0x212774
// the vertex attribute map (font.cpp)
void shader_set_vertex_map(Shader* s, u64 streams, u16 attributes);                  // 0x20e6ec
struct ShaderPath;
// the output state's current technique: the cached one of 'path' under a precomputed hash
void output_state_use_hash(void* state, ShaderPath* path, u32 hash, const char* error);   // 0x20e180
// the technique of 'path' built with 'defines' becomes the output state's current one (font.cpp)
void output_state_use(u8* state, ShaderPath* path, const char* defines);                  // 0x20e1b0
void shader_use_technique(Shader* s, ShaderPath* path, const char* defines);              // 0x20f780
struct GameModelInstance;
// once per instance (_14 set after): a new BasicShader in every material slot of every mesh of the model's grid
void game_model_instance_basic_shaders(GameModelInstance* inst);   // 0x21fc48
void construct(GOWShader* self);        // 0x2125cc
// GowViewShader (vtable 0x4d80b0): GOWShader's skinning with the view's projection; never constructed in GOW1
extern const ShaderVt g_gow_view_shader_vt;   // 0x4d80b0
void construct_gow_view_shader(Shader* self);   // 0x21263c / 0x212674
// the BasicShader parameter hashes {g_Transforms[0], g_Texture, g_MaterialColor}
void basic_shader_hashes_construct(be<u32>* out);   // 0x213574 / 0x2126ac
// The GOWShader destructor is inline at its callers: vtable back to 0x4d8078, then destruct(Shader*).
inline void destruct(GOWShader* self) {
    self->vt = &g_gow_shader_vt;
    destruct(static_cast<Shader*>(self));
}

}  // namespace gowc::render
