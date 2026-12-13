// SuperMedo God of War Collection PC - decompiled GOW1: class 15's model draw. For each part (model data) of a
// model object the view sees: the part's joint matrix into the camera's space, its sphere tested against the
// view (whole, or through the part's own sphere tree), then a draw record for the model (skinning matrices,
// lights, projection) and the part's meshes at the level of detail its depth picks.
#include "gow1/engine/model_obj.h"

#include <bit>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/camera.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/world_level.h"
#include "engine/engine/mesh_vif_read.h"
#include "gow1/engine/view_camera.h"
#include "gow1/engine/light.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/core/trig.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/material.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_instance.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::bep<gowc::render::View> g_006a0fe0;   // the view being drawn (server_class.cpp)
extern gowc::be<gowc::u32> g_006a0ff4;              // the view's packet (server_class.cpp)
extern gowc::be<gowc::u32> g_006a0ffc;              // 1: the view has none of the bits 0x800000aa
extern gowc::be<gowc::u32> g_006a0fd8;              // the render server's frame scratch ...
extern gowc::be<gowc::u32> g_006a0fdc;              // ... and the bytes of it used this frame
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level (level_sets.cpp)
extern gowc::be<gowc::u32> g_006d03ec;              // the "everything paused" flag (class table +0x41c)
extern gowc::be<gowc::u32> g_006d0a24;              // which stream-1 copy this frame writes
}

namespace gowc::render {
extern u8 g_renderer_state[0x134980];   // 0x563a78 (renderer_state.cpp)
extern DrawList& g_gs_draw_list;         // 0x6583c0 the opaque mesh sort list (gs_packet.cpp)
}

