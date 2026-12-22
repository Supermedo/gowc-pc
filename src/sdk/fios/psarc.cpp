// SuperMedo God of War Collection PC - FIOS replacement: the dearchiver media layer (PSARC archives).
//
// Opening a file whose name ends with one of the dearchiver's extensions (".psarc"), read-only, mounts it:
// the header and TOC are read through the lower media and the archive's files then appear under the
// archive's directory ("/gow1.psarc" -> "/wad/r_perm.wad_ps3", "/_movies/bonus03.m2v", ...). Members are
// found by the MD5 of their name as the archive stores it; directories through the manifest (entry 0).
// Blocks are inflated on the CPU with zlib (the PS3 ran EDGE zlib on SPU through the game's decompressor
// object); closing the archive file unmounts it.
//
// PSARC layout (big-endian): header 0x20 bytes {'PSAR', u16 major, u16 minor, compression four-cc,
// TOC length, TOC entry size, entry count, block size, flags (1 ignore case, 2 absolute paths)}, the
// entries {md5[16], u32 first block, u40 size, u40 offset}, then one compressed size per block (u16 for
// 64 KB blocks; 0 = a full block). A block whose compressed size equals its size is stored; otherwise it
// is a zlib stream, inflated as raw deflate after its 2-byte header (what the game's decompressor did).
#include <zlib.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "sdk/fios/fios_internal.h"
#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#endif

