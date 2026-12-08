// SuperMedo God of War Collection PC - decompiled GOW1: model files.
//
// 'cmdl' assets are one mesh each: a version word, the vertex attributes, the index list, the materials
// and the draw ranges (streams). 'cgmd' assets ("game models") are a grid of meshes, each a cmdl inside
// the file. Level records of class 15, kind 3, are game models (engine/model_record.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/assets/embedded_asset.h"
#include "gow1/render/mesh.h"

namespace gowc::core {
struct Reader;
}

namespace gowc::render {

// a game model (0x24 bytes, vtable 0x4d8198): a grid of meshes (null where a cell is empty)
struct GameModel {
    bep<const void> vt;                  // 0x00
    be<u32> dims[3];                     // 0x04 the grid's size
    be<u32> per_cell;                    // 0x10 meshes per cell
    ps3std::vector<bep<Mesh>> meshes;    // 0x14 dims[0] * dims[1] * dims[2] * per_cell
};
GOWC_SIZE(GameModel, 0x24);

// an instance of a game model (0x18 bytes)
struct GameModelInstance {
    be<u32> dims[3];          // 0x00 the model's
    be<u32> per_cell;         // 0x0c the model's
    bep<GameModel> model;     // 0x10
    be<u32> _14;              // 0x14
};
GOWC_SIZE(GameModelInstance, 0x18);

GameModelInstance* game_model_instance_new(GameModel* m);   // 0x21f96c

// the factories' result holder (a raw pointer: constructor clears it, destructor does nothing)
void asset_result_init(bep<assets::AssetObject>* r);       // 0x2c0d94
void asset_result_destruct(bep<assets::AssetObject>* r);   // 0x2c0da4

void bounds_read(Bounds* b, core::Reader* r);                         // 0x2d2d50
void read_index_list(ps3std::vector<be<u32>>* v, core::Reader* r);    // 0x26790c
void mesh_stream_read(MeshStream* s, core::Reader* r);                // 0x21a1ac

void mesh_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result);         // 0x218544 'cmdl'
void game_model_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result);   // 0x215ee8 'cgmd'
// a game model from a level record's payload (an unnamed 'cgmd' file)
u32 game_model_load(u8* data, s32 size);   // 0x21fab4

}  // namespace gowc::render