namespace gowc::engine {

namespace {

be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

// (inlined) a node's world matrix
const Mat4* node_world(WorldNode* n) {
    if (s16(n->joint) == kJointNone) return &n->local;
    if (u64(n->stamp) != u64(g_xform_stamp)) node_update_world(n, g_xform_stamp);
    return &n->world;
}

// fctiwz: to an integer toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}

struct Vec3f {
    f32 x, y, z;
};
// a point through a matrix's rows 0..2 and translation
Vec3f xform(const Mat4& m, f32 x, f32 y, f32 z) {
    auto M = [&](u32 i) { return f32(m.m[i]); };
    return {std::fmaf(z, M(8), std::fmaf(x, M(0), y * M(4))) + M(12),
            std::fmaf(z, M(9), std::fmaf(x, M(1), y * M(5))) + M(13),
            std::fmaf(z, M(10), std::fmaf(x, M(2), y * M(6))) + M(14)};
}

// (inlined) an animation player listed for the late update when its model is drawn
void anim_late(Obj* anim) {
    if (anim && (u32(word(anim, 0x34)) & 2) && (u16(anim->state) & 4)) class3_late_push(anim);
}

Model* model_of(ModelObj* o) { return o->owner.get()->model.get(); }

// A group of a part: u16 entries, u16 levels, the levels' offsets (from the group), then per entry its joint.
// A level starts with the depth it is used to.
u8* part_group(u8* part, u32 k) { return part + u32(word(part, 0x50 + 4 * k)); }
u32 group_entries(const u8* g) { return *reinterpret_cast<const be<u16>*>(g); }
u32 group_levels(const u8* g) { return *reinterpret_cast<const be<u16>*>(g + 2); }
u8* group_level(u8* g, u32 l) { return g + u32(word(g, 4 + 4 * l)); }
u32 group_joint(u8* g, u32 j) { return word(g, 4 + 4 * group_levels(g) + 4 * j); }

struct Lod {
    f32 alpha;
    u32 level;
    u8* data;
};

// (inlined in 0x193da4 and 0x19413c) the level of detail of a group: the object's fixed one, the last one
// (a single level, or the view without the depth levels), or the first one nearer than the depth; with depth
// levels the alpha fades over the description's near / far fade depths (+0x70 / +0x74)
Lod pick_lod(ModelObj* o, u8* g) {
    const u32 levels = group_levels(g);
    const s32 fixed = o->lod;
    Lod r{1.0f, 0, nullptr};
    if (fixed >= 0) {
        r.level = u32(fixed > s32(levels) - 1 ? s32(levels) - 1 : fixed);
        r.data = group_level(g, r.level);
        return r;
    }
    if (levels == 1 || u32(g_006a0ffc) == 0) {
        r.level = levels - 1;
        r.data = group_level(g, r.level);
        return r;
    }
    const f32 depth = g_model_pass.depth;
    if (s32(levels) > 0) {
        for (u32 l = 0; l < levels; ++l) {
            r.level = l;
            r.data = group_level(g, l);
            if (*reinterpret_cast<const be<f32>*>(r.data) < depth) break;
        }
    }
    const u8* def = reinterpret_cast<const u8*>(o->def.get());
    const f32 fnear = *reinterpret_cast<const be<f32>*>(def + 0x70);
    const f32 ffar = *reinterpret_cast<const be<f32>*>(def + 0x74);
    f32 a = ((g_model_pass.depth - ffar) * -16.0f) / ffar;
    if (!(a > 0.0f)) a = 0.0f;
    else if (!(a < 1.0f)) a = 1.0f;
    if (fnear < 0.0f) {
        f32 b = ((fnear - g_model_pass.depth) * -16.0f) / fnear;
        if (!(b > 0.0f)) b = 0.0f;
        else if (!(b < 1.0f)) b = 1.0f;
        if (!(a < b)) a = b;
    }
    r.alpha = a;
    return r;
}

// an item of the render server's mesh sort lists: the sort key, the draw slot and the stream node
struct SortItem {
    be<u64> key;                      // 0x00
    bep<render::ModelDrawSlot> slot;  // 0x08
    bep<render::RenderNode> node;     // 0x0c
};
GOWC_SIZE(SortItem, 0x10);

}  // namespace

// @gow1 0018db10  (returns the copy) the render-node handle of a mesh cell of the object's draw state; the
// grid index from the description's model instance (dims[1], dims[2], per cell)
u32 mesh_handle(ModelObj* o, s32 part, s32 group, s32 level, s32 entry) {
    const auto* inst = reinterpret_cast<const render::GameModelInstance*>(
        ptr<u8>(u32(word(const_cast<ObjDef*>(o->def.get()), 0xa0))));
    const u32 d1 = inst->dims[1], d2 = inst->dims[2], per = inst->per_cell;
    const u32 idx = d2 * per * u32(part) + per * u32(group) + per * (d2 * d1) * u32(entry) + u32(level);
    auto* st = reinterpret_cast<render::ModelDrawState*>(o->draw_state.get());
    return st->handles[idx];   // (copied out with memmove)
}

namespace {

// @gow1 0018d8a0  a draw slot of the object's draw state
render::ModelDrawSlot* draw_slot(ModelObj* o, s32 n) {
    auto* st = reinterpret_cast<render::ModelDrawState*>(o->draw_state.get());
    return st->slots.first.get() + n;
}

// ---- part 1's meshes read back from their PS2-era VIF packets: vif_entry_vertices (src/engine/engine/mesh_vif_read.cpp)

// @gow1 001d91d8  part `part`'s mesh entries at a level of detail turned into the mesh node's vertex list
// (when the object has no _120 and the mesh asks for it, +0x40): stride 0x1c, the format's vertex count; each
// entry with its material's target count (+0x40) of target bytes (after the entry offsets, 4 per entry)
void part_mesh_vertices(ModelObj* o, u32 part, u32 group, u32 level, u32 entry, u8* mesh) {
    auto* node = reinterpret_cast<render::MeshNode*>(mesh);
    if (u32(o->_120) != 0) return;
    render::Mesh* m = node->mesh.get();
    if (m->_40 == 0) return;
    u8* base = ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[part]));
    u8* lod = group_level(part_group(base, group), level);
    u32 out = addr_of(render::vertex_buffer_alloc(reinterpret_cast<render::VertexBuffer*>(&node->skin), 0x1c,
                                                  s32(u32(m->format->vertex_count))));
    const s32 n = s32(u32(word(lod, 4)));
    if (n <= 0) return;
    u32 sel[21];
    for (s32 i = 0; i < n; ++i) {
        u8* e = lod + u32(word(lod, 0xc + 4 * u32(i)));
        const HeapArray* mats = o->class8.get();
        const u8* mat = ptr<u8>(u32(reinterpret_cast<const be<u32>*>(mats->data.get())[*reinterpret_cast<const be<u16>*>(e + 8)]));
        const s32 targets = s16(*reinterpret_cast<const be<u16>*>(mat + 0x40));
        for (s32 j = 0; j < targets; ++j) sel[j] = lod[0xc + u32(word(lod, 4)) * 4 + 4 * u32(i) + u32(j)];
        vif_entry_vertices(e, entry, sel, u32(targets), &out);
    }
}

