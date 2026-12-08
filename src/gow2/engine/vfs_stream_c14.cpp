// SuperMedo God of War Collection PC - decompiled GOW2: the VFS byte stream base's destructors
// and table (GOW1 src/gow1/vfs/vfs_load.cpp stream_destruct 0x1e7f00 / 0x1e7f0c, stream_destroy 0x1e7ed0, table
// 0x4d7bc0). GOW2's table 0x518318 holds {0x3171d8, 0x3171a8, 0, 0}: read and peek are pure (null slots). Checked
// against the asm.
#include "gow1/mem/heap.h"
#include "gow1/vfs/vfs.h"

namespace gowc::vfs {

void stream_destruct2(Stream* s);
void stream_destroy2(Stream* s);

// @gow2 00518318
extern const StreamVt k_stream_vt2 = {stream_destruct2, stream_destroy2, nullptr, nullptr};

// @gow2 003171d8 @gow2 003171e4  back to the base's table
void stream_destruct2(Stream* s) { s->vt = &k_stream_vt2; }

// @gow2 003171a8  the same, then freed
void stream_destroy2(Stream* s) {
    s->vt = &k_stream_vt2;
    mem::free_checked(s);
}

}  // namespace gowc::vfs
