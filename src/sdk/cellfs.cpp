// SuperMedo God of War Collection PC - the PS3 file system (cellFs) on Windows.
//
// PS3 paths map to the player's game copy and host folders:
//   /dev_bdvd/...   the disc: the player's copy (platform/game_copy.h), a folder or a decrypted .iso (read through
//                   sdk/iso_image.h); read-only
//   /app_home/...   the disc's PS3_GAME/USRDIR (where the executables live)
//   /dev_hdd0/...   userdata/dev_hdd0 next to the exe (saves, caches: the only writable place)
// Opening anything on the disc for writing fails with CELL_EROFS: the port never modifies the copy.
// A copy dumped to a FAT32 drive has its big files split into .66600, .66601, ... pieces; they read as one file.
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "platform/linux_compat.h"
namespace {
constexpr int kHostORdOnly = O_RDONLY;
constexpr int kHostOWrOnly = O_WRONLY;
constexpr int kHostORdWr   = O_RDWR;
constexpr int kHostOCreat  = O_CREAT;
constexpr int kHostOExcl   = O_EXCL;
constexpr int kHostOTrunc  = O_TRUNC;
constexpr int kHostOAppend = O_APPEND;
}  // namespace
#undef O_RDONLY
#undef O_WRONLY
#undef O_RDWR
#undef O_ACCMODE
#undef O_CREAT
#undef O_EXCL
#undef O_TRUNC
#undef O_APPEND
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gowc/arena.h"
#include "platform/game_copy.h"
#include "sdk/iso_image.h"
#include "sdk/ps3_api.h"

#ifndef _WIN32
extern "C" void gowc_run_on_arena_stack(void (*fn)(void*), void* arg, gowc::u32 stack_bytes);
#endif

namespace fs = std::filesystem;