// @gow1 0019008c  a mesh of a part drawn: the mesh node gets the alpha, the record's lights and projection
// (part 1 its own pass first); then each stream node of the level of detail's meshes gets the frame and its
// skinning matrices for this pass and goes into a sort list (blended: the material's first layer has bits
// 0x1400000000000000) under a key of the slot's kind / layer bits, the mesh's flags and the pass bits
void mesh_draw(f32 alpha, u8* lod, ModelObj* o, u32 part, u32 group, u32 level, u32 entry) {
    if (u32(word(lod, 4)) == 0) return;
    const u32 h = mesh_handle(o, s32(part), s32(group), s32(level), s32(entry));
    render::RenderNode* node = render::draw_context_node(render::g_draw_context.get(), h);
    if (!node) return;
    const u32 pass = g_006a0ffc;
    u8* mesh = ptr<u8>(u32(node->_10));
    u64 bits = (u64(pass) << 63) | 0x84000;
    if (alpha < 1.0f) bits |= 0x0010000040000000ull;
    *reinterpret_cast<be<f32>*>(mesh + 0xd4) = alpha;
    ModelDrawRec* rec = g_model_pass.rec.get();
    if (const u32 lights = rec->lights) {
        u8* L = ptr<u8>(lights);
        auto F = [&](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(L + off); };
        auto D = [&](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(mesh + off); };
        D(0x8c) = f32(F(0x00));
        D(0x90) = f32(F(0x10));
        D(0x94) = f32(F(0x20));
        D(0x98) = f32(F(0x04));
        D(0x9c) = f32(F(0x14));
        D(0xa0) = f32(F(0x24));
        std::memcpy(mesh + 0xa4, L + 0x30, 0x10);
        std::memcpy(mesh + 0xb4, L + 0x40, 0x10);
        std::memcpy(mesh + 0xc4, L + 0x50, 0x10);
    }
    std::memcpy(mesh + 0x4c, &rec->projection, 0x40);
    if (part == 1) part_mesh_vertices(o, 1, group, level, entry, mesh);
    const u32 joints_at = 4 * pass + 0x18, frame_at = 4 * pass + 0x20;
    for (u32 off = 0;; off += 4) {
        u8* n = reinterpret_cast<u8*>(node);
        const HeapArray* mats = o->class8.get();
        u8* e = lod + u32(word(lod, 0xc + off));
        const u32 eflags = word(e, 0x10), ew = word(e, 0x14);
        const u16 kind = *reinterpret_cast<const be<u16>*>(e + 2);
        u8* mat = ptr<u8>(u32(reinterpret_cast<const be<u32>*>(mats->data.get())[*reinterpret_cast<const be<u16>*>(e + 8)]));
        word(n, frame_at) = u32(render::g_gfx->frame);
        rec = g_model_pass.rec.get();
        if (eflags & 0x40) {
            word(n, joints_at) = addr_of(rec->blended.get());
        } else {
            u32 j = addr_of(rec->joints.get());
            if (kind == 0x1d) j += 0x40;
            word(n, joints_at) = j;
        }
        u64 b = (u64(*reinterpret_cast<const be<u16>*>(mat + 0x3c)) << 37) | bits;
        const u64 layer_bits = *reinterpret_cast<const be<u64>*>(ptr<u8>(u32(word(mat, 0x64))));
        // the render server's two sort lists: the blended ones (R+0x348b0, 0x598328) and the opaque ones
        render::DrawList& list = (layer_bits & 0x1400000000000000ull)
                                     ? *reinterpret_cast<render::DrawList*>(render::g_renderer_state + 0x348b0)
                                     : render::g_gs_draw_list;
        const u32 c = u32(list.count) + 1;
        list.count = c;
        auto* it = reinterpret_cast<SortItem*>(&list.entries[c - 1]);
        const auto* stream = ptr<u8>(u32(word(n, 0x14)));
        render::ModelDrawSlot* slot = draw_slot(o, s16(*reinterpret_cast<const be<u16>*>(stream + 0x18)));
        it->node = node;
        it->slot = slot;
        if (s32(u32(slot->_08)) > 1) {
            b |= 0x40000;
        } else if (const u32 t = slot->layers[0]._04) {
            b |= u64((u32(word(ptr<u8>(t), 0x10)) >> 31) & 1) << 36;
        }
        u64 key = (u64(u32(slot->kind) & 7) << 60) | (u64(u32(slot->_04) & 0xf) << 55) |
                  (u64(slot->_12c & 1) << 59) | (u64(eflags & 0x1ff) << 28) | (u64(ew & 0x1ff) << 20) | b;
        if (kind == 0xe) key |= 1ull << 53;
        it->key = key;
        node = node->next.get();
        if (!node) return;
    }
}


void part_setup(ModelObj* o, u8* part);   // 0x193224

