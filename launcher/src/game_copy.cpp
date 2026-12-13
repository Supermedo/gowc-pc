#include "game_copy.hpp"
#include "paths.hpp"
#include "util.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

constexpr uint64_t kIsoSector = 2048;
constexpr uint64_t kMaxIsoDirBytes = 64ULL << 20;
constexpr size_t kMaxIsoEntries = 2000000;
constexpr size_t kMaxCandidates = 64;

inline uint16_t le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline uint16_t be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]));
}

inline uint32_t be32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::string iso_record_name(const uint8_t* rec, bool joliet) {
    uint8_t n = rec[32];
    const uint8_t* raw = rec + 33;
    std::string out;
    if (joliet) {
        size_t even = static_cast<size_t>(n) & ~size_t(1);
        out.reserve(even / 2);
        for (size_t i = 0; i < even; i += 2) {
            uint16_t u = be16(raw + i);
            append_utf8(out, u);
        }
    } else {
        out.reserve(n);
        bool ascii_only = true;
        for (size_t i = 0; i < n; ++i) {
            if (raw[i] >= 0x80) { ascii_only = false; break; }
        }
        if (ascii_only) {
            out.assign(reinterpret_cast<const char*>(raw), n);
        } else {
            for (size_t i = 0; i < n; ++i) append_utf8(out, raw[i]);
        }
    }
    auto semi = out.find(';');
    if (semi != std::string::npos) out.resize(semi);
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

std::pair<std::string, std::string> parse_sfo_view(const uint8_t* data, size_t total) {
    if (total < 20 || data[0] != 0x00 || data[1] != 'P' || data[2] != 'S' || data[3] != 'F') {
        return {"", ""};
    }
    uint32_t keys_off = le32(data + 8);
    uint32_t data_off = le32(data + 12);
    uint32_t count = le32(data + 16);
    std::string title_id;
    std::string title;

    for (uint32_t i = 0; i < count; ++i) {
        size_t e = 20 + size_t(i) * 16;
        if (e + 16 > total) break;
        size_t ko = size_t(keys_off) + le16(data + e);
        size_t val_len = le32(data + e + 4);
        size_t dof = size_t(data_off) + le32(data + e + 12);
        if (ko >= total || dof > total || val_len > total - dof) continue;

        size_t k_end = ko;
        while (k_end < total && data[k_end] != 0) ++k_end;
        std::string_view key(reinterpret_cast<const char*>(data + ko), k_end - ko);

        bool is_tid = (key == "TITLE_ID");
        bool is_title = (!is_tid && key == "TITLE");
        if (!is_tid && !is_title) continue;

        size_t v_len = 0;
        while (v_len < val_len && data[dof + v_len] != 0) ++v_len;
        std::string val(reinterpret_cast<const char*>(data + dof), v_len);
        for (char& ch : val) {
            if (ch == '\r' || ch == '\n') ch = ' ';
        }
        if (is_tid) title_id = std::move(val);
        else title = std::move(val);
        if (!title_id.empty() && !title.empty()) break;
    }
    return {title_id, title};
}

inline bool gtf_ok_view(const uint8_t* data, size_t size) {
    if (size < 0x2C) return false;
    return data[0x18] == 0xA5 &&
           be16(data + 0x20) == 1280 &&
           be16(data + 0x22) == 720 &&
           be32(data + 0x28) == 5120;
}

bool is_iso_path(const fs::path& p) {
#ifdef _WIN32
    return iequals_ascii(p.extension().string(), ".iso");
#else
    const std::string& s = p.native();
    if (s.size() < 4) return false;
    return iequals_ascii(std::string_view(s.data() + s.size() - 4, 4), ".iso");
#endif
}

#ifndef _WIN32
inline bool stat_is_dir(const char* p) {
    struct stat st;
    return ::stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

inline bool stat_is_file(const char* p) {
    struct stat st;
    return ::stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

inline bool stat_exists(const char* p, bool* out_is_dir = nullptr, bool* out_is_reg = nullptr) {
    struct stat st;
    if (::stat(p, &st) != 0) return false;
    if (out_is_dir) *out_is_dir = S_ISDIR(st.st_mode);
    if (out_is_reg) *out_is_reg = S_ISREG(st.st_mode);
    return true;
}

inline std::string fast_realpath_posix(const fs::path& pick) {
    char rbuf[PATH_MAX];
    if (::realpath(pick.c_str(), rbuf)) {
        return std::string(rbuf);
    }
    std::error_code ec;
    fs::path w = fs::weakly_canonical(pick, ec);
    return ec ? pick.native() : w.native();
}

// Fast no-fstat small-file reader from path (returns false on error or EISDIR).
bool read_path_small(const char* path, uint8_t* stack_buf, size_t stack_cap,
                     size_t max_bytes, std::vector<uint8_t>& heap_buf,
                     const uint8_t*& out_ptr, size_t& out_len) {
    int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    size_t first_want = std::min(stack_cap, max_bytes);
    size_t got = 0;
    while (got < first_want) {
        ssize_t n = ::read(fd, stack_buf + got, first_want - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            return false;
        }
        if (n == 0) break;
        got += static_cast<size_t>(n);
    }
    if (got < first_want || got == max_bytes) {
        ::close(fd);
        out_ptr = stack_buf;
        out_len = got;
        return true;
    }
    struct stat st;
    size_t total_want = max_bytes;
    if (::fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0) {
        total_want = static_cast<size_t>(std::min<uint64_t>(static_cast<uint64_t>(st.st_size), max_bytes));
    }
    // Guard against concurrent truncation between first read and fstat().
    total_want = std::max(total_want, got);
    heap_buf.resize(total_want);
    std::memcpy(heap_buf.data(), stack_buf, got);
    size_t pos = got;
    while (pos < total_want) {
        ssize_t n = ::read(fd, heap_buf.data() + pos, total_want - pos);
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            heap_buf.clear();
            return false;
        }
        if (n == 0) break;
        pos += static_cast<size_t>(n);
    }
    ::close(fd);
    heap_buf.resize(pos);
    out_ptr = heap_buf.data();
    out_len = heap_buf.size();
    return true;
}

// Direct stat first; only falls back to opendir/readdir when exact case misses.
bool find_child_ci_posix(const std::string& parent, std::string_view name, std::string& out_path,
                         bool* out_is_dir = nullptr, bool* out_is_reg = nullptr) {
    out_path.clear();
    out_path.reserve(parent.size() + 1 + name.size());
    out_path.append(parent);
    if (!out_path.empty() && out_path.back() != '/') out_path.push_back('/');
    out_path.append(name.data(), name.size());

    if (stat_exists(out_path.c_str(), out_is_dir, out_is_reg)) {
        return true;
    }

    DIR* dp = ::opendir(parent.c_str());
    if (!dp) return false;
    bool found = false;
    while (struct dirent* ent = ::readdir(dp)) {
        const char* dn = ent->d_name;
        if (dn[0] == '.' && (dn[1] == '\0' || (dn[1] == '.' && dn[2] == '\0'))) continue;
        if (iequals_ascii(dn, name)) {
            out_path.assign(parent);
            if (!out_path.empty() && out_path.back() != '/') out_path.push_back('/');
            out_path.append(dn);
            if (out_is_dir || out_is_reg) {
                found = stat_exists(out_path.c_str(), out_is_dir, out_is_reg);
            } else {
                found = true;
            }
            break;
        }
    }
    ::closedir(dp);
    return found;
}

bool resolve_rel_posix(const std::string& root, std::string_view rel, bool is_flat,
                       std::string& out_path, bool* out_is_dir = nullptr, bool* out_is_reg = nullptr) {
    size_t i = 0;
    const size_t n = rel.size();
    bool first_seg = true;
    std::string cur = root;
    std::string next_p;
    bool is_d = false;
    bool is_r = false;

    while (i < n) {
        while (i < n && rel[i] == '/') ++i;
        size_t start = i;
        while (i < n && rel[i] != '/') ++i;
        if (i == start) break;
        std::string_view seg = rel.substr(start, i - start);
        if (first_seg) {
            first_seg = false;
            if (is_flat && iequals_ascii(seg, "ps3_game")) continue;
        }
        bool last_seg = (i >= n);
        if (!find_child_ci_posix(cur, seg, next_p,
                                 last_seg ? &is_d : nullptr,
                                 last_seg ? &is_r : nullptr)) {
            return false;
        }
        cur.swap(next_p);
    }
    out_path = std::move(cur);
    if (out_is_dir) *out_is_dir = is_d;
    if (out_is_reg) *out_is_reg = is_r;
    return true;
}

std::optional<GameCopyLocation> copy_root_posix(const std::string& d) {
    std::string child;
    bool is_d = false;
    if (find_child_ci_posix(d, "PS3_GAME", child, &is_d) && is_d) {
        return GameCopyLocation{fs::path(d), false, false};
    }
    auto slash = d.rfind('/');
    std::string_view base = (slash == std::string::npos) ? std::string_view(d) : std::string_view(d).substr(slash + 1);
    if (iequals_ascii(base, "ps3_game") && slash != std::string::npos && slash > 0) {
        return GameCopyLocation{fs::path(d.substr(0, slash)), false, false};
    }
    bool usr_d = false;
    bool sfo_r = false;
    if (find_child_ci_posix(d, "USRDIR", child, &usr_d) && usr_d &&
        find_child_ci_posix(d, "PARAM.SFO", child, nullptr, &sfo_r) && sfo_r) {
        return GameCopyLocation{fs::path(d), false, true};
    }
    return std::nullopt;
}

ValidationResult check_folder_posix(const GameCopyLocation& loc) {
    ValidationResult res;
    res.location = loc;

    const std::string& root = loc.root.native();
    std::string ps3_dir;
    if (loc.is_flat) {
        ps3_dir = root;
    } else {
        ps3_dir.reserve(root.size() + 16);
        ps3_dir.assign(root);
        if (!ps3_dir.empty() && ps3_dir.back() != '/') ps3_dir.push_back('/');
        ps3_dir.append("PS3_GAME");
        if (!stat_is_dir(ps3_dir.c_str())) {
            bool is_d = false;
            if (!find_child_ci_posix(root, "PS3_GAME", ps3_dir, &is_d) || !is_d) {
                res.ok = false;
                res.is_expected_region = true;
                res.problem = "It has no PS3_GAME/USRDIR folder.";
                return res;
            }
        }
    }

    std::string path_buf;
    path_buf.reserve(ps3_dir.size() + 48);

    // 1. Read PARAM.SFO (fast exact-case open, stack buffer for <= 4KB)
    {
        uint8_t sfo_stack[4096];
        std::vector<uint8_t> sfo_heap;
        const uint8_t* ptr = nullptr;
        size_t len = 0;

        path_buf.assign(ps3_dir);
        path_buf.append("/PARAM.SFO");
        bool got_sfo = read_path_small(path_buf.c_str(), sfo_stack, sizeof(sfo_stack), 1u << 16,
                                       sfo_heap, ptr, len);
        if (!got_sfo) {
            std::string ci_p;
            if (find_child_ci_posix(ps3_dir, "PARAM.SFO", ci_p)) {
                got_sfo = read_path_small(ci_p.c_str(), sfo_stack, sizeof(sfo_stack), 1u << 16,
                                          sfo_heap, ptr, len);
            }
        }
        if (got_sfo) {
            auto [tid, title] = parse_sfo_view(ptr, len);
            res.title_id = std::move(tid);
            res.title = std::move(title);
        }
    }
    res.is_expected_region = res.title_id.empty() || res.title_id == kExpectedTitleId;

    // 2. Read gow_i1080.gtf (fast exact-case open into 48-byte stack buffer!)
    {
        uint8_t gtf_buf[0x30];
        std::vector<uint8_t> dummy_heap;
        const uint8_t* ptr = nullptr;
        size_t len = 0;

        path_buf.assign(ps3_dir);
        path_buf.append("/USRDIR/data/gow_i1080.gtf");
        bool got_gtf = read_path_small(path_buf.c_str(), gtf_buf, sizeof(gtf_buf), 0x30,
                                       dummy_heap, ptr, len);
        if (!got_gtf) {
            std::string ci_p;
            if (resolve_rel_posix(ps3_dir, "USRDIR/data/gow_i1080.gtf", false, ci_p)) {
                got_gtf = read_path_small(ci_p.c_str(), gtf_buf, sizeof(gtf_buf), 0x30,
                                          dummy_heap, ptr, len);
            }
        }
        if (!got_gtf) {
            res.ok = false;
            if (!res.title.empty()) {
                res.problem = "It is \"" + res.title + "\" (" + res.title_id +
                              ") and it does not have the game's files (PS3_GAME/USRDIR/data/gow_i1080.gtf). "
                              "Is it God of War Collection, and is the copy complete?";
            } else {
                std::string usr_p;
                bool usr_d = false;
                if (!find_child_ci_posix(ps3_dir, "USRDIR", usr_p, &usr_d) || !usr_d) {
                    res.problem = "It has no PS3_GAME/USRDIR folder.";
                } else {
                    res.problem = "The game's files are missing (PS3_GAME/USRDIR/data/gow_i1080.gtf). Is the copy complete?";
                }
            }
            return res;
        }
        if (!gtf_ok_view(ptr, len)) {
            res.ok = false;
            res.problem = "Its game files are encrypted. Use a decrypted copy: a folder dumped from a PS3, "
                          "or an .iso decrypted with the disc's key.";
            return res;
        }
    }

    // 3. Fast path: if exact-case GOW1/exec/gow1.psarc and GOW2/exec/gow2.psarc both exist as regular files,
    //    then GOW1 and GOW2 directories are guaranteed to exist! (2 stat syscalls total.)
    path_buf.assign(ps3_dir);
    path_buf.append("/USRDIR/GOW1/exec/gow1.psarc");
    bool fast_p1 = stat_is_file(path_buf.c_str());

    bool fast_p2 = false;
    if (fast_p1) {
        path_buf.assign(ps3_dir);
        path_buf.append("/USRDIR/GOW2/exec/gow2.psarc");
        fast_p2 = stat_is_file(path_buf.c_str());
    }
    if (fast_p1 && fast_p2) {
        res.ok = true;
        return res;
    }

    // Full fallback preserving exact upstream error order + case-insensitive & .66600 split support.
    std::string usrdir_p;
    bool usr_d = false;
    if (!find_child_ci_posix(ps3_dir, "USRDIR", usrdir_p, &usr_d) || !usr_d) {
        res.ok = false;
        res.problem = "It has no PS3_GAME/USRDIR/GOW1 folder. Is the copy complete?";
        return res;
    }

    std::string gow_dirs[2];
    const char* subs[2] = {"GOW1", "GOW2"};
    for (int k = 0; k < 2; ++k) {
        bool is_d = false;
        if (!find_child_ci_posix(usrdir_p, subs[k], gow_dirs[k], &is_d) || !is_d) {
            res.ok = false;
            res.problem = std::string("It has no PS3_GAME/USRDIR/") + subs[k] + " folder. Is the copy complete?";
            return res;
        }
    }

    const char* archives[2] = {"GOW1/exec/gow1.psarc", "GOW2/exec/gow2.psarc"};
    const char* archive_files[2] = {"gow1.psarc", "gow2.psarc"};
    const char* split_files[2] = {"gow1.psarc.66600", "gow2.psarc.66600"};
    for (int k = 0; k < 2; ++k) {
        std::string exec_dir;
        bool exec_d = false;
        bool found_arc = false;
        if (find_child_ci_posix(gow_dirs[k], "exec", exec_dir, &exec_d) && exec_d) {
            std::string arc_p;
            bool is_r = false;
            if (find_child_ci_posix(exec_dir, archive_files[k], arc_p, nullptr, &is_r) && is_r) {
                found_arc = true;
            } else if (find_child_ci_posix(exec_dir, split_files[k], arc_p, nullptr, &is_r) && is_r) {
                found_arc = true;
            }
        }
        if (!found_arc) {
            res.ok = false;
            res.problem = std::string("It is missing PS3_GAME/USRDIR/") + archives[k] +
                          ", the game's data archive (6 to 7 GB). The copy is not complete: "
                          "copy that file over again from your dump.";
            return res;
        }
    }

    res.ok = true;
    return res;
}
#else
std::optional<fs::path> find_child_ci(const fs::path& parent, std::string_view name) {
    std::error_code ec;
    fs::path direct = parent / name;
    if (fs::exists(direct, ec)) return direct;

    for (auto it = fs::directory_iterator(parent, ec); !ec && it != fs::directory_iterator(); ++it) {
        if (iequals_ascii(it->path().filename().string(), name)) {
            return it->path();
        }
    }
    return std::nullopt;
}

std::optional<fs::path> resolve_folder_rel(const fs::path& root, std::string_view rel, bool is_flat) {
    fs::path cur = root;
    size_t i = 0;
    const size_t n = rel.size();
    bool first = true;
    while (i < n) {
        while (i < n && rel[i] == '/') ++i;
        size_t start = i;
        while (i < n && rel[i] != '/') ++i;
        if (i == start) break;
        std::string_view seg = rel.substr(start, i - start);
        if (first) {
            first = false;
            if (is_flat && iequals_ascii(seg, "ps3_game")) continue;
        }
        auto nxt = find_child_ci(cur, seg);
        if (!nxt) return std::nullopt;
        cur = std::move(*nxt);
    }
    return cur;
}

std::optional<GameCopyLocation> copy_root_win(const fs::path& d) {
    std::error_code ec;
    auto ps3 = find_child_ci(d, "PS3_GAME");
    if (ps3 && fs::is_directory(*ps3, ec)) {
        return GameCopyLocation{d, false, false};
    }
    if (iequals_ascii(d.filename().string(), "ps3_game") && d.has_parent_path() && d.parent_path() != d) {
        return GameCopyLocation{d.parent_path(), false, false};
    }
    auto usrdir = find_child_ci(d, "USRDIR");
    auto sfo = find_child_ci(d, "PARAM.SFO");
    if (usrdir && fs::is_directory(*usrdir, ec) && sfo && fs::is_regular_file(*sfo, ec)) {
        return GameCopyLocation{d, false, true};
    }
    return std::nullopt;
}

ValidationResult check_folder_win(const GameCopyLocation& loc) {
    ValidationResult res;
    res.location = loc;
    std::error_code ec;

    auto read_rel = [&](std::string_view rel, size_t max_bytes) -> std::optional<std::vector<uint8_t>> {
        auto p = resolve_folder_rel(loc.root, rel, loc.is_flat);
        if (!p) return std::nullopt;
        std::vector<uint8_t> buf;
        if (!read_file_to_bytes(*p, buf, max_bytes)) return std::nullopt;
        return buf;
    };
    auto is_dir_rel = [&](std::string_view rel) -> bool {
        auto p = resolve_folder_rel(loc.root, rel, loc.is_flat);
        return p.has_value() && fs::is_directory(*p, ec);
    };
    auto has_file_rel = [&](const std::string& rel) -> bool {
        auto p = resolve_folder_rel(loc.root, rel, loc.is_flat);
        if (p && fs::is_regular_file(*p, ec)) return true;
        auto sp = resolve_folder_rel(loc.root, rel + ".66600", loc.is_flat);
        return sp.has_value() && fs::is_regular_file(*sp, ec);
    };

    if (auto sfo_data = read_rel("PS3_GAME/PARAM.SFO", 1u << 16)) {
        auto [tid, title] = parse_sfo_view(sfo_data->data(), sfo_data->size());
        res.title_id = std::move(tid);
        res.title = std::move(title);
    }
    res.is_expected_region = res.title_id.empty() || res.title_id == kExpectedTitleId;

    auto gtf_data = read_rel("PS3_GAME/USRDIR/data/gow_i1080.gtf", 0x30);
    if (!gtf_data) {
        res.ok = false;
        if (!res.title.empty()) {
            res.problem = "It is \"" + res.title + "\" (" + res.title_id +
                          ") and it does not have the game's files (PS3_GAME/USRDIR/data/gow_i1080.gtf). "
                          "Is it God of War Collection, and is the copy complete?";
        } else if (!is_dir_rel("PS3_GAME/USRDIR")) {
            res.problem = "It has no PS3_GAME/USRDIR folder.";
        } else {
            res.problem = "The game's files are missing (PS3_GAME/USRDIR/data/gow_i1080.gtf). Is the copy complete?";
        }
        return res;
    }
    if (!gtf_ok_view(gtf_data->data(), gtf_data->size())) {
        res.ok = false;
        res.problem = "Its game files are encrypted. Use a decrypted copy: a folder dumped from a PS3, "
                      "or an .iso decrypted with the disc's key.";
        return res;
    }
    for (const char* sub : {"GOW1", "GOW2"}) {
        if (!is_dir_rel(std::string("PS3_GAME/USRDIR/") + sub)) {
            res.ok = false;
            res.problem = std::string("It has no PS3_GAME/USRDIR/") + sub + " folder. Is the copy complete?";
            return res;
        }
    }
    for (const char* archive : {"GOW1/exec/gow1.psarc", "GOW2/exec/gow2.psarc"}) {
        if (!has_file_rel(std::string("PS3_GAME/USRDIR/") + archive)) {
            res.ok = false;
            res.problem = std::string("It is missing PS3_GAME/USRDIR/") + archive +
                          ", the game's data archive (6 to 7 GB). The copy is not complete: "
                          "copy that file over again from your dump.";
            return res;
        }
    }
    res.ok = true;
    return res;
}
#endif

ValidationResult check_iso_location(const GameCopyLocation& loc, int adopted_fd = -1) {
    ValidationResult res;
    res.location = loc;

    IsoImage iso(loc.root);
#ifndef _WIN32
    auto [ok, err] = (adopted_fd >= 0) ? iso.open_adopted_fd(adopted_fd) : iso.open();
#else
    (void)adopted_fd;
    auto [ok, err] = iso.open();
#endif
    if (!ok) {
        res.ok = false;
        res.problem = std::move(err);
        return res;
    }

    if (const IsoEntry* sfo = iso.find_sv("PS3_GAME/PARAM.SFO"); sfo && !sfo->is_dir) {
        uint8_t sfo_stack[4096];
        std::vector<uint8_t> sfo_heap;
        size_t want = static_cast<size_t>(std::min<uint64_t>(sfo->size, 1u << 16));
        const uint8_t* ptr = nullptr;
        int64_t got = -1;
        if (want <= sizeof(sfo_stack)) {
            got = iso.read_into(*sfo, sfo_stack, want, 0);
            ptr = sfo_stack;
        } else {
            sfo_heap.resize(want);
            got = iso.read_into(*sfo, sfo_heap.data(), want, 0);
            ptr = sfo_heap.data();
        }
        if (got > 0) {
            auto [tid, title] = parse_sfo_view(ptr, static_cast<size_t>(got));
            res.title_id = std::move(tid);
            res.title = std::move(title);
        }
    }
    if (!iso.last_error().empty()) {
        res.ok = false;
        res.problem = iso.last_error();
        return res;
    }
    res.is_expected_region = res.title_id.empty() || res.title_id == kExpectedTitleId;

    const IsoEntry* gtf = iso.find_sv("PS3_GAME/USRDIR/data/gow_i1080.gtf");
    if (!iso.last_error().empty()) {
        res.ok = false;
        res.problem = iso.last_error();
        return res;
    }
    if (!gtf || gtf->is_dir) {
        res.ok = false;
        if (!res.title.empty()) {
            res.problem = "It is \"" + res.title + "\" (" + res.title_id +
                          ") and it does not have the game's files (PS3_GAME/USRDIR/data/gow_i1080.gtf). "
                          "Is it God of War Collection, and is the copy complete?";
        } else {
            const IsoEntry* usr = iso.find_sv("PS3_GAME/USRDIR");
            if (!usr || !usr->is_dir) {
                res.problem = "It has no PS3_GAME/USRDIR folder.";
            } else {
                res.problem = "The game's files are missing (PS3_GAME/USRDIR/data/gow_i1080.gtf). Is the copy complete?";
            }
        }
        return res;
    }

    uint8_t gtf_buf[0x30];
    int64_t gtf_got = iso.read_into(*gtf, gtf_buf, sizeof(gtf_buf), 0);
    if (gtf_got < 0 || !gtf_ok_view(gtf_buf, static_cast<size_t>(gtf_got))) {
        res.ok = false;
        res.problem = "Its game files are encrypted. Use a decrypted copy: a folder dumped from a PS3, "
                      "or an .iso decrypted with the disc's key.";
        return res;
    }

    const IsoEntry* gow1 = iso.find_sv("PS3_GAME/USRDIR/GOW1");
    if (!gow1 || !gow1->is_dir) {
        res.ok = false;
        res.problem = "It has no PS3_GAME/USRDIR/GOW1 folder. Is the copy complete?";
        return res;
    }
    const IsoEntry* gow2 = iso.find_sv("PS3_GAME/USRDIR/GOW2");
    if (!gow2 || !gow2->is_dir) {
        res.ok = false;
        res.problem = "It has no PS3_GAME/USRDIR/GOW2 folder. Is the copy complete?";
        return res;
    }

    const IsoEntry* p1 = iso.find_sv("PS3_GAME/USRDIR/GOW1/exec/gow1.psarc");
    if (!p1 || p1->is_dir) {
        res.ok = false;
        res.problem = "It is missing PS3_GAME/USRDIR/GOW1/exec/gow1.psarc, the game's data archive (6 to 7 GB). "
                      "The copy is not complete: copy that file over again from your dump.";
        return res;
    }
    const IsoEntry* p2 = iso.find_sv("PS3_GAME/USRDIR/GOW2/exec/gow2.psarc");
    if (!p2 || p2->is_dir) {
        res.ok = false;
        res.problem = "It is missing PS3_GAME/USRDIR/GOW2/exec/gow2.psarc, the game's data archive (6 to 7 GB). "
                      "The copy is not complete: copy that file over again from your dump.";
        return res;
    }
    if (!iso.last_error().empty()) {
        res.ok = false;
        res.problem = iso.last_error();
        return res;
    }

    res.ok = true;
    return res;
}

ValidationResult check_location(const GameCopyLocation& loc) {
    if (loc.is_iso) return check_iso_location(loc);
#ifndef _WIN32
    return check_folder_posix(loc);
#else
    return check_folder_win(loc);
#endif
}

std::optional<GameCopyLocation> copy_root(const fs::path& d) {
#ifndef _WIN32
    return copy_root_posix(d.native());
#else
    return copy_root_win(d);
#endif
}

void find_below(const fs::path& dir, int depth, std::vector<GameCopyLocation>& out) {
    if (out.size() >= kMaxCandidates) return;
    if (auto loc = copy_root(dir)) {
        out.push_back(std::move(*loc));
        return;
    }
    if (depth <= 0) return;

    std::vector<fs::path> subdirs;
    std::vector<fs::path> isos;
#ifndef _WIN32
    const std::string& dstr = dir.native();
    DIR* dp = ::opendir(dstr.c_str());
    if (dp) {
        std::string full;
        while (struct dirent* ent = ::readdir(dp)) {
            const char* dn = ent->d_name;
            if (dn[0] == '.' && (dn[1] == '\0' || (dn[1] == '.' && dn[2] == '\0'))) continue;
            full.assign(dstr);
            if (!full.empty() && full.back() != '/') full.push_back('/');
            full.append(dn);
            bool is_d = (ent->d_type == DT_DIR);
            bool is_r = (ent->d_type == DT_REG);
            if (ent->d_type == DT_UNKNOWN || ent->d_type == DT_LNK) {
                stat_exists(full.c_str(), &is_d, &is_r);
            }
            if (is_d) {
                subdirs.emplace_back(full);
            } else if (is_r) {
                std::string_view sv(dn);
                if (sv.size() >= 4 && iequals_ascii(sv.substr(sv.size() - 4), ".iso")) {
                    isos.emplace_back(full);
                }
            }
        }
        ::closedir(dp);
    }
#else
    std::error_code ec;
    for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator(); ++it) {
        std::error_code iec;
        if (it->is_directory(iec)) {
            subdirs.push_back(it->path());
        } else if (it->is_regular_file(iec) && is_iso_path(it->path())) {
            isos.push_back(it->path());
        }
    }
#endif
    std::sort(isos.begin(), isos.end());
    std::sort(subdirs.begin(), subdirs.end());

    for (const auto& iso : isos) {
        if (out.size() >= kMaxCandidates) break;
        out.push_back(GameCopyLocation{iso, true, false});
    }
    for (const auto& sub : subdirs) {
        if (out.size() >= kMaxCandidates) break;
        find_below(sub, depth - 1, out);
    }
}

struct IniKvView {
    std::string_view key;
    std::string_view val;
};

std::optional<IniKvView> parse_ini_kv_sv(std::string_view line) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] == '#' || line[i] == ';') return std::nullopt;
    auto eq = line.find('=', i);
    if (eq == std::string_view::npos) return std::nullopt;

    std::string_view key = line.substr(i, eq - i);
    while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.remove_suffix(1);
    if (key.empty()) return std::nullopt;

    std::string_view val = line.substr(eq + 1);
    auto is_trim = [](char c) {
        return c == ' ' || c == '\t' || c == '"' || c == '\r' || c == '\n';
    };
    while (!val.empty() && is_trim(val.front())) val.remove_prefix(1);
    while (!val.empty() && is_trim(val.back())) val.remove_suffix(1);
    return IniKvView{key, val};
}

}  // namespace

