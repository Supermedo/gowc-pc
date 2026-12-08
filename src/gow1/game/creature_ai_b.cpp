// SuperMedo God of War Collection PC - decompiled GOW1: a creature AI state's animation
// renamed (rope/creature_grab.cpp gives a grabbed creature the grab's own clips), next to creature_ai.cpp.
#include "gow1/engine/name_hash.h"
#include "gowc/types.h"

namespace gowc::engine {
void upper_copy_ext(char* dst, const char* src);   // 0x1b69ac subsystems.cpp (24 chars, upper-cased)
}

namespace gowc::game {

struct CreatureAiState;   // creature_ai.cpp (0x1c bytes; +4 the animation id)
void creature_ai_state_resolve(CreatureAiState* s, u8* anims);   // 0x12704 creature_ai.cpp

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// state `id` of a kind's array (CreatureAi +8 + 4 * kind) gets the animation named `name` (upper-cased,
// hashed with its case) and finds it again in the AI's animation set (+4)
void rename(u8* ai, u8* states, u32 id, const char* name) {
    u8* s = states + id * 0x1c;
    char buf[0x28];
    engine::upper_copy_ext(buf, name);
    at<be<u32>>(s, 4) = engine::name_hash_cased(buf, 0);
    creature_ai_state_resolve(reinterpret_cast<CreatureAiState*>(s), ptr<u8>(u32(at<be<u32>>(ai, 4))));
}
}  // namespace

// @gow1 00012798  state `id` of every kind that has an array (the four at CreatureAi +8)
void creature_ai_state_rename_all(u8* ai, u32 id, const char* name) {
    for (u32 off = 0; off <= 0xc; off += 4) {
        const u32 arr = u32(at<be<u32>>(ai, 8 + off));
        if (arr != 0) rename(ai, ptr<u8>(arr), id, name);
    }
}

// @gow1 00012868  state `id` of kind `kind` (its array must exist)
void creature_ai_state_rename(u8* ai, s32 kind, u32 id, const char* name) {
    rename(ai, ptr<u8>(u32(at<be<u32>>(ai, 8 + 4 * kind))), id, name);
}

}  // namespace gowc::game
