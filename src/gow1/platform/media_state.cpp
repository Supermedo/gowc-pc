// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the media state object (0x6d0730), the game's
// fios::allocator subclass. FIOS allocates through it from the game heap at 0x69952c.
#include "gow1/platform/media.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_006d0730[];
}

namespace gowc::media {

namespace {
void* pure_allocate(fios::allocator*, u32, u32, const char*, s32) { sdk::pure_virtual_called(); }
void pure_deallocate(fios::allocator*, void*, u32, const char*, s32) { sdk::pure_virtual_called(); }
void* pure_reallocate(fios::allocator*, void*, u32, u32, const char*, s32) { sdk::pure_virtual_called(); }
}  // namespace

void allocator_base_dtor(fios::allocator* a);
void allocator_base_destroy(fios::allocator* a);

// @gow1 004d69d0  cell::fios::allocator (abstract)
const fios::AllocatorVt g_fios_allocator_vt = {
    pure_allocate, pure_deallocate, pure_reallocate, allocator_base_dtor, allocator_base_destroy,
};

// @gow1 003938dc @gow2 0042b12c
void allocator_base_dtor(fios::allocator* a) { a->vt = &g_fios_allocator_vt; }
// @gow1 003938ac @gow2 0042b0fc  (GOW2 0x42de50, the same code, is an emitter destructor: src/gow2/particle/emitter2.cpp)
void allocator_base_destroy(fios::allocator* a) {
    a->vt = &g_fios_allocator_vt;
    mem::free_checked(a);
}

// @gow1 00393f8c @gow2 0042b7dc  flags bits 0-4: log2 of the alignment
static void* media_allocate(fios::allocator*, u32 size, u32 flags, const char*, s32) {
    return mem::heap_alloc(mem::g_heaps.bp, size, 1u << (flags & 31));
}
// @gow1 00393f64 @gow2 0042b7b4
static void media_deallocate(fios::allocator*, void* p, u32, const char*, s32) { mem::free(p); }
// @gow1 00393868 @gow2 0042dc50 @gow2 0042dc5c @gow2 0042dc68 @gow2 0042b0b8  (not supported: always fails)
static void* media_reallocate(fios::allocator*, void*, u32, u32, const char*, s32) { return nullptr; }
// @gow1 00393fcc @gow2 0042b81c @gow1 001bfb28 @gow2 002b44ec  @gow1 001bfab8 @gow2 002b447c
static void media_dtor(fios::allocator* a) { a->vt = &g_fios_allocator_vt; }
// @gow1 003938e8 @gow2 0042b138
static void media_destroy(fios::allocator* a) {
    a->vt = &g_fios_allocator_vt;
    mem::free_checked(a);
}

// @gow1 004d69b0 @gow2 00517480
const fios::AllocatorVt g_media_allocator_vt = {
    media_allocate, media_deallocate, media_reallocate, media_dtor, media_destroy,
};

// @gow1 001beb44 @gow2 002b3508 @gow1 001beb1c @gow2 002b34e0
void media_state_construct(MediaState* m) {
    m->psarc = nullptr;
    m->vt = &g_media_allocator_vt;
    m->ps3media = nullptr;
    m->_08 = 0;
    m->decompressor = nullptr;
    m->dearchiver = nullptr;
    m->scheduler = nullptr;
}

// @gow1 001bfac4 @gow2 002b4488
static void media_state_init_and_destruction(int initialize, int priority) {
    auto* m = reinterpret_cast<MediaState*>(g_006d0730);
    if (initialize == 1) {
        if (priority == 0xffff) media_state_construct(m);
    } else if (initialize == 0 && priority == 0xffff) {
        media_dtor(reinterpret_cast<fios::allocator*>(m));
    }
}
// @gow1 001bfb18 @gow2 002b44dc
void media_state_static_init() { media_state_init_and_destruction(1, 0xffff); }
// @gow1 001bfb08 @gow2 002b44cc
void media_state_static_term() { media_state_init_and_destruction(0, 0xffff); }

}  // namespace gowc::media
