// SuperMedo God of War Collection PC - decompiled GOW1: the draw state of a game model instance (the
// class 15 model objects of engine/model_record.cpp keep it at +0xdc). It holds one render-node handle per
// mesh of the model's grid, and a vector of 0x130-byte draw slots (one per class 8 object of the model's
// description).
#include "gow1/render/model_instance.h"

#include <cstring>

#include "gow1/assets/asset_handle.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/mesh.h"
#include "sdk/libc.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_005626fc[];   // the null asset entry (0x30 bytes); 0x52cf50 holds its address (never written)
}

namespace gowc::render {

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(ModelDrawLayer, _54, 0x54);
GOWC_OFFSET(ModelDrawSlot, layers, 0x0c);
GOWC_OFFSET(ModelDrawSlot, _12c, 0x12c);
GOWC_OFFSET(ModelDrawState, cells, 0x10);
GOWC_OFFSET(ModelDrawState, handles, 0x14);
#pragma clang diagnostic pop

// Meshes in the cells x = [first, end) of the grid get a render node (owner +0xd8 = the instance); every
// other cell, and empty ones, get -1.
// @gow1 00220a68
// @lib gow1 0031c028 memcpy
ModelDrawState* model_draw_state_new(GameModelInstance* inst, s32 first, s32 end, u32 slots) {
    const u32 cells = u32(inst->dims[0]) * u32(inst->dims[1]) * (u32(inst->dims[2]) * u32(inst->per_cell));
    auto* st = static_cast<ModelDrawState*>(sdk::memalign(0x10, (cells * 4 + 0x14) & ~3u));

    // the slot every element is copied from; the layers' first words are never written (stack garbage
    // on the PS3, zero here)
    ModelDrawSlot proto;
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
    proto._12c = 0;
    proto._12d = 0;

    // vector<ModelDrawSlot>(slots, proto)
    st->slots.end = nullptr;
    st->slots.first = nullptr;
    st->slots.last = nullptr;
    if (slots != 0) {
        if (slots > ps3std::max_size<ModelDrawSlot>()) ps3std::throw_length_error("vector<T> too long");
        ModelDrawSlot* buf = ps3std::allocate<ModelDrawSlot>(slots);
        st->slots.first = buf;
        st->slots.end = buf + slots;
        st->slots.last = buf;
        for (u32 i = 0; i < slots; ++i) std::memcpy(buf + i, &proto, 0x12e);
        st->slots.last = buf + slots;
    }
    st->cells = cells;

    GameModel* model = inst->model.get();
    assets::AssetHandle lock;
    assets::handle_init(&lock, &assets::g_handle_base_vt, reinterpret_cast<assets::AssetEntry*>(g_005626fc));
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
                        draw_context_create_mesh_node(&h, g_draw_context.get(), &lock, mesh);   // 0x1fdcc8
                        u8* node = reinterpret_cast<u8*>(draw_context_node(g_draw_context.get(), h));   // 0x1fca50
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

// @gow1 0021f704  a draw slot of one layer (its first 0x5e bytes), the layer's _54 as its kind
void model_draw_slot_set_one(ModelDrawSlot* s, const ModelDrawLayer* layer, u32 w04) {
    s->_08 = 1;
    std::memcpy(&s->layers[0], layer, 0x5e);
    s->kind = u32(layer->_54);
    s->_12c = 1;
    s->_04 = w04;
}

// @gow1 0021f778  a draw slot set: the layers' first 0x5e bytes each, the count, the first layer's _54 as
// its kind
void model_draw_slot_set(ModelDrawSlot* s, const ModelDrawLayer* layers, s32 n, u32 w04, u8 b12c) {
    s->_08 = u32(n);
    for (s32 i = 0; i < n; ++i) std::memcpy(&s->layers[i], &layers[i], 0x5e);
    s->_12c = b12c;
    s->kind = u32(layers[0]._54);
    s->_04 = w04;
}

// model_draw_state_free (0x21f9e4, GOW2 0x1813dc) moved to src/engine/render/model_draw_state_free.cpp

}  // namespace gowc::render