IsoImage::IsoImage(fs::path file_path) : file_path_(std::move(file_path)) {}

IsoImage::~IsoImage() {
    close_handle();
}

IsoImage::IsoImage(IsoImage&& other) noexcept
    : file_path_(std::move(other.file_path_)),
#ifdef _WIN32
      fp_(other.fp_),
#else
      fd_(other.fd_),
#endif
      block_size_(other.block_size_),
      joliet_(other.joliet_),
      root_entry_(std::move(other.root_entry_)),
      window_off_(other.window_off_),
      window_len_(other.window_len_),
      dir_caches_(std::move(other.dir_caches_)),
      total_entries_(other.total_entries_),
      last_error_(std::move(other.last_error_)) {
    if (window_len_ > 0) std::memcpy(window_, other.window_, window_len_);
#ifdef _WIN32
    other.fp_ = nullptr;
#else
    other.fd_ = -1;
#endif
}

IsoImage& IsoImage::operator=(IsoImage&& other) noexcept {
    if (this != &other) {
        close_handle();
        file_path_ = std::move(other.file_path_);
#ifdef _WIN32
        fp_ = other.fp_;
        other.fp_ = nullptr;
#else
        fd_ = other.fd_;
        other.fd_ = -1;
#endif
        block_size_ = other.block_size_;
        joliet_ = other.joliet_;
        root_entry_ = std::move(other.root_entry_);
        window_off_ = other.window_off_;
        window_len_ = other.window_len_;
        if (window_len_ > 0) std::memcpy(window_, other.window_, window_len_);
        dir_caches_ = std::move(other.dir_caches_);
        total_entries_ = other.total_entries_;
        last_error_ = std::move(other.last_error_);
    }
    return *this;
}