namespace gowc::ps3 {

constexpr s32 CELL_OK = 0;
constexpr s32 CELL_EINVAL = s32(0x80010002), CELL_ENOENT = s32(0x80010006), CELL_EISDIR = s32(0x80010012),
              CELL_EEXIST = s32(0x80010014), CELL_EROFS = s32(0x80010026), CELL_EBADF = s32(0x8001002A),
              CELL_EIO = s32(0x8001002B), CELL_EMFILE = s32(0x8001002C), CELL_ENOTDIR = s32(0x8001002E),
              CELL_ENOTEMPTY = s32(0x80010036);
constexpr s32 O_WRONLY = 1, O_RDWR = 2, O_ACCMODE = 3, O_CREAT = 0x40, O_EXCL = 0x80, O_TRUNC = 0x200,
              O_APPEND = 0x400;

namespace {

fs::path exe_dir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(buf).parent_path();
#else
    return gowc::linux_compat::exe_dir();
#endif
}

// the disc image, when the copy is an .iso (its file tree read on first use)
const iso::Image* disc_image() {
    static const iso::Image* img = []() -> const iso::Image* {
        const game_copy::Location& l = game_copy::location();
        if (!l.iso) return nullptr;
        auto* i = new iso::Image;
        std::string err;
        if (!i->open(l.root, &err)) {
            gowc::log("[fs] the disc image cannot be read: %s\n", err.c_str());
            delete i;
            return nullptr;
        }
        return i;
    }();
    return img;
}

fs::path user_root() {
    static fs::path root = exe_dir() / "userdata";
    return root;
}

fs::path from_utf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

// where a PS3 path is: a host file or folder, or a file or folder in the disc image
struct Target {
    fs::path host;                       // (not in the image)
    bool in_image = false;               // on the disc image: `entry` is it, null when it isn't there
    const iso::Entry* entry = nullptr;
    bool ro = false;                     // on the disc
};

// a disc path made plain: '/'-separated, no empty or "." parts, ".." taken back (never above the disc)
std::string clean(const std::string& rel) {
    std::vector<std::string> parts;
    size_t s = 0;
    while (s <= rel.size()) {
        size_t e = rel.find('/', s);
        if (e == std::string::npos) e = rel.size();
        const std::string part = rel.substr(s, e - s);
        if (part == "..") {
            if (!parts.empty()) parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        s = e + 1;
    }
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : "/") + p;
    return out;
}

bool map_path(const char* ps3, Target& t) {
    std::string p = ps3 ? ps3 : "";
    auto strip = [&](const char* prefix) {
        size_t n = std::strlen(prefix);
        if (p.compare(0, n, prefix) == 0 && (p.size() == n || p[n] == '/')) {
            std::string rest = p.substr(n);
            while (!rest.empty() && rest[0] == '/') rest.erase(0, 1);
            return std::optional<std::string>(rest);
        }
        return std::optional<std::string>();
    };
    auto on_disc = [&](std::string rel) {
        const game_copy::Location& l = game_copy::location();
        if (l.root.empty()) return false;
        t.ro = true;
        rel = clean(rel);
        if (l.iso) {
            t.in_image = true;
            t.entry = disc_image() ? disc_image()->find(rel) : nullptr;
            return true;
        }
        // (a flat copy holds PS3_GAME's contents itself)
        if (l.flat && rel.size() >= 8 && _strnicmp(rel.c_str(), "PS3_GAME", 8) == 0 && (rel.size() == 8 || rel[8] == '/'))
            rel.erase(0, rel.size() == 8 ? 8 : 9);
#ifdef _WIN32
        t.host = (l.root / from_utf8(rel)).lexically_normal();
#else
        t.host = gowc::linux_compat::resolve_case_insensitive(l.root, rel).lexically_normal();
#endif
        return true;
    };
    if (auto r = strip("/dev_bdvd")) return on_disc(*r);
    if (auto r2 = strip("/app_home")) return on_disc("PS3_GAME/USRDIR/" + *r2);
    if (auto r3 = strip("/dev_hdd0")) {
        t.host = (user_root() / "dev_hdd0" / from_utf8(*r3)).lexically_normal();
        return true;
    }
    if (auto r4 = strip("/dev_hdd1")) {
        t.host = (user_root() / "dev_hdd1" / from_utf8(*r4)).lexically_normal();
        return true;
    }
    return false;
}

// A PS3 dump made to a FAT32 drive splits every file over 4 GB into pieces named <file>.66600, <file>.66601, ...
// (both games' .psarc archives are). Whether `name` is such a piece (*first: the .66600 one).
bool is_split_piece(const std::string& name, bool* first) {
    const size_t n = name.size();
    if (n < 7 || name.compare(n - 6, 4, ".666") != 0 || !isdigit(u8(name[n - 2])) || !isdigit(u8(name[n - 1])))
        return false;
    if (first) *first = name.compare(n - 2, 2, "00") == 0;
    return true;
}

// the pieces of `p` in order, empty when there are none
std::vector<fs::path> split_pieces(const fs::path& p) {
    std::vector<fs::path> out;
    for (int i = 0; i < 100; ++i) {
        char ext[8];
        std::snprintf(ext, sizeof ext, ".666%02d", i);
        fs::path q = p;
        q += ext;
        std::error_code ec;
        if (!fs::is_regular_file(q, ec)) break;
        out.push_back(q);
    }
    return out;
}

#ifdef _WIN32
using HostFd = HANDLE;
static const HostFd kInvalidFd = INVALID_HANDLE_VALUE;   // (not constexpr: INVALID_HANDLE_VALUE is a cast)
inline void close_host_fd(HostFd h) { CloseHandle(h); }
inline HostFd iso_handle_to_fd(void* h) { return HANDLE(h); }
inline void* fd_to_iso_handle(HostFd h) { return h; }
#else
using HostFd = int;
constexpr HostFd kInvalidFd = -1;
inline void close_host_fd(HostFd h) { ::close(h); }
inline HostFd iso_handle_to_fd(void* h) { return int(intptr_t(h)); }
inline void* fd_to_iso_handle(HostFd h) { return reinterpret_cast<void*>(intptr_t(h)); }
#endif

struct Piece {
    HostFd h;
    u64 start, size;
};

struct File {
    HostFd h = kInvalidFd;
    bool dir = false;
    const iso::Entry* entry = nullptr;          // a file in the disc image (h is a handle on the image)
    std::vector<Piece> pieces;                  // a file split into pieces (h unused)
    u64 split_size = 0;
    u64 pos = 0;                                // the read position of an image file or a split one
    struct Name {
        std::string name;                       // UTF-8
        bool dir;
    };
    std::vector<Name> entries;                  // directories: listing taken at open
    size_t next = 0;
    bool dot_done = false, dotdot_done = false;
    ~File() {
        if (h != kInvalidFd) close_host_fd(h);
        for (const Piece& p : pieces) close_host_fd(p.h);
    }
};

std::mutex g_lock;
std::vector<std::shared_ptr<File>> g_files(256);   // fd 0..2 are reserved like on the PS3

s32 new_fd(std::shared_ptr<File> f) {
    std::lock_guard lk(g_lock);
    for (size_t i = 3; i < g_files.size(); ++i) {
        if (!g_files[i]) {
            g_files[i] = std::move(f);
            return s32(i);
        }
    }
    return -1;
}

std::shared_ptr<File> get(s32 fd) {
    std::lock_guard lk(g_lock);
    return fd >= 0 && size_t(fd) < g_files.size() ? g_files[fd] : nullptr;
}

// opens the pieces of a split file; false (nothing left open) if one can't be opened
bool open_split(File* f, const std::vector<fs::path>& parts) {
    for (const fs::path& q : parts) {
#ifdef _WIN32
        HANDLE h = CreateFileW(q.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                               nullptr);
        LARGE_INTEGER sz{};
        if (h == INVALID_HANDLE_VALUE || !GetFileSizeEx(h, &sz)) {
            gowc::log("[fs] open of the split piece %ls failed (%lu)\n", q.c_str(), GetLastError());
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            for (const Piece& p : f->pieces) CloseHandle(p.h);
            f->pieces.clear();
            return false;
        }
        const u64 piece_sz = u64(sz.QuadPart);
#else
        int h = ::open(q.c_str(), kHostORdOnly);
        struct stat st {};
        if (h < 0 || ::fstat(h, &st) != 0) {
            gowc::log("[fs] open of the split piece %s failed (%d)\n", q.c_str(), errno);
            if (h >= 0) ::close(h);
            for (const Piece& p : f->pieces) ::close(p.h);
            f->pieces.clear();
            return false;
        }
        const u64 piece_sz = u64(st.st_size);
#endif
        f->pieces.push_back({h, f->split_size, piece_sz});
        f->split_size += piece_sz;
    }
    return true;
}

// reads n bytes at off across the pieces; the bytes read, or -1 on an error
int64_t read_split(const File* f, u64 off, void* buf, u64 n) {
    auto* out = static_cast<u8*>(buf);
    u64 total = 0;
    for (const Piece& p : f->pieces) {
        if (total == n) break;
        const u64 at = off + total;
        if (at >= p.start + p.size) continue;
        u64 in = at - p.start;
        while (total < n && in < p.size) {
#ifdef _WIN32
            const DWORD chunk = DWORD(std::min<u64>({n - total, p.size - in, 1u << 30}));
            OVERLAPPED ov{};
            ov.Offset = DWORD(in);
            ov.OffsetHigh = DWORD(in >> 32);
            DWORD got = 0;
            if (!ReadFile(p.h, out + total, chunk, &got, &ov) && GetLastError() != ERROR_HANDLE_EOF) return -1;
            if (got == 0) return int64_t(total);
#else
            const size_t chunk = size_t(std::min<u64>({n - total, p.size - in, 1u << 30}));
            ssize_t r;
            do {
                r = ::pread(p.h, out + total, chunk, off_t(in));
            } while (r < 0 && errno == EINTR);
            if (r < 0) return -1;
            if (r == 0) return int64_t(total);
            const u64 got = u64(r);
#endif
            total += got;
            in += got;
        }
    }
    return int64_t(total);
}

void put_u64(be<u32>& hi, be<u32>& lo, u64 v) {
    hi = u32(v >> 32);
    lo = u32(v);
}

void fill_stat(CellFsStat* sb, bool dir, u64 size, u64 mtime_s) {
    std::memset(sb, 0, sizeof *sb);
    sb->st_mode = dir ? 0040777 : 0100666;
    put_u64(sb->st_atime_hi, sb->st_atime_lo, mtime_s);
    put_u64(sb->st_mtime_hi, sb->st_mtime_lo, mtime_s);
    put_u64(sb->st_ctime_hi, sb->st_ctime_lo, mtime_s);
    put_u64(sb->st_size_hi, sb->st_size_lo, size);
    put_u64(sb->st_blksize_hi, sb->st_blksize_lo, dir ? 0x200 : 0x10000);
}

#ifdef _WIN32
u64 unix_time(const FILETIME& ft) {
    u64 t = (u64(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    return t / 10000000 - 11644473600ull;
}
#endif

}  // namespace

// (PC feature: platform/trophies.cpp keeps the trophies there too)
std::filesystem::path user_data_root() { return user_root(); }

}  // namespace gowc::ps3

using namespace gowc;
using namespace gowc::ps3;

extern "C" {

// @sdk cellFsOpen
s32 cellFsOpen(const char* path, s32 flags, be<s32>* fd, const void*, u64) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    bool write = (flags & O_ACCMODE) != 0 || (flags & (O_CREAT | O_TRUNC | O_APPEND));
    if (write && t.ro) return CELL_EROFS;
    if (t.in_image) {
        if (!t.entry) {
            gowc::log("[fs] open %s failed (not in the disc image)\n", path);
            return CELL_ENOENT;
        }
        if (t.entry->dir) return CELL_EISDIR;
        HostFd h = iso_handle_to_fd(disc_image()->open_handle());
        if (h == kInvalidFd) return CELL_EIO;
        auto f = std::make_shared<File>();
        f->h = h;
        f->entry = t.entry;
        s32 n = new_fd(std::move(f));
        if (n < 0) return CELL_EMFILE;
        *fd = n;
        return CELL_OK;
    }
    const fs::path& p = t.host;
    std::error_code ec;
    if (fs::is_directory(p, ec)) return CELL_EISDIR;
    if (!write && !fs::exists(p, ec)) {
        if (std::vector<fs::path> parts = split_pieces(p); !parts.empty()) {
            auto f = std::make_shared<File>();
            if (!open_split(f.get(), parts)) return CELL_EIO;
            s32 n = new_fd(std::move(f));
            if (n < 0) return CELL_EMFILE;
            gowc::log("[fs] %s: read from %zu split pieces\n", path, parts.size());
            *fd = n;
            return CELL_OK;
        }
    }
    if (write) fs::create_directories(p.parent_path(), ec);
#ifdef _WIN32
    DWORD access = GENERIC_READ | ((flags & O_ACCMODE) ? GENERIC_WRITE : 0);
    DWORD disp = OPEN_EXISTING;
    if (flags & O_CREAT) disp = (flags & O_EXCL) ? CREATE_NEW : ((flags & O_TRUNC) ? CREATE_ALWAYS : OPEN_ALWAYS);
    else if (flags & O_TRUNC) disp = TRUNCATE_EXISTING;
    HANDLE h = CreateFileW(p.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, disp,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        gowc::log("[fs] open %s failed (%lu)\n", path, e);
        return e == ERROR_FILE_EXISTS ? CELL_EEXIST : CELL_ENOENT;
    }
    if (flags & O_APPEND) SetFilePointer(h, 0, nullptr, FILE_END);
#else
    int oflags = (flags & O_ACCMODE) == O_WRONLY ? kHostOWrOnly : (flags & O_ACCMODE) == O_RDWR ? kHostORdWr : kHostORdOnly;
    if (flags & O_CREAT) oflags |= kHostOCreat;
    if (flags & O_EXCL) oflags |= kHostOExcl;
    if (flags & O_TRUNC) oflags |= kHostOTrunc;
    if (flags & O_APPEND) oflags |= kHostOAppend;
    int h = ::open(p.c_str(), oflags, 0666);
    if (h < 0) {
        int e = errno;
        gowc::log("[fs] open %s (%s) failed (%d)\n", path, p.c_str(), e);
        return e == EEXIST ? CELL_EEXIST : CELL_ENOENT;
    }
#endif
    auto f = std::make_shared<File>();
    f->h = h;
    s32 n = new_fd(std::move(f));
    if (n < 0) return CELL_EMFILE;
    *fd = n;
    return CELL_OK;
}

// @sdk cellFsClose
s32 cellFsClose(s32 fd) {
    std::shared_ptr<File> f;
    {
        std::lock_guard lk(g_lock);
        if (fd < 0 || size_t(fd) >= g_files.size() || !g_files[fd] || g_files[fd]->dir) return CELL_EBADF;
        f = std::move(g_files[fd]);
    }
    return CELL_OK;
}

// @sdk cellFsRead
s32 cellFsRead(s32 fd, void* buf, u64 nbytes, be<u64>* nread) {
    auto f = get(fd);
    if (!f || f->dir) return CELL_EBADF;
    if (f->entry) {
        const int64_t got = disc_image()->read(fd_to_iso_handle(f->h), *f->entry, f->pos, buf, nbytes);
        if (got < 0) return CELL_EIO;
        f->pos += u64(got);
        if (nread) *nread = u64(got);
        return CELL_OK;
    }
    if (!f->pieces.empty()) {
        const int64_t got = read_split(f.get(), f->pos, buf, nbytes);
        if (got < 0) return CELL_EIO;
        f->pos += u64(got);
        if (nread) *nread = u64(got);
        return CELL_OK;
    }
    u64 total = 0;
    auto* p = static_cast<u8*>(buf);
    while (total < nbytes) {
#ifdef _WIN32
        DWORD chunk = DWORD(std::min<u64>(nbytes - total, 1u << 30)), got = 0;
        if (!ReadFile(f->h, p + total, chunk, &got, nullptr)) return CELL_EIO;
        total += got;
        if (got < chunk) break;
#else
        size_t chunk = size_t(std::min<u64>(nbytes - total, 1u << 30));
        ssize_t r;
        do {
            r = ::read(f->h, p + total, chunk);
        } while (r < 0 && errno == EINTR);
        if (r < 0) return CELL_EIO;
        total += u64(r);
        if (r == 0) break;
#endif
    }
    if (nread) *nread = total;
    return CELL_OK;
}

// @sdk cellFsWrite
s32 cellFsWrite(s32 fd, const void* buf, u64 nbytes, be<u64>* nwrite) {
    auto f = get(fd);
    if (!f || f->dir || f->entry || !f->pieces.empty()) return CELL_EBADF;
#ifdef _WIN32
    DWORD put = 0;
    if (!WriteFile(f->h, buf, DWORD(nbytes), &put, nullptr)) return CELL_EIO;
    if (nwrite) *nwrite = put;
#else
    ssize_t put;
    do {
        put = ::write(f->h, buf, size_t(nbytes));
    } while (put < 0 && errno == EINTR);
    if (put < 0) return CELL_EIO;
    if (nwrite) *nwrite = u64(put);
#endif
    return CELL_OK;
}

// @sdk cellFsLseek
s32 cellFsLseek(s32 fd, s64 offset, s32 whence, be<u64>* pos) {
    auto f = get(fd);
    if (!f || f->dir) return CELL_EBADF;
    if (whence < 0 || whence > 2) return CELL_EINVAL;   // SEEK_SET, SEEK_CUR, SEEK_END
    if (f->entry || !f->pieces.empty()) {
        const u64 size = f->entry ? f->entry->size : f->split_size;
        const s64 base = whence == 0 ? 0 : whence == 1 ? s64(f->pos) : s64(size);
        if (base + offset < 0) return CELL_EINVAL;
        f->pos = u64(base + offset);
        if (pos) *pos = f->pos;
        return CELL_OK;
    }
#ifdef _WIN32
    LARGE_INTEGER d, n;
    d.QuadPart = offset;
    if (!SetFilePointerEx(f->h, d, &n, DWORD(whence))) return CELL_EINVAL;
    if (pos) *pos = u64(n.QuadPart);
#else
    const int pw = whence == 0 ? SEEK_SET : whence == 1 ? SEEK_CUR : SEEK_END;
    off_t n = ::lseek(f->h, off_t(offset), pw);
    if (n < 0) return CELL_EINVAL;
    if (pos) *pos = u64(n);
#endif
    return CELL_OK;
}

// @sdk cellFsFstat
s32 cellFsFstat(s32 fd, CellFsStat* sb) {
    auto f = get(fd);
    if (!f || f->dir) return CELL_EBADF;
    if (f->entry) {
        fill_stat(sb, false, f->entry->size, u64(f->entry->mtime));
        return CELL_OK;
    }
#ifdef _WIN32
    BY_HANDLE_FILE_INFORMATION fi;
    if (!f->pieces.empty()) {
        if (!GetFileInformationByHandle(f->pieces[0].h, &fi)) return CELL_EIO;
        fill_stat(sb, false, f->split_size, unix_time(fi.ftLastWriteTime));
        return CELL_OK;
    }
    if (!GetFileInformationByHandle(f->h, &fi)) return CELL_EIO;
    fill_stat(sb, false, (u64(fi.nFileSizeHigh) << 32) | fi.nFileSizeLow, unix_time(fi.ftLastWriteTime));
#else
    struct stat st {};
    if (!f->pieces.empty()) {
        if (::fstat(f->pieces[0].h, &st) != 0) return CELL_EIO;
        fill_stat(sb, false, f->split_size, u64(st.st_mtime));
        return CELL_OK;
    }
    if (::fstat(f->h, &st) != 0) return CELL_EIO;
    fill_stat(sb, false, u64(st.st_size), u64(st.st_mtime));
#endif
    return CELL_OK;
}

// @sdk cellFsStat
s32 cellFsStat(const char* path, CellFsStat* sb) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    if (t.in_image) {
        if (!t.entry) return CELL_ENOENT;
        fill_stat(sb, t.entry->dir, t.entry->size, u64(t.entry->mtime));
        return CELL_OK;
    }
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(t.host.c_str(), GetFileExInfoStandard, &a)) {
        u64 size = 0;
        const std::vector<fs::path> parts = split_pieces(t.host);
        for (const fs::path& q : parts) {
            if (!GetFileAttributesExW(q.c_str(), GetFileExInfoStandard, &a)) return CELL_ENOENT;
            size += (u64(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
        }
        if (parts.empty()) return CELL_ENOENT;
        fill_stat(sb, false, size, unix_time(a.ftLastWriteTime));
        return CELL_OK;
    }
    bool dir = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    fill_stat(sb, dir, dir ? 0 : (u64(a.nFileSizeHigh) << 32) | a.nFileSizeLow, unix_time(a.ftLastWriteTime));
#else
    struct stat st {};
    if (::stat(t.host.c_str(), &st) != 0) {
        u64 size = 0;
        const std::vector<fs::path> parts = split_pieces(t.host);
        for (const fs::path& q : parts) {
            if (::stat(q.c_str(), &st) != 0) return CELL_ENOENT;
            size += u64(st.st_size);
        }
        if (parts.empty()) return CELL_ENOENT;
        fill_stat(sb, false, size, u64(st.st_mtime));
        return CELL_OK;
    }
    bool dir = S_ISDIR(st.st_mode);
    fill_stat(sb, dir, dir ? 0 : u64(st.st_size), u64(st.st_mtime));
#endif
    return CELL_OK;
}

// @sdk cellFsFsync
s32 cellFsFsync(s32 fd) {
    auto f = get(fd);
    if (!f || f->dir) return CELL_EBADF;
    if (!f->entry && f->pieces.empty()) {
#ifdef _WIN32
        FlushFileBuffers(f->h);
#else
        ::fsync(f->h);
#endif
    }
    return CELL_OK;
}

// @sdk cellFsOpendir
s32 cellFsOpendir(const char* path, be<s32>* fd) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    auto f = std::make_shared<File>();
    f->dir = true;
    if (t.in_image) {
        if (!t.entry) return CELL_ENOENT;
        if (!t.entry->dir) return CELL_ENOTDIR;
        for (u32 c : t.entry->children) f->entries.push_back({disc_image()->entry(c).name, disc_image()->entry(c).dir});
    } else {
        std::error_code ec;
        if (!fs::exists(t.host, ec)) return CELL_ENOENT;
        if (!fs::is_directory(t.host, ec)) return CELL_ENOTDIR;
        for (auto& e : fs::directory_iterator(t.host, ec)) {
            auto u8 = e.path().filename().u8string();
            std::string name(u8.begin(), u8.end());
            std::error_code e2;
            const bool is_dir = e.is_directory(e2);
            bool first = false;
            if (!is_dir && is_split_piece(name, &first)) {   // a split file is listed once, by its own name
                if (!first) continue;
                name.resize(name.size() - 6);
            }
            f->entries.push_back({name, is_dir});
        }
    }
    s32 n = new_fd(std::move(f));
    if (n < 0) return CELL_EMFILE;
    *fd = n;
    return CELL_OK;
}

