// SuperMedo God of War Collection PC - decompiled GOW2: class 0xf's model draw (GOW1 src/gow1/engine/model_draw.cpp
// and engine/lights.cpp lights_on_sphere). The flow is GOW1's: each visible part of a model object gets its joint's
// matrix in the camera's space and its sphere in the world (g_model_pass), is tested against the view (whole, or
// through the part's sphere tree), then a draw record (skinning matrices, lights, projection) is made once per model
// and the part's meshes are drawn at the level of detail its depth picks. GOW2's differences:
//  - the camera's view matrix is made inline with the shadow camera switch (0x7f0790), as in c0f_server_update_all2;
//  - the parts keep their groups at +0x18 (GOW1 +0x50), their joint as a u16 at +0x14, flags u16 +0xc, group count
//    u16 +8; the description's fade depths at +0x80 / +0x84 and its "animates" word at +0x88; the instance
//    description's frame count at +0x66; the per-part spheres at the object's +0x128;
//  - a single-joint model's second matrix keeps the model's rows and puts the object's pivot (description +8) in the
//    camera's space as its translation;
//  - animation players are pushed for the late update only when their +0x28 bit 1 is set (and, for materials, the
//    pause flag lets only materials with +0x41 bit 1 through);
//  - the lights: a flag-0x400 light fills the block's slot 0 (light flag 0x10) or 1, the other lights only weigh the
//    dominant direction; lights with flag 0x40 are skipped on request.
#include <bit>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/camera.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/light.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/sphere_table.h"
#include "gow1/engine/world_level.h"
#include "gow1/core/trig.h"
#include "gow1/render/material.h"
#include "gow1/render/model_instance.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_file.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "engine/mem/heap.h"
#include "engine/engine/mesh_vif_read.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f2e4c;   // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f2e50;   // 1: the view has none of the bits 0x800000aa (GOW1 0x6a0ffc)
extern gowc::be<gowc::u32> g_007f2e60;   // the render server's frame scratch (GOW1 0x6a0fd8) ...
extern gowc::be<gowc::u32> g_007f2e64;   // ... and the bytes of it used this frame (GOW1 0x6a0fdc)
extern gowc::be<gowc::u32> g_007f0790;   // the shadow camera switch (shadow_volume.cpp)
extern gowc::be<gowc::u32> g_008223e4;   // the "everything paused" flag (GOW1 0x6d03ec)
extern gowc::be<gowc::u32> g_008226d0;   // which stream-1 copy this frame writes (GOW1 0x6d0a24)
}

namespace gowc::render {
void shadow_camera(engine::Mat4* M);   // src/gow2/render/shadow_volume.cpp
extern u8 g_renderer_state[];
}   // src/gow2/render/shadow_volume.cpp

namespace gowc::engine {

void* lights_default_level();   // class 6's default level (0x7f2e38; src/engine/engine/gow2_bridge.cpp)

namespace {

inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding
template <class T> T& at(const void* p, u32 off) { return *reinterpret_cast<T*>(const_cast<u8*>(static_cast<const u8*>(p)) + off); }

render::View* view2() { return ptr<render::View>(u32(g_007f2e4c)); }

// the view's first camera (null with none: the PS3 reads through it)
Camera* view_camera2() {
    u8* view = ptr<u8>(u32(g_007f2e4c));
    auto* head = reinterpret_cast<render::ViewLink*>(view + 0x360);
    render::ViewLink* first = head->next.get();
    return first != head ? first->camera.get() : nullptr;
}

const Mat4* node_world2(WorldNode* n) {
    if (s16(n->joint) == kJointNone) return &n->local;
    if (u64(n->stamp) != u64(g_xform_stamp)) node_update_world(n, g_xform_stamp);
    return &n->world;
}

// (inlined) the camera's view matrix: the inverse of its world matrix (through the shadow camera when the switch is
// on), made again when the camera moved since
const Mat4* camera_view2(Camera* cam) {
    const Mat4* world = node_world2(cam);
    if (u64(cam->_f0) < u64(cam->stamp)) {
        Mat4 m = *world;
        if (u32(g_007f0790) != 0) render::shadow_camera(&m);
        cam->_f0 = u64(cam->stamp);
        Mat4 inv;
        render::mat4_inverse_rigid(&inv, &m);
        cam->projection = inv;
        cam->dirty = u32(cam->dirty) | 1;
    }
    return &cam->projection;
}

struct Vec3f {
    f32 x, y, z;
};
// a point through a matrix's rows 0..2 and translation
Vec3f xform(const Mat4& m, f32 x, f32 y, f32 z) {
    auto M = [&](u32 i) { return f32(m.m[i]); };
    return {fmadd(z, M(8), fmadd(x, M(0), y * M(4))) + M(12), fmadd(z, M(9), fmadd(x, M(1), y * M(5))) + M(13),
            fmadd(z, M(10), fmadd(x, M(2), y * M(6))) + M(14)};
}

// (inlined) an animation player listed for class 3's late update
void anim_late2(Obj* anim) {
    if (anim && (u16(at<be<u16>>(anim, 0x28)) & 2) && (u16(anim->state) & 4)) class3_late_push(anim);
}

Model* model_of(ModelObj* o) { return o->owner.get()->model.get(); }

// A group of a part: u16 entries, u16 levels, the levels' offsets (from the group), then per entry its joint
u8* part_group2(u8* part, u32 k) { return part + u32(at<be<u32>>(part, 0x18 + 4 * k)); }
u32 group_entries(const u8* g) { return *reinterpret_cast<const be<u16>*>(g); }
u32 group_levels(const u8* g) { return *reinterpret_cast<const be<u16>*>(g + 2); }
u8* group_level(u8* g, u32 l) { return g + u32(at<be<u32>>(g, 4 + 4 * l)); }
u32 group_joint(u8* g, u32 j) { return at<be<u32>>(g, 4 + 4 * group_levels(g) + 4 * j); }
u32 instance_frames(ModelObj* o) {
    return *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o->owner->def.get()) + 0x66);
}

struct Lod {
    f32 alpha;
    u32 level;
    u8* data;
};