void IsoImage::close_handle() noexcept {
#ifdef _WIN32
    if (fp_) {
        std::fclose(static_cast<FILE*>(fp_));
        fp_ = nullptr;
    }
#else
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
#endif
}

int64_t IsoImage::pread_raw(uint64_t offset, uint8_t* dst, size_t len) const {
    if (len == 0) return 0;
#ifdef _WIN32
    if (!fp_) return -1;
    FILE* f = static_cast<FILE*>(fp_);
    if (_fseeki64(f, static_cast<__int64>(offset), SEEK_SET) != 0) return -1;
    size_t got = std::fread(dst, 1, len, f);
    return static_cast<int64_t>(got);
#else
    if (fd_ < 0) return -1;
    size_t total = 0;
    while (total < len) {
        ssize_t n = ::pread(fd_, dst + total, len - total, static_cast<off_t>(offset + total));
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;
        total += static_cast<size_t>(n);
    }
    return static_cast<int64_t>(total);
#endif
}

int64_t IsoImage::pread_bytes(uint64_t offset, uint8_t* dst, size_t len) const {
    if (len == 0) return 0;
    if (window_len_ > 0 && offset >= window_off_ &&
        offset - window_off_ <= window_len_ &&
        len <= window_len_ - (offset - window_off_)) {
        std::memcpy(dst, window_ + (offset - window_off_), len);
        return static_cast<int64_t>(len);
    }
    return pread_raw(offset, dst, len);
}