// @sdk cellFsReaddir
s32 cellFsReaddir(s32 fd, CellFsDirent* dir, be<u64>* nread) {
    auto f = get(fd);
    if (!f || !f->dir) return CELL_EBADF;
    std::memset(dir, 0, sizeof *dir);
    std::string name;
    u8 type = 1;
    if (!f->dot_done) {
        f->dot_done = true;
        name = ".";
    } else if (!f->dotdot_done) {
        f->dotdot_done = true;
        name = "..";
    } else if (f->next < f->entries.size()) {
        const File::Name& e = f->entries[f->next++];
        name = e.name;
        type = e.dir ? 1 : 2;
    } else {
        *nread = 0;
        return CELL_OK;
    }
    dir->d_type = type;
    dir->d_namlen = u8(std::min<size_t>(name.size(), 255));
    std::memcpy(dir->d_name, name.data(), dir->d_namlen);
    *nread = sizeof(CellFsDirent);
    return CELL_OK;
}

// @sdk cellFsClosedir
s32 cellFsClosedir(s32 fd) {
    std::shared_ptr<File> f;
    {
        std::lock_guard lk(g_lock);
        if (fd < 0 || size_t(fd) >= g_files.size() || !g_files[fd] || !g_files[fd]->dir) return CELL_EBADF;
        f = std::move(g_files[fd]);
    }
    return CELL_OK;
}

