// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: a buffer owned on a heap (world_level.h
// HeapBuffer; moved from src/gow1/engine/world_class.cpp, the same code in both games).
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 00385c0c @gow2 0041e1bc
void heap_buffer_base_dtor(HeapBuffer* b);
// @gow1 00385bdc @gow2 0041e18c
void heap_buffer_base_destroy_self(HeapBuffer* b);
const HeapBufferVt g_heap_buffer_base_vt = {heap_buffer_base_dtor, heap_buffer_base_destroy_self};   // @gow1 004d50c0 @gow2 00515e58
void heap_buffer_base_dtor(HeapBuffer* b) { b->vt = &g_heap_buffer_base_vt; }
void heap_buffer_base_destroy_self(HeapBuffer* b) {
    b->vt = &g_heap_buffer_base_vt;
    mem::free_checked(b);
}
// @gow1 003865ec @gow2 0041eba0
void heap_buffer_dtor(HeapBuffer* b);
// @gow1 00386584 @gow2 0041eb38
void heap_buffer_destroy_self(HeapBuffer* b);
const HeapBufferVt g_heap_buffer_vt = {heap_buffer_dtor, heap_buffer_destroy_self};   // @gow1 004d50b0 @gow2 00515e48
void heap_buffer_dtor(HeapBuffer* b) {
    b->vt = &g_heap_buffer_vt;
    if (b->data) mem::free_checked(b->data);
    b->vt = &g_heap_buffer_base_vt;
}
void heap_buffer_destroy_self(HeapBuffer* b) {
    heap_buffer_dtor(b);
    mem::free_checked(b);
}

}  // namespace gowc::engine