const IsoImage::DirCache* IsoImage::load_dir(const IsoExtent& ex) const {
    for (const auto& dc : dir_caches_) {
        if (dc->extent_offset == ex.offset) return dc.get();
    }

    if (ex.size > kMaxIsoDirBytes) {
        last_error_ = "The image's file system is damaged (a huge directory).";
        return nullptr;
    }

    uint8_t stack_buf[8192];
    std::vector<uint8_t> heap_buf;
    uint8_t* buf_ptr = stack_buf;
    const size_t buf_sz = static_cast<size_t>(ex.size);
    if (buf_sz > sizeof(stack_buf)) {
        heap_buf.resize(buf_sz);
        buf_ptr = heap_buf.data();
    }

    if (buf_sz > 0) {
        int64_t got = pread_bytes(ex.offset, buf_ptr, buf_sz);
        if (got < 0 || static_cast<size_t>(got) < buf_sz) {
            last_error_ = "The image could not be read. Is the file complete?";
            return nullptr;
        }
    }

    auto cache = std::make_unique<DirCache>();
    cache->extent_offset = ex.offset;
    cache->children.reserve(16);

    std::optional<size_t> pending;
    size_t o = 0;
    while (o < buf_sz) {
        uint8_t rec_len = buf_ptr[o];
        if (rec_len == 0) {
            o = (o / kIsoSector + 1) * kIsoSector;
            continue;
        }
        if (rec_len < 34 || o + rec_len > buf_sz || 33u + buf_ptr[o + 32] > rec_len) break;
        const uint8_t* r = buf_ptr + o;
        o += rec_len;

        if (r[32] == 1 && (r[33] == 0 || r[33] == 1)) continue;

        uint8_t flags = r[25];
        uint64_t at = uint64_t(le32(r + 2)) * block_size_;
        uint64_t sz = uint64_t(le32(r + 10));
        std::string name = iso_record_name(r, joliet_);
        if (name.empty()) continue;

        if (pending && cache->children[*pending].name == name) {
            cache->children[*pending].extents.push_back(IsoExtent{at, sz});
            cache->children[*pending].size += sz;
            if ((flags & 0x80) == 0) pending.reset();
            continue;
        }

        pending.reset();
        if (total_entries_ >= kMaxIsoEntries) {
            last_error_ = "The image's file system is damaged (too many files).";
            return nullptr;
        }

        bool is_dir = (flags & 0x02) != 0;
        IsoEntry entry;
        entry.name = std::move(name);
        entry.is_dir = is_dir;
        entry.size = is_dir ? 0 : sz;
        entry.extents.push_back(IsoExtent{at, sz});

        size_t idx = cache->children.size();
        cache->children.push_back(std::move(entry));
        ++total_entries_;
        if (!is_dir && (flags & 0x80) != 0) {
            pending = idx;
        }
    }

    const DirCache* ptr = cache.get();
    dir_caches_.push_back(std::move(cache));
    return ptr;
}

