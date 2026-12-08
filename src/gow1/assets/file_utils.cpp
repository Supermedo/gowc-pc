// SuperMedo God of War Collection PC - decompiled GOW1: CFileUtils::LoadFileAsString.
#include "gow1/assets/asset_path.h"
#include "gow1/core/log.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"

namespace gowc::assets {

// @gow1 00111a78 @gow2 00207eb8  the file read in one go into a malloc'd buffer of size + 1 (NUL-terminated), body then
// assigned from it as a C string (so it stops at the first NUL); the size from fstat is returned even when
// the buffer could not be allocated
s64 load_file_as_string(const char* path, string* body) {
    body->erase(0, body->size());
    be<s32> fd;
    fd = 0;
    const s32 err = cellFsOpen(path, 0, &fd, nullptr, 0);
    if (err != 0) {
        if (err != s32(0x80010006))   // CELL_FS_ENOENT
            core::game_log("CFileUtils::LoadFileAsString: %s - PS3 Error: %d\n", path, s64(err));
        return -1;
    }
    CellFsStat st;
    cellFsFstat(fd, &st);
    const s64 size = s64((u64(u32(st.st_size_hi)) << 32) | u32(st.st_size_lo));
    char* buf = static_cast<char*>(sdk::malloc(u32(size + 1)));
    be<u64> nread;
    nread = 0;
    if (buf != nullptr) {   // the PS3 reads and stores the NUL even through a null buffer
        cellFsRead(fd, buf, u64(size), &nread);
        buf[u32(size)] = 0;
    }
    cellFsClose(fd);
    if (buf == nullptr) return size;
    {
        const string tmp(buf);
        *body = tmp;
    }
    sdk::free(buf);
    return size;
}

}  // namespace gowc::assets