// @gow1 001905e0  the model's materials made into its draw state's slots (one per class 8 material): per
// layer the colours (layer_params_make with the object's tint, from the frame arena), the mask bits it draws
// with, the blend mode, the texture transform (scroll +0x48/+0x4c in 1/4096, rotation +0x28, scale
// +0x2c/+0x30 about the centre), and the state bits
void model_obj_materials(ModelObj* o) {
    f32 depth = 0.0f;
    if (u8* t = ptr<u8>(u32(o->_108)); t && s32(u32(word(t, 0x20))) >= 0) depth = std::bit_cast<f32>(u32(o->_11c));
    const u64 c8 = o->bits_c8;
    const u64 c0 = o->bits_c0;
    u32 light_bits = 0;
    if (const u32 lights = g_model_pass.rec->lights) light_bits = word(ptr<u8>(lights), 0x60);
    HeapArray* mats = o->class8.get();
    if (u32(mats->count) == 0) return;
    const u32 bit_1000 = u32(c0) & 0x1000;
    for (u32 m = 0; m < u32(o->class8->count); ++m) {
        auto* mat = ptr<render::Material>(u32(reinterpret_cast<be<u32>*>(o->class8->data.get())[m]));
        const u32 special = mat->special;
        u32 blended = 0;
        if (f32(o->color[3]) != 1.0f || (u64(o->bits_c0) & 0x80000)) blended = 0x8000;
        u32 slot_04 = 0;
        if ((blended | u16(mat->flags)) & 0x8000) slot_04 = u16(mat->_3e);
        render::ModelDrawLayer layers[3];
        for (render::ModelDrawLayer& l : layers) {
            for (u32 i = 0; i < 12; ++i) l._08[i] = std::bit_cast<u32>(0.0f);
            l._04 = 0;
            l._38 = 0;
            l.axis_x[2] = 0.0f;
            l.axis_x[0] = 1.0f;
            l.axis_x[1] = 0.0f;
            l.axis_y[2] = 0.0f;
            l.axis_y[0] = 0.0f;
            l.axis_y[1] = 1.0f;
            l._5d = 1;
            l._54 = -1;
            l._58 = std::bit_cast<u32>(0.0f);
            l._5c = 0;
        }
        u32 any_40 = 0;
        for (s32 li = 0; li < s32(s16(mat->layer_count)); ++li) {
            render::ModelDrawLayer& out = layers[li];
            const f32 tint[4] = {o->color[0], o->color[1], o->color[2], o->color[3]};
            render::MaterialLayer* layer = mat->layers[li].get();
            u64 bits = c0 | (c8 & u64(layer->flags));
            const u64 bits2 = c8 & u64(layer->flags2);
            if (const u32 tex = layer->texture) {
                out._04 = word(ptr<u8>(tex), 0x70);
                bits |= bits2 & u64(*reinterpret_cast<be<u64>*>(ptr<u8>(tex) + 0x20));
                out._58 = std::bit_cast<u32>(depth);
                out._00 = u32(bits) & 0x500000;
            } else {
                out._04 = 0;
            }
            mem::Arena* arena = render::g_video.arena.get();
            auto* p = reinterpret_cast<render::LayerParams*>(arena->hi.get() - 0x40);
            arena->hi = reinterpret_cast<u8*>(p);
            p->flags = 0;
            render::layer_params_make(mat, p, layer, bits, bits2, tint);
            const u8 alpha_byte = u8(fctiwz(f32(p->alpha) * 128.0f));
            if (alpha_byte != 0x80 || (bits & 0x60000)) bits |= 0x80000;
            out._5d = ((bits >> 19) ^ 1) & 1;
            const auto* pw = reinterpret_cast<const be<u32>*>(p);
            for (u32 i = 0; i < 4; ++i) out._08[i] = pw[i];
            for (u32 i = 0; i < 4; ++i)
                out._08[4 + i] = std::bit_cast<u32>(f32(p->_10[i]) * 0.0078125f);
            for (u32 i = 0; i < 4; ++i) out._08[8 + i] = pw[8 + i];
            switch (u32(bits) & 0xff000000u) {
            case 0x42000000u: out._38 = 2; break;
            case 0x44000000u: out._38 = 0; break;
            case 0x48000000u: out._38 = 1; break;
            case 0x01000000u: out._38 = 3; break;
            default: break;
            }
            const u32 lf = layer->_54;
            f32 su = 0.0f, sv = 0.0f;
            if (lf & 1) {
                su = f32(s32(u32(layer->_48))) * 0.000244140625f;
                sv = f32(s32(u32(layer->_4c))) * 0.000244140625f;
            }
            const f32 ku = layer->_2c, kv = layer->_30;
            if (lf & 2) {
                const f32 a = std::bit_cast<f32>(u32(layer->_28));
                const f32 s1 = math::sin_cos(a, 1);
                const f32 s0 = math::sin_cos(a, 0);
                out.axis_y[1] = s1 * kv;
                out.axis_x[0] = s1 * ku;
                out.axis_y[0] = s0 * ku;
                out.axis_x[1] = kv * -s0;
                const f32 tu = std::fmaf(s1, ku * -0.5f, s0 * (kv * 0.5f));
                const f32 tv = std::fmaf(s0, ku * -0.5f, s1 * (kv * -0.5f));
                out.axis_x[2] = (su + tu) + 0.5f;
                out.axis_y[2] = (sv + tv) + 0.5f;
            } else if (lf & 0xc) {
                out.axis_x[0] = ku;
                out.axis_y[1] = kv;
                out.axis_x[1] = 0.0f;
                out.axis_y[0] = 0.0f;
                out.axis_x[2] = std::fmaf(ku, -0.5f, su + 0.5f);
                out.axis_y[2] = std::fmaf(kv, -0.5f, sv + 0.5f);
            } else {
                out.axis_x[1] = 0.0f;
                out.axis_x[0] = 1.0f;
                out.axis_y[1] = 1.0f;
                out.axis_y[0] = 0.0f;
                out.axis_x[2] = su;
                out.axis_y[2] = sv;
            }
            const u32 field = u32(bits >> 32) & 0x1f;
            const s32 lg = 31 - s32(std::countl_zero(field));
            out._54 = lg < 0 ? 0 : lg;
            u32 st = light_bits | u32(p->flags);
            if (bit_1000) st |= 4;
            if (bits & 2) st |= 2;
            out._5c = u8(st);
            any_40 = (any_40 & 0xff) | u32((bits >> 40) & 1);
        }
        auto* ds = reinterpret_cast<render::ModelDrawState*>(o->draw_state.get());
        render::ModelDrawSlot* slot = ds->slots.first.get() + m;
        slot->_12d = special != 0;
        render::model_draw_slot_set(slot, layers, s16(mat->layer_count), slot_04 & 0xffff, u8(any_40 & 1));
    }
}

