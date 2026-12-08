// SuperMedo God of War Collection PC - decompiled GOW1: static initializer of boost::regex's memory block
// cache (regex_support.cpp): construction does nothing; destruction frees every cached block.
#include "gow1/assets/regex_support.h"
#include "gow1/mem/heap.h"

namespace gowc::assets {

// @gow1 002d016c @gow2 001ef22c
static void pool_init_and_destruction(int initialize, int priority) {
    if (initialize != 0 || priority != 0xffff)
        return;
    while (MemBlockNode* block = g_mem_block_cache.next.get()) {
        g_mem_block_cache.next = block->next;
        mem::free_checked(block);
    }
}
// @gow1 002d0200 @gow2 001ef2c0
void pool_static_init() { pool_init_and_destruction(1, 0xffff); }
// @gow1 002d01f0 @gow2 001ef2b0
void pool_static_term() { pool_init_and_destruction(0, 0xffff); }

}  // namespace gowc::assets