std::pair<bool, std::string> IsoImage::open() {
    close_handle();
#ifdef _WIN32
    fp_ = _wfopen(file_path_.c_str(), L"rb");
    if (!fp_) return {false, "The file cannot be opened."};
#else
    fd_ = ::open(file_path_.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd_ < 0) return {false, "The file cannot be opened."};
#endif
    return parse_open_handle();
}

#ifndef _WIN32
std::pair<bool, std::string> IsoImage::open_adopted_fd(int fd) {
    close_handle();
    fd_ = fd;
    if (fd_ < 0) return {false, "The file cannot be opened."};
    return parse_open_handle();
}
#endif

std::pair<bool, std::string> IsoImage::parse_open_handle() {
    dir_caches_.clear();
    total_entries_ = 0;
    last_error_.clear();
    block_size_ = kIsoSector;
    joliet_ = false;
    window_off_ = 16 * kIsoSector;
    window_len_ = 0;

    // Single 64 KiB read-ahead window (uninitialized member buffer: 0 heap allocs, 0 zero-fill!)
    int64_t wgot = pread_raw(window_off_, window_, sizeof(window_));
    if (wgot <= 0) {
        close_handle();
        return {false, "It is not a disc image (it has no ISO 9660 file system)."};
    }
    window_len_ = static_cast<size_t>(wgot);

    uint8_t pvd_root[34]{};
    uint8_t jol_root[34]{};
    bool has_pvd = false;
    bool has_jol = false;

    uint8_t extra_vd[kIsoSector];
    for (uint64_t s = 16; s < 16 + 64; ++s) {
        const uint8_t* vd = nullptr;
        uint64_t off = s * kIsoSector;
        if (off >= window_off_ && (off - window_off_) + kIsoSector <= window_len_) {
            vd = window_ + (off - window_off_);
        } else {
            if (pread_raw(off, extra_vd, kIsoSector) < static_cast<int64_t>(kIsoSector)) break;
            vd = extra_vd;
        }
        if (std::memcmp(vd + 1, "CD001", 5) != 0 || vd[0] == 255) break;
        if (vd[0] == 1 && !has_pvd) {
            std::memcpy(pvd_root, vd + 156, 34);
            has_pvd = true;
            uint16_t b = le16(vd + 128);
            if (b >= 512 && b <= kIsoSector) block_size_ = b;
        } else if (vd[0] == 2 && !has_jol &&
                   vd[88] == 0x25 && vd[89] == 0x2F &&
                   (vd[90] == 0x40 || vd[90] == 0x43 || vd[90] == 0x45)) {
            std::memcpy(jol_root, vd + 156, 34);
            has_jol = true;
        }
    }

    if (!has_pvd && !has_jol) {
        close_handle();
        return {false, "It is not a disc image (it has no ISO 9660 file system)."};
    }

    joliet_ = has_jol;
    const uint8_t* rr = joliet_ ? jol_root : pvd_root;

    root_entry_ = IsoEntry{};
    root_entry_.name.clear();
    root_entry_.is_dir = true;
    root_entry_.size = 0;
    root_entry_.extents.push_back(IsoExtent{uint64_t(le32(rr + 2)) * block_size_, uint64_t(le32(rr + 10))});
    total_entries_ = 1;

    if (!load_dir(root_entry_.extents[0])) {
        std::string err = last_error_.empty() ? "The image could not be read. Is the file complete?" : last_error_;
        close_handle();
        dir_caches_.clear();
        return {false, std::move(err)};
    }

    return {true, ""};
}

