// SuperMedo God of War Collection PC - decompiled GOW1: the game model's class (vtable 0x4d8198). The
// struct and its 'cgmd' factory are in model_file.h.
#pragma once
#include "gow1/render/model_file.h"

namespace gowc::render {

struct GameModelVt {
    void (*dtor)(GameModel* self);      // 0x00
    void (*destroy)(GameModel* self);   // 0x04
};
extern const GameModelVt g_game_model_vt;   // 0x4d8198

void game_model_construct(GameModel* gm);   // 0x215eb8 (an empty model)
void game_model_destruct(GameModel* gm);    // 0x215b60 (destroys every mesh)
void game_model_destroy(GameModel* gm);     // 0x215d80 (destruct, then free)

}  // namespace gowc::render