namespace gowc::fios {

// ---- MD5 (RFC 1321)

namespace {

constexpr u32 kMd5Shift[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                               5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                               4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                               6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
constexpr u32 kMd5K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

void md5_block(u32 h[4], const u8* p) {
    u32 w[16];
    for (int i = 0; i < 16; i++) w[i] = u32(p[i * 4]) | u32(p[i * 4 + 1]) << 8 | u32(p[i * 4 + 2]) << 16 | u32(p[i * 4 + 3]) << 24;
    u32 a = h[0], b = h[1], c = h[2], d = h[3];
    for (int i = 0; i < 64; i++) {
        u32 f, g;
        if (i < 16) f = (b & c) | (~b & d), g = i;
        else if (i < 32) f = (d & b) | (~d & c), g = (5 * i + 1) & 15;
        else if (i < 48) f = b ^ c ^ d, g = (3 * i + 5) & 15;
        else f = c ^ (b | ~d), g = (7 * i) & 15;
        u32 t = d;
        d = c;
        c = b;
        u32 x = a + f + kMd5K[i] + w[g];
        b = b + ((x << kMd5Shift[i]) | (x >> (32 - kMd5Shift[i])));
        a = t;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d;
}

}  // namespace

void md5(const void* data, u32 size, u8 out[16]) {
    u32 h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    const u8* p = static_cast<const u8*>(data);
    u32 n = size;
    for (; n >= 64; n -= 64, p += 64) md5_block(h, p);
    u8 tail[128] = {};
    std::memcpy(tail, p, n);
    tail[n] = 0x80;
    u32 len = n < 56 ? 64 : 128;
    u64 bits = u64(size) * 8;
    for (int i = 0; i < 8; i++) tail[len - 8 + i] = u8(bits >> (8 * i));
    md5_block(h, tail);
    if (len == 128) md5_block(h, tail + 64);
    for (int i = 0; i < 16; i++) out[i] = u8(h[i / 4] >> (8 * (i % 4)));
}

namespace {

constexpr u32 kPsarMagic = 0x50534152;   // 'PSAR'
constexpr u32 kArchiveIgnoreCase = 1, kArchiveAbsolute = 2;

u32 rd32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }
u64 rd40(const u8* p) { return u64(p[0]) << 32 | rd32(p + 1); }

struct Entry {
    u8 md5[16];
    u32 first_block;
    u64 size;
    u64 offset;
};

struct Archive {
    u32 id = 0;
    s32 owner_fd = -1;          // the opener's handle on the archive file: closing it unmounts
    s32 fd = -1;                // the dearchiver's own handle on it in the lower media
    std::string dir;            // directory the members appear under ("" for the root)
    u32 block_size = 0, flags = 0;
    std::vector<Entry> entries;
    std::vector<u32> zsize;     // compressed size of each block
    std::vector<u64> zstart;    // running sum of zsize (zstart[b]: bytes before block b)
    std::unordered_map<std::string, u32> by_md5;
    bool manifest_loaded = false;
    std::vector<std::string> names;   // manifest, as the names are hashed
    std::string stem;           // the archive file's name without ".psarc" ("gow1"): its mods folder (below)
    FILE* loose = nullptr;      // (PC mods) a loose file standing in for a member: its one entry is the file
    u32 cached = ~0u;           // block held in cache
    std::vector<u8> cache, zbuf;
    z_stream zs{};
    bool zs_ready = false;
    ~Archive() {
        if (zs_ready) inflateEnd(&zs);
    }
};

struct DearchiverImpl {
    std::mutex lock;
    std::vector<std::unique_ptr<Archive>> archives;
    u32 next_id = 1;
};

DearchiverImpl* impl_of(media* m) { return static_cast<DearchiverImpl*>(static_cast<dearchiver*>(m)->impl); }

// ---- lower media helpers

s32 lower_open(media* lower, const char* path, u32 flags, s32* fd, s64* size) {
    MediaRequest r;
    r.kind = kMediaOpen;
    r.path = path;
    r.flags = flags;
    media_execute(lower, &r);
    *fd = r.fd;
    if (size) *size = r.file_size;
    return r.err;
}

void lower_close(media* lower, s32 fd) {
    MediaRequest r;
    r.kind = kMediaClose;
    r.fd = fd;
    media_execute(lower, &r);
}

// Reads exactly size bytes or fails (kErrEof when the file is shorter).
s32 lower_read(media* lower, s32 fd, void* buf, s64 offset, s64 size) {
    MediaRequest r;
    r.kind = kMediaRead;
    r.fd = fd;
    r.buf = buf;
    r.offset = offset;
    r.size = size;
    media_execute(lower, &r);
    if (r.err != kErrOk) return r.err;
    return r.transferred == size ? kErrOk : kErrEof;
}

bool ends_with_nocase(const char* s, const char* ext) {
    size_t n = std::strlen(s), e = std::strlen(ext);
    if (e == 0 || e > n) return false;
    for (size_t i = 0; i < e; i++) {
        if (std::tolower(u8(s[n - e + i])) != std::tolower(u8(ext[i]))) return false;
    }
    return true;
}

bool is_archive_name(const dearchiver* d, const char* path) {
    u32 n = std::min<u32>(d->n_extensions, 8);
    for (u32 i = 0; i < n; i++) {
        if (const char* ext = d->extensions[i]; ext && ends_with_nocase(path, ext)) return true;
    }
    return false;
}

// ---- mounting

s32 mount_failed(const char* path, const char* what, s32 err) {
    debug_print("fios open archive '%s' failed %s: err = %d\n", path, what, err);
    return err;
}

s32 mount(dearchiver* d, const char* path, s32 owner_fd) {
    media* lower = d->lower;
    auto a = std::make_unique<Archive>();
    s32 err = lower_open(lower, path, kO_RDONLY, &a->fd, nullptr);
    if (err != kErrOk) return mount_failed(path, "reading header", err);
    auto fail = [&](const char* what, s32 e) {
        lower_close(lower, a->fd);
        return mount_failed(path, what, e);
    };

    u8 hdr[0x20];
    err = lower_read(lower, a->fd, hdr, 0, sizeof hdr);
    if (err == kErrOk && rd32(hdr) != kPsarMagic) err = kErrMedia;
    if (err != kErrOk) return fail("reading header", err);
    u32 compression = rd32(hdr + 8), toc_len = rd32(hdr + 12), entry_size = rd32(hdr + 16);
    u32 count = rd32(hdr + 20);
    a->block_size = rd32(hdr + 24);
    a->flags = rd32(hdr + 28);

    bool have_decompressor = false;
    for (u32 i = 0; i < std::min<u32>(d->n_decompressors, 8); i++) {
        if (decompressor* dec = d->decompressors[i]; dec && u32(dec->type) == compression) have_decompressor = true;
    }
    if (!have_decompressor) return fail("algorithm check - no matching decompressor", kErrBadParam);

    if (toc_len < sizeof hdr || entry_size < 30 || a->block_size == 0 ||
        u64(entry_size) * count > toc_len - sizeof hdr)
        return fail("reading/allocating TOC", kErrMedia);
    std::vector<u8> toc(toc_len - sizeof hdr);
    err = lower_read(lower, a->fd, toc.data(), sizeof hdr, s64(toc.size()));
    if (err != kErrOk) return fail("reading/allocating TOC", err);

    a->entries.resize(count);
    for (u32 i = 0; i < count; i++) {
        const u8* p = toc.data() + u64(i) * entry_size;
        Entry& e = a->entries[i];
        std::memcpy(e.md5, p, 16);
        e.first_block = rd32(p + 16);
        e.size = rd40(p + 20);
        e.offset = rd40(p + 25);
        a->by_md5.emplace(std::string(reinterpret_cast<const char*>(e.md5), 16), i);
    }
    u32 width = a->block_size <= 0x10000 ? 2 : a->block_size <= 0x1000000 ? 3 : 4;
    size_t table = u64(entry_size) * count;
    size_t blocks = (toc.size() - table) / width;
    a->zsize.resize(blocks);
    a->zstart.resize(blocks + 1);
    for (size_t b = 0; b < blocks; b++) {
        const u8* p = toc.data() + table + b * width;
        u32 z = 0;
        for (u32 k = 0; k < width; k++) z = z << 8 | p[k];
        a->zsize[b] = z ? z : a->block_size;
        a->zstart[b + 1] = a->zstart[b] + a->zsize[b];
    }
    for (const Entry& e : a->entries) {
        u64 nblocks = (e.size + a->block_size - 1) / a->block_size;
        if (e.first_block + nblocks > blocks) return fail("reading/allocating TOC", kErrMedia);
    }
    a->cache.resize(a->block_size);
    a->zbuf.resize(a->block_size);

    const char* slash = std::strrchr(path, '/');
    a->dir.assign(path, slash ? size_t(slash - path) : 0);
    a->stem = slash ? slash + 1 : path;
    if (const size_t dot = a->stem.rfind('.'); dot != std::string::npos) a->stem.erase(dot);
    for (char& c : a->stem) c = char(std::tolower(u8(c)));
    a->owner_fd = owner_fd;
    DearchiverImpl& im = *impl_of(d);
    a->id = im.next_id++;
    im.archives.push_back(std::move(a));
    return kErrOk;
}

void unmount(dearchiver* d, size_t index) {
    DearchiverImpl& im = *impl_of(d);
    if (im.archives[index]->loose) std::fclose(im.archives[index]->loose);
    else lower_close(d->lower, im.archives[index]->fd);
    im.archives.erase(im.archives.begin() + index);
}

Archive* archive_by_id(dearchiver* d, u32 id) {
    for (auto& a : impl_of(d)->archives) {
        if (a->id == id) return a.get();
    }
    return nullptr;
}

// ---- members

// The name a path has inside the archive (as hashed), or false if the path is outside its directory.
bool member_name(const Archive& a, const char* path, std::string& name) {
    size_t n = a.dir.size();
    if (n && (std::strncmp(path, a.dir.c_str(), n) != 0 || path[n] != '/')) return false;
    name = path + n;                                   // "/wad/x.wad_ps3"
    if (!(a.flags & kArchiveAbsolute)) name.erase(0, 1);
    if (a.flags & kArchiveIgnoreCase) {
        for (char& c : name) c = char(std::toupper(u8(c)));
    }
    return true;
}

// Reads and inflates block i of entry e into a.cache (or straight into dst when it is a whole stored block).
s32 load_block(dearchiver* d, Archive& a, const Entry& e, u32 i, u8* dst_whole = nullptr) {
    u32 b = e.first_block + i;
    if (a.cached == b && !dst_whole) return kErrOk;
    u64 done = u64(i) * a.block_size;
    u32 len = u32(std::min<u64>(a.block_size, e.size - done));
    u32 z = a.zsize[b];
    s64 pos = s64(e.offset + (a.zstart[b] - a.zstart[e.first_block]));
    if (z == len) {   // stored
        u8* dst = dst_whole ? dst_whole : a.cache.data();
        s32 err = lower_read(d->lower, a.fd, dst, pos, len);
        if (!dst_whole) a.cached = err == kErrOk ? b : ~0u;
        return err;
    }
    if (z < 2 || z > a.zbuf.size()) return kErrMedia;
    a.cached = ~0u;
    s32 err = lower_read(d->lower, a.fd, a.zbuf.data(), pos, z);
    if (err != kErrOk) return err;
    if (!a.zs_ready) {
        if (inflateInit2(&a.zs, -15) != Z_OK) return kErrNoMem;
        a.zs_ready = true;
    } else {
        inflateReset(&a.zs);
    }
    u8* dst = dst_whole ? dst_whole : a.cache.data();
    a.zs.next_in = a.zbuf.data() + 2;   // past the zlib header
    a.zs.avail_in = z - 2;
    a.zs.next_out = dst;
    a.zs.avail_out = len;
    int zr = inflate(&a.zs, Z_FINISH);
    if ((zr != Z_STREAM_END && zr != Z_OK && zr != Z_BUF_ERROR) || a.zs.avail_out != 0) {
        debug_print("fios: PSARC block %u failed to inflate (zlib %d)\n", b, zr);
        return kErrMedia;
    }
    if (!dst_whole) a.cached = b;
    return kErrOk;
}

void member_read(dearchiver* d, Archive& a, u32 index, MediaRequest* r) {
    const Entry& e = a.entries[index];
    if (a.loose) {   // (PC mods) a loose file
        const u64 off = u64(r->offset);
        const u64 n = off < e.size ? std::min<u64>(e.size - off, u64(r->size)) : 0;
        r->transferred = 0;
#ifdef _WIN32
        const bool at = _fseeki64(a.loose, s64(off), SEEK_SET) == 0;
#else
        const bool at = fseeko(a.loose, off_t(off), SEEK_SET) == 0;
#endif
        if (!at || std::fread(r->buf, 1, size_t(n), a.loose) != size_t(n)) {
            r->err = kErrMedia;
            return;
        }
        r->transferred = s64(n);
        r->err = kErrOk;
        return;
    }
    u8* out = static_cast<u8*>(r->buf);
    u64 off = u64(r->offset);
    u64 end = std::min<u64>(e.size, off + u64(r->size));
    r->transferred = 0;
    while (off < end) {
        u32 i = u32(off / a.block_size);
        u32 within = u32(off % a.block_size);
        u32 len = u32(std::min<u64>(a.block_size, e.size - u64(i) * a.block_size));
        u32 n = u32(std::min<u64>(len - within, end - off));
        s32 err;
        if (within == 0 && n == len && a.cached != e.first_block + i) {
            err = load_block(d, a, e, i, out);
        } else {
            err = load_block(d, a, e, i);
            if (err == kErrOk) std::memcpy(out, a.cache.data() + within, n);
        }
        if (err != kErrOk) {
            r->err = err;
            return;
        }
        out += n;
        off += n;
        r->transferred += n;
    }
    r->err = kErrOk;
}

void load_manifest(dearchiver* d, Archive& a) {
    a.manifest_loaded = true;
    if (a.entries.empty()) return;
    const Entry& e = a.entries[0];
    std::string text(size_t(e.size), '\0');
    MediaRequest r;
    r.buf = text.data();
    r.offset = 0;
    r.size = s64(e.size);
    member_read(d, a, 0, &r);
    if (r.err != kErrOk) return;
    size_t start = 0;
    while (start < text.size()) {
        size_t nl = text.find('\n', start);
        if (nl == std::string::npos) nl = text.size();
        std::string name = text.substr(start, nl - start);
        if (!name.empty() && name.back() == '\r') name.pop_back();
        if (a.flags & kArchiveIgnoreCase) {
            for (char& c : name) c = char(std::toupper(u8(c)));
        }
        if (!name.empty()) a.names.push_back(std::move(name));
        start = nl + 1;
    }
}

struct Found {
    Archive* archive = nullptr;
    u32 entry = 0;
    bool dir = false;
};

// ---- PC feature (requests #18 #19, our own code): the mods folder
// A file in mods/<archive>/ next to the exe (mods/gow1/wad/r_shell.wad_ps3 for "/wad/r_shell.wad_ps3" of
// gow1.psarc; the same path as the archive's member, any case) is read in its place: fan translations and texture
// packs ship such files. It is opened once and stays open as an archive of one entry (index 1, as 0 is a
// manifest); a member the folder does not hold is read from the archive as always.

std::filesystem::path mods_root() {
    static const std::filesystem::path root = [] {
#ifdef _WIN32
        wchar_t buf[MAX_PATH * 2];
        const DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
        std::filesystem::path exe = n ? std::filesystem::path(std::wstring(buf, n)) : std::filesystem::current_path() / "x";
        return exe.parent_path() / "mods";
#else
        return gowc::linux_compat::exe_dir() / "mods";
#endif
    }();
    return root;
}

Found find_loose(dearchiver* d, const char* path) {
    DearchiverImpl& im = *impl_of(d);
    std::error_code ec;
    static const bool any = std::filesystem::is_directory(mods_root(), ec);
    if (!any) return {};
    for (auto it = im.archives.rbegin(); it != im.archives.rend(); ++it) {
        Archive& a = **it;
        if (a.loose || a.stem.empty()) continue;
        const size_t n = a.dir.size();
        if (n && (std::strncmp(path, a.dir.c_str(), n) != 0 || path[n] != '/')) continue;
        const std::string rel = path + n + 1;   // "wad/r_shell.wad_ps3"
        if (rel.empty()) continue;
        std::string key = a.stem + '/' + rel;
        for (char& c : key) c = char(std::tolower(u8(c)));
        for (auto& l : im.archives)
            if (l->loose && l->dir == key) return {l.get(), 1, false};
#ifdef _WIN32
        const std::filesystem::path file = mods_root() / a.stem / std::filesystem::path(rel).make_preferred();
#else
        const std::filesystem::path file = gowc::linux_compat::resolve_case_insensitive(mods_root() / a.stem, rel);
#endif
        if (!std::filesystem::is_regular_file(file, ec)) return {};
        const u64 size = u64(std::filesystem::file_size(file, ec));
        if (ec) return {};
#ifdef _WIN32
        FILE* f = _wfopen(file.c_str(), L"rb");
#else
        FILE* f = std::fopen(file.c_str(), "rb");
#endif
        if (!f) return {};
        debug_print("fios mods: %s read from mods/%s\n", path, key.c_str());
        auto l = std::make_unique<Archive>();
        l->loose = f;
        l->dir = key;   // (never a path's prefix: no leading '/')
        l->entries.resize(2);
        l->entries[1].size = size;
        l->id = im.next_id++;
        im.archives.insert(im.archives.begin(), std::move(l));   // before the archives: not searched for members
        return {im.archives.front().get(), 1, false};
    }
    return {};
}

// Looks a canonical path up in the mounted archives, newest first: a member file, else a directory
// that holds members. (PC) The mods folder first.
Found find(dearchiver* d, const char* path) {
    if (Found l = find_loose(d, path); l.archive) return l;
    auto& list = impl_of(d)->archives;
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        Archive& a = **it;
        std::string name;
        if (!member_name(a, path, name) || name.empty() || name == "/") continue;
        u8 h[16];
        md5(name.data(), u32(name.size()), h);
        auto f = a.by_md5.find(std::string(reinterpret_cast<const char*>(h), 16));
        if (f != a.by_md5.end() && f->second != 0) return {&a, f->second, false};
    }
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        Archive& a = **it;
        std::string name;
        if (!member_name(a, path, name) || name.empty() || name == "/") continue;
        if (!a.manifest_loaded) load_manifest(d, a);
        name += '/';
        for (const std::string& n : a.names) {
            if (n.compare(0, name.size(), name) == 0) return {&a, 0, true};
        }
    }
    return {};
}

// ---- the media interface

void dearchiver_execute(media* self, MediaRequest* r) {
    auto* d = static_cast<dearchiver*>(self);
    DearchiverImpl& im = *impl_of(d);
    std::lock_guard lk(im.lock);
    switch (r->kind) {
    case kMediaOpen: {
        Found f = find(d, r->path);
        if (f.archive && !f.dir) {
            if ((r->flags & kO_RDWR) != kO_RDONLY) {
                r->err = kErrReadOnly;
                return;
            }
            r->err = kErrOk;
            r->fd = -1;
            r->archive = f.archive->id;
            r->entry = f.entry;
            r->file_size = s64(f.archive->entries[f.entry].size);
            return;
        }
        media_execute(d->lower, r);
        if (r->err != kErrOk || !is_archive_name(d, r->path)) return;
        if ((r->flags & kO_RDWR) != kO_RDONLY) {
            debug_print("fios open archive '%s' will not read contents: mode != kO_RDONLY\n", r->path);
            return;
        }
        if (s32 err = mount(d, r->path, r->fd); err != kErrOk) {
            lower_close(d->lower, r->fd);
            r->fd = -1;
            r->err = err;
        }
        return;
    }
    case kMediaClose:
        if (r->archive) {   // a member: nothing open below
            r->err = archive_by_id(d, r->archive) ? kErrOk : kErrBadHandle;
            return;
        }
        for (size_t i = 0; i < im.archives.size(); i++) {
            if (im.archives[i]->owner_fd == r->fd) {
                unmount(d, i);
                break;
            }
        }
        media_execute(d->lower, r);
        return;
    case kMediaRead:
        if (r->archive) {
            Archive* a = archive_by_id(d, r->archive);
            if (!a || r->entry >= a->entries.size()) {
                r->err = kErrBadHandle;
                r->transferred = 0;
                return;
            }
            member_read(d, *a, r->entry, r);
            return;
        }
        media_execute(d->lower, r);
        return;
    case kMediaStat: {
        Found f = find(d, r->path);
        if (f.archive) {
            r->err = kErrOk;
            r->is_dir = f.dir;
            r->file_size = f.dir ? 0 : s64(f.archive->entries[f.entry].size);
            return;
        }
        media_execute(d->lower, r);
        return;
    }
    default:
        r->err = kErrBadParam;
        return;
    }
}

// Unmounts everything (closing the archives in the lower media). The lower media and the decompressor
// belong to the caller.
// @lib gow1 00242d70 fios @lib gow2 002fd740 fios::dearchiver::~dearchiver
void dearchiver_destruct(media* self) {
    auto* d = static_cast<dearchiver*>(self);
    if (auto* im = impl_of(d)) {
        while (!im->archives.empty()) unmount(d, im->archives.size() - 1);
        delete im;
        d->impl = nullptr;
    }
    media_base_destruct(d);
}

// The game deletes its dearchiver through this slot (shutdown, 0x1bf9bc).
// @lib gow1 00242fc8 fios @lib gow2 002fd998 fios::dearchiver::~dearchiver (deleting)
void dearchiver_destroy(media* self) {
    dearchiver_destruct(self);
    deallocate(self, 0x10000000, 3);
}

// PS3 vtable 0x4d83a0
const MediaVt g_dearchiver_vt = {dearchiver_destruct, dearchiver_destroy, dearchiver_execute};

}  // namespace

// lower: the media the archives are read from; dec: the decompressor whose type must match an archive's
// compression; extension: what marks an archive file (".psarc"). arg4/arg5 are stored as given (0 in GOW1).
// @lib gow1 00240ed0 fios @lib gow2 002fb8a0 fios::dearchiver::dearchiver
void dearchiver_construct(dearchiver* d, media* lower, decompressor* dec, u32 arg4, u8 arg5, const char* extension) {
    media_base_construct(d, &g_dearchiver_vt, kMagicMedia, lower);
    d->n_decompressors = dec ? 1 : 0;
    for (auto& p : d->decompressors) p = nullptr;
    d->decompressors[0] = dec;
    d->n_extensions = extension ? 1 : 0;
    for (auto& p : d->extensions) p = nullptr;
    d->extensions[0] = extension;
    d->_68 = arg4;
    d->_6c = arg5;
    d->impl = new DearchiverImpl;
}

}  // namespace gowc::fios
