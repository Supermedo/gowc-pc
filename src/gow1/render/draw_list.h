// SuperMedo God of War Collection PC - decompiled GOW1: views and draw lists.
//
// A frame draws views: a view is a camera (3x4) and a projection (an explicit 4x4, or one built from the
// field of view). Its draw entries {sort key, render node} are copied into a draw list, sorted by key
// (stably: equal keys keep their order) and walked; each entry is drawn by a shader, either the caller's
// or the node's own material: shader slot 0x1c binds it for the entry, slot 0x28 draws the entry's node.
// The loading screen draws one view with one entry: the full-screen quad (draw_with_shader).
#pragma once
#include "gowc/types.h"
#include "gow1/render/gfx.h"

namespace gowc::render {

struct DrawContext;
struct RenderNode;
struct Shader;

// a draw entry (16 bytes)
struct DrawEntry {
    be<u64> key;              // 0x00 sort key (ORed with the node material's key)
    be<u32> _08;              // 0x08
    bep<RenderNode> node;     // 0x0c
};
static_assert(sizeof(DrawEntry) == 0x10);

constexpr u32 kDrawListEntries = 0x4000;
struct DrawList {
    DrawEntry entries[kDrawListEntries];   // 0x00000
    be<u32> count;                         // 0x40000
};
static_assert(sizeof(DrawList) == 0x40008);

// (SceneView: the renderer's view; view.h's View is the game's camera view)
struct SceneView;
struct SceneViewVt {
    void (*dtor)(SceneView* self);      // 0x00
    void (*destroy)(SceneView* self);   // 0x04
};
struct SceneView {
    bep<const SceneViewVt> vt;   // 0x00 0x4d7e18
    RenderTargets targets;       // 0x04 none, zmax 1, viewport mode 1
    be<f32> camera[12];          // 0x28 3x4, identity
    be<f32> projection[16];      // 0x58 4x4, identity
    be<f32> aspect;              // 0x98 1.33
    be<f32> fov;                 // 0x9c pi/4
    be<f32> znear, zfar;         // 0xa0 1, 10000
    u8 use_projection;           // 0xa8 1: 'projection' as it is; 0: one from fov/aspect/near/far (not set by the constructor)
    u8 _a9[3];
};
static_assert(sizeof(SceneView) == 0xac);

void scene_view_construct(SceneView* v);   // 0x1fff5c
inline void view_construct(SceneView* v) { scene_view_construct(v); }
void view_destruct(SceneView* v);    // 0x1ffe40

// draws a view's entries into 'list' (camera, projection, the sorted list)
void draw_view(DrawContext* c, SceneView* v, const DrawEntry* entries, s32 count, DrawList* list);   // 0x1fec84
// copies and sorts entries into list
void draw_list_build(DrawContext* c, const DrawEntry* entries, s32 count, DrawList* list);   // 0x1fe668
// draws entries [first, end) with 'shader' (null: each node's material); flags bit 2 runs the context's
// frame callbacks after
void draw_entries(DrawContext* c, DrawEntry* entries, s32 first, s32 end, u32 flags, Shader* shader);   // 0x1fd404

// the context's full-screen quad (built on first use)
void draw_context_make_quad(DrawContext* c);   // 0x1fedb4
// the full-screen quad drawn with 'shader'
void draw_with_shader(DrawContext* c, Shader* shader);   // 0x1ffa80

// (PC ultrawide) per-frame 16:9 scissor crop for centred Flash UI, 3D screen objects, and HUD/menu particles
void uw_crop_clear();
void uw_crop_set_pass_scissor(u16 x, u16 y, u16 w, u16 h);
void uw_crop_mark(u32 node_addr);
bool uw_crop_marked(u32 node_addr);
void uw_uncropped_inst_mark(u32 inst_addr);
bool uw_uncropped_inst_marked(u32 inst_addr);
void uw_crop_apply(bool crop);

}  // namespace gowc::render
