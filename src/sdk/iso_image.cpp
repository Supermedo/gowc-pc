// SuperMedo God of War Collection PC - a read-only ISO 9660 disc image (sdk/iso_image.h).
#include "sdk/iso_image.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstring>
#include <unordered_set>

namespace fs = std::filesystem;

namespace gowc::iso {

namespace {

constexpr uint64_t kSector = 2048;   // directory records never cross a 2048-byte sector

uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }

#ifdef _WIN32
bool read_at(HANDLE h, uint64_t off, void* buf, uint32_t n) {
    OVERLAPPED ov{};
    ov.Offset = DWORD(off);
    ov.OffsetHigh = DWORD(off >> 32);
    DWORD got = 0;
    return ReadFile(h, buf, n, &got, &ov) && got == n;
}
#else
bool read_at(int fd, uint64_t off, void* buf, uint32_t n) {
    auto* p = static_cast<uint8_t*>(buf);
    uint32_t done = 0;
    while (done < n) {
        const ssize_t r = ::pread(fd, p + done, n - done, off_t(off + done));
        if (r < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (r == 0) return false;
        done += uint32_t(r);
    }
    return true;
}
#endif

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

void put_utf8(std::string& out, uint32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xc0 | c >> 6);
        out += char(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        out += char(0xe0 | c >> 12);
        out += char(0x80 | (c >> 6 & 0x3f));
        out += char(0x80 | (c & 0x3f));
    } else {
        out += char(0xf0 | c >> 18);
        out += char(0x80 | (c >> 12 & 0x3f));
        out += char(0x80 | (c >> 6 & 0x3f));
        out += char(0x80 | (c & 0x3f));
    }
}

// a record's name: Joliet names are UCS-2 big-endian; the ";1" version and a lone trailing '.' are dropped
std::string record_name(const uint8_t* r, bool joliet) {
    const int n = r[32];
    const uint8_t* s = r + 33;
    std::string out;
    if (joliet) {
        for (int i = 0; i + 1 < n; i += 2) {
            uint32_t c = uint32_t(s[i]) << 8 | s[i + 1];
            if (c >= 0xd800 && c < 0xdc00 && i + 3 < n) {   // a surrogate pair (UTF-16 writers)
                const uint32_t c2 = uint32_t(s[i + 2]) << 8 | s[i + 3];
                if (c2 >= 0xdc00 && c2 < 0xe000) {
                    c = 0x10000 + ((c - 0xd800) << 10) + (c2 - 0xdc00);
                    i += 2;
                }
            }
            put_utf8(out, c);
        }
    } else {
        out.assign(reinterpret_cast<const char*>(s), size_t(n));
    }
    if (const size_t semi = out.find(';'); semi != std::string::npos) out.resize(semi);
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

// 7 bytes: years since 1900, month, day, hour, minute, second, offset from GMT in 15-minute steps
int64_t record_time(const uint8_t* t) {
    int y = 1900 + t[0];
    const int m = t[1], d = t[2];
    if (m < 1 || m > 12 || d < 1 || d > 31) return 0;
    y -= m <= 2;   // days from 1970-01-01 (the civil-calendar count: eras of 400 years)
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = unsigned((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const int64_t days = int64_t(era) * 146097 + int64_t(doe) - 719468;
    return days * 86400 + t[3] * 3600 + t[4] * 60 + t[5] - int64_t(int8_t(t[6])) * 15 * 60;
}

}  // namespace

bool Image::open(const fs::path& file, std::string* error) {
    file_ = file;
    entries_.clear();
    by_path_.clear();
    auto fail = [&](const char* e) {
        if (error) *error = e;
        entries_.clear();
        by_path_.clear();
        return false;
    };
#ifdef _WIN32
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return fail("The file cannot be opened.");
    struct Closer {
        HANDLE h;
        ~Closer() { CloseHandle(h); }
    } closer{h};
#else
    int h = ::open(file.c_str(), O_RDONLY);
    if (h < 0) return fail("The file cannot be opened.");
    struct Closer {
        int h;
        ~Closer() { ::close(h); }
    } closer{h};
#endif

    // the volume descriptors from sector 16: 1 primary, 2 supplementary (Joliet when its escape sequence is
    // %/@, %/C or %/E), 255 the end of the set
    uint8_t vd[kSector];
    uint8_t pvd_root[34]{}, jol_root[34]{};
    bool have_pvd = false, have_jol = false;
    uint64_t block = 2048;
    for (uint64_t s = 16; s < 16 + 64; ++s) {
        if (!read_at(h, s * kSector, vd, kSector) || std::memcmp(vd + 1, "CD001", 5) != 0 || vd[0] == 255) break;
        if (vd[0] == 1 && !have_pvd) {
            std::memcpy(pvd_root, vd + 156, 34);
            have_pvd = true;
            if (const uint32_t b = vd[128] | vd[129] << 8; b >= 512 && b <= kSector) block = b;
        } else if (vd[0] == 2 && !have_jol && vd[88] == 0x25 && vd[89] == 0x2f &&
                   (vd[90] == 0x40 || vd[90] == 0x43 || vd[90] == 0x45)) {
            std::memcpy(jol_root, vd + 156, 34);
            have_jol = true;
        }
    }
    if (!have_pvd && !have_jol) return fail("It is not a disc image (it has no ISO 9660 file system).");
    const bool joliet = have_jol;
    const uint8_t* rr = joliet ? jol_root : pvd_root;

    Entry root;
    root.dir = true;
    root.mtime = record_time(rr + 18);
    root.extents.push_back({le32(rr + 2) * block, le32(rr + 10)});
    entries_.push_back(std::move(root));
    by_path_.emplace("", 0);

    // the tree, breadth first; each directory's extent read whole
    std::vector<std::pair<uint32_t, std::string>> queue{{0u, std::string()}};
    std::unordered_set<uint64_t> seen;
    std::vector<uint8_t> buf;
    for (size_t qi = 0; qi < queue.size(); ++qi) {
        const uint32_t di = queue[qi].first;
        const std::string dpath = queue[qi].second;
        const Extent ex = entries_[di].extents[0];
        if (!seen.insert(ex.offset).second) continue;   // (a loop in a broken image)
        if (ex.size > (64u << 20)) return fail("The image's file system is damaged (a huge directory).");
        buf.assign(size_t(ex.size), 0);
        if (ex.size && !read_at(h, ex.offset, buf.data(), uint32_t(ex.size)))
            return fail("The image could not be read. Is the file complete?");
        uint32_t pending = UINT32_MAX;   // a multi-extent file still taking extents
        for (size_t o = 0; o < buf.size();) {
            const uint8_t len = buf[o];
            if (len == 0) {   // the rest of this sector is padding
                o = (o / kSector + 1) * kSector;
                continue;
            }
            if (len < 34 || o + len > buf.size() || 33 + size_t(buf[o + 32]) > len) break;
            const uint8_t* r = &buf[o];
            o += len;
            if (r[32] == 1 && (r[33] == 0 || r[33] == 1)) continue;   // "." and ".."
            const uint8_t flags = r[25];
            const uint64_t at = le32(r + 2) * block, size = le32(r + 10);
            std::string name = record_name(r, joliet);
            if (name.empty()) continue;
            if (pending != UINT32_MAX && entries_[pending].name == name) {   // the file's next extent
                entries_[pending].extents.push_back({at, size});
                entries_[pending].size += size;
                if (!(flags & 0x80)) pending = UINT32_MAX;
                continue;
            }
            pending = UINT32_MAX;
            if (entries_.size() >= 2000000) return fail("The image's file system is damaged (too many files).");
            Entry e;
            e.name = std::move(name);
            e.dir = (flags & 0x02) != 0;
            e.size = e.dir ? 0 : size;
            e.mtime = record_time(r + 18);
            e.extents.push_back({at, size});
            const uint32_t idx = uint32_t(entries_.size());
            std::string p = dpath.empty() ? lower(e.name) : dpath + "/" + lower(e.name);
            entries_.push_back(std::move(e));
            entries_[di].children.push_back(idx);
            by_path_.emplace(p, idx);
            if (entries_[idx].dir) queue.emplace_back(idx, std::move(p));
            else if (flags & 0x80) pending = idx;
        }
    }
    return true;
}

const Entry* Image::find(const std::string& path) const {
    const auto it = by_path_.find(lower(path));
    return it == by_path_.end() ? nullptr : &entries_[it->second];
}

void* Image::open_handle() const {
#ifdef _WIN32
    return CreateFileW(file_.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
    int fd = ::open(file_.c_str(), O_RDONLY);
    return reinterpret_cast<void*>(intptr_t(fd));
#endif
}

int64_t Image::read(void* h, const Entry& e, uint64_t off, void* buf, uint64_t n) const {
    if (e.dir || off >= e.size) return 0;
    n = std::min(n, e.size - off);
    auto* out = static_cast<uint8_t*>(buf);
    uint64_t done = 0, base = 0;   // base: the file offset where extent x starts
    for (const Extent& x : e.extents) {
        if (done == n) break;
        const uint64_t pos = off + done;
        if (pos < base + x.size) {
            uint64_t in = pos - base, want = std::min(x.size - in, n - done);
            while (want) {
#ifdef _WIN32
                const DWORD chunk = DWORD(std::min<uint64_t>(want, 1u << 30));
                OVERLAPPED ov{};
                const uint64_t at = x.offset + in;
                ov.Offset = DWORD(at);
                ov.OffsetHigh = DWORD(at >> 32);
                DWORD got = 0;
                if (!ReadFile(HANDLE(h), out + done, chunk, &got, &ov) && GetLastError() != ERROR_HANDLE_EOF)
                    return -1;
#else
                const size_t chunk = size_t(std::min<uint64_t>(want, 1u << 30));
                const uint64_t at = x.offset + in;
                ssize_t r;
                do {
                    r = ::pread(int(intptr_t(h)), out + done, chunk, off_t(at));
                } while (r < 0 && errno == EINTR);
                if (r < 0) return -1;
                if (r == 0) return int64_t(done);   // EOF
                const size_t got = size_t(r);
#endif
                done += got;
                in += got;
                want -= got;
#ifdef _WIN32
                if (got < chunk) return int64_t(done);   // the image ends early (a cut-off file)
#endif
            }
        }
        base += x.size;
    }
    return int64_t(done);
}

}  // namespace gowc::iso