// (inlined in 0x28a0a4 and 0x28a454; GOW1 pick_lod) the level of detail of a group: the object's fixed one, the last
// one (a single level, or the view without the depth levels), or the first one nearer than the depth; with depth
// levels the alpha fades over the description's near / far fade depths (+0x80 / +0x84)
Lod pick_lod2(ModelObj* o, u8* g) {
    const u32 levels = group_levels(g);
    const s32 fixed = s16(o->lod);
    Lod r{1.0f, 0, nullptr};
    if (fixed >= 0) {
        r.level = u32(s32(levels) - 1 < fixed ? s32(levels) - 1 : fixed);
        r.data = group_level(g, r.level);
        return r;
    }
    if (levels == 1 || u32(g_007f2e50) == 0) {
        r.level = levels - 1;
        r.data = group_level(g, r.level);
        return r;
    }
    const f32 depth = g_model_pass.depth;
    for (u32 l = 0; l < levels; ++l) {
        r.level = l;
        r.data = group_level(g, l);
        if (!(depth <= f32(*reinterpret_cast<const be<f32>*>(r.data)))) break;
    }
    const u8* def = reinterpret_cast<const u8*>(o->def.get());
    const f32 fnear = *reinterpret_cast<const be<f32>*>(def + 0x80);
    const f32 ffar = *reinterpret_cast<const be<f32>*>(def + 0x84);
    auto clamp01 = [](f32 v) {
        f32 c = 0.0f;
        if (0.0f < v) {
            c = v;
            if (1.0f <= v) c = 1.0f;
        }
        return c;
    };
    f32 a = clamp01(((f32(g_model_pass.depth) - ffar) * -16.0f) / ffar);
    if (fnear < 0.0f) {
        const f32 b = clamp01(((fnear - f32(g_model_pass.depth)) * -16.0f) / fnear);
        if (b <= a) a = b;
    }
    r.alpha = a;
    return r;
}

// GOW2's part sphere (a tree node or the part's own): BoundSphere's layout
BoundSphere* part_sphere2(ModelObj* o, u32 i, u8* part) {
    if (u16(at<be<u16>>(part, 0xc)) & 0x10)
        return reinterpret_cast<BoundSphere*>(part + (u32(u16(at<be<u16>>(part, 8))) + 5) * 4 + 4);
    return reinterpret_cast<BoundSphere*>(reinterpret_cast<u8*>(o) + 0x128 + i * 0x14);
}

// fctiwz: to an integer toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}

// @gow2 00181170  GOW1 model_draw_slot_set 0x21f778: GOW2's slot (0xd0 bytes) keeps two layers, the byte at +0xcc
void model_draw_slot_set2(u8* s, const render::ModelDrawLayer* layers, s32 n, u32 w04, u8 bcc) {
    at<be<u32>>(s, 8) = u32(n);
    for (s32 i = 0; i < n; ++i) std::memcpy(s + 0xc + 0x60 * u32(i), &layers[i], 0x5e);
    s[0xcc] = bcc;
    at<be<u32>>(s, 0) = u32(layers[0]._54);
    at<be<u32>>(s, 4) = w04;
}

}  // namespace

