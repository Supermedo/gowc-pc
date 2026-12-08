// SuperMedo God of War Collection PC - newlib cellFs / TTY FD wrappers (0x326e7c+).
// CRT open/close/read/write/lseek map onto sdk/cellfs.cpp and host stdio for fd 0–2.
#include <cstdio>
#include <cstring>

#include "gowc/types.h"
#include "sdk/ps3_api.h"

extern "C" {
gowc::s32* fn_0031b108();
}

namespace gowc::ps3std {

using gowc::ps3::CellFsDirent;
using gowc::ps3::CellFsStat;

namespace {

constexpr s32 k_einval = s32(0x80010002);
constexpr s32 k_enull = s32(0x8001000D);
constexpr s32 k_ebadf = s32(0x8001002A);
constexpr s32 k_o_creat = 0x40;

s32 set_err(s32 cell_err) {
    if (cell_err == 0) return 0;
    if (s32* e = fn_0031b108()) *e = cell_err;
    return -1;
}

s32 fail(s32 cell_err) {
    if (s32* e = fn_0031b108()) *e = cell_err;
    return -1;
}

// Host-side FD attribute table (PS3 BSS at 0x810d68); crt_start clears it.
constexpr u32 k_fd_slots = 0x100;
s32 g_fd_flag[k_fd_slots];
s32 g_fd_aux[k_fd_slots];
s32 g_fd_stdin = 0, g_fd_stdout = 1, g_fd_stderr = 2;

}  // namespace

// newlib `struct stat` field layout expected by the CRT (72-byte object).
struct NewlibStat {
    u32 pad0[2];
    s32 mode;
    u32 pad_nlink;
    s32 uid;
    s32 gid;
    u32 pad_rdev;
    u32 pad7;
    u64 size;
    u64 atime;
    u64 mtime;
    u64 ctime;
    u32 blksize;
    u32 pad_blocks;
};
static_assert(sizeof(NewlibStat) == 72);

struct DirState {
    s32 fd;
    void* buf;
    s32 index;
    s32 capacity;
    s32 err;
};

// cellFsStat → newlib stat.
// @gow1 00326e7c @gow2 00375c34
void stat_from_cellfs(const CellFsStat* src, NewlibStat* dst) {
    std::memset(dst, 0, sizeof(*dst));
    dst->mode = s32(src->st_mode);
    dst->uid = s32(src->st_uid);
    dst->gid = s32(src->st_gid);
    dst->atime = (u64(u32(src->st_atime_hi)) << 32) | u32(src->st_atime_lo);
    dst->mtime = (u64(u32(src->st_mtime_hi)) << 32) | u32(src->st_mtime_lo);
    dst->ctime = (u64(u32(src->st_ctime_hi)) << 32) | u32(src->st_ctime_lo);
    dst->size = (u64(u32(src->st_size_hi)) << 32) | u32(src->st_size_lo);
    dst->blksize = u32(src->st_blksize_lo);  // PS3 stores blksize as hi/lo; CRT uses low word
}

// cellFsGetFreeSize-ish (LV2 0x342): unused; report success.
// @gow1 00326f08 @gow2 00375cc0
s32 fs_get_free_size() { return 0; }

// utime-ish (LV2 0x32f): null times → EINVAL; otherwise no-op success.
// @gow1 00326f5c @gow2 00375d14
s32 fs_utime(const char* /*path*/, const void* times) {
    if (!times) return fail(k_enull);
    return 0;
}

// rename (0x32b) - no cellFsRename in the SDK yet; unused by the game.
// @gow1 00326ff0 @gow2 00375da8
s32 fs_rename(const char* /*from*/, const char* /*to*/) { return 0; }

// unlink.
// @gow1 00327044 @gow2 00375dfc
s32 fs_unlink(const char* path) { return set_err(cellFsUnlink(path)); }

// stat(path, buf).
// @gow1 00327098 @gow2 00375e50
s32 fs_stat(const char* path, NewlibStat* out) {
    CellFsStat sb{};
    s32 e = cellFsStat(path, &sb);
    if (e) return set_err(e);
    stat_from_cellfs(&sb, out);
    return 0;
}

// fstat(fd, buf).
// @gow1 00327114 @gow2 00375ecc
s32 fs_fstat(s32 fd, NewlibStat* out) {
    CellFsStat sb{};
    s32 e = cellFsFstat(fd, &sb);
    if (e) return set_err(e);
    stat_from_cellfs(&sb, out);
    return 0;
}

// @gow1 00327190 @gow2 00375f48
s32 fs_link(const char* /*a*/, const char* /*b*/) { return 0; }

// @gow1 003271e4 @gow2 00375f9c
s32 fs_symlink(const char* /*a*/, const char* /*b*/) { return 0; }

// ftruncate-ish (0x334): stdin/out/err → EBADF.
// @gow1 00327238 @gow2 00375ff0
s32 fs_ftruncate(u32 fd, s64 /*len*/) {
    if (fd <= 2) return fail(k_ebadf);
    return 0;
}

// rmdir.
// @gow1 003272b8 @gow2 00376070
s32 fs_rmdir(const char* path) { return set_err(cellFsRmdir(path)); }

// mkdir.
// @gow1 0032730c @gow2 003760c4
s32 fs_mkdir(const char* path, s32 mode) { return set_err(cellFsMkdir(path, mode)); }

// chmod-ish (0x32e).
// @gow1 00327360 @gow2 00376118
s32 fs_chmod(const char* /*path*/, s32 /*mode*/) { return 0; }

// lseek64.
// @gow1 003273b4 @gow2 0037616c
s64 fs_lseek64(u32 fd, s64 off, s32 whence) {
    if (fd <= 2) {
        fail(k_ebadf);
        return -1;
    }
    be<u64> pos = 0;
    s32 e = cellFsLseek(s32(fd), off, whence, &pos);
    if (e) {
        set_err(e);
        return -1;
    }
    return s64(u64(pos));
}

// close - fds 0–2 are no-ops.
// @gow1 0032743c @gow2 003761f4
s32 fs_close(u32 fd) {
    if (fd <= 2) return 0;
    return set_err(cellFsClose(s32(fd)));
}

// fsync / aio-ish (0x331); host flush when it is a real fd.
// @gow1 003274a0 @gow2 00376258
s32 fs_fsync(s32 fd) {
    if (fd > 2) return set_err(cellFsFsync(fd));
    return 0;
}

// open - returns fd or -1.
// @gow1 00327520 @gow2 003762d8
s32 fs_open(const char* path, s32 flags, s32 mode) {
    be<s32> fd = -1;
    const void* arg = nullptr;
    u64 asz = 0;
    be<s32> mode_be = mode;
    if (flags & k_o_creat) {
        arg = &mode_be;
        asz = sizeof(mode_be);
    }
    s32 e = cellFsOpen(path, flags, &fd, arg, asz);
    if (e) {
        set_err(e);
        return -1;
    }
    return s32(fd);
}

// opendir state machine (LV2 0x325/0x326). Unused by game paths we own.
// @gow1 003275b8 @gow2 00376370
void* fs_opendir(DirState* d) {
    if (!d) {
        fail(k_enull);
        return nullptr;
    }
    if (d->err) {
        fail(k_ebadf);
        return nullptr;
    }
    if (d->index >= d->capacity) return nullptr;
    be<u64> nread = 0;
    auto* ent = reinterpret_cast<CellFsDirent*>(static_cast<u8*>(d->buf) + d->index * 0x10c);
    s32 e = cellFsReaddir(d->fd, ent, &nread);
    if (e || u64(nread) == 0) {
        if (e) set_err(e);
        return nullptr;
    }
    d->index += 1;
    return ent;
}

// closedir.
// @gow1 00327734 @gow2 003764ec
s32 fs_closedir(DirState* d) {
    if (!d) return fail(k_enull);
    if (d->err) return fail(k_ebadf);
    s32 e = cellFsClosedir(d->fd);
    return set_err(e);
}

// readdir into caller buffer (LV2 0x325/0x326 path). Stub unused.
// @gow1 0032783c @gow2 003765f4
void* fs_readdir_raw(s32 /*fd*/, void* /*buf*/, s64* /*n*/) { return nullptr; }

// lseek (32-bit position).
// @gow1 00327a78 @gow2 00376830
s32 fs_lseek(u32 fd, s32 off, s32 whence) {
    s64 r = fs_lseek64(fd, off, whence);
    return s32(r);
}

// @gow1 00327b04 @gow2 003768bc
s32 fs_link2(const char* a, const char* b) { return fs_link(a, b); }

// @gow1 00327b58 @gow2 00376910
s32 fs_symlink2(const char* a, const char* b) { return fs_symlink(a, b); }

// read - stdin via host getc loop; stdout/stderr rejected; else cellFsRead.
// @gow1 00327bac @gow2 00376964
s32 fs_read(s32 fd, void* buf, u32 nbytes) {
    if (fd == 0) {
        if (!buf) return fail(k_enull);
        if (nbytes == 0) return 0;
        auto* out = static_cast<char*>(buf);
        u32 got = 0;
        while (got < nbytes) {
            int c = std::fgetc(stdin);
            if (c == EOF) break;
            if (c == '\r') c = '\n';
            out[got++] = char(c);
            if (c == '\n') break;
        }
        return s32(got);
    }
    if (fd == 1 || fd == 2) return fail(k_einval);
    be<u64> nread = 0;
    s32 e = cellFsRead(fd, buf, nbytes, &nread);
    if (e) {
        set_err(e);
        return -1;
    }
    return s32(u64(nread));
}

// write - stdout/stderr via host FILE*; stdin rejected; else cellFsWrite.
// @gow1 00327dbc @gow2 00376b74
s32 fs_write(s32 fd, const void* buf, u32 nbytes) {
    if (fd == 1 || fd == 2) {
        if (!buf) return fail(k_enull);
        FILE* out = fd == 1 ? stdout : stderr;
        size_t w = std::fwrite(buf, 1, nbytes, out);
        return s32(w);
    }
    if (fd == 0) return fail(k_einval);
    be<u64> nwrite = 0;
    s32 e = cellFsWrite(fd, buf, nbytes, &nwrite);
    if (e) {
        set_err(e);
        return -1;
    }
    return s32(u64(nwrite));
}

// FD table init (crt_start).
// @gow1 00327ef4 @gow2 00376cac
void fd_table_init() {
    g_fd_stdin = 0;
    g_fd_stdout = 1;
    g_fd_stderr = 2;
    for (u32 i = 0; i < k_fd_slots; ++i) {
        g_fd_flag[i] = -1;
        g_fd_aux[i] = 0;
    }
}

// @gow1 00327f58 @gow2 00376d10
void fd_table_nop() {}

void lock_stdio_slot(s32 idx);     // libc_locks.cpp (0x32300c)
void unlock_stdio_slot(s32 idx);   // libc_locks.cpp (0x322f90)

// Free an FD table slot under stdio lock 4.
// @gow1 00327f5c @gow2 00376d14
void fd_table_free(u32 slot) {
    lock_stdio_slot(4);
    if (slot < k_fd_slots) g_fd_flag[slot] = -1;
    unlock_stdio_slot(4);
}

// Allocate an FD table slot; returns index or -1.
// @gow1 00327fbc @gow2 00376d74
s32 fd_table_alloc(s32 flag, s32 aux) {
    lock_stdio_slot(4);
    for (u32 i = 0; i < k_fd_slots; ++i) {
        if (g_fd_flag[i] == -1) {
            g_fd_flag[i] = flag;
            g_fd_aux[i] = aux;
            unlock_stdio_slot(4);
            return s32(i);
        }
    }
    unlock_stdio_slot(4);
    return -1;
}

}  // namespace gowc::ps3std