const IsoEntry* IsoImage::find_sv(std::string_view rel_path) const {
    while (!rel_path.empty() && rel_path.front() == '/') rel_path.remove_prefix(1);
    while (!rel_path.empty() && rel_path.back() == '/') rel_path.remove_suffix(1);
    if (rel_path.empty()) return &root_entry_;

    const IsoEntry* cur = &root_entry_;
    size_t i = 0;
    const size_t n = rel_path.size();
    while (i < n) {
        while (i < n && rel_path[i] == '/') ++i;
        size_t start = i;
        while (i < n && rel_path[i] != '/') ++i;
        if (i == start) break;
        std::string_view seg = rel_path.substr(start, i - start);

        if (!cur->is_dir || cur->extents.empty()) return nullptr;
        const DirCache* dc = load_dir(cur->extents[0]);
        if (!dc) return nullptr;

        const IsoEntry* next_entry = nullptr;
        for (const auto& ch : dc->children) {
            if (iequals_ascii(ch.name, seg)) {
                next_entry = &ch;
                break;
            }
        }
        if (!next_entry) return nullptr;
        cur = next_entry;
    }
    return cur;
}

const IsoEntry* IsoImage::find(const std::string& rel_path) const {
    return find_sv(rel_path);
}

int64_t IsoImage::read_into(const IsoEntry& entry, uint8_t* dst, size_t max_bytes, uint64_t offset) const {
    if (entry.is_dir || offset >= entry.size) return 0;
    size_t want_total = static_cast<size_t>(std::min<uint64_t>(max_bytes, entry.size - offset));
    size_t done = 0;
    uint64_t base = 0;
    for (const auto& ex : entry.extents) {
        if (done >= want_total) break;
        uint64_t pos = offset + done;
        if (pos < base + ex.size) {
            uint64_t in_ex = pos - base;
            size_t want = static_cast<size_t>(std::min<uint64_t>(ex.size - in_ex, want_total - done));
            int64_t got = pread_bytes(ex.offset + in_ex, dst + done, want);
            if (got < 0) return -1;
            done += static_cast<size_t>(got);
            if (static_cast<size_t>(got) < want) break;
        }
        base += ex.size;
    }
    return static_cast<int64_t>(done);
}