// @sdk cellFsMkdir
s32 cellFsMkdir(const char* path, s32) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    if (t.ro) return CELL_EROFS;
    const fs::path& p = t.host;
    std::error_code ec;
    if (fs::exists(p, ec)) return CELL_EEXIST;
    if (!fs::exists(p.parent_path(), ec)) return CELL_ENOENT;
    return fs::create_directory(p, ec) ? CELL_OK : CELL_EIO;
}

// @sdk cellFsRmdir
s32 cellFsRmdir(const char* path) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    if (t.ro) return CELL_EROFS;
    const fs::path& p = t.host;
    std::error_code ec;
    if (!fs::is_directory(p, ec)) return CELL_ENOTDIR;
    if (!fs::is_empty(p, ec)) return CELL_ENOTEMPTY;
    return fs::remove(p, ec) ? CELL_OK : CELL_EIO;
}

// @sdk cellFsUnlink
s32 cellFsUnlink(const char* path) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    if (t.ro) return CELL_EROFS;
    const fs::path& p = t.host;
    std::error_code ec;
    if (fs::is_directory(p, ec)) return CELL_EISDIR;
    return fs::remove(p, ec) ? CELL_OK : CELL_ENOENT;
}

// @sdk cellFsGetFreeSize
s32 cellFsGetFreeSize(const char* path, be<u32>* block_size, be<u64>* block_count) {
    Target t;
    if (!map_path(path, t)) return CELL_ENOENT;
    *block_size = 4096;
    if (t.ro) {   // the disc: nothing free
        *block_count = 0;
        return CELL_OK;
    }
    std::error_code ec;
    fs::create_directories(user_root(), ec);
    auto sp = fs::space(user_root(), ec);
    *block_count = sp.available / 4096;
    return CELL_OK;
}

