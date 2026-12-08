// SuperMedo God of War Collection PC - decompiled GOW2: a game model instance's draw state (GOW1
// src/gow1/render/model_instance.cpp model_draw_state_new 0x220a68). The state is laid out as GOW1's
// (slots vector at +0, cells +0x10, handles +0x14), but GOW2's draw slot is 0xd0 bytes with two 0x60-byte
// layers (GOW1: 0x130 bytes, three layers), and its three trailing bytes (+0xcc..) are cleared.
#include <cstring>

#include "gow1/assets/asset_handle.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_instance.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_006b8a08[];   // the null asset entry (0x56c650 holds its address)
}

namespace gowc::render {

namespace {
struct ModelDrawSlot2 {
    be<u32> kind;                 // 0x00 2
    be<u32> _04, _08;             // 0x04
    ModelDrawLayer layers[2];     // 0x0c
    u8 _cc, _cd, _ce;             // 0xcc
    u8 _pad;
};
GOWC_SIZE(ModelDrawSlot2, 0xd0);
}  // namespace

// Meshes in the cells x = [first, end) of the grid get a render node (owner +0xd8 = the instance); every
// other cell, and empty ones, get -1.
// @gow2 00182254
// @lib gow2 0037bbe8 memalign
// @lib gow2 0036ade0 memcpy
ModelDrawState* model_draw_state_new2(GameModelInstance* inst, s32 first, s32 end, u32 slots) {
    const u32 cells = u32(inst->dims[0]) * u32(inst->dims[1]) * u32(inst->dims[2]) * u32(inst->per_cell);
    auto* st = static_cast<ModelDrawState*>(sdk::memalign(0x10, cells * 4 + 0x14));

    // the slot every element is copied from; the layers' first words are never written (stack garbage
    // on the PS3, zero here)
    ModelDrawSlot2 proto;
    std::memset(&proto, 0, sizeof(proto));
    proto.kind = 2;
    proto._08 = 0;
    proto._04 = 0;
    for (ModelDrawLayer& l : proto.layers) {
        for (be<u32>& w : l._08) w = 0;
        l._5d = 1;
        l.axis_x[2] = 0.0f;
        l.axis_x[0] = 1.0f;
        l.axis_x[1] = 0.0f;
        l.axis_y[2] = 0.0f;
        l.axis_y[0] = 0.0f;
        l.axis_y[1] = 1.0f;
        l._04 = 0;
        l._38 = 0;
        l._54 = -1;
        l._58 = 0;
        l._5c = 0;
    }
    proto._cc = 0;
    proto._cd = 0;
    proto._ce = 0;

    // vector<slot>(slots, proto), each element copied 0xcf bytes
    auto* words = reinterpret_cast<be<u32>*>(st);
    words[3] = 0;
    words[1] = 0;
    words[2] = 0;
    if (slots != 0) {
        if (slots >= 0x13b13b2) ps3std::throw_length_error("vector<T> too long");
        auto* buf = static_cast<u8*>(mem::alloc_aligned(slots * 0xd0, 4));
        words[1] = addr_of(buf);
        words[3] = addr_of(buf) + slots * 0xd0;
        words[2] = addr_of(buf);
        for (u32 i = 0; i < slots; ++i) std::memcpy(buf + i * 0xd0, &proto, 0xcf);
        words[2] = addr_of(buf) + slots * 0xd0;
    }
    st->cells = cells;

    GameModel* model = inst->model.get();
    assets::AssetHandle lock;
    assets::handle_init(&lock, &assets::g_handle_base_vt, reinterpret_cast<assets::AssetEntry*>(g_006b8a08));
    for (s32 x = 0; x < s32(u32(model->dims[0])); ++x) {
        for (s32 y = 0; y < s32(u32(model->dims[1])); ++y) {
            for (s32 z = 0; z < s32(u32(model->dims[2])); ++z) {
                for (s32 k = 0; k < s32(u32(model->per_cell)); ++k) {
                    const u32 per = model->per_cell;
                    const u32 d1 = model->dims[1];
                    const u32 d2 = model->dims[2];
                    const u32 idx = u32(y) * (per * d2) + u32(z) * per + (u32(k) + u32(x) * (per * (d2 * d1)));
                    Mesh* mesh = model->meshes.first.get()[idx].get();
                    if (mesh && x >= first && x < end) {
                        u32 h;
                        draw_context_create_mesh_node(&h, g_draw_context.get(), &lock, mesh);
                        u8* node = reinterpret_cast<u8*>(draw_context_node(g_draw_context.get(), h));
                        st->handles[idx] = h;
                        u8* owner = *reinterpret_cast<bep<u8>*>(node + 0x10);
                        *reinterpret_cast<bep<GameModelInstance>*>(owner + 0xd8) = inst;
                    } else {
                        st->handles[idx] = 0xffffffffu;
                    }
                }
            }
        }
    }
    assets::handle_destruct(&lock);
    return st;
}

}  // namespace gowc::render