std::pair<std::string, std::string> parse_sfo(const std::vector<uint8_t>& data) {
    return parse_sfo_view(data.data(), data.size());
}

bool gtf_ok(const std::vector<uint8_t>& data) {
    return gtf_ok_view(data.data(), data.size());
}

ValidationResult validate_pick(const fs::path& pick) {
#ifndef _WIN32
    // Fast path 1: direct .iso file pick — check extension FIRST, zero extra stat/opendir!
    if (is_iso_path(pick)) {
        int iso_fd = ::open(pick.c_str(), O_RDONLY | O_CLOEXEC);
        if (iso_fd >= 0) {
            // Confirm it's not a directory named "*.iso" by checking realpath + IsoImage pread (EISDIR fails cleanly).
            struct stat st;
            if (::fstat(iso_fd, &st) == 0 && !S_ISDIR(st.st_mode)) {
                std::string norm_str = fast_realpath_posix(pick);
                return check_iso_location(GameCopyLocation{fs::path(std::move(norm_str)), true, false}, iso_fd);
            }
            ::close(iso_fd);
        }
    }

    // Fast path 2: standard folder pick containing PS3_GAME/PARAM.SFO (zero stat on pick or PS3_GAME!)
    {
        const std::string& pstr = pick.native();
        std::string path_buf;
        path_buf.reserve(pstr.size() + 48);
        path_buf.assign(pstr);
        if (!path_buf.empty() && path_buf.back() != '/') path_buf.push_back('/');
        size_t base_len = path_buf.size();
        path_buf.append("PS3_GAME/PARAM.SFO");

        uint8_t sfo_stack[4096];
        std::vector<uint8_t> sfo_heap;
        const uint8_t* ptr = nullptr;
        size_t len = 0;
        if (read_path_small(path_buf.c_str(), sfo_stack, sizeof(sfo_stack), 1u << 16, sfo_heap, ptr, len)) {
            ValidationResult res;
            auto [tid, title] = parse_sfo_view(ptr, len);
            res.title_id = std::move(tid);
            res.title = std::move(title);
            res.is_expected_region = res.title_id.empty() || res.title_id == kExpectedTitleId;

            path_buf.resize(base_len);
            path_buf.append("PS3_GAME/USRDIR/data/gow_i1080.gtf");
            uint8_t gtf_buf[0x30];
            std::vector<uint8_t> dummy_heap;
            if (read_path_small(path_buf.c_str(), gtf_buf, sizeof(gtf_buf), 0x30, dummy_heap, ptr, len)) {
                std::string norm_str = fast_realpath_posix(pick);
                res.location = GameCopyLocation{fs::path(std::move(norm_str)), false, false};
                if (!gtf_ok_view(ptr, len)) {
                    res.ok = false;
                    res.problem = "Its game files are encrypted. Use a decrypted copy: a folder dumped from a PS3, "
                                  "or an .iso decrypted with the disc's key.";
                    return res;
                }
                path_buf.resize(base_len);
                path_buf.append("PS3_GAME/USRDIR/GOW1/exec/gow1.psarc");
                if (stat_is_file(path_buf.c_str())) {
                    path_buf.resize(base_len);
                    path_buf.append("PS3_GAME/USRDIR/GOW2/exec/gow2.psarc");
                    if (stat_is_file(path_buf.c_str())) {
                        res.ok = true;
                        return res;
                    }
                }
                // Missing psarc or .66600 split or CI name -> run full ordered fallback
                return check_folder_posix(*res.location);
            }
        }
    }

    bool is_dir = false;
    if (!stat_exists(pick.c_str(), &is_dir)) {
        ValidationResult r;
        r.ok = false;
        r.problem = "It is not there. Is the drive connected?";
        return r;
    }

    fs::path norm(fast_realpath_posix(pick));
    if (!is_dir && is_iso_path(norm)) {
        return check_iso_location(GameCopyLocation{norm, true, false});
    }

    fs::path dir_pick = is_dir ? norm : norm.parent_path();
    if (auto loc = copy_root_posix(dir_pick.native())) {
        return check_folder_posix(*loc);
    }

    fs::path p = dir_pick;
    for (int i = 0; i < 4; ++i) {
        if (!p.has_parent_path() || p.parent_path() == p) break;
        p = p.parent_path();
        if (auto loc = copy_root_posix(p.native())) {
            return check_folder_posix(*loc);
        }
    }

    std::vector<GameCopyLocation> cands;
    find_below(dir_pick, 2, cands);
#else
    std::error_code ec;
    if (!fs::exists(pick, ec)) {
        ValidationResult r;
        r.ok = false;
        r.problem = "It is not there. Is the drive connected?";
        return r;
    }
    fs::path norm = fs::weakly_canonical(pick, ec);
    if (ec) norm = fs::absolute(pick, ec);

    if (!fs::is_directory(norm, ec)) {
        if (is_iso_path(norm)) {
            return check_iso_location(GameCopyLocation{norm, true, false});
        }
        norm = norm.parent_path();
    }

    fs::path p = norm;
    for (int i = 0; i < 5; ++i) {
        if (auto loc = copy_root(p)) return check_location(*loc);
        if (!p.has_parent_path() || p.parent_path() == p) break;
        p = p.parent_path();
    }

    std::vector<GameCopyLocation> cands;
    find_below(norm, 2, cands);
#endif

    if (cands.empty()) {
        ValidationResult r;
        r.ok = false;
        r.problem = "No PS3_GAME folder or .iso file was found there.";
        return r;
    }

    auto rank = [](const GameCopyLocation& loc) {
        std::string n = to_lower_ascii(loc.root.filename().string());
        bool named = (n.find("god") != std::string::npos) ||
                     (n.find("gow") != std::string::npos) ||
                     (n.find("bcus98229") != std::string::npos);
        return (named ? 0 : 2) + (loc.is_iso ? 1 : 0);
    };
    std::stable_sort(cands.begin(), cands.end(),
                     [&](const auto& a, const auto& b) { return rank(a) < rank(b); });

    std::optional<ValidationResult> first_ok;
    std::optional<ValidationResult> gow_bad;
    std::optional<ValidationResult> first_bad;

    for (const auto& loc : cands) {
        ValidationResult res = check_location(loc);
        if (res.ok && res.title_id == kExpectedTitleId) return res;
        if (res.ok && !first_ok) first_ok = res;
        if (!res.ok && !first_bad) first_bad = res;
        if (!res.ok && !gow_bad && icontains_ascii(res.title, "god of war")) {
            gow_bad = res;
        }
    }

    if (first_ok) return *first_ok;
    if (cands.size() == 1 && first_bad) return *first_bad;
    if (gow_bad && gow_bad->location) {
        gow_bad->problem = gow_bad->location->root.string() + ":\n" + gow_bad->problem;
        return *gow_bad;
    }

    ValidationResult r;
    r.ok = false;
    r.problem = "None of the " + std::to_string(cands.size()) + " game copies there is God of War Collection.";
    return r;
}

