// SuperMedo God of War Collection PC - decompiled GOW2: the GS/VU packet builder (GOW1 gs_packet_build 0x1e6024,
// src/gow1/render/gs_packet.cpp, not built for gow2). Each object linked in one slot of the frame tables gets a
// 0x130-byte GS packet node, its shader fill, vertices, and (when the object has one) a type-3 Renderer_SPU job.
// The same flow as GOW1; GOW2 differences: the object packet is view_object_packet2 (view.cpp), the job's step is
// the system's own (c13_part_step2) and its +0xdc word is not written, the extra object hangs at
// +0xd0 -> +8 -> +0 -> +0x54 -> +0x44 (GOW1 +0x64 -> +0x38), and the sort entry's key is 0x8060000000000000 with
// +8 zero (GOW1 0x8040000000000000 / 0xdeadbeef).
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gcm_heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/mesh.h"
#include "gow1/render/technique.h"
#include "gow1/render/view.h"
#include "sdk/ps3_api.h"
#include "sdk/ps3std/vector.h"

extern "C" {
extern gowc::u8 g_00826d48;   // set: type-5 objects get no job and no sort entry (GOW1 0x6d2138 g_gs_skip_type5)
}

namespace gowc::engine {
struct C13Part;
f32 c13_part_step2(C13Part* p);   // 0x28c05c (c13_frame2.cpp)
}  // namespace gowc::engine

namespace gowc::render {

extern u8 g_renderer_state[];   // 0x6ba098 (renderer_state.cpp)
void view_object_packet2(DrawXformPacket* out, View* view, engine::WorldNode* node);   // 0x2de97c (view.cpp)
u32 primitive_gcm(s32 kind);    // 0x14df7c (src/engine/render/gs_packet_draw.cpp)

namespace {

// the frame's GS packets (the opaque sort list R+0xf4950, 0x7ae9e8) and their handles (R+0x134958, 0x7ee9f0)
DrawList& gs_draw_list2() { return *reinterpret_cast<DrawList*>(g_renderer_state + 0xf4950); }
ps3std::vector<be<u32>>& gs_packet_handles2() {
    return *reinterpret_cast<ps3std::vector<be<u32>>*>(g_renderer_state + 0x134958);
}

struct GsVuJob2 {
    be<u32> type;                            // 0x00 3
    be<u32> vram_addr;                       // 0x04
    be<u32> vram_offset;                     // 0x08
    be<u32> size;                            // 0x0c
    be<u32> primitive;                       // 0x10
    be<u32> obj_17c;                         // 0x14
    be<u32> rec;                             // 0x18 def+0x6c
    be<u32> rec_data;                        // 0x1c *(rec+8)+0xf0
    be<u32> vb_data;                         // 0x20
    be<u32> vb_bytes;                        // 0x24
    DrawXformPacket xform;                   // 0x28
    engine::Mat4 view_proj_screen;           // 0x90
    be<f32> step;                            // 0xd0
    be<u16> obj_152;                         // 0xd4
    be<u16> obj_15a;                         // 0xd6
    be<u16> tex_w;                           // 0xd8
    be<u16> tex_h;                           // 0xda
    be<u32> _dc;                             // 0xdc (not written by GOW2)
};
static_assert(sizeof(GsVuJob2) == 0xe0);

// the pass kind of a slot (inlined; GOW1 slot_kind): slots 0, 1, 6 over, 2 and 4 subtract, 3 add (GOW2 leaves
// slot 5 and slots above 6 with whatever the register held; 0 here, as GOW1)
u32 slot_kind2(u32 slot) {
    if (slot > 6) return 0;
    const u32 bit = 1u << slot;
    if (bit & 0x43) return 0;
    if (bit & 0x14) return 2;
    if (bit & 8) return 1;
    return 0;
}

u8* p8(const u8* b, u32 o) { return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(b + o))); }
u32 w32(const u8* b, u32 o) { return u32(*reinterpret_cast<const be<u32>*>(b + o)); }

}  // namespace

