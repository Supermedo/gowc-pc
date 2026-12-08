// SuperMedo God of War Collection PC - decompiled GOW1: a model_draw piece with no
// caller left in GOW1: a table of heap blocks freed.
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {
// a block (+0x10) with a table of `count` (+4) heap pointers (+8) made alongside it
struct BlockTable {
    be<u32> _00;
    be<s32> count;            // 0x04
    bep<bep<void>> entries;   // 0x08
    be<u32> _0c;
    bep<void> block;          // 0x10
};
}  // namespace

// Every entry of the table freed and cleared, then the block itself (nothing when there is no block)
// @gow1 0018d8b8 @gow2 00282dd8
void block_table_free(void* table) {
    auto* t = static_cast<BlockTable*>(table);
    if (!t->block) return;
    const s32 n = t->count;
    for (s32 i = 0; i != n; ++i) {
        void* e = t->entries.get()[i].get();
        if (!e) continue;
        mem::free(e);
        t->entries.get()[i] = nullptr;
    }
    mem::free(t->block.get());
    t->block = nullptr;
}

}  // namespace gowc::engine