std::map<std::string, std::string> read_gowc_ini(const fs::path& game_dir) {
    std::map<std::string, std::string> result;
    std::string content;
    if (!read_file_to_string(game_dir / "gowc.ini", content)) return result;

    std::string_view sv(content);
    if (sv.size() >= 3 &&
        static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB &&
        static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    size_t pos = 0;
    while (pos < sv.size()) {
        size_t nl = sv.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, nl - pos);
        pos = (nl == std::string_view::npos) ? sv.size() : (nl + 1);
        if (auto kv = parse_ini_kv_sv(line)) {
            result.try_emplace(to_lower_ascii(kv->key), std::string(kv->val));
        }
    }
    return result;
}

std::optional<fs::path> get_configured_disc(
    const fs::path& game_dir,
    const std::function<fs::path(const std::string&)>& path_parser) {
    std::string content;
    if (!read_file_to_string(game_dir / "gowc.ini", content)) return std::nullopt;

    std::string_view sv(content);
    if (sv.size() >= 3 &&
        static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB &&
        static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    size_t pos = 0;
    while (pos < sv.size()) {
        size_t nl = sv.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, nl - pos);
        pos = (nl == std::string_view::npos) ? sv.size() : (nl + 1);
        if (auto kv = parse_ini_kv_sv(line); kv && iequals_ascii(kv->key, "disc")) {
            if (kv->val.empty()) return std::nullopt;
            std::string val_str(kv->val);
            if (path_parser) return path_parser(val_str);
            return parse_disc_path_from_ini(val_str, game_dir);
        }
    }
    return std::nullopt;
}

std::optional<fs::path> save_gowc_ini(
    const fs::path& game_dir,
    const fs::path& disc_path,
    bool disable_builtin_updater,
    const std::function<std::string(const fs::path&)>& path_formatter) {
    std::error_code dir_ec;
    fs::create_directories(game_dir, dir_ec);
    if (dir_ec) return std::nullopt;
    fs::path ini_path = game_dir / "gowc.ini";

    std::string existing;
    std::error_code ex_ec;
    bool exists = fs::exists(ini_path, ex_ec);
    if (ex_ec) return std::nullopt;
    bool has_existing = false;
    if (exists) {
        if (!read_file_to_string(ini_path, existing)) return std::nullopt;
        has_existing = true;
    }

    std::string formatted = path_formatter ? path_formatter(disc_path) : format_disc_path_for_ini(disc_path);

    std::string payload;
    payload.reserve(existing.size() + formatted.size() + 32);

    bool wrote_disc = false;
    bool has_updates = false;

    if (has_existing) {
        std::string_view sv(existing);
        if (sv.size() >= 3 &&
            static_cast<uint8_t>(sv[0]) == 0xEF &&
            static_cast<uint8_t>(sv[1]) == 0xBB &&
            static_cast<uint8_t>(sv[2]) == 0xBF) {
            sv.remove_prefix(3);
        }
        size_t pos = 0;
        while (pos < sv.size()) {
            size_t nl = sv.find('\n', pos);
            std::string_view line = (nl == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, nl - pos);
            pos = (nl == std::string_view::npos) ? sv.size() : (nl + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.remove_suffix(1);

            if (auto kv = parse_ini_kv_sv(line)) {
                if (iequals_ascii(kv->key, "disc")) {
                    if (!wrote_disc) {
                        payload.append("disc=");
                        payload.append(formatted);
                        payload.append("\r\n");
                        wrote_disc = true;
                    }
                    continue;
                }
                if (iequals_ascii(kv->key, "updates")) has_updates = true;
            }
            payload.append(line.data(), line.size());
            payload.append("\r\n");
        }
    }

    if (!wrote_disc) {
        payload.append("disc=");
        payload.append(formatted);
        payload.append("\r\n");
    }
    if (disable_builtin_updater && !has_updates) {
        payload.append("updates=off\r\n");
    }

    if (!atomic_write_bytes(ini_path, payload.data(), payload.size())) {
        return std::nullopt;
    }
    return ini_path;
}

}  // namespace gowc