// @gow2 002df010  (GOW1 gs_packet_build 0x1e6024) one slot of the frame tables: a GS/VU packet per linked object
void gs_packet_build2(u8* tables, u32 group, u32 kind, u32 slot) {
    auto* head = reinterpret_cast<be<u32>*>(tables + 0x118 + 8 * (kind * 7 + group * 0x23 + slot));
    if (!u32(*head)) return;
    mem::heap_push(mem::g_heaps.bp.get());
    u32 pass_kind = slot_kind2(slot);
    for (u32 link = u32(*head); link; link = w32(ptr<u8>(link), 0)) {
        u8* node = ptr<u8>(link) - 8;
        u8* obj = p8(node, 0x10);
        u8* cam = p8(node, 0x14);
        auto* view = ptr<View>(w32(node, 0x18));
        u8* def = p8(obj, 0x1c);
        DrawXformPacket xform{};
        view_object_packet2(&xform, view, reinterpret_cast<engine::WorldNode*>(obj));
        const u32 def54 = w32(def, 0x54);
        const u8 obj_152 = obj[0x152];
        const f32 step = engine::c13_part_step2(reinterpret_cast<engine::C13Part*>(obj));
        u8* rec = p8(def, 0x6c);
        const u32 handle = gs_packet_handle_create();
        auto* packet = static_cast<GsDrawPacket*>(static_cast<void*>(draw_context_node(g_draw_context.get(), handle)));
        if (!packet) continue;
        be<u32> h;
        h = handle;
        gs_packet_handles2().push_back(h);

        engine::Mat4 proj{};
        gs_draw_projection(cam, kind == 4 ? 1 : 0, &proj);
        if ((kind == 4 || f32(view->aspect) > 0.0f) && !uw_uncropped_inst_marked(w32(obj, 0x18)))
            uw_crop_mark(addr_of(packet));
        u8* extra_obj = nullptr;
        if (def54 & 0x80) extra_obj = p8(p8(p8(p8(p8(obj, 0xd0), 8), 0), 0x54), 0x44);
        if (def54 & 0x6040) {
            const u32 low = def54 & 3;
            if (low == 1) pass_kind = 1;
            else if (low == 0) pass_kind = 0;
            else if (low == 2) pass_kind = 2;
        }
        const u32 bit2 = def54 >> 2 & 3;
        const u32 bit10 = def54 >> 10 & 1;
        const u32 type = w32(rec, 4);
        if (type == 5) {
            gs_shader_fill_kind2(packet, &proj, pass_kind, bit10, bit2, kind, slot);
        } else {
            const u32 extra = extra_obj ? w32(extra_obj, 0x70) : 0;
            gs_shader_fill_kind1(packet, &proj, extra, pass_kind, bit10, bit2, kind, slot);
        }

        u32 attr = 0, vcount = 0, prim = 0;
        bool vertices = true;
        u8 skip = 0;
        const u32 n = w32(obj, 0x160);
        switch (type) {
        case 0: attr = 5; vcount = n; prim = 4; break;
        case 4: attr = 5; vcount = n * 60; prim = 0; break;
        case 5: attr = 0x25; vcount = n * 60; prim = 0; break;
        case 7: attr = 5; vcount = n * 2; prim = 3; break;
        case 1: case 2: case 3: case 8: case 9: attr = 0x25; vcount = n * 6; prim = 0; break;
        default: vertices = false; break;   // 6 and above 9
        }
        u32 vb_bytes = 0;
        if (vertices) {
            packet->attr_flags = attr;
            vb_bytes = gs_packet_set_vertices(packet, s32(vcount), prim, 1);
            if (type == 5) skip = g_00826d48;
        }
        if (skip) continue;

        GsVuJob2 job{};
        job.type = 3;
        be<u32> scratch_size;
        GcmHeapBlock* block = gs_packet_scratch(g_gfx.get(), s32(vcount), &scratch_size);
        job.vram_addr = addr_of(block->address.get());
        cellGcmAddressToOffset(block->address.get(), &job.vram_offset);
        job.size = u32(scratch_size);
        job.primitive = primitive_gcm(s32(u32(packet->primitive)));
        gs_packet_set_scratch(packet, block);
        job.rec = addr_of(rec);
        job.rec_data = w32(rec, 8) + 0xf0;
        job.vb_data = u32(packet->vb_data);
        job.vb_bytes = vb_bytes;
        job.xform = xform;

        // the view rebuilt first when dirty or its first camera's flags word has bit 0 or 1
        engine::Camera* cam0 = nullptr;
        ViewLink* ring = reinterpret_cast<ViewLink*>(&view->cameras);
        if (view->cameras.next.get() != ring) cam0 = view->cameras.next->camera.get();
        if (u32(view->dirty) != 0 || (cam0 && (u32(cam0->dirty) & 3) != 0)) view_update(view);
        job.view_proj_screen = view->view_proj_screen;
        job.step = step;
        job.obj_152 = obj_152;
        job.obj_15a = (obj[0x153] & 1) ? u16(*reinterpret_cast<be<u16>*>(obj + 0x15a)) : u16(0);
        if (!extra_obj) {
            job.tex_w = 0x40;
            job.tex_h = 0x40;
        } else {
            u8* tex = p8(extra_obj, 0x10);
            job.tex_w = u16(*reinterpret_cast<be<u16>*>(tex + 0x14));
            job.tex_h = u16(*reinterpret_cast<be<u16>*>(tex + 0x16));
        }
        if (const u32 spu = w32(obj, 0x17c)) {
            job.obj_17c = spu;
            gfx_push_particle_job(g_gfx.get(), &job);
        }
        gs_packet_bind_streams(packet);
        DrawList& list = gs_draw_list2();
        const u32 i = u32(list.count) + 1;
        list.count = i;
        DrawEntry& e = list.entries[i - 1];
        e.key = 0x8060000000000000ull;
        e._08 = 0u;
        e.node = reinterpret_cast<RenderNode*>(packet);
    }
    mem::heap_pop();
}

}  // namespace gowc::render
