// SuperMedo God of War Collection PC - decompiled: a game model instance's draw state freed. Both games
// (moved from src/gow1/render/model_instance.cpp: GOW2's model object destructor 0x2848b4 frees it).
#include "gow1/render/model_instance.h"

#include "gow1/render/draw_context.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

namespace gowc::render {

// @gow1 0021f9e4 @gow2 001813dc  a draw state freed (null: nothing): its render-node handles back, its slots' storage, then
// the state itself (the C heap's)
void model_draw_state_free(ModelDrawState* st) {
    if (!st) return;
    for (s32 i = 0; i < s32(u32(st->cells)); ++i) handles_free(g_draw_context.get(), st->handles[i]);
    if (st->slots.first) mem::free_checked(st->slots.first.get());
    st->slots.end = nullptr;
    st->slots.first = nullptr;
    st->slots.last = nullptr;
    sdk::free(st);
}

}  // namespace gowc::render
