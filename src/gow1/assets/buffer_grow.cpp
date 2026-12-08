// SuperMedo God of War Collection PC - decompiled GOW1: boost::re_detail::raw_storage::resize, the growable
// byte buffer boost::regex compiles its state machine into (also used by the regex code at 0x40b850..).
#include "gow1/assets/raw_storage.h"

#include <cstring>

#include "gow1/assets/std_error.h"
#include "gow1/mem/heap.h"

namespace gowc::assets {

// @gow1 002d1800 @gow2 001f08c0  raw_storage::resize(n): grow to at least n bytes (doubling from the current capacity, 1024
// for an empty buffer), rounded up to 4 bytes; copies the used bytes over and frees the old block. A failed
// allocation raises "Error: critical regex++ failure in: ptr" (which returns in this build) and then copies
// into the null block, as the PS3 code does.
void raw_storage_resize(RawStorage* self, u32 n) {
    u32 newsize = self->start ? u32(self->last.addr) - u32(self->start.addr) : 1024;
    while (newsize < n) newsize *= 2;
    u32 datasize = u32(self->end.addr) - u32(self->start.addr);
    newsize = (newsize + 3) & ~3u;   // padding_mask

    u8* ptr = static_cast<u8*>(mem::alloc(newsize));
    if (ptr == nullptr) regex_critical_failure("ptr");
    std::memcpy(ptr, self->start.get(), datasize);   // @lib gow1 0031c028 memcpy @lib gow2 0036ade0 memcpy
    mem::free_checked(self->start.get());

    self->start = ptr;
    self->end = ptr + datasize;
    self->last = ptr + newsize;
}

}  // namespace gowc::assets