// @gow2 002867f4  GOW1 model_obj_materials 0x1905e0: the model's materials made into its draw state's slots (one per
// class 8 material, two layers at most): per layer the colours (layer_params_make with the object's tint, from the
// frame arena), the mask bits, the blend mode, the texture transform (scroll +0x34/+0x38 in 1/4096, rotation +0x28,
// scale +0x2c/+0x30 about the centre) and the state bits. GOW2's slot has two flags from the material (+0xcd: its
// +0x44 set, +0xce: its +0x48 set; GOW1 one, "special").
void model_obj_materials2(ModelObj* o) {
    f32 depth = 0.0f;
    if (u8* t = ptr<u8>(u32(o->_108)); t && s32(u32(at<be<u32>>(t, 0x20))) >= 0) depth = std::bit_cast<f32>(u32(o->_11c));
    const u64 c8 = o->bits_c8;
    const u64 c0 = o->bits_c0;
    u8 light_bits = 0;
    if (const u32 lights = g_model_pass.rec->lights) light_bits = u8(u32(at<be<u32>>(ptr<u8>(lights), 0x60)));
    HeapArray* mats = o->class8.get();
    if (u32(mats->count) == 0) return;
    for (u32 m = 0; m < u32(o->class8->count); ++m) {
        auto* mat = ptr<render::Material>(u32(reinterpret_cast<be<u32>*>(o->class8->data.get())[m]));
        const u32 flag_cd = mat->special, flag_ce = mat->_48;
        u32 blended = 0;
        if (f32(o->color[3]) != 1.0f || (u64(o->bits_c0) & 0x80000)) blended = 0x8000;
        u32 slot_04 = 0;
        if ((blended | (u16(mat->flags) & 0x8000)) != 0) slot_04 = u16(mat->_3e);
        render::ModelDrawLayer layers[2];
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
        u64 any_40 = 0;
        for (s32 li = 0; li < s32(mat->layer_count); ++li) {
            render::ModelDrawLayer& out = layers[li];
            const f32 tint[4] = {o->color[0], o->color[1], o->color[2], o->color[3]};
            render::MaterialLayer* layer = mat->layers[li].get();
            u64 bits = c0 | (c8 & u64(layer->flags));
            const u64 bits2 = c8 & u64(layer->flags2);
            if (const u32 tex = layer->texture) {
                out._04 = at<be<u32>>(ptr<u8>(tex), 0x70);
                bits |= bits2 & u64(at<be<u64>>(ptr<u8>(tex), 0x20));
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
            for (u32 i = 0; i < 4; ++i) out._08[4 + i] = std::bit_cast<u32>(f32(p->_10[i]) * 0.0078125f);
            for (u32 i = 0; i < 4; ++i) out._08[8 + i] = pw[8 + i];
            switch (u32(bits) & 0xff000000u) {
            case 0x42000000u: out._38 = 2; break;
            case 0x44000000u: out._38 = 0; break;
            case 0x48000000u: out._38 = 1; break;
            case 0x01000000u: out._38 = 3; break;
            default: break;
            }
            const u32 lf = layer->_54;   // (GOW2 +0x3c)
            f32 su = 0.0f, sv = 0.0f;
            if (lf & 1) {
                su = f32(s32(u32(layer->_34))) * 0.000244140625f;
                sv = f32(s32(u32(layer->_38))) * 0.000244140625f;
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
                const f32 tu = fmadd(s1, ku * -0.5f, s0 * (kv * 0.5f));
                const f32 tv = fmadd(s0, ku * -0.5f, s1 * (kv * -0.5f));
                out.axis_x[2] = (su + tu) + 0.5f;
                out.axis_y[2] = (sv + tv) + 0.5f;
            } else if (lf & 0xc) {
                out.axis_x[0] = ku;
                out.axis_y[1] = kv;
                out.axis_x[1] = 0.0f;
                out.axis_y[0] = 0.0f;
                out.axis_x[2] = fmadd(ku, -0.5f, su + 0.5f);
                out.axis_y[2] = fmadd(kv, -0.5f, sv + 0.5f);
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
            u8 st = u8(light_bits | u8(u32(p->flags)));
            if (c0 & 0x1000) st |= 4;
            if (bits & 2) st |= 2;
            out._5c = st;
            any_40 |= (bits >> 40) & 1;
        }
        auto* ds = reinterpret_cast<render::ModelDrawState*>(o->draw_state.get());
        u8* slot = reinterpret_cast<u8*>(ds->slots.first.get()) + m * 0xd0;
        slot[0xcd] = flag_cd != 0;
        slot[0xce] = flag_ce != 0;
        model_draw_slot_set2(slot, layers, s32(mat->layer_count), slot_04 & 0xffff, u8(any_40));
    }
}

// @gow2 00283124  GOW1 mesh_handle 0x18db10: the render-node handle of a mesh cell of the object's draw state (the
// model instance at the description's +0xb4; GOW1 +0xa0)
u32 mesh_handle2(ModelObj* o, s32 part, s32 group, s32 level, s32 entry) {
    const auto* inst = ptr<render::GameModelInstance>(u32(at<be<u32>>(o->def.get(), 0xb4)));
    const u32 d1 = inst->dims[1], d2 = inst->dims[2], per = inst->per_cell;
    const u32 idx = (d2 * per * u32(part) + per * u32(group) + per * (d2 * d1) * u32(entry) + u32(level)) & 0x3fffffffu;
    auto* st = reinterpret_cast<render::ModelDrawState*>(o->draw_state.get());
    return st->handles[idx];   // (copied out with memmove)
}

namespace {

// the render server's two sort lists (GOW1 R+0x348b0 / gs_packet.cpp's g_gs_draw_list): the blended ones (0x6ee950)
// and the opaque ones (0x7ae9e8)
render::DrawList& sort_list2(bool blended) {
    return *reinterpret_cast<render::DrawList*>(render::g_renderer_state + (blended ? 0x348b8 : 0xf4950));
}

struct SortItem2 {
    be<u64> key;          // 0x00
    be<u32> slot;         // 0x08 the draw slot (0xd0 bytes)
    bep<render::RenderNode> node;   // 0x0c
};

}  // namespace

// @gow2 002d20ac  GOW1 part_mesh_vertices 0x1d91d8: part `part`'s mesh entries at a level of detail turned into the
// mesh node's vertex list (when the object has no +0x120 and the mesh asks for it, +0x40): stride 0x1c, the format's
// vertex count; each entry with its material's target count (an s8 at +0x40; GOW1 s16) of target bytes (after the
// entry offsets, 4 per entry). GOW2: the groups at +0x18, the entry count a u16 at +4, the offsets from +8.
void part_mesh_vertices2(ModelObj* o, u32 part, u32 group, u32 level, u32 entry, u8* mesh) {
    auto* node = reinterpret_cast<render::MeshNode*>(mesh);
    if (u32(o->_120) != 0) return;
    render::Mesh* m = node->mesh.get();
    if (m->_40 == 0) return;
    u8* base = ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[part]));
    u8* lod = group_level(part_group2(base, group), level);
    u32 out = addr_of(render::vertex_buffer_alloc(reinterpret_cast<render::VertexBuffer*>(&node->skin), 0x1c,
                                                  s32(u32(m->format->vertex_count))));
    const s32 n = s32(u32(at<be<u16>>(lod, 4)));
    if (n <= 0) return;
    u32 sel[21];
    s32 i = 0;
    do {
        u8* e = lod + u32(at<be<u32>>(lod, 8 + 4 * u32(i)));
        const HeapArray* mats = o->class8.get();
        const u8* mat = ptr<u8>(u32(reinterpret_cast<const be<u32>*>(mats->data.get())[at<be<u16>>(e, 8)]));
        s32 targets = s8(mat[0x40]);
        for (s32 j = 0; targets > j; targets = s8(mat[0x40]), ++j)
            sel[j] = lod[8 + u32(at<be<u16>>(lod, 4)) * 4 + 4 * u32(i) + u32(j)];
        ++i;
        vif_entry_vertices(e, entry, sel, u32(targets), &out);
    } while (n != i);
}

