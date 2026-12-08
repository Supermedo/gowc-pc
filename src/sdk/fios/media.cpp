// SuperMedo God of War Collection PC - FIOS replacement: ps3media, the bottom media layer. Requests are
// executed with cellFs (src/sdk/cellfs.cpp), the path being the media's root followed by the op's path.
#include <cstring>
#include <mutex>
#include <string>

#include "sdk/fios/fios_internal.h"
#include "sdk/ps3_api.h"

namespace gowc::fios {

namespace {

// cellFs open flags
constexpr s32 kFsRdonly = 0, kFsWronly = 1, kFsRdwr = 2, kFsCreat = 0100, kFsTrunc = 01000, kFsAppend = 02000;
constexpr s32 kFsModeTypeMask = 0170000, kFsModeDir = 0040000;

struct Ps3MediaImpl {
    std::mutex lock;   // a read is a seek and a read on the shared descriptor
};

Ps3MediaImpl* impl_of(media* m) { return static_cast<Ps3MediaImpl*>(static_cast<ps3media*>(m)->impl); }

// root + path without a doubled '/'
std::string full_path(const ps3media* m, const char* path) {
    std::string p = m->root;
    if (!p.empty() && p.back() == '/' && path[0] == '/') p.pop_back();
    p += path;
    return p;
}

s32 fs_flags(u32 flags) {
    s32 f = kFsRdonly;
    switch (flags & kO_RDWR) {
    case kO_WRONLY: f = kFsWronly; break;
    case kO_RDWR: f = kFsRdwr; break;
    default: break;
    }
    if (flags & kO_CREAT) f |= kFsCreat;
    if (flags & kO_TRUNC) f |= kFsTrunc;
    if (flags & kO_APPEND) f |= kFsAppend;
    return f;
}

s64 stat_size(const CellFsStat& st) { return s64((u64(u32(st.st_size_hi)) << 32) | u32(st.st_size_lo)); }
bool stat_is_dir(const CellFsStat& st) { return (s32(st.st_mode) & kFsModeTypeMask) == kFsModeDir; }

void ps3media_execute(media* self, MediaRequest* r) {
    auto* m = static_cast<ps3media*>(self);
    switch (r->kind) {
    case kMediaOpen: {
        std::string p = full_path(m, r->path);
        be<s32> fd = -1;
        s32 e = cellFsOpen(p.c_str(), fs_flags(r->flags), &fd, nullptr, 0);
        r->err = map_cellfs_error(e);
        if (r->err != kErrOk) return;
        CellFsStat st{};
        if (s32 se = cellFsFstat(fd, &st); se < 0) {
            cellFsClose(fd);
            r->err = map_cellfs_error(se);
            return;
        }
        r->fd = fd;
        r->archive = 0;
        r->entry = 0;
        r->file_size = stat_size(st);
        break;
    }
    case kMediaClose:
        r->err = map_cellfs_error(cellFsClose(r->fd));
        break;
    case kMediaRead: {
        std::lock_guard lk(impl_of(self)->lock);
        be<u64> pos = 0, got = 0;
        s32 e = cellFsLseek(r->fd, r->offset, 0, &pos);
        if (e >= 0) e = cellFsRead(r->fd, r->buf, u64(r->size), &got);
        r->err = map_cellfs_error(e);
        r->transferred = e >= 0 ? s64(u64(got)) : 0;
        break;
    }
    case kMediaStat: {
        std::string p = full_path(m, r->path);
        CellFsStat st{};
        s32 e = cellFsStat(p.c_str(), &st);
        r->err = map_cellfs_error(e);
        if (r->err == kErrOk) {
            r->is_dir = stat_is_dir(st);
            r->file_size = r->is_dir ? 0 : stat_size(st);
        }
        break;
    }
    default:
        r->err = kErrBadParam;
        break;
    }
}

// @lib gow1 0025670c fios @lib gow2 003110dc fios::ps3media::~ps3media
void ps3media_destruct(media* self) {
    auto* m = static_cast<ps3media*>(self);
    delete static_cast<Ps3MediaImpl*>(m->impl);
    m->impl = nullptr;
    media_base_destruct(m);
}

// The game deletes its ps3media through this slot (shutdown, 0x1bf9bc).
// @lib gow1 00256684 fios @lib gow2 00311054 fios::ps3media::~ps3media (deleting)
void ps3media_destroy(media* self) {
    ps3media_destruct(self);
    deallocate(self, 0x10000000, 3);
}

// PS3 vtable 0x4d8430
const MediaVt g_ps3media_vt = {ps3media_destruct, ps3media_destroy, ps3media_execute};

}  // namespace

// root: the directory the media serves ("/dev_bdvd/PS3_GAME/USRDIR/GOW1/exec/"); at most 255 bytes kept.
// (The PS3 also noted whether it was a /dev_hdd0 or /dev_hdd1 path, for its cache policy.)
// @lib gow1 00255bc0 fios @lib gow2 00310590 fios::ps3media::ps3media
void ps3media_construct(ps3media* m, const char* root) {
    media_base_construct(m, &g_ps3media_vt, kMagicMedia, nullptr);
    std::memset(m->root, 0, sizeof m->root);
    if (root) std::strncpy(m->root, root, sizeof m->root - 1);
    m->impl = new Ps3MediaImpl;
}

}  // namespace gowc::fios