extern "C" {
void fn_00326e7c(const gowc::ps3::CellFsStat* src, void* dst) {
    gowc::ps3std::stat_from_cellfs(src, static_cast<gowc::ps3std::NewlibStat*>(dst));
}
gowc::s32 fn_00326f08() { return gowc::ps3std::fs_get_free_size(); }
gowc::s32 fn_00326f5c(const char* path, const void* times) { return gowc::ps3std::fs_utime(path, times); }
gowc::s32 fn_00326ff0(const char* a, const char* b) { return gowc::ps3std::fs_rename(a, b); }
gowc::s32 fn_00327044(const char* path) { return gowc::ps3std::fs_unlink(path); }
gowc::s32 fn_00327098(const char* path, void* st) {
    return gowc::ps3std::fs_stat(path, static_cast<gowc::ps3std::NewlibStat*>(st));
}
gowc::s32 fn_00327114(gowc::s32 fd, void* st) {
    return gowc::ps3std::fs_fstat(fd, static_cast<gowc::ps3std::NewlibStat*>(st));
}
gowc::s32 fn_00327190(const char* a, const char* b) { return gowc::ps3std::fs_link(a, b); }
gowc::s32 fn_003271e4(const char* a, const char* b) { return gowc::ps3std::fs_symlink(a, b); }
gowc::s32 fn_00327238(gowc::u32 fd, gowc::s64 len) { return gowc::ps3std::fs_ftruncate(fd, len); }
gowc::s32 fn_003272b8(const char* path) { return gowc::ps3std::fs_rmdir(path); }
gowc::s32 fn_0032730c(const char* path, gowc::s32 mode) { return gowc::ps3std::fs_mkdir(path, mode); }
gowc::s32 fn_00327360(const char* path, gowc::s32 mode) { return gowc::ps3std::fs_chmod(path, mode); }
gowc::s64 fn_003273b4(gowc::u32 fd, gowc::s64 off, gowc::s32 whence) {
    return gowc::ps3std::fs_lseek64(fd, off, whence);
}
gowc::s32 fn_0032743c(gowc::u32 fd) { return gowc::ps3std::fs_close(fd); }
gowc::s32 fn_003274a0(gowc::s32 fd) { return gowc::ps3std::fs_fsync(fd); }
gowc::s32 fn_00327520(const char* path, gowc::s32 flags, gowc::s32 mode) {
    return gowc::ps3std::fs_open(path, flags, mode);
}
void* fn_003275b8(void* d) { return gowc::ps3std::fs_opendir(static_cast<gowc::ps3std::DirState*>(d)); }
gowc::s32 fn_00327734(void* d) { return gowc::ps3std::fs_closedir(static_cast<gowc::ps3std::DirState*>(d)); }
void* fn_0032783c(gowc::s32 fd, void* buf, gowc::s64* n) { return gowc::ps3std::fs_readdir_raw(fd, buf, n); }
gowc::s32 fn_00327a78(gowc::u32 fd, gowc::s32 off, gowc::s32 whence) {
    return gowc::ps3std::fs_lseek(fd, off, whence);
}
gowc::s32 fn_00327b04(const char* a, const char* b) { return gowc::ps3std::fs_link2(a, b); }
gowc::s32 fn_00327b58(const char* a, const char* b) { return gowc::ps3std::fs_symlink2(a, b); }
gowc::s32 fn_00327bac(gowc::s32 fd, void* buf, gowc::u32 n) { return gowc::ps3std::fs_read(fd, buf, n); }
gowc::s32 fn_00327dbc(gowc::s32 fd, const void* buf, gowc::u32 n) {
    return gowc::ps3std::fs_write(fd, buf, n);
}
void fn_00327ef4() { gowc::ps3std::fd_table_init(); }
void fn_00327f58() { gowc::ps3std::fd_table_nop(); }
void fn_00327f5c(gowc::u32 slot) { gowc::ps3std::fd_table_free(slot); }
gowc::s32 fn_00327fbc(gowc::s32 flag, gowc::s32 aux) { return gowc::ps3std::fd_table_alloc(flag, aux); }
}