// @gow1 0018f5c4  a material's animation player (+0x44) runs late when it plays
void material_anim_late(Obj* mat) {
    Obj* anim = ptr<Obj>(u32(word(mat, 0x44)));
    if (!anim || !(u16(anim->state) & 4)) return;
    class3_late_push(anim);
}

// @gow1 00193224  the model's draw record (0x54 bytes of the frame scratch): the model matrix in the camera's
// space (or the object's own world matrix), the visible joints reset to the root, the skinning matrices from
// the frame arena (a single joint: the model matrix and the camera's rows scaled by it; else skinned, blended
// for parts flagged 0x10 nearer than the fade depth), the lights, and the projection
void part_setup(ModelObj* o, u8* part) {
    Camera* cam = view_camera(g_006a0fe0.get());
    const Mat4 cview = *camera_view(cam);
    const u64 bits = o->bits_c0;
    Mat4 mv;
    if (!(bits & kModelMaskWorld)) {
        Mat4 t;
        render::mat4_mul(&t, node_world(o), &cview);
        mv = t;
        if (bits & (kModelMaskAtCamera | kModelMaskScaleOnly | kModelMaskBillboard)) {
            model_matrix_fix(&mv, bits);
            if (bits & kModelMaskAtCamera) {
                mv.m[15] = 1.0f;
                mv.m[14] = 0.0f;
                mv.m[12] = 0.0f;
                mv.m[13] = 0.0f;
            }
        }
    } else {
        mv = *node_world(o);
    }

    const u32 used = g_006a0fdc;
    g_006a0fdc = used + sizeof(ModelDrawRec);
    auto* rec = ptr<ModelDrawRec>(used + u32(g_006a0fd8));
    rec->packet = &g_006a0ff4;
    rec->obj = o;
    Model* model = model_of(o);
    const u32 words = model->num_visible_words;
    const u32 joints = model->num_joints;
    for (u32 i = 0; i < words; ++i) model->joint_visible[i] = 0;
    const u32 root = model->root_joint;
    model->joint_visible[root >> 5] = u32(model->joint_visible[root >> 5]) | (1u << (root & 31));
    anim_late(model->anim.get());
    mem::Arena* arena = render::g_video.arena.get();
    auto* top = reinterpret_cast<Mat4*>(arena->hi.get()) - (joints + 2);
    arena->hi = reinterpret_cast<u8*>(top);
    Mat4* mats = top + 1;
    rec->joints = mats;

    if (joints <= 1) {
        mats[0] = mv;
        if (!(bits & kModelMaskAtCamera)) {
            // the camera's rows scaled by the model's scale, its translation as is
            auto M = [&](u32 i) { return f32(mv.m[i]); };
            const f32 s = std::sqrt(std::fmaf(M(2), M(2), std::fmaf(M(0), M(0), M(1) * M(1))));
            for (u32 i = 0; i < 12; ++i) mats[1].m[i] = s * f32(cview.m[i]);
            for (u32 i = 12; i < 16; ++i) mats[1].m[i] = cview.m[i];
        } else {
            mats[1] = mv;
        }
    } else {
        if (u32(g_model_pass._00) == 0) {
            // the scratch moves on by the joints, back to its start when 16 KB would be passed
            u8* base = static_cast<u8*>(mem::g_mem.scratch.get());
            const u32 next = addr_of(g_model_pass.scratch.get()) + 0x10 + joints * 0x40;
            g_model_pass.scratch = addr_of(base) + 0x3fef > next ? ptr<u8>(next) : base;
        }
        if ((u32(o->flags) & 0x10) && !(f32(o->fade_depth) >= f32(g_model_pass.depth))) {
            const u32 nblend = word(part, 0x2c);
            auto* btop = reinterpret_cast<Mat4*>(arena->hi.get()) - (joints + 2 + nblend);
            arena->hi = reinterpret_cast<u8*>(btop);
            Mat4* blend = btop + 1;
            rec->blended = blend;
            if (!model->joint_flags) model_draw_joints_blend(g_model_pass.depth, model, rec->joints.get(), blend, &mv);
            else model_draw_joints_blend_flagged(g_model_pass.depth, model, rec->joints.get(), blend, &mv);
            // the blended matrices: each a weighted sum of the listed ones ({count, (matrix, weight) x count})
            const u32 first = word(part, 0x28);
            const u8* list = part + 0x50 + ((u32(word(part, 0x18)) + 1) * 5 + u32(word(part, 8))) * 4 - 0x14;
            u32 at = 0;
            for (u32 k = 0; k < nblend; ++k) {
                const u32 n = *reinterpret_cast<const be<u32>*>(list + 4 * at);
                const u32 pairs = at + 1;
                ++at;
                Mat4& out = blend[k + first];
                for (u32 i = 0; i < 16; ++i) out.m[i] = 0.0f;
                if (!n) continue;
                for (u32 p = 0; p < n; ++p) {
                    const auto* e = reinterpret_cast<const be<u32>*>(list + 4 * (pairs + 2 * p));
                    const Mat4& src = blend[u32(e[0])];
                    const f32 w = std::bit_cast<f32>(u32(e[1]));
                    for (u32 i = 0; i < 16; ++i) out.m[i] = std::fmaf(w, f32(src.m[i]), f32(out.m[i]));
                }
                at += 2 * n;
            }
        } else {
            rec->blended = nullptr;
            if (!model->joint_flags) model_draw_joints(g_model_pass.depth, model, rec->joints.get(), &mv);
            else model_draw_joints_flagged(g_model_pass.depth, model, rec->joints.get(), &mv);
        }
    }

    u32 lights = 0;
    if (bits & 0x810) {
        Vec4 s;
        s.x = g_model_pass.sphere[0];
        s.y = g_model_pass.sphere[1];
        s.z = g_model_pass.sphere[2];
        s.w = g_model_pass.sphere[3];
        lights = addr_of(lights_on_sphere(static_cast<LightsLevel*>(g_006a0fc8.get()), &o->light_dir, s,
                                            u32(bits) & 8));
        if (!(bits & 0x800)) lights = 0;
    }
    rec->lights = lights;
    o->bits_c0 = u64(o->bits_c0) & ~kModelMaskFresh;
    o->bits_c8 = u64(o->bits_c8) & ~kModelMaskFresh;
    g_model_pass.rec = rec;
    render::gs_draw_projection(ptr<u8>(u32(*rec->packet.get())), 0, &rec->projection);
    // PC ultrawide: horizontally stretch R_Shell's animated title/menu fire backdrop ("gofireplane")
    // across the full ultrawide viewport by restoring its 16:9 horizontal projection scale (keeping
    // its depth behind Kratos and its fade-out behaviour intact).
    const f32 dev_aspect = render::gfx_aspect(render::g_gfx.get());
    if (rsx::is_ultrawide(dev_aspect)) {
        const Instance* in = o ? o->owner.get() : nullptr;
        if (in && in->def && obj_type(u32(in->def->id)) == 2) {
            const char* name = reinterpret_cast<const char*>(in->def.get()) + 0xc;
            if ((name[0] == 'g' || name[0] == 'G') && (name[2] == 'f' || name[2] == 'F') &&
                sdk::stricmp(name, "gofireplane") == 0) {
                rec->projection.m[0] = f32(rec->projection.m[0]) * (dev_aspect / rsx::kAspect16x9);
            }
        }
    }
}

