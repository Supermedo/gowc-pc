// SuperMedo God of War Collection PC - decompiled GOW1: teardowns next to
// game_templates.cpp that nothing in GOW1 calls: the break pieces' pool and the creature auras' pool
// destroyed, and the WadInfoGroup template's instance for a definition made.
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"

extern "C" gowc::bep<gowc::vfs::TweakTemplate> g_00561e58;   // the WadInfoGroup template (game_templates.cpp)

namespace gowc::vfs {
void template_make_instance(TweakTemplate* t);   // vfs_b.cpp 0x1ca2c8
}
namespace gowc::engine {
extern mem::Pool* g_break_piece_pool;   // breakable.cpp 0x53a098
}
namespace gowc::game {
extern bep<mem::Pool> g_aura_pool;      // creature_aura.cpp 0x560968

// @gow1 0004ee1c  the break pieces' pool destroyed
void break_piece_pool_destroy() {
    mem::pool_destroy(engine::g_break_piece_pool);
    engine::g_break_piece_pool = nullptr;
}

// @gow1 000bdd18  the creature auras' pool destroyed
void aura_pool_destroy() {
    mem::pool_destroy(g_aura_pool.get());
    g_aura_pool = nullptr;
}

// @gow1 000de3dc  the WadInfoGroup instance numbered by the definition's +0x12 made
void wadinfo_group_make(const u8* def) {
    vfs::TweakTemplate* t = g_00561e58.get();
    t->ref_num = u16(*reinterpret_cast<const be<u16>*>(def + 0x12));
    vfs::template_make_instance(t);
}

}  // namespace gowc::game