// @gow2 0028628c  GOW1 mesh_draw 0x19008c: a mesh of a part drawn: the mesh node gets the alpha, the record's lights
// and projection (part 1 its own vertices first); then each stream node of the level of detail's meshes (u16 count
// at +4, offsets from +8; GOW1 u32 / +0xc) gets the frame and its skinning matrices for this pass (kind 0x18: from
// the second matrix; GOW1 0x1d) and goes into a sort list (blended: the material's first layer has bits
// 0x1400000000000000) under a key of the slot's kind / layer bits, the mesh's flags and the pass bits (kind 0xe: bit
// 54, kind 0x18: bit 53; GOW1 0xe: 53)
void mesh_draw2(f32 alpha, u8* lod, ModelObj* o, u32 part, u32 group, u32 level, u32 entry) {
    if (u16(at<be<u16>>(lod, 4)) == 0) return;
    const u32 h = mesh_handle2(o, s32(part), s32(group), s32(level), s32(entry));
    render::RenderNode* node = render::draw_context_node(render::g_draw_context.get(), h);
    if (!node) return;
    const u32 pass = g_007f2e50;
    u8* mesh = ptr<u8>(u32(node->_10));
    u64 bits = (u64(pass) << 63) | 0x84000;
    if (alpha < 1.0f) bits |= 0x0010000040000000ull;
    at<be<f32>>(mesh, 0xd4) = alpha;
    {   // (PC test aid GOWC_FADELOG: meshes drawn faded, every 600th frame)
        static const bool fade_log = std::getenv("GOWC_FADELOG") != nullptr;
        if (fade_log && alpha < 1.0f && u32(render::g_gfx->frame) % 600 == 0) {
            const u8* def = reinterpret_cast<const u8*>(o->def.get());
            std::printf("[fade] frame %u obj %08x part %u group %u level %u entry %u alpha %.3f depth %.1f near %.1f far %.1f sphere %.1f %.1f %.1f r %.1f\n",
                        u32(render::g_gfx->frame), addr_of(o), part, group, level, entry, alpha, f32(g_model_pass.depth),
                        f32(*reinterpret_cast<const be<f32>*>(def + 0x80)), f32(*reinterpret_cast<const be<f32>*>(def + 0x84)),
                        f32(g_model_pass.sphere[0]), f32(g_model_pass.sphere[1]), f32(g_model_pass.sphere[2]), f32(g_model_pass.sphere[3]));
            std::fflush(stdout);
        }
    }
    ModelDrawRec* rec = g_model_pass.rec.get();
    if (const u32 lights = rec->lights) {
        u8* L = ptr<u8>(lights);
        auto F = [&](u32 off) -> be<f32>& { return at<be<f32>>(L, off); };
        auto D = [&](u32 off) -> be<f32>& { return at<be<f32>>(mesh, off); };
        D(0x8c) = f32(F(0x00));
        D(0x90) = f32(F(0x10));
        D(0x94) = f32(F(0x20));
        D(0x98) = f32(F(0x04));
        D(0x9c) = f32(F(0x14));
        D(0xa0) = f32(F(0x24));
        std::memcpy(mesh + 0xa4, L + 0x30, 0x30);
        rec = g_model_pass.rec.get();
    }
    std::memcpy(mesh + 0x4c, &rec->projection, 0x40);
    if (part == 1) part_mesh_vertices2(o, 1, group, level, entry, mesh);
    const bool uw_crop_shell = f32(ptr<render::View>(u32(g_007f2e4c))->aspect) > 0.0f &&
                               !render::uw_uncropped_inst_marked(addr_of(o->owner.get()));
    const u32 joints_at = 4 * pass + 0x18, frame_at = 4 * pass + 0x20;
    for (u32 off = 0;; off += 4) {
        if (uw_crop_shell) render::uw_crop_mark(addr_of(node));
        u8* n = reinterpret_cast<u8*>(node);
        u8* e = lod + u32(at<be<u32>>(lod, 8 + off));
        const u32 eflags = at<be<u32>>(e, 0x10), ew = at<be<u32>>(e, 0x14);
        const u16 kind = at<be<u16>>(e, 2);
        const HeapArray* mats = o->class8.get();
        u8* mat = ptr<u8>(u32(reinterpret_cast<const be<u32>*>(mats->data.get())[u16(at<be<u16>>(e, 8))]));
        at<be<u32>>(n, frame_at) = u32(render::g_gfx->frame);
        rec = g_model_pass.rec.get();
        if (eflags & 0x40) {
            at<be<u32>>(n, joints_at) = addr_of(rec->blended.get());
        } else {
            u32 j = addr_of(rec->joints.get());
            if (kind == 0x18) j += 0x40;
            at<be<u32>>(n, joints_at) = j;
        }
        u64 b = (u64(u16(at<be<u16>>(mat, 0x3c))) << 37) | bits;
        const u64 layer_bits = at<be<u64>>(ptr<u8>(u32(at<be<u32>>(mat, 0x54))), 0);
        render::DrawList& list = sort_list2((layer_bits & 0x1400000000000000ull) != 0);
        const u32 c = u32(list.count) + 1;
        list.count = c;
        auto* it = reinterpret_cast<SortItem2*>(&list.entries[c - 1]);
        const auto* stream = ptr<u8>(u32(at<be<u32>>(n, 0x14)));
        // (GOW1 draw_slot; GOW2 0x282dc0: the draw state's slots, 0xd0 bytes each)
        u8* slot = reinterpret_cast<u8*>(reinterpret_cast<render::ModelDrawState*>(o->draw_state.get())->slots.first.get()) +
                   u32(u16(at<be<u16>>(stream, 0x18))) * 0xd0;
        it->node = node;
        it->slot = addr_of(slot);
        if (s32(u32(at<be<u32>>(slot, 8))) > 1) {
            b |= 0x40000;
        } else if (const u32 t = at<be<u32>>(slot, 0x10)) {
            b |= u64((u32(at<be<u32>>(ptr<u8>(t), 0x10)) >> 31) & 1) << 36;
        }
        u64 key = (u64(u32(at<be<u32>>(slot, 0)) & 7) << 60) | (u64(u32(at<be<u32>>(slot, 4)) & 0xf) << 55) |
                  (u64(slot[0xcc] & 1) << 59) | (u64(eflags & 0x1ff) << 28) | (u64(ew & 0x1ff) << 20) | b;
        if (kind == 0xe) key |= 1ull << 54;
        else if (kind == 0x18) key |= 1ull << 53;
        it->key = key;
        node = node->next.get();
        if (!node) return;
    }
}

namespace {
}  // namespace

// @gow2 002858dc  GOW1 material_anim_late 0x18f5c4: a material's animation player (+0x4c) runs late when it plays
// (+0x28 bit 1, state bit 2); while everything is paused only for materials with +0x41 bit 1
void material_anim_late2(u8* mat) {
    Obj* anim = ptr<Obj>(u32(at<be<u32>>(mat, 0x4c)));
    if (!anim) return;
    if (!(u16(at<be<u16>>(anim, 0x28)) & 2)) return;
    if (!(u16(anim->state) & 4)) return;
    if (u32(g_008223e4) != 0 && !(mat[0x41] & 2)) return;
    class3_late_push(anim);
}

