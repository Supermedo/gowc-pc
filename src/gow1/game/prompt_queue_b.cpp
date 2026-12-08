// SuperMedo God of War Collection PC - decompiled GOW1: the choice prompt request (the
// prompt queue is game_start.cpp's page queue, 0xa26b8).
#include "gow1/game/game_object.h"

namespace gowc::game {

void page_queue_push(const void* req);   // 0xa26b8 game_start.cpp

namespace {
// the request as it is built on the stack (only the first three words are written; game_flow.cpp reads it)
struct ChoiceQueued {
    be<s32> prompt;   // 0x00 -1
    be<s32> choice;   // 0x04
    be<s32> held;     // 0x08 -1
    u8 _0c[0x14];     // (not written)
};
GOWC_SIZE(ChoiceQueued, 0x20);
}  // namespace

// @gow1 000a2820  choice prompt `id` queued, unless it is the one up (the Game's +0x152c)
void prompt_queue_choice(s32 id) {
    const s32 up = s32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_game_statics.game.get()) + 0x152c));
    if (up == id) return;
    ChoiceQueued r{};
    r.choice = id;
    r.prompt = -1;
    r.held = -1;
    page_queue_push(&r);
}

}  // namespace gowc::game