// Asynchronous reads: one worker thread per request is plenty for a game that keeps a few in flight.
// @sdk cellFsAioInit
s32 cellFsAioInit(const char*) { return CELL_OK; }

// @sdk cellFsAioRead
s32 cellFsAioRead(CellFsAio* aio, be<s32>* id, void (*func)(CellFsAio* aio, s32 err, s32 id, u64 size)) {
    static std::atomic<s32> next_id{1};
    s32 req = next_id++;
    *id = req;
    std::thread([aio, req, func] {
        s32 fd = s32(u32(aio->fd));
        auto f = get(fd);
        s32 err = CELL_OK;
        u64 got = 0;
        if (!f || f->dir) {
            err = CELL_EBADF;
        } else if (f->entry) {
            const int64_t n = disc_image()->read(fd_to_iso_handle(f->h), *f->entry, aio->offset, aio->buf.get(), u64(aio->size));
            if (n < 0) err = CELL_EIO;
            else got = u64(n);
        } else if (!f->pieces.empty()) {
            const int64_t n = read_split(f.get(), aio->offset, aio->buf.get(), u64(aio->size));
            if (n < 0) err = CELL_EIO;
            else got = u64(n);
        } else {
#ifdef _WIN32
            OVERLAPPED ov{};
            u64 off = aio->offset;
            ov.Offset = DWORD(off);
            ov.OffsetHigh = DWORD(off >> 32);
            DWORD n = 0;
            if (!ReadFile(f->h, aio->buf.get(), DWORD(u64(aio->size)), &n, &ov) &&
                GetLastError() != ERROR_HANDLE_EOF)
                err = CELL_EIO;
            got = n;
#else
            u64 off = aio->offset;
            u64 want = u64(aio->size);
            auto* out = static_cast<u8*>(aio->buf.get());
            while (got < want) {
                ssize_t r;
                do {
                    r = ::pread(f->h, out + got, size_t(want - got), off_t(off + got));
                } while (r < 0 && errno == EINTR);
                if (r < 0) { err = CELL_EIO; break; }
                if (r == 0) break;
                got += u64(r);
            }
#endif
        }
#ifdef _WIN32
        if (func) func(aio, err, req, got);
#else
        if (func) {
            struct Ctx {
                void (*fn)(CellFsAio*, s32, s32, u64);
                CellFsAio* aio;
                s32 err;
                s32 req;
                u64 got;
            } ctx{func, aio, err, req, got};
            gowc_run_on_arena_stack([](void* p) {
                auto* c = static_cast<Ctx*>(p);
                c->fn(c->aio, c->err, c->req, c->got);
            }, &ctx, 512u << 10);
        }
#endif
    }).detach();
    return CELL_OK;
}

// @sdk cellFsAioCancel
s32 cellFsAioCancel(s32) { return CELL_EINVAL; }   // requests run to completion immediately

}  // extern "C"