// @gow2 0027e664  GOW1 lights_on_sphere 0x18938c: the lights on a sphere (radius at most 1000) summed into the block
// the model's meshes read. A light (with `skip_40`, not those with flag 0x40) has its strength fall from its alpha at
// its centre to its edge strength at its near radius (+0xc4 / +0xc8), then to 0 at its range (+0xcc; distances from the
// sphere's centre less a third of its radius), times +0xdc; under 1e-5 it is dropped. Ambient lights (flags & 0xb 0 or
// 8) are averaged; a flag-0x400 light keeps the brightest colour of slot 0 (flag 0x10) or 1 and adds its direction to
// it; any light with flag 4 adds to the dominant direction (w its distance term). With `desaturate`, a light's colour
// first moves towards its largest component by +0xe0.
LightsBlock* lights_on_sphere2(LightsLevel* L, Vec4* dominant, Vec4 sphere, u32 desaturate, u32 skip_40) {
    const f32 sx = sphere.x, sy = sphere.y, sz = sphere.z;
    f32 r = sphere.w;
    if (1000.0f < r) r = 1000.0f;
    if (u32(L->dirty)) lights_rebuild(L);
    be<u32> list[32 + 12];   // (see GOW1: the always-on lights are appended without a bound)
    s32 n = sphere_table_query(ptr<SphereTable>(u32(L->_3c)), Vec4{sx, sy, sz, r}, list, 0x20);
    for (u32 i = 0; i < u32(L->always_count); ++i) {
        Light* l = L->always[i];
        const f32 dy = f32(l->pos[1]) - sy;
        const f32 dx = f32(l->pos[0]) - sx;
        const f32 reach = r + f32(at<be<f32>>(l, 0xcc));
        const f32 dz = f32(l->pos[2]) - sz;
        if (fmadd(dz, dz, fmadd(dx, dx, dy * dy)) <= reach * reach) list[n++] = addr_of(l);
    }
    const f32 third = r / 3.0f;
    struct Slot {
        f32 x = 0.0f, y = 0.0f, z = 0.0f;
        f32 r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
        u32 count = 0;
    } slots[2];   // [0]: flag 0x10, [1]: the others
    f32 amb_r = 0.0f, amb_g = 0.0f, amb_b = 0.0f, amb_a = 0.0f;
    s32 amb_count = 0;
    f32 dom_x = 0.0f, dom_y = 0.0f, dom_z = 0.0f, dom_w = 0.0f;
    auto keep_max = [](f32 old, f32 v) { return v < old ? old : v; };
    if (n > 0) {
        for (u32 i = 0; i < u32(n); ++i) {
            u8* l = ptr<u8>(list[i]);
            const u32 flags = at<be<u32>>(l, 0xc0);
            if (skip_40 && (flags & 0x40)) continue;
            const f32 dy = f32(at<be<f32>>(l, 0x14)) - sy;
            const f32 dx = f32(at<be<f32>>(l, 0x10)) - sx;
            const f32 dz = f32(at<be<f32>>(l, 0x18)) - sz;
            const f32 d2 = fmadd(dz, dz, fmadd(dx, dx, dy * dy));
            const f32 d = std::sqrt(d2) - third;
            const f32 range = at<be<f32>>(l, 0xcc);
            f32 k = 0.0f;
            if (!(d > range)) {
                const f32 near_r = at<be<f32>>(l, 0xc4);
                if (d <= near_r) {
                    const f32 t = d / near_r;
                    k = fmadd(1.0f - t, at<be<f32>>(l, 0x3c), t * f32(at<be<f32>>(l, 0xc8)));
                } else {
                    k = (1.0f - (d - near_r) / (range - near_r)) * f32(at<be<f32>>(l, 0xc8));
                }
            }
            const f32 s = k * f32(at<be<f32>>(l, 0xdc));
            if (!(std::fabs(s) > 1e-5f)) continue;
            const u32 kind = flags & 0xb;
            const bool ambient = kind == 0 || kind == 8;
            // the light's direction (a point light: towards it, normalized; w its +0x1c less the radius)
            auto direction = [&](f32& vx, f32& vy, f32& vz, f32& w) {
                if (!(flags & 1)) {
                    vx = at<be<f32>>(l, 0x20);
                    w = at<be<f32>>(l, 0x2c);
                    vz = at<be<f32>>(l, 0x28);
                    vy = at<be<f32>>(l, 0x24);
                    return;
                }
                f32 px = dx, py = dy, pz = dz;
                const f32 len = std::sqrt(fmadd(pz, pz, fmadd(px, px, py * py)));
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    pz = pz * inv;
                    px = px * inv;
                    py = py * inv;
                }
                w = f32(at<be<f32>>(l, 0x1c)) - r;
                vx = px;
                vy = py;
                vz = pz;
            };
            if (!(flags & 0x400) && !ambient) {   // only the dominant direction
                if (flags & 4) {
                    f32 vx, vy, vz, w;
                    if (!(flags & 1)) {
                        direction(vx, vy, vz, w);
                    } else {   // (the distance already made)
                        f32 px = dx, py = dy, pz = dz;
                        const f32 len = std::sqrt(d2);
                        if (len != 0.0f) {
                            const f32 inv = 1.0f / len;
                            pz = pz * inv;
                            px = px * inv;
                            py = py * inv;
                        }
                        w = f32(at<be<f32>>(l, 0x1c)) - r;
                        vx = px;
                        vy = py;
                        vz = pz;
                    }
                    dom_x = fmadd(vx, s, dom_x);
                    dom_w = fmadd(w, s, dom_w);
                    dom_y = fmadd(vy, s, dom_y);
                    dom_z = fmadd(vz, s, dom_z);
                }
                continue;
            }
            f32 ca = at<be<f32>>(l, 0x3c), cb = at<be<f32>>(l, 0x38), cg = at<be<f32>>(l, 0x34), cr = at<be<f32>>(l, 0x30);
            if (desaturate) {
                const f32 grey = at<be<f32>>(l, 0xe0);
                if (grey > 0.0f) {
                    f32 m = cg > cr ? cg : cr;
                    if (m < cb) m = cb;
                    const f32 db = m - cb, dr = m - cr, da = ca - ca, dg = m - cg;   // (sic: alpha - alpha)
                    cb = fmadd(db, grey, cb);
                    cr = fmadd(dr, grey, cr);
                    ca = fmadd(da, grey, ca);
                    cg = fmadd(dg, grey, cg);
                }
            }
            const f32 sr = cr * s, sg = cg * s, sb = cb * s, sa = ca * s;
            if (ambient) {
                amb_r = amb_r + sr;
                ++amb_count;
                amb_g = amb_g + sg;
                amb_b = amb_b + sb;
                amb_a = amb_a + sa;
                continue;
            }
            f32 vx, vy, vz, w;
            direction(vx, vy, vz, w);
            const f32 wx = vx * s, wy = vy * s, wz = vz * s;
            Slot& slot = slots[(flags & 0x10) ? 0 : 1];
            slot.r = keep_max(slot.r, sr);
            slot.g = keep_max(slot.g, sg);
            slot.b = keep_max(slot.b, sb);
            slot.a = keep_max(slot.a, sa);
            slot.x = slot.x + wx;
            slot.z = slot.z + wz;
            ++slot.count;
            slot.y = slot.y + wy;
            if (flags & 4) {
                dom_x = dom_x + wx;
                dom_w = fmadd(w, s, dom_w);
                dom_y = dom_y + wy;
                dom_z = dom_z + wz;
            }
        }
        if (amb_count > 0) {
            const f32 c = f32(f64(s64(amb_count)));
            amb_b = amb_b / c;
            amb_g = amb_g / c;
            amb_r = amb_r / c;
            amb_a = 0.0f;
        }
    }
    auto* arena = render::g_video.arena.get();
    auto* out = reinterpret_cast<LightsBlock*>(arena->hi.get() - sizeof(LightsBlock));
    arena->hi = reinterpret_cast<u8*>(out);
    out->_60 = 8;
    out->ambient[0] = amb_r;
    out->ambient[3] = amb_a;
    out->ambient[1] = amb_g;
    out->ambient[2] = amb_b;
    const Mat4& V = *camera_view2(view_camera2());
    if (dominant) {
        f32 x = dom_x, y = dom_y, z = dom_z;
        const f32 len = std::sqrt(fmadd(z, z, fmadd(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv;
            x = x * inv;
            y = y * inv;
        }
        dominant->w = dom_w;
        dominant->x = x;
        dominant->y = y;
        dominant->z = z;
    }
    for (u32 k = 0; k < 2; ++k) {
        be<f32>* c = k ? out->color1 : out->color0;
        const Slot& s = slots[k];
        if (!s.count) {
            out->dir_x[k] = 0.0f;
            out->dir_y[k] = 0.0f;
            out->dir_z[k] = 0.0f;
            c[3] = 0.0f;
            c[0] = 0.0f;
            c[1] = 0.0f;
            c[2] = 0.0f;
            continue;
        }
        f32 x = s.x, y = s.y, z = s.z;
        const f32 len = std::sqrt(fmadd(z, z, fmadd(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv;
            x = x * inv;
            y = y * inv;
        }
        // the largest of the colour and alpha (the PS3's compare chain)
        f32 m0, m;
        bool red;
        if (s.b <= s.a) {
            m0 = s.a;
            red = !(s.r <= s.g);
        } else {
            m0 = s.b;
            red = s.g < s.r;
        }
        if (red) m = s.r < m0 ? m0 : s.r;
        else m = s.g < m0 ? m0 : s.g;
        auto col = [&](int cc) {
            f32 v = y * f32(V.m[4 + cc]);
            v = fmadd(x, V.m[cc], v);
            v = fmadd(z, V.m[8 + cc], v);
            return fmadd(V.m[12 + cc], 0.0f, v);
        };
        out->dir_z[k] = col(2);
        out->dir_x[k] = col(0);
        out->dir_y[k] = col(1);
        c[3] = m;
        c[0] = s.r;
        c[1] = s.g;
        c[2] = s.b;
    }
    return out;
}

// @gow2 002892b8  GOW1 part_setup 0x193224: the model's draw record (0x54 bytes of the frame scratch): the model matrix
// in the camera's space (or the object's own world matrix), the visible joints reset to the root, the skinning
// matrices from the frame arena (a single joint: the model matrix, then its rows with the object's pivot in the
// camera's space; else skinned, blended for objects flagged 0x10 nearer than the fade depth), the lights, the
// projection. (`radius` is passed through by the PS3; nothing reads it.)
void part_setup2(f32 /*radius*/, ModelObj* o, u8* part) {
    u8* view = ptr<u8>(u32(g_007f2e4c));
    const Mat4 cview = *camera_view2(view_camera2());
    const u64 bits = o->bits_c0;
    Mat4 mv;
    if (!(bits & kModelMaskWorld)) {
        Mat4 t;
        render::mat4_mul(&t, node_world2(o), &cview);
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
        mv = *node_world2(o);
    }

    const u32 used = g_007f2e64;
    auto* rec = ptr<ModelDrawRec>(used + u32(g_007f2e60));
    g_007f2e64 = used + sizeof(ModelDrawRec);
    rec->packet = ptr<be<u32>>(addr_of(view) + 0x3b8);
    rec->obj = o;
    Model* model = model_of(o);
    const u32 joints = model->num_joints;
    const u32 words = model->num_visible_words;
    for (u32 i = 0; i < words; ++i) model->joint_visible[i] = 0;
    const u32 root = model->root_joint;
    model->joint_visible[root >> 5] = u32(model->joint_visible[root >> 5]) | (1u << (root & 31));
    anim_late2(model->anim.get());
    mem::Arena* arena = render::g_video.arena.get();
    auto* top = reinterpret_cast<Mat4*>(arena->hi.get()) - (joints + 2);
    arena->hi = reinterpret_cast<u8*>(top);
    Mat4* mats = top + 1;
    rec->joints = mats;

    if (joints < 2) {
        mats[0] = mv;
        if (!(bits & kModelMaskAtCamera)) {
            for (u32 i = 0; i < 12; ++i) mats[1].m[i] = mats[0].m[i];
            const Mat4* w = node_world2(o);
            const u8* def = reinterpret_cast<const u8*>(o->def.get());
            const f32 dy = f32(w->m[13]) - f32(*reinterpret_cast<const be<f32>*>(def + 0xc));
            const f32 dx = f32(w->m[12]) - f32(*reinterpret_cast<const be<f32>*>(def + 8));
            const f32 dz = f32(w->m[14]) - f32(*reinterpret_cast<const be<f32>*>(def + 0x10));
            const f32 dw = w->m[15];
            for (u32 c = 0; c < 4; ++c) {
                f32 v = dy * f32(cview.m[4 + c]);
                v = fmadd(dx, cview.m[c], v);
                v = fmadd(dz, cview.m[8 + c], v);
                mats[1].m[12 + c] = fmadd(dw, cview.m[12 + c], v);
            }
        } else {
            mats[1] = mv;
        }
    } else {
        if (u32(g_model_pass._00) == 0) {
            // the scratch moves on by the joints, back to its start when 16 KB would be passed
            u8* base = static_cast<u8*>(mem::g_mem.scratch.get());
            const u32 next = joints * 0x40 + addr_of(g_model_pass.scratch.get()) + 0x10;
            g_model_pass.scratch = next < addr_of(base) + 0x3fefu ? ptr<u8>(next) : base;
        }
        if ((u32(o->flags) & 0x10) && !(f32(g_model_pass.depth) <= f32(o->fade_depth))) {
            const u32 nblend = u16(at<be<u16>>(part, 0x10));
            auto* btop = reinterpret_cast<Mat4*>(arena->hi.get()) - (joints + 2 + nblend);
            arena->hi = reinterpret_cast<u8*>(btop);
            Mat4* blend = btop + 1;
            rec->blended = blend;
            if (!model->joint_flags) model_draw_joints_blend(g_model_pass.depth, model, rec->joints.get(), blend, &mv);
            else model_draw_joints_blend_flagged(g_model_pass.depth, model, rec->joints.get(), blend, &mv);
            // the blended matrices: each a weighted sum of the listed ones ({count, (matrix, weight) x count})
            const u32 first = u16(at<be<u16>>(part, 0xe));
            const u8* list = part + 0x18 +
                             ((u32(u16(at<be<u16>>(part, 0xa))) + 1) * 5 + u32(u16(at<be<u16>>(part, 8)))) * 4 - 0x14;
            u32 pos = 0;
            for (u32 k = 0; k < nblend; ++k) {
                const u32 cnt = *reinterpret_cast<const be<u32>*>(list + 4 * pos);
                const u32 pairs = pos + 1;
                ++pos;
                Mat4& out = blend[first + k];
                for (u32 i = 0; i < 16; ++i) out.m[i] = 0.0f;
                if (!cnt) continue;
                for (u32 p = 0; p < cnt; ++p) {
                    const auto* e = reinterpret_cast<const be<u32>*>(list + 4 * (pairs + 2 * p));
                    const Mat4& src = blend[u32(e[0])];
                    const f32 wgt = std::bit_cast<f32>(u32(e[1]));
                    for (u32 i = 0; i < 16; ++i) out.m[i] = fmadd(wgt, f32(src.m[i]), f32(out.m[i]));
                }
                pos += 2 * cnt;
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
        lights = addr_of(lights_on_sphere2(static_cast<LightsLevel*>(lights_default_level()), &o->light_dir, s,
                                           u32(bits >> 3) & 1, u32(bits >> 53) & 1));
        if (!(bits & 0x800)) lights = 0;
    }
    rec->lights = lights;
    o->bits_c0 = u64(o->bits_c0) & ~kModelMaskFresh;
    o->bits_c8 = u64(o->bits_c8) & ~kModelMaskFresh;
    g_model_pass.rec = rec;
    render::gs_draw_projection(ptr<u8>(u32(*rec->packet.get())), 0, &rec->projection);
}

// @gow2 0028a0a4  GOW1 part_draw 0x193da4: a part drawn whole: the draw record, the materials for the model's first
// part, then every visible entry of every group at its level of detail. (The radius, part matrix and clip result are
// passed through by the PS3; only the radius goes on, to part_setup2, which ignores it.)
void part_draw2(f32 radius, ObjClass*, ModelObj* o, u32 i, u8* part, const Mat4*, u32) {
    ModelDrawRec* before = g_model_pass.rec.get();
    const u32 groups = u16(at<be<u16>>(part, 8));
    Model* model = model_of(o);
    const u32 frames = instance_frames(o);
    part_setup2(radius, o, part);
    if (!before) model_obj_materials2(o);
    for (u32 k = 0; k < groups; ++k) {
        u8* g = part_group2(part, k);
        const u32 n = group_entries(g);
        if (!n) continue;
        for (u32 j = 0; j < n; ++j) {
            if (!model_joint_is_visible(model, group_joint(g, j))) continue;
            const Lod l = pick_lod2(o, g);
            mesh_draw2(l.alpha, l.data, o, i, k, l.level, frames * n + j);
        }
    }
}

// @gow2 0028a454  GOW1 part_tree_draw 0x19413c: a part drawn through its sphere tree (from node `node`, testing the
// view's planes in `planes`; the bits of a node's planes it is inside are kept for its children): each leaf in view is
// a group's entry, drawn at its level of detail once the record and materials are made
void part_tree_draw2(ObjClass*, ModelObj* o, u32 i, u8* part, const Mat4* mv, u32 node, u32 planes, BoundSphere* tree) {
    render::View* view = view2();
    Model* model = model_of(o);
    const u32 frames = instance_frames(o);
    struct Item {
        u32 node, planes;
    } stack[32];
    u32 sp = 0;
    static const bool no_view_cull = std::getenv("GOWC_NOVIEWCULL") != nullptr;   // (PC test aid: no view tests)
    if (no_view_cull) planes = 0;
    for (;;) {
        const BoundSphere& s = tree[node - 1];
        const Vec3f c = xform(*mv, s.x, s.y, s.z);
        const f32 r = f32(s.r) * f32(g_model_pass.scale);
        bool culled = false;
        if (planes) {
            const f32 nearp = view->near_plane, farp = view->far_plane;
            u32 in = 0;
            if (!(c.z - r < nearp) || !(farp < c.z + r)) {
                culled = true;
            } else {
                in = nearp <= c.z + r ? 0 : 0x20;
                if (farp < c.z - r) in |= 0x10;
                const f32 xd = c.z * f32(view->planes[0].z), xs = c.x * f32(view->planes[0].x);
                if (!(std::fabs(xs) - r < xd)) {
                    culled = true;
                } else {
                    if (r < xs + xd) in |= 1;
                    if (r < xd - xs) in |= 2;
                    const f32 yd = c.z * f32(view->planes[1].z), ys = c.y * f32(view->planes[1].y);
                    if (yd <= std::fabs(ys) - r) {
                        culled = true;
                    } else {
                        if (r < ys + yd) in |= 8;
                        if (r < yd - ys) in |= 4;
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
            if (sphere_in_view(c.x, c.y, c.z, r, view) != 0x80000000u || no_view_cull) {
                if (!g_model_pass.rec) {
                    part_setup2(r, o, part);
                    model_obj_materials2(o);
                }
                const u32 k = u32(s32(s16(s.index)));
                const u32 j = u32(s32(s16(u16(s._2))));
                u8* g = part_group2(part, k);
                if (model_joint_is_visible(model, group_joint(g, j))) {
                    const Lod l = pick_lod2(o, g);
                    mesh_draw2(l.alpha, l.data, o, i, k, l.level, j + frames * group_entries(g));
                }
            }
        }
        if (sp == 0) return;
        --sp;
        node = stack[sp].node;
        planes = stack[sp].planes;
    }
}

// PC feature (src/engine/engine/pc_button_icons.cpp): true when the part is a circle marker's, shown as
// the PC's circle icon instead
bool pc_marker_part(const void* owner, f32 x, f32 y, f32 z, f32 r, render::View* v);

// @gow2 0028aa14  GOW1 model_obj_draw 0x1946f8: a model object drawn: with its root joint hidden only its animation
// player runs late; else each visible part (instance mesh bits +0xf8) gets its joint's matrix in the camera's space,
// its sphere in the world (g_model_pass), the model's depth, and is drawn whole (tested once against the view, or not
// at all when `inside`) or through its sphere tree
void model_obj_draw2(ObjClass* c, ModelObj* o, u32 inside) {
    g_model_pass._28 = 0;
    g_model_pass.rec = nullptr;
    Model* model = model_of(o);
    if (model->joint_flags && u32(model->joint_flags.get()[u16(model->root_joint)]) == 0) {
        anim_late2(model->anim.get());
        return;
    }
    render::View* view = view2();
    Camera* cam = view_camera2();
    const u32 n = o->parts.count;
    for (u32 i = 0; i < n; ++i) {
        const u32 vis = at<be<u32>>(o->owner.get(), 0xf8 + (i >> 5) * 4);
        if (!((1u << (i & 31)) & vis)) continue;
        u8* part = ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[i]));
        const u32 joint = u16(at<be<u16>>(part, 0x14));
        Mat4 jw;
        if (u64(model->stamp) == u64(g_xform_stamp)) jw = model->world_joints.get()[joint];
        else model_joint_world(&jw, model, s32(joint));
        auto J = [&](u32 k) { return f32(jw.m[k]); };
        g_model_pass.scale = std::sqrt(fmadd(J(2), J(2), fmadd(J(0), J(0), J(1) * J(1))));

        const u64 bits = o->bits_c0;
        Mat4 mv;
        if (!(bits & kModelMaskWorld)) {
            const Mat4* cv = camera_view2(cam);
            Mat4 t;
            render::mat4_mul(&t, &jw, cv);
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
            mv = *node_world2(o);
        }
        if (s16(o->lod) >= 0) g_model_pass.depth = 0.0f;
        else g_model_pass.depth = f32(mv.m[14]) * camera_focal_scale(cam);
        if (f32(o->max_depth) < f32(g_model_pass.depth)) o->max_depth = f32(g_model_pass.depth);

        const bool own_tree = u16(at<be<u16>>(part, 0xc)) & 0x10;
        BoundSphere* sph = part_sphere2(o, i, part);
        const Vec3f w = xform(jw, sph->x, sph->y, sph->z);
        g_model_pass.sphere[0] = w.x;
        g_model_pass.sphere[1] = w.y;
        g_model_pass.sphere[2] = w.z;
        g_model_pass.sphere[3] = f32(sph->r) * f32(g_model_pass.scale);
        if (pc_marker_part(o->owner.get(), w.x, w.y, w.z, f32(sph->r) * f32(g_model_pass.scale), view)) continue;   // PC feature
        const bool animates = (u16(at<be<u16>>(part, 0xc)) & 2) || u32(at<be<u32>>(o->def.get(), 0x88));
        g_model_pass.stream = animates && u32(g_008223e4) == 0 ? u32(g_008226d0) : 0u;
        HeapArray* mats = o->class8.get();
        for (u32 k = 0; k < u32(mats->count); ++k)
            material_anim_late2(ptr<u8>(u32(reinterpret_cast<be<u32>*>(mats->data.get())[k])));

        const bool always = (u64(o->bits_c0) >> 4) & 1;
        const u32 trees = u16(at<be<u16>>(ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[i])), 8));
        if (always || !own_tree || trees <= 1) {
            const Vec3f v = xform(mv, sph->x, sph->y, sph->z);
            const f32 r = f32(sph->r) * f32(g_model_pass.scale);
            const u32 res = sphere_in_view(v.x, v.y, v.z, r, view);
            static const bool no_view_cull = std::getenv("GOWC_NOVIEWCULL") != nullptr;   // (PC test aid)
            if (res != 0x80000000u || always || no_view_cull) part_draw2(r, c, o, i, part, &mv, res);
        } else if (inside) {
            part_draw2(f32(sph->r) * f32(g_model_pass.scale), c, o, i, part, &mv, 0);
        } else {
            part_tree_draw2(c, o, i, part, &mv, 1, 0x3f, sph);
        }
    }
}

}  // namespace gowc::engine