// @gow1 00193da4  a part drawn whole: the draw record, the materials for the model's first part, then every
// visible entry of every group at its level of detail. (The PS3 also passes the radius, the part matrix and
// the clip result through; nothing reads them.)
void part_draw(ModelObj* o, u32 i, u8* part) {
    ModelDrawRec* before = g_model_pass.rec.get();
    const u32 groups = word(part, 8);
    Model* model = model_of(o);
    const u32 frames = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o->owner->def.get()) + 0x5e);
    part_setup(o, part);
    if (!before) model_obj_materials(o);
    for (u32 k = 0; k < groups; ++k) {
        u8* g = part_group(part, k);
        const u32 n = group_entries(g);
        if (!n) continue;
        const u32 base = frames * n;
        for (u32 j = 0; j < n; ++j) {
            if (!model_joint_is_visible(model, group_joint(g, j))) continue;
            const Lod l = pick_lod(o, g);
            mesh_draw(l.alpha, l.data, o, i, k, l.level, base + j);
        }
    }
}

// @gow1 0019413c  a part drawn through its sphere tree (from node `node`, testing the view's planes in
// `planes`; the bits of a node's planes it is inside are kept for its children): each leaf in view is a
// group's entry, drawn at its level of detail once the record and materials are made
void part_tree_draw(ObjClass*, ModelObj* o, u32 i, u8* part, const Mat4* mv, u32 node, u32 planes,
                    BoundSphere* tree) {
    render::View* view = g_006a0fe0.get();
    Model* model = model_of(o);
    const u32 frames = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o->owner->def.get()) + 0x5e);
    struct Item {
        u32 node, planes;
    } stack[32];
    u32 sp = 0;
    for (;;) {
        const BoundSphere& s = tree[node - 1];
        const Vec3f c = xform(*mv, s.x, s.y, s.z);
        const f32 r = f32(s.r) * f32(g_model_pass.scale);
        bool culled = false;
        if (planes) {
            const f32 nearp = view->near_plane, farp = view->far_plane;
            u32 in = 0;
            if (c.z - r >= nearp || c.z + r <= farp) {
                culled = true;
            } else {
                in = nearp > c.z + r ? 0x20 : 0;
                if (c.z - r > farp) in |= 0x10;
                const f32 xd = c.z * f32(view->planes[0].z), xs = c.x * f32(view->planes[0].x);
                if (std::fabs(xs) - r >= xd) {
                    culled = true;
                } else {
                    if (xs + xd > r) in |= 1;
                    if (xd - xs > r) in |= 2;
                    const f32 yd = c.z * f32(view->planes[1].z), ys = c.y * f32(view->planes[1].y);
                    if (std::fabs(ys) - r >= yd) {
                        culled = true;
                    } else {
                        if (ys + yd > r) in |= 8;
                        if (yd - ys > r) in |= 4;
                        planes &= in;
                    }
                }
            }
        }
        if (!culled) {
            if (s16(s.index) == -1) {
                stack[sp++] = {node * 2, planes};
                node = node * 2 + 1;
                continue;
            }
            if (sphere_in_view(c.x, c.y, c.z, r, view) != 0x80000000u) {
                if (!g_model_pass.rec) {
                    part_setup(o, part);
                    model_obj_materials(o);
                }
                const u32 k = u32(s32(s16(s.index)));
                const u32 j = u32(s32(s16(u16(s._2))));
                u8* g = part_group(part, k);
                if (model_joint_is_visible(model, group_joint(g, j))) {
                    const Lod l = pick_lod(o, g);
                    mesh_draw(l.alpha, l.data, o, i, k, l.level, j + frames * group_entries(g));
                }
            }
        }
        if (sp == 0) return;
        --sp;
        node = stack[sp].node;
        planes = stack[sp].planes;
    }
}

}  // namespace
// (material_anim_late for render/draw_passes_b.cpp, it being file-local here)
void material_anim_late_ext(Obj* mat) { material_anim_late(mat); }

// sphere_in_view (GOW1 0x1a21e8 / GOW2 0x298e44) moved to src/engine/engine/model_matrix.cpp

// mat4_orthonormalize 0x1cc4f0 moved to src/engine/engine/object.cpp (GOW2 shares it)

// model_matrix_fix (GOW1 0x192fb0 / GOW2 0x288f5c) moved to src/engine/engine/model_matrix.cpp

// PC feature (src/engine/engine/pc_button_icons.cpp): true when the part is a circle marker's, shown as
// the PC's circle icon instead
bool pc_marker_part(const void* owner, f32 x, f32 y, f32 z, f32 r, render::View* v);

// @gow1 001946f8  a model object drawn: with its root joint hidden only its animation player runs late; else
// each visible part (instance mesh bits +0xf8) gets its joint's matrix in the camera's space, its sphere in the
// world (g_model_pass), the model's depth, and is drawn whole (tested once against the view, or not at all
// when `inside`) or through its sphere tree
void model_obj_draw(ObjClass* c, ModelObj* o, u32 inside) {
    g_model_pass._28 = 0;
    g_model_pass.rec = nullptr;
    Model* model = model_of(o);
    if (model->joint_flags && u32(model->joint_flags.get()[u16(model->root_joint)]) == 0) {
        anim_late(model->anim.get());
        return;
    }
    render::View* view = g_006a0fe0.get();
    Camera* cam = view_camera(view);
    const u32 n = o->parts.count;
    for (u32 i = 0; i < n; ++i) {
        const u32 vis = word(o->owner.get(), 0xf8 + (i >> 5) * 4);
        if (!((1u << (i & 31)) & vis)) continue;
        u8* part = ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[i]));
        const s32 joint = s32(u32(word(part, 0x34)));
        Mat4 jw;
        if (u64(model->stamp) == u64(g_xform_stamp)) jw = model->world_joints.get()[joint];
        else model_joint_world(&jw, model, joint);
        auto J = [&](u32 k) { return f32(jw.m[k]); };
        g_model_pass.scale = std::sqrt(std::fmaf(J(2), J(2), std::fmaf(J(0), J(0), J(1) * J(1))));
        static const bool scale_log = std::getenv("GOWC_SCALELOG") != nullptr;   // port debug aid
        if (scale_log && f32(g_model_pass.scale) > 1e4f) {
            auto row0 = [](const Mat4& m) {
                return std::sqrt(f32(m.m[0]) * f32(m.m[0]) + f32(m.m[1]) * f32(m.m[1]) + f32(m.m[2]) * f32(m.m[2]));
            };
            std::fprintf(stderr, "scalelog: obj %08x def %08x model %08x part %u joint %d/%u scale %g stamp %d owner %08x "
                         "owner.local %g owner.joint %d\n", addr_of(o), addr_of(o->def.get()), addr_of(model), i, joint,
                         u32(u16(model->num_joints)), f32(g_model_pass.scale), u64(model->stamp) == u64(g_xform_stamp),
                         addr_of(model->owner.get()), row0(model->owner->local), s32(s16(model->owner->joint)));
            for (s32 j = joint; j > 0; j = s16(model->joints.get()[j].parent))
                std::fprintf(stderr, "scalelog:   joint %d local row0 %g t %g %g %g\n", j, row0(model->local_joints.get()[j]),
                             f32(model->local_joints.get()[j].m[12]), f32(model->local_joints.get()[j].m[13]),
                             f32(model->local_joints.get()[j].m[14]));
        }

        const u64 bits = o->bits_c0;
        Mat4 mv;
        if (!(bits & kModelMaskWorld)) {
            Mat4 t;
            render::mat4_mul(&t, &jw, camera_view(cam));
            mv = t;
            if (bits & (kModelMaskAtCamera | kModelMaskScaleOnly | kModelMaskBillboard)) {
                model_matrix_fix(&mv, bits);
                if (bits & kModelMaskAtCamera) {
                    mv.m[15] = 1.0f;
                    mv.m[14] = 0.0f;
                    mv.m[12] = 0.0f;
                    mv.m[13] = 0.0f;
                }
            }
        } else {
            mv = *node_world(o);
        }
        if (s16(o->lod) >= 0) g_model_pass.depth = 0.0f;
        else g_model_pass.depth = f32(mv.m[14]) * camera_focal_scale(cam);
        if (!(f32(o->max_depth) >= f32(g_model_pass.depth))) o->max_depth = f32(g_model_pass.depth);

        const bool own_tree = u32(word(part, 0x20)) & 0x10;
        auto* sph = own_tree ? reinterpret_cast<BoundSphere*>(part + (u32(word(part, 8)) + 5) * 4 + 0x3c)
                             : &o->spheres[i];
        const Vec3f w = xform(jw, sph->x, sph->y, sph->z);
        g_model_pass.sphere[0] = w.x;
        g_model_pass.sphere[1] = w.y;
        g_model_pass.sphere[2] = w.z;
        g_model_pass.sphere[3] = f32(sph->r) * f32(g_model_pass.scale);
        if (pc_marker_part(o->owner.get(), w.x, w.y, w.z, f32(sph->r) * f32(g_model_pass.scale), view)) continue;   // PC feature
        const bool animates = (u32(word(part, 0x20)) & 2) || u32(word(const_cast<ObjDef*>(o->def.get()), 0x78));
        g_model_pass.stream = animates && u32(g_006d03ec) == 0 ? u32(g_006d0a24) : 0u;
        HeapArray* mats = o->class8.get();
        for (u32 k = 0; k < u32(mats->count); ++k)
            material_anim_late(ptr<Obj>(u32(reinterpret_cast<be<u32>*>(mats->data.get())[k])));

        const bool always = (u64(o->bits_c0) >> 4) & 1;
        const u32 trees = word(ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[i])), 8);
        if (always || !own_tree || trees <= 1) {
            const Vec3f v = xform(mv, sph->x, sph->y, sph->z);
            const f32 r = f32(sph->r) * f32(g_model_pass.scale);
            const u32 res = sphere_in_view(v.x, v.y, v.z, r, view);
            if (res != 0x80000000u || always) part_draw(o, i, part);
        } else if (inside) {
            part_draw(o, i, part);
        } else {
            part_tree_draw(c, o, i, part, &mv, 1, 0x3f, sph);
        }
    }
}

}  // namespace gowc::engine
