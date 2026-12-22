#include "proton.hpp"
#include "paths.hpp"
#include "util.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

#ifndef _WIN32

// Zero-copy streaming VDF token reader (only copies into scratch when escape sequences exist).
bool next_vdf_tok(std::string_view text, size_t& pos, std::string& scratch,
                  std::string_view& out_tok, bool& out_quoted) {
    const size_t n = text.size();
    while (pos < n) {
        char ch = text[pos];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            ++pos;
            continue;
        }
        if (ch == '/' && pos + 1 < n && text[pos + 1] == '/') {
            size_t nl = text.find('\n', pos + 2);
            if (nl == std::string_view::npos) {
                pos = n;
                return false;
            }
            pos = nl + 1;
            continue;
        }
        if (ch == '{' || ch == '}') {
            out_tok = text.substr(pos, 1);
            out_quoted = false;
            ++pos;
            return true;
        }
        if (ch == '"') {
            ++pos;
            size_t start = pos;
            bool has_esc = false;
            while (pos < n) {
                char c = text[pos];
                if (c == '\\' && pos + 1 < n) {
                    has_esc = true;
                    pos += 2;
                    continue;
                }
                if (c == '"') break;
                ++pos;
            }
            size_t end = pos;
            if (pos < n && text[pos] == '"') ++pos;
            out_quoted = true;
            if (!has_esc) {
                out_tok = text.substr(start, end - start);
            } else {
                scratch.clear();
                scratch.reserve(end - start);
                for (size_t k = start; k < end; ++k) {
                    if (text[k] == '\\' && k + 1 < end) {
                        char nxt = text[++k];
                        if (nxt == 'n') scratch.push_back('\n');
                        else if (nxt == 't') scratch.push_back('\t');
                        else if (nxt == 'r') scratch.push_back('\r');
                        else scratch.push_back(nxt);
                    } else {
                        scratch.push_back(text[k]);
                    }
                }
                out_tok = scratch;
            }
            return true;
        }
        size_t start = pos;
        while (pos < n && text[pos] != ' ' && text[pos] != '\t' && text[pos] != '\r' &&
               text[pos] != '\n' && text[pos] != '{' && text[pos] != '}' && text[pos] != '"') {
            if (text[pos] == '/' && pos + 1 < n && text[pos + 1] == '/') break;
            ++pos;
        }
        out_tok = text.substr(start, pos - start);
        out_quoted = false;
        return true;
    }
    return false;
}

void skip_vdf_block(std::string_view text, size_t& pos, std::string& scratch) {
    int depth = 1;
    std::string_view tok;
    bool quoted = false;
    while (depth > 0 && next_vdf_tok(text, pos, scratch, tok, quoted)) {
        if (!quoted && tok == "{") ++depth;
        else if (!quoted && tok == "}") --depth;
    }
}

void strip_utf8_bom(std::string_view& sv) {
    if (sv.size() >= 3 &&
        static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB &&
        static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }
}

// Allocation-free on-the-fly version tuple comparison (returns >0 if a > b, <0 if a < b, 0 if equal).
int compare_version_tuples(std::string_view a, std::string_view b) {
    auto next_num = [](std::string_view s, size_t& i, int& out) -> bool {
        while (i < s.size() && (s[i] < '0' || s[i] > '9')) ++i;
        if (i >= s.size()) return false;
        int val = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            val = val * 10 + (s[i] - '0');
            ++i;
        }
        out = val;
        return true;
    };
    size_t ia = 0, ib = 0;
    while (true) {
        int va = 0, vb = 0;
        bool ha = next_num(a, ia, va);
        bool hb = next_num(b, ib, vb);
        if (!ha && !hb) return 0;
        if (ha != hb) return ha ? 1 : -1;
        if (va != vb) return (va > vb) ? 1 : -1;
    }
}

bool has_any_digit(std::string_view s) {
    for (char c : s) {
        if (c >= '0' && c <= '9') return true;
    }
    return false;
}

int runner_tier(const ProtonRunner& r) {
    if (r.kind == "proton-ge") return 0;
    if (r.kind == "proton-cachyos") return 1;
    if (r.kind == "umu") return 2;
    if (r.kind == "proton-custom") return 3;
    if (r.kind == "proton-steam") {
        if (icontains_ascii(r.name, "experimental") || iequals_ascii(r.compat_tool_id, "proton_experimental")) return 4;
        if (icontains_ascii(r.name, "hotfix") || iequals_ascii(r.compat_tool_id, "proton_hotfix") ||
            icontains_ascii(r.name, "next")) return 5;
        return 6;
    }
    return 7;
}

bool runner_less(const ProtonRunner& a, const ProtonRunner& b) {
    int ta = runner_tier(a);
    int tb = runner_tier(b);
    if (ta != tb) return ta < tb;

    std::string_view va_src = has_any_digit(a.name) ? std::string_view(a.name) : std::string_view(a.compat_tool_id);
    std::string_view vb_src = has_any_digit(b.name) ? std::string_view(b.name) : std::string_view(b.compat_tool_id);
    int cmp = compare_version_tuples(va_src, vb_src);
    if (cmp != 0) return cmp > 0;  // newest first

    return iless_ascii(a.name, b.name);
}

std::optional<fs::path> find_in_path_sv(std::string_view exe_name, std::string_view path_env) {
    std::string cand;
    cand.reserve(128);
    size_t i = 0;
    const size_t n = path_env.size();
    while (i <= n) {
        size_t colon = path_env.find(':', i);
        std::string_view dir = (colon == std::string_view::npos) ? path_env.substr(i) : path_env.substr(i, colon - i);
        if (!dir.empty()) {
            cand.assign(dir.data(), dir.size());
            if (cand.back() != '/') cand.push_back('/');
            cand.append(exe_name.data(), exe_name.size());
            if (::access(cand.c_str(), X_OK) == 0 && fast_is_file_cstr(cand.c_str())) {
                return fs::path(std::move(cand));
            }
        }
        if (colon == std::string_view::npos) break;
        i = colon + 1;
    }
    return std::nullopt;
}

// Extract cleaned host PATH directly without allocating a full env map.
std::string get_clean_host_path() {
    if (const char* orig = std::getenv("GOWC_ORIG_PATH")) {
        return std::string(orig);
    }
    const char* raw_path = std::getenv("PATH");
    if (!raw_path || !*raw_path) return {};
    const char* raw_appdir = std::getenv("APPDIR");
    if (!raw_appdir || !*raw_appdir) {
        return std::string(raw_path);
    }
    std::string_view appdir(raw_appdir);
    while (!appdir.empty() && appdir.back() == '/') appdir.remove_suffix(1);
    if (appdir.empty()) return std::string(raw_path);

    std::string_view pv(raw_path);
    std::string out;
    out.reserve(pv.size());
    size_t i = 0;
    while (i <= pv.size()) {
        size_t colon = pv.find(':', i);
        std::string_view seg = (colon == std::string_view::npos) ? pv.substr(i) : pv.substr(i, colon - i);
        bool drop = (seg == appdir) ||
                    (seg.size() > appdir.size() && seg.compare(0, appdir.size(), appdir) == 0 && seg[appdir.size()] == '/');
        if (!drop) {
            if (!out.empty()) out.push_back(':');
            out.append(seg.data(), seg.size());
        }
        if (colon == std::string_view::npos) break;
        i = colon + 1;
    }
    return out;
}

bool is_flatpak_steam_path(const fs::path& p) {
    return p.native().find("com.valvesoftware.Steam") != std::string::npos;
}

std::vector<std::pair<fs::path, bool>> default_steam_roots() {
    fs::path home = get_home_dir();
    const std::string& hs = home.native();
    const std::pair<std::string, bool> cands[] = {
        {hs + "/.local/share/Steam", false},
        {hs + "/.steam/root", false},
        {hs + "/.steam/steam", false},
        {hs + "/.steam/debian-installation", false},
        {hs + "/.var/app/com.valvesoftware.Steam/.local/share/Steam", true},
        {hs + "/.var/app/com.valvesoftware.Steam/.steam/root", true},
    };
    std::vector<std::pair<fs::path, bool>> out;
    out.reserve(4);
    for (const auto& [p, fp] : cands) {
        if (!fast_is_dir_cstr(p.c_str())) continue;
        std::string real = fast_realpath_str(p);
        bool dup = false;
        for (const auto& [ep, _] : out) {
            if (ep.native() == real) { dup = true; break; }
        }
        if (!dup) out.emplace_back(fs::path(std::move(real)), fp);
    }
    return out;
}

struct CompatToolVdfEntry {
    std::string tool_id;
    std::string install_path;
    std::string display_name;
};

void parse_compat_tool_vdf(const std::string& content, std::vector<CompatToolVdfEntry>& out) {
    std::string_view sv(content);
    strip_utf8_bom(sv);
    size_t pos = 0;
    std::string k_buf, v_buf, scratch;
    std::string_view tok;
    bool quoted = false;

    while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
        if (!quoted && (tok == "{" || tok == "}")) continue;
        std::string top_key(tok);
        std::string_view nxt;
        bool nq = false;
        if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
        if (!nq && nxt == "{") {
            if (!iequals_ascii(top_key, "compatibilitytools")) {
                skip_vdf_block(sv, pos, scratch);
                continue;
            }
            // Inside compatibilitytools { ... }
            while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
                if (!quoted && tok == "}") break;
                if (!quoted && tok == "{") continue;
                std::string sub_key(tok);
                if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
                if (!nq && nxt == "{") {
                    if (!iequals_ascii(sub_key, "compat_tools")) {
                        skip_vdf_block(sv, pos, scratch);
                        continue;
                    }
                    // Inside compat_tools { "<tool_id>" { ... } }
                    while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
                        if (!quoted && tok == "}") break;
                        if (!quoted && tok == "{") continue;
                        std::string tid(tok);
                        if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
                        if (!nq && nxt == "{") {
                            CompatToolVdfEntry entry;
                            entry.tool_id = std::move(tid);
                            while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
                                if (!quoted && tok == "}") break;
                                if (!quoted && tok == "{") continue;
                                std::string fkey(tok);
                                if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
                                if (!nq && nxt == "{") {
                                    skip_vdf_block(sv, pos, scratch);
                                } else if (!nq && nxt == "}") {
                                    break;
                                } else {
                                    if (iequals_ascii(fkey, "install_path")) {
                                        entry.install_path = std::string(trim_sv(nxt));
                                    } else if (iequals_ascii(fkey, "display_name")) {
                                        entry.display_name = std::string(trim_sv(nxt));
                                    }
                                }
                            }
                            out.push_back(std::move(entry));
                        } else if (!nq && nxt == "}") {
                            break;
                        }
                    }
                } else if (!nq && nxt == "}") {
                    break;
                }
            }
        }
    }
}

void scan_compat_tools_dir_fd(
    int compat_fd,
    const std::string& cstr_canonical,
    const std::string& source_label,
    const std::optional<fs::path>& steam_root,
    bool is_flatpak,
    std::vector<ProtonRunner>& out) {
    DIR* dp = ::fdopendir(compat_fd);
    if (!dp) {
        ::close(compat_fd);
        return;
    }

    struct DirItem {
        std::string name;
        bool is_symlink;
    };
    std::vector<DirItem> entries;
    entries.reserve(8);

    while (struct dirent* ent = ::readdir(dp)) {
        const char* dn = ent->d_name;
        if (dn[0] == '.' && (dn[1] == '\0' || (dn[1] == '.' && dn[2] == '\0'))) continue;
        bool is_sym = (ent->d_type == DT_LNK);
        bool is_dir = (ent->d_type == DT_DIR);
        if (ent->d_type == DT_UNKNOWN || is_sym) {
            is_dir = fstatat_is_dir(compat_fd, dn);
            if (!is_sym) {
                struct stat lst;
                if (::fstatat(compat_fd, dn, &lst, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(lst.st_mode)) is_sym = true;
            }
        }
        if (is_dir) {
            entries.push_back(DirItem{dn, is_sym});
        }
    }

    std::sort(entries.begin(), entries.end(), [](const DirItem& a, const DirItem& b) {
        return iless_ascii(a.name, b.name);
    });

    std::string rel_buf;
    std::string vdf_content;
    std::vector<CompatToolVdfEntry> vdf_entries;
    for (const auto& item : entries) {
        bool found_from_vdf = false;
        rel_buf.assign(item.name);
        rel_buf.append("/compatibilitytool.vdf");
        if (read_openat_to_string(compat_fd, rel_buf.c_str(), vdf_content)) {
            vdf_entries.clear();
            parse_compat_tool_vdf(vdf_content, vdf_entries);
            for (auto& ve : vdf_entries) {
                bool used_custom_ip = (!ve.install_path.empty() && ve.install_path != ".");
                std::string tool_dir;
                if (!used_custom_ip) {
                    rel_buf.assign(item.name);
                    rel_buf.append("/proton");
                    if (!fstatat_is_file(compat_fd, rel_buf.c_str())) continue;
                    tool_dir.reserve(cstr_canonical.size() + 1 + item.name.size());
                    tool_dir.assign(cstr_canonical);
                    tool_dir.push_back('/');
                    tool_dir.append(item.name);
                } else {
                    std::string entry_path = cstr_canonical + "/" + item.name;
                    tool_dir = (ve.install_path[0] == '/') ? ve.install_path : (entry_path + "/" + ve.install_path);
                    if (!fast_is_file_cstr((tool_dir + "/proton").c_str())) {
                        rel_buf.assign(item.name);
                        rel_buf.append("/proton");
                        if (fstatat_is_file(compat_fd, rel_buf.c_str())) {
                            tool_dir = std::move(entry_path);
                            used_custom_ip = false;
                        } else {
                            continue;
                        }
                    }
                }
                std::string name = ve.display_name.empty() ? ve.tool_id : ve.display_name;
                auto [kind, rec] = classify_runner(name, ve.tool_id, item.name, true);
                std::string resolved = (!item.is_symlink && !used_custom_ip)
                                           ? std::move(tool_dir)
                                           : fast_realpath_str(tool_dir);
                out.push_back(ProtonRunner{
                    std::move(name), std::move(ve.tool_id), fs::path(std::move(resolved)),
                    std::move(kind), rec, source_label, steam_root, is_flatpak,
                });
                found_from_vdf = true;
            }
        }
        if (!found_from_vdf) {
            rel_buf.assign(item.name);
            rel_buf.append("/proton");
            if (fstatat_is_file(compat_fd, rel_buf.c_str())) {
                std::string entry_path;
                entry_path.reserve(cstr_canonical.size() + 1 + item.name.size());
                entry_path.assign(cstr_canonical);
                entry_path.push_back('/');
                entry_path.append(item.name);
                auto [kind, rec] = classify_runner(item.name, item.name, item.name, true);
                std::string resolved = !item.is_symlink ? std::move(entry_path) : fast_realpath_str(entry_path);
                out.push_back(ProtonRunner{
                    item.name, item.name, fs::path(std::move(resolved)),
                    std::move(kind), rec, source_label, steam_root, is_flatpak,
                });
            }
        }
    }
    ::closedir(dp);
}

void scan_compat_tools_dir(
    const fs::path& compat_dir,
    bool parent_is_canonical,
    const std::string& source_label,
    const std::optional<fs::path>& steam_root,
    bool is_flatpak,
    std::vector<ProtonRunner>& out) {
    int cfd = ::open(compat_dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (cfd < 0) return;
    std::string canon;
    if (parent_is_canonical) {
        struct stat lst;
        if (::lstat(compat_dir.c_str(), &lst) == 0 && S_ISLNK(lst.st_mode)) {
            canon = fast_realpath_str(compat_dir.native());
        } else {
            canon = compat_dir.native();
        }
    } else {
        canon = fast_realpath_str(compat_dir.native());
    }
    scan_compat_tools_dir_fd(cfd, canon, source_label, steam_root, is_flatpak, out);
}

std::vector<std::string> parse_library_folders(const std::string& steam_root_canonical, int steam_root_fd) {
    std::vector<std::string> libs;
    libs.reserve(4);
    libs.push_back(steam_root_canonical);

    auto add_lib = [&](std::string_view raw) {
        std::string_view s = trim_sv(raw);
        if (s.empty() || s == steam_root_canonical) return;
        std::string ps(s);
        if (!fast_is_dir_cstr(ps.c_str())) return;
        std::string real = fast_realpath_str(ps);
        for (const auto& ex : libs) {
            if (ex == real) return;
        }
        libs.push_back(std::move(real));
    };

    std::string content;
    bool got = (steam_root_fd >= 0)
                   ? (read_openat_to_string(steam_root_fd, "steamapps/libraryfolders.vdf", content) ||
                      read_openat_to_string(steam_root_fd, "SteamApps/libraryfolders.vdf", content))
                   : (read_file_to_string(steam_root_canonical + "/steamapps/libraryfolders.vdf", content) ||
                      read_file_to_string(steam_root_canonical + "/SteamApps/libraryfolders.vdf", content));
    if (!got) return libs;

    std::string_view sv(content);
    strip_utf8_bom(sv);
    size_t pos = 0;
    std::string k_buf, v_buf, scratch;
    std::string_view tok, nxt;
    bool quoted = false, nq = false;

    while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
        if (!quoted && (tok == "{" || tok == "}")) continue;
        std::string top_key(tok);
        if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
        if (!nq && nxt == "{") {
            if (!iequals_ascii(top_key, "libraryfolders")) {
                skip_vdf_block(sv, pos, scratch);
                continue;
            }
            while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
                if (!quoted && tok == "}") break;
                if (!quoted && tok == "{") continue;
                std::string k(tok);
                if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
                if (!nq && nxt == "{") {
                    while (next_vdf_tok(sv, pos, k_buf, tok, quoted)) {
                        if (!quoted && tok == "}") break;
                        if (!quoted && tok == "{") continue;
                        std::string fkey(tok);
                        if (!next_vdf_tok(sv, pos, v_buf, nxt, nq)) break;
                        if (!nq && nxt == "{") {
                            skip_vdf_block(sv, pos, scratch);
                        } else if (!nq && nxt == "}") {
                            break;
                        } else if (iequals_ascii(fkey, "path")) {
                            add_lib(nxt);
                        }
                    }
                } else if (!nq && nxt == "}") {
                    break;
                } else if (is_all_digits(k)) {
                    add_lib(nxt);
                }
            }
            break;
        }
    }
    return libs;
}

void scan_steam_library_protons(
    const fs::path& steam_root,
    int steam_root_fd,
    const std::string& source_label,
    bool is_flatpak,
    std::vector<ProtonRunner>& out) {
    const std::string& sr_str = steam_root.native();
    auto libs = parse_library_folders(sr_str, steam_root_fd);

    std::string rel_buf;
    for (size_t li = 0; li < libs.size(); ++li) {
        const std::string& lib_root = libs[li];
        int cfd = -1;
        const char* rel_used = "steamapps/common";
        if (li == 0 && steam_root_fd >= 0) {
            cfd = ::openat(steam_root_fd, "steamapps/common", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            if (cfd < 0) {
                rel_used = "SteamApps/common";
                cfd = ::openat(steam_root_fd, rel_used, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            }
        } else {
            cfd = ::open((lib_root + "/steamapps/common").c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            if (cfd < 0) {
                rel_used = "SteamApps/common";
                cfd = ::open((lib_root + "/SteamApps/common").c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            }
        }
        if (cfd < 0) continue;

        std::string common_canon = lib_root + "/" + rel_used;
        {
            struct stat lst;
            if (::lstat(common_canon.c_str(), &lst) == 0 && S_ISLNK(lst.st_mode)) {
                common_canon = fast_realpath_str(common_canon);
            }
        }

        DIR* dp = ::fdopendir(cfd);
        if (!dp) {
            ::close(cfd);
            continue;
        }

        struct DirItem {
            std::string name;
            bool is_symlink;
        };
        std::vector<DirItem> entries;
        entries.reserve(8);

        while (struct dirent* ent = ::readdir(dp)) {
            const char* dn = ent->d_name;
            if (!istarts_with_ascii(dn, "proton")) continue;
            bool is_sym = (ent->d_type == DT_LNK);
            bool is_dir = (ent->d_type == DT_DIR);
            if (ent->d_type == DT_UNKNOWN || is_sym) {
                is_dir = fstatat_is_dir(cfd, dn);
                if (!is_sym) {
                    struct stat lst;
                    if (::fstatat(cfd, dn, &lst, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(lst.st_mode)) is_sym = true;
                }
            }
            if (is_dir) {
                entries.push_back(DirItem{dn, is_sym});
            }
        }

        std::sort(entries.begin(), entries.end(), [](const DirItem& a, const DirItem& b) {
            return a.name < b.name;
        });

        for (const auto& item : entries) {
            rel_buf.assign(item.name);
            rel_buf.append("/proton");
            if (!fstatat_is_file(cfd, rel_buf.c_str())) continue;

            std::string entry_path;
            entry_path.reserve(common_canon.size() + 1 + item.name.size());
            entry_path.assign(common_canon);
            entry_path.push_back('/');
            entry_path.append(item.name);

            std::string cid = steam_proton_compat_id(item.name);
            auto [kind, rec] = classify_runner(item.name, cid, item.name, false);
            std::string resolved = !item.is_symlink ? std::move(entry_path) : fast_realpath_str(entry_path);
            out.push_back(ProtonRunner{
                item.name, std::move(cid), fs::path(std::move(resolved)),
                std::move(kind), rec, source_label, steam_root, is_flatpak,
            });
        }
        ::closedir(dp);
    }
}

std::optional<fs::path> infer_steam_root(const fs::path& runner_path) {
    fs::path cur(fast_realpath_str(runner_path.native()));
    while (cur.has_parent_path() && cur.parent_path() != cur) {
        std::string fname = cur.filename().string();
        if (iequals_ascii(fname, "compatibilitytools.d") || iequals_ascii(fname, "steamapps")) {
            fs::path parent = cur.parent_path();
            if (parent == "/usr/share/steam" || parent == "/usr/local/share/steam") return std::nullopt;
            return parent;
        }
        cur = cur.parent_path();
    }
    return std::nullopt;
}

// Fast posix_spawn helper taking pre-built argv and envp.
// When out_pid != nullptr and wait == false, stores the spawned child pid for non-blocking waitpid polling.
int spawn_process_posix(
    const char* exe_path,
    char* const* argv_ptrs,
    char* const* env_ptrs,
    const std::string& cwd,
    const std::optional<fs::path>& log_path,
    bool wait,
    pid_t* out_pid = nullptr) {
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    if (posix_spawn_file_actions_init(&actions) != 0) return -1;
    if (posix_spawnattr_init(&attr) != 0) {
        posix_spawn_file_actions_destroy(&actions);
        return -1;
    }

    if (!wait) {
#ifdef POSIX_SPAWN_SETSID
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
#else
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
        posix_spawnattr_setpgroup(&attr, 0);
#endif
    }

#if (defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 29))) || defined(__APPLE__)
    if (!cwd.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, cwd.c_str());
    }
#endif

    if (log_path) {
        fs::path lp_parent = log_path->parent_path();
        if (!lp_parent.empty() && !fast_is_dir_cstr(lp_parent.c_str())) {
            std::error_code ec;
            fs::create_directories(lp_parent, ec);
        }
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, log_path->c_str(),
                                         O_WRONLY | O_CREAT | O_TRUNC, 0644);
        posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    }

    pid_t pid = -1;
    int sp_rc = ::posix_spawn(&pid, exe_path, &actions, &attr, argv_ptrs, env_ptrs);

    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);

    if (sp_rc != 0) return -1;
    if (wait) {
        int status = 0;
        pid_t w = -1;
        do {
            w = ::waitpid(pid, &status, 0);
        } while (w < 0 && errno == EINTR);
        if (w < 0) return -1;
        return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    }
    if (out_pid) *out_pid = pid;
    return 0;
}

// Exact colon-delimited lookup so "/mnt/disc-backup" never suppresses "/mnt/disc".
bool compat_mounts_contains(std::string_view existing, std::string_view target) {
    size_t pos = 0;
    while (pos <= existing.size()) {
        size_t colon = existing.find(':', pos);
        std::string_view entry = (colon == std::string_view::npos)
                                     ? existing.substr(pos)
                                     : existing.substr(pos, colon - pos);
        if (entry == target) return true;
        if (colon == std::string_view::npos) break;
        pos = colon + 1;
    }
    return false;
}

std::mutex g_detached_pids_mtx;
std::vector<pid_t> g_detached_pids;

void reap_detached_helpers_locked() {
    g_detached_pids.erase(
        std::remove_if(g_detached_pids.begin(), g_detached_pids.end(), [](pid_t pid) {
            int st = 0;
            pid_t w = ::waitpid(pid, &st, WNOHANG);
            return (w > 0) || (w < 0 && errno == ECHILD);
        }),
        g_detached_pids.end());
}

void reap_detached_helpers() {
    std::lock_guard<std::mutex> lk(g_detached_pids_mtx);
    reap_detached_helpers_locked();
}

// Fire-and-forget POSIX spawn using parent-side posix_spawn + non-blocking reaper list.
// Avoids calling non-async-signal-safe APIs after fork() in a multi-threaded GUI process.
int spawn_detached_posix(
    const char* exe_path,
    char* const* argv_ptrs,
    char* const* env_ptrs,
    const std::string& cwd,
    const std::optional<fs::path>& log_path) {
    reap_detached_helpers();
    pid_t pid = -1;
    int rc = spawn_process_posix(exe_path, argv_ptrs, env_ptrs, cwd, log_path, false, &pid);
    if (rc == 0 && pid > 0) {
        std::lock_guard<std::mutex> lk(g_detached_pids_mtx);
        reap_detached_helpers_locked();
        g_detached_pids.push_back(pid);
    }
    return rc;
}

// Convert an environment map to a null-terminated POSIX envp array.
void env_map_to_envp(
    const std::map<std::string, std::string>& env_map,
    std::vector<std::string>& owned_strs,
    std::vector<char*>& env_ptrs) {
    owned_strs.clear();
    owned_strs.reserve(env_map.size());
    env_ptrs.clear();
    env_ptrs.reserve(env_map.size() + 1);
    for (const auto& [k, v] : env_map) {
        owned_strs.push_back(k + "=" + v);
        env_ptrs.push_back(owned_strs.back().data());
    }
    env_ptrs.push_back(nullptr);
}

#endif

}  // namespace

std::map<std::string, std::string> clean_host_env(
    const std::optional<std::map<std::string, std::string>>& base_env) {
    std::map<std::string, std::string> env;
    if (base_env) {
        env = *base_env;
    } else {
#ifndef _WIN32
        if (environ) {
            for (char** p = environ; *p; ++p) {
                const char* s = *p;
                const char* eq = std::strchr(s, '=');
                if (eq) {
                    env.emplace(std::string(s, static_cast<size_t>(eq - s)), std::string(eq + 1));
                }
            }
        }
#endif
    }

    static constexpr std::pair<const char*, const char*> kOrigVars[] = {
        {"GOWC_ORIG_PATH", "PATH"},
        {"GOWC_ORIG_LD_LIBRARY_PATH", "LD_LIBRARY_PATH"},
        {"GOWC_ORIG_PYTHONHOME", "PYTHONHOME"},
        {"GOWC_ORIG_PYTHONPATH", "PYTHONPATH"},
        {"GOWC_ORIG_PYTHONNOUSERSITE", "PYTHONNOUSERSITE"},
        {"GOWC_ORIG_XDG_DATA_DIRS", "XDG_DATA_DIRS"},
        {"GOWC_ORIG_SDL_VIDEODRIVER", "SDL_VIDEODRIVER"},
    };

    std::string appdir;
    if (auto it = env.find("APPDIR"); it != env.end()) {
        appdir = it->second;
        while (!appdir.empty() && appdir.back() == '/') appdir.pop_back();
    }

    for (const auto& [orig_k, target_k] : kOrigVars) {
        auto it = env.find(orig_k);
        if (it != env.end()) {
            std::string val = std::move(it->second);
            env.erase(it);
            if (!val.empty()) env[target_k] = std::move(val);
            else env.erase(target_k);
        }
    }

    if (!appdir.empty()) {
        if (auto it = env.find("PATH"); it != env.end()) {
            std::string_view pv(it->second);
            std::string out;
            out.reserve(pv.size());
            size_t i = 0;
            while (i <= pv.size()) {
                size_t col = pv.find(':', i);
                std::string_view seg = (col == std::string_view::npos) ? pv.substr(i) : pv.substr(i, col - i);
                bool drop = (seg == appdir) ||
                            (seg.size() > appdir.size() &&
                             seg.compare(0, appdir.size(), appdir) == 0 &&
                             seg[appdir.size()] == '/');
                if (!drop) {
                    if (!out.empty()) out.push_back(':');
                    out.append(seg.data(), seg.size());
                }
                if (col == std::string_view::npos) break;
                i = col + 1;
            }
            it->second = std::move(out);
        }
    }

    for (const char* drop : {"APPDIR", "APPIMAGE", "ARGV0", "OWD"}) {
        env.erase(drop);
    }
    return env;
}

std::optional<fs::path> needs_compat_mount(const std::optional<fs::path>& path) {
#ifdef _WIN32
    (void)path;
    return std::nullopt;
#else
    if (!path) return std::nullopt;
    std::string resolved = fast_realpath_str(path->native());
    std::string_view target_dir(resolved);
    if (!fast_is_dir_cstr(resolved.c_str())) {
        auto slash = target_dir.rfind('/');
        if (slash != std::string_view::npos) {
            target_dir = (slash == 0) ? std::string_view("/") : target_dir.substr(0, slash);
        }
    }
    static constexpr std::string_view kVisibleRoots[] = {"/home", "/media", "/mnt", "/run/media", "/var/home"};
    for (std::string_view r : kVisibleRoots) {
        if (target_dir == r ||
            (target_dir.size() > r.size() && target_dir.compare(0, r.size(), r) == 0 && target_dir[r.size()] == '/')) {
            return std::nullopt;
        }
    }
    return fs::path(target_dir);
#endif
}

std::pair<std::string, bool> classify_runner(
    const std::string& name,
    const std::string& compat_tool_id,
    const std::string& folder_name,
    bool is_custom) {
    auto has_ge = [](std::string_view s) {
        return icontains_ascii(s, "ge-proton") || icontains_ascii(s, "proton-ge") || icontains_ascii(s, "proton_ge");
    };
    if (has_ge(name) || has_ge(compat_tool_id) || has_ge(folder_name)) {
        return {"proton-ge", true};
    }
    if (icontains_ascii(name, "cachyos") || icontains_ascii(compat_tool_id, "cachyos") ||
        icontains_ascii(folder_name, "cachyos")) {
        return {"proton-cachyos", true};
    }
    if (is_custom) return {"proton-custom", false};
    return {"proton-steam", false};
}

std::string steam_proton_compat_id(const std::string& folder_name) {
    std::string_view sv = trim_sv(folder_name);
    if (icontains_ascii(sv, "experimental")) return "proton_experimental";
    if (icontains_ascii(sv, "hotfix")) return "proton_hotfix";
    if (icontains_ascii(sv, "next")) return "proton_next";

    // Match ^proton\s+(\d+)(?:\.(\d+))? without std::regex
    if (istarts_with_ascii(sv, "proton") && sv.size() > 6 && std::isspace(static_cast<unsigned char>(sv[6]))) {
        size_t i = 6;
        while (i < sv.size() && std::isspace(static_cast<unsigned char>(sv[i]))) ++i;
        size_t maj_s = i;
        while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') ++i;
        if (i > maj_s) {
            std::string_view major = sv.substr(maj_s, i - maj_s);
            std::string_view minor;
            if (i < sv.size() && sv[i] == '.') {
                ++i;
                size_t min_s = i;
                while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') ++i;
                if (i > min_s) minor = sv.substr(min_s, i - min_s);
            }
            std::string out;
            out.reserve(7 + major.size() + minor.size());
            out.append("proton_");
            out.append(major);
            if (!minor.empty() && minor != "0") out.append(minor);
            return out;
        }
    }

    std::string slug;
    slug.reserve(sv.size());
    bool prev_us = false;
    for (char c : sv) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            slug.push_back(ascii_lower(c));
            prev_us = false;
        } else if (!prev_us && !slug.empty()) {
            slug.push_back('_');
            prev_us = true;
        }
    }
    while (!slug.empty() && slug.back() == '_') slug.pop_back();
    return slug.empty() ? folder_name : slug;
}

ProtonRunner make_native_linux_runner(const fs::path& game_dir) {
    return ProtonRunner{
        "Native Linux",
        kNativeLinuxCompatId,
        game_dir,
        "native",
        true,
        "Built-in",
        std::nullopt,
        false,
    };
}

std::vector<ProtonRunner> detect_proton_runners(
    const std::optional<std::vector<fs::path>>& steam_roots) {
#ifdef _WIN32
    (void)steam_roots;
    return {ProtonRunner{
        "Native Windows", "native", fs::path("."), "native", true, "Windows", std::nullopt, false,
    }};
#else
    std::vector<ProtonRunner> discovered;
    discovered.reserve(16);
    std::vector<std::pair<fs::path, bool>> roots_with_flags;
    std::vector<std::pair<fs::path, std::string>> standalone_dirs;

    if (!steam_roots) {
        roots_with_flags = default_steam_roots();
        fs::path home = get_home_dir();
        standalone_dirs = {
            {home / ".local" / "share" / "Steam" / "compatibilitytools.d", "Steam compatibilitytools.d"},
            {home / ".local" / "share" / "umu" / "compatibilitytools.d", "umu compatibilitytools.d"},
            {fs::path("/usr/share/steam/compatibilitytools.d"), "System compatibilitytools.d"},
            {fs::path("/usr/local/share/steam/compatibilitytools.d"), "System compatibilitytools.d"},
        };
    } else {
        roots_with_flags.reserve(steam_roots->size());
        for (const auto& r : *steam_roots) {
            char rbuf[PATH_MAX];
            if (!::realpath(r.c_str(), rbuf)) continue;
            std::string real(rbuf);
            bool dup = false;
            for (const auto& [er, _] : roots_with_flags) {
                if (er.native() == real) { dup = true; break; }
            }
            if (!dup) {
                roots_with_flags.emplace_back(fs::path(std::move(real)), is_flatpak_steam_path(r));
            }
        }
    }

    for (const auto& [root, is_fp] : roots_with_flags) {
        scan_compat_tools_dir(
            root / "compatibilitytools.d",
            true,
            is_fp ? "Flatpak Steam compatibilitytools.d" : "Steam compatibilitytools.d",
            root, is_fp, discovered);
        scan_steam_library_protons(
            root, -1,
            is_fp ? "Flatpak Steam Library" : "Steam Library", is_fp, discovered);
    }

    for (const auto& [cdir, label] : standalone_dirs) {
        scan_compat_tools_dir(cdir, false, label, std::nullopt, false, discovered);
    }

    // Deduplicate by already-canonicalized runner path (linear check beats std::set for small N).
    std::vector<ProtonRunner> unique;
    unique.reserve(discovered.size());
    for (auto& r : discovered) {
        bool dup = false;
        for (const auto& u : unique) {
            if (u.path.native() == r.path.native()) { dup = true; break; }
        }
        if (!dup) unique.push_back(std::move(r));
    }

    bool has_recommended = std::any_of(unique.begin(), unique.end(), [](const ProtonRunner& r) {
        return r.kind == "proton-ge" || r.kind == "proton-cachyos";
    });
    if (!steam_roots && !has_recommended) {
        if (auto umu = detect_umu_run()) {
            unique.push_back(ProtonRunner{
                "GE-Proton (Latest)",
                "umu-ge-proton",
                *umu,
                "umu",
                true,
                "umu-launcher",
                std::nullopt,
                false,
            });
        }
    }

    std::sort(unique.begin(), unique.end(), runner_less);
    return unique;
#endif
}

std::vector<ProtonRunner> detect_runtime_runners(
    const fs::path& game_dir,
    const std::optional<std::vector<fs::path>>& steam_roots) {
#ifdef _WIN32
    (void)game_dir;
    return detect_proton_runners(steam_roots);
#else
    const bool native_ok = has_native_binaries(game_dir);
    const bool win_ok = has_windows_binaries(game_dir);
    if (native_ok && !win_ok) {
        return {make_native_linux_runner(game_dir)};
    }
    auto runners = detect_proton_runners(steam_roots);
    if (native_ok) {
        runners.insert(runners.begin(), make_native_linux_runner(game_dir));
    }
    return runners;
#endif
}

std::vector<ProtonRunner> filter_runners_for_steam(
    const std::vector<ProtonRunner>& runners,
    const fs::path& steam_root,
    bool is_flatpak) {
#ifndef _WIN32
    std::string target_real = fast_realpath_str(steam_root.native());
#else
    std::error_code ec;
    fs::path target_real_p = fs::canonical(steam_root, ec);
    if (ec) target_real_p = steam_root;
#endif

    std::vector<ProtonRunner> out;
    out.reserve(runners.size());
    for (const auto& r : runners) {
        if (r.kind == "umu" || r.kind == "native") continue;
        if (r.steam_root) {
#ifndef _WIN32
            if (r.steam_root->native() == target_real ||
                fast_realpath_str(r.steam_root->native()) == target_real) {
                out.push_back(r);
            }
#else
            fs::path r_real = fs::canonical(*r.steam_root, ec);
            if (ec) r_real = *r.steam_root;
            if (r_real == target_real_p) out.push_back(r);
#endif
        } else {
            if (!is_flatpak && !r.is_flatpak && !istarts_with_ascii(r.source, "umu")) {
                out.push_back(r);
            }
        }
    }
    return out;
}

std::optional<ProtonRunner> select_proton_runner(
    const std::vector<ProtonRunner>& runners,
    const std::string& requested) {
    if (runners.empty()) return std::nullopt;
    std::string_view needle = trim_sv(requested);
    if (needle.empty()) return runners.front();
    for (const auto& r : runners) {
        if (iequals_ascii(r.name, needle) || iequals_ascii(r.compat_tool_id, needle)) return r;
    }
    for (const auto& r : runners) {
        if (icontains_ascii(r.name, needle) ||
            icontains_ascii(r.compat_tool_id, needle) ||
            iequals_ascii(r.kind, needle)) {
            return r;
        }
    }
    return std::nullopt;
}

std::optional<fs::path> detect_umu_run() {
#ifdef _WIN32
    return std::nullopt;
#else
    if (const char* dis = std::getenv("GOWC_DISABLE_UMU"); dis && dis[0] == '1' && dis[1] == '\0') {
        return std::nullopt;
    }
    std::string path_env = get_clean_host_path();
    if (!path_env.empty()) {
        if (auto found = find_in_path_sv("umu-run", path_env)) return found;
    }

    // Check synced umu-run directly without running full get_paths() directory scan
    std::string data_home;
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) {
        data_home = std::string(trim_sv(xdg));
    } else {
        data_home = get_home_dir().native() + "/.local/share";
    }
    std::string synced = data_home + "/gowc-pc/umu/umu-run";
    if (::access(synced.c_str(), X_OK) == 0 && fast_is_file_cstr(synced.c_str())) {
        return fs::path(std::move(synced));
    }

    if (const char* ad = std::getenv("APPDIR"); ad && *ad) {
        std::string bundled = std::string(trim_sv(ad)) + "/usr/share/gowc/umu/umu-run";
        if (::access(bundled.c_str(), X_OK) == 0 && fast_is_file_cstr(bundled.c_str())) {
            return fs::path(std::move(bundled));
        }
    }

    fs::path exe_parent = get_executable_path().parent_path().parent_path();
    std::string rel_umu = exe_parent.native() + "/share/gowc/umu/umu-run";
    if (::access(rel_umu.c_str(), X_OK) == 0 && fast_is_file_cstr(rel_umu.c_str())) {
        return fs::path(std::move(rel_umu));
    }
    return std::nullopt;
#endif
}

ProtonPlusInfo detect_protonplus() {
    ProtonPlusInfo info;
#ifndef _WIN32
    std::string path_env = get_clean_host_path();
    if (auto native_bin = find_in_path_sv("protonplus", path_env)) {
        info.installed = true;
        info.launch_cmd = {native_bin->string()};
        info.method = "native";
        return info;
    }
    if (find_in_path_sv("flatpak", path_env)) {
        std::string home = get_home_dir().native();
        std::string user_fp = home + "/.local/share/flatpak/app/" + kProtonPlusFlatpakId;
        std::string sys_fp = std::string("/var/lib/flatpak/app/") + kProtonPlusFlatpakId;
        if (fast_is_dir_cstr(user_fp.c_str()) || fast_is_dir_cstr(sys_fp.c_str())) {
            info.installed = true;
            info.launch_cmd = {"flatpak", "run", kProtonPlusFlatpakId};
            info.method = "flatpak";
            return info;
        }
    }
#endif
    return info;
}

LaunchCommand build_launch_command(
    const fs::path& exe_path,
    const ProtonRunner& runner,
    const fs::path& prefix_dir,
    const std::optional<fs::path>& steam_root,
    const std::optional<fs::path>& umu_path,
    const std::optional<fs::path>& disc_path) {
    LaunchCommand lc;
    lc.cwd = exe_path.parent_path();
    lc.env = clean_host_env();

#ifdef _WIN32
    (void)runner;
    (void)prefix_dir;
    (void)steam_root;
    (void)umu_path;
    (void)disc_path;
    lc.argv = {exe_path.string()};
    lc.env["GOWC_NO_UPDATE"] = "1";
    return lc;
#else
    if (runner.kind == "native") {
        lc.argv = {exe_path.string()};
        lc.env["GOWC_NO_UPDATE"] = "1";
        if (disc_path && !disc_path->empty()) {
            lc.env["GOWC_DISC"] = disc_path->string();
        }
        if (lc.env.find("GOWC_VK_SHADER_CACHE") == lc.env.end()) {
            std::string cache_home;
            if (auto it = lc.env.find("XDG_CACHE_HOME"); it != lc.env.end() && !it->second.empty()) {
                cache_home = it->second;
            } else {
                cache_home = (get_home_dir() / ".cache").string();
            }
            lc.env["GOWC_VK_SHADER_CACHE"] = cache_home + "/gowc-pc/vk_shader_cache";
        }
        fs::path bundled_lib = lc.cwd / "lib";
        if (fast_is_dir_cstr(bundled_lib.c_str())) {
            auto it = lc.env.find("LD_LIBRARY_PATH");
            if (it != lc.env.end() && !it->second.empty()) {
                it->second = bundled_lib.string() + ":" + it->second;
            } else {
                lc.env["LD_LIBRARY_PATH"] = bundled_lib.string();
            }
        }
        return lc;
    }

    if (auto mnt = needs_compat_mount(disc_path)) {
        std::string existing = lc.env.count("STEAM_COMPAT_MOUNTS") ? lc.env["STEAM_COMPAT_MOUNTS"] : "";
        std::string ms = mnt->string();
        if (!compat_mounts_contains(existing, ms)) {
            lc.env["STEAM_COMPAT_MOUNTS"] = existing.empty() ? ms : (existing + ":" + ms);
        }
    }

    // Enable NVIDIA NGX/NVAPI under Proton when user has installed DLSS DLLs beside the game exe.
    if (fast_is_file_cstr((lc.cwd / "gowc_ngx.dll").c_str()) &&
        fast_is_file_cstr((lc.cwd / "nvngx_dlss.dll").c_str()) &&
        lc.env.find("PROTON_ENABLE_NVAPI") == lc.env.end()) {
        lc.env["PROTON_ENABLE_NVAPI"] = "1";
    }

    if (runner.kind == "umu") {
        lc.argv = {(umu_path ? umu_path->string() : runner.path.string()), exe_path.string()};
        lc.env["PROTONPATH"] = "GE-Proton";
        lc.env["WINEPREFIX"] = prefix_dir.string();
        lc.env["GAMEID"] = "umu-default";
        lc.env["GOWC_NO_UPDATE"] = "1";
    } else if (umu_path) {
        lc.argv = {umu_path->string(), exe_path.string()};
        lc.env["PROTONPATH"] = runner.path.string();
        lc.env["WINEPREFIX"] = prefix_dir.string();
        lc.env["GAMEID"] = "umu-default";
        lc.env["GOWC_NO_UPDATE"] = "1";
    } else {
        fs::path sroot;
        if (steam_root) sroot = *steam_root;
        else if (runner.steam_root) sroot = *runner.steam_root;
        else if (auto inf = infer_steam_root(runner.path)) sroot = *inf;
        else {
            auto defs = default_steam_roots();
            sroot = defs.empty() ? (get_home_dir() / ".local" / "share" / "Steam") : defs[0].first;
        }
        lc.argv = {(runner.path / "proton").string(), "waitforexitandrun", exe_path.string()};
        lc.env["STEAM_COMPAT_DATA_PATH"] = prefix_dir.string();
        lc.env["STEAM_COMPAT_CLIENT_INSTALL_PATH"] = sroot.string();
        lc.env["SteamAppId"] = "0";
        lc.env["STEAM_COMPAT_APP_ID"] = "0";
        lc.env["GOWC_NO_UPDATE"] = "1";
    }
    return lc;
#endif
}

static int launch_exe_impl(
    const fs::path& exe_path,
    const ProtonRunner& runner,
    const fs::path& prefix_dir,
    bool wait,
    const std::optional<fs::path>& disc_path,
    const std::optional<fs::path>& log_path,
    SpawnedProcess* out_proc) {
#ifdef _WIN32
    (void)runner;
    (void)prefix_dir;
    (void)disc_path;
    (void)log_path;
    std::wstring cmdline = L"\"" + exe_path.wstring() + L"\"";
    std::wstring cwd = exe_path.parent_path().wstring();
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        cwd.empty() ? nullptr : cwd.c_str(), &si, &pi)) {
        return -1;
    }
    CloseHandle(pi.hThread);
    if (wait) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        return static_cast<int>(code);
    }
    if (out_proc) {
        out_proc->handle = pi.hProcess;
    } else {
        CloseHandle(pi.hProcess);
    }
    return 0;
#else
    const bool is_native = (runner.kind == "native");
    if (!is_native && !fast_is_dir_cstr(prefix_dir.c_str())) {
        std::error_code ec;
        fs::create_directories(prefix_dir, ec);
    }

    auto umu = is_native ? std::optional<fs::path>(std::nullopt)
                         : ((runner.kind == "umu") ? std::optional<fs::path>(runner.path) : detect_umu_run());
    LaunchCommand lc = build_launch_command(exe_path, runner, prefix_dir, std::nullopt, umu, disc_path);
    if (lc.argv.empty()) return -1;

    std::vector<char*> argv_ptrs;
    argv_ptrs.reserve(lc.argv.size() + 1);
    for (auto& a : lc.argv) argv_ptrs.push_back(a.data());
    argv_ptrs.push_back(nullptr);

    std::vector<std::string> owned_env;
    std::vector<char*> env_ptrs;
    env_map_to_envp(lc.env, owned_env, env_ptrs);

    pid_t pid = -1;
    int rc = (!wait && !out_proc)
                 ? spawn_detached_posix(argv_ptrs[0], argv_ptrs.data(), env_ptrs.data(), lc.cwd.native(), log_path)
                 : spawn_process_posix(argv_ptrs[0], argv_ptrs.data(), env_ptrs.data(), lc.cwd.native(), log_path, wait,
                                       out_proc ? &pid : nullptr);
    if (rc == 0 && out_proc && !wait) {
        out_proc->pid = static_cast<int>(pid);
    }
    return rc;
#endif
}

SpawnedProcess spawn_exe(
    const fs::path& exe_path,
    const ProtonRunner& runner,
    const fs::path& prefix_dir,
    const std::optional<fs::path>& disc_path,
    const std::optional<fs::path>& log_path) {
    SpawnedProcess proc{};
    if (launch_exe_impl(exe_path, runner, prefix_dir, false, disc_path, log_path, &proc) != 0) {
        return SpawnedProcess{};
    }
    return proc;
}

bool poll_process(SpawnedProcess& proc, int* exit_code) {
#ifndef _WIN32
    reap_detached_helpers();
#endif
    if (!proc.valid()) return true;
#ifdef _WIN32
    HANDLE h = static_cast<HANDLE>(proc.handle);
    DWORD res = WaitForSingleObject(h, 0);
    if (res == WAIT_TIMEOUT) return false;
    DWORD code = 0;
    if (GetExitCodeProcess(h, &code) && exit_code) {
        *exit_code = static_cast<int>(code);
    }
    CloseHandle(h);
    proc.handle = nullptr;
    return true;
#else
    int status = 0;
    pid_t w = ::waitpid(static_cast<pid_t>(proc.pid), &status, WNOHANG);
    if (w == 0) return false;  // Still running
    if (w < 0 && errno == EINTR) return false;
    if (exit_code) {
        if (w > 0 && WIFEXITED(status)) *exit_code = WEXITSTATUS(status);
        else if (w > 0 && WIFSIGNALED(status)) *exit_code = 128 + WTERMSIG(status);
        else *exit_code = 0;
    }
    proc.pid = -1;
    return true;
#endif
}

void close_process_handle(SpawnedProcess& proc) {
#ifdef _WIN32
    if (proc.handle) {
        CloseHandle(static_cast<HANDLE>(proc.handle));
        proc.handle = nullptr;
    }
#else
    if (proc.pid > 0) {
        std::lock_guard<std::mutex> lk(g_detached_pids_mtx);
        reap_detached_helpers_locked();
        g_detached_pids.push_back(static_cast<pid_t>(proc.pid));
        proc.pid = -1;
    }
#endif
}

std::string diagnose_launch_failure(
    const std::string& title,
    int exit_code,
    const std::optional<fs::path>& log_path,
    bool is_native) {
#ifdef _WIN32
    (void)log_path;
    (void)is_native;
    return title + " exited with code " + std::to_string(exit_code);
#else
    std::string log_content;
    if (log_path && !log_path->empty()) {
        (void)read_file_to_string(*log_path, log_content, 65536);
    }

    if (is_native && !log_content.empty()) {
        if (icontains_ascii(log_content, "libSDL3.so.0 not available") ||
            icontains_ascii(log_content, "libSDL3.so")) {
            return title + ": missing libSDL3.so.0 — run --sync --force or install SDL3";
        }
        if (icontains_ascii(log_content, "libshaderc_shared.so.1 unavailable") ||
            icontains_ascii(log_content, "libshaderc_shared.so.1 not available") ||
            icontains_ascii(log_content, "libshaderc_shared.so")) {
            return title + ": missing libshaderc_shared.so.1 — run --sync --force or install shaderc";
        }
        if (icontains_ascii(log_content, "libvulkan.so.1") ||
            icontains_ascii(log_content, "vkCreateInstance") ||
            icontains_ascii(log_content, "vulkan init failed")) {
            return title + ": Vulkan failed to initialize — check GPU drivers & log";
        }
        if (icontains_ascii(log_content, "no game copy")) {
            return title + ": PS3 game copy not found — re-select it in Options";
        }
    }

    std::string log_hint = (log_path && !log_path->empty())
                               ? (" — check " + shorten_home_path(*log_path))
                               : std::string();

    if (exit_code > 128 && exit_code < 192) {
        int sig = exit_code - 128;
        const char* sig_name = nullptr;
        switch (sig) {
            case 4:  sig_name = "SIGILL"; break;
            case 6:  sig_name = "SIGABRT"; break;
            case 7:  sig_name = "SIGBUS"; break;
            case 8:  sig_name = "SIGFPE"; break;
            case 9:  sig_name = "SIGKILL"; break;
            case 11: sig_name = "SIGSEGV"; break;
            case 15: sig_name = "SIGTERM"; break;
            default: break;
        }
        std::string sig_desc = sig_name ? std::string(sig_name) : ("signal " + std::to_string(sig));
        return title + " crashed (" + sig_desc + ")" + log_hint;
    }

    return title + " exited with code " + std::to_string(exit_code) + log_hint;
#endif
}

int launch_exe(
    const fs::path& exe_path,
    const ProtonRunner& runner,
    const fs::path& prefix_dir,
    bool wait,
    const std::optional<fs::path>& disc_path,
    const std::optional<fs::path>& log_path) {
    return launch_exe_impl(exe_path, runner, prefix_dir, wait, disc_path, log_path, nullptr);
}

bool open_folder_in_file_manager(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    HINSTANCE res = ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(res) > 32;
#else
    std::string path_env = get_clean_host_path();
    auto bin = find_in_path_sv("xdg-open", path_env.empty() ? std::string_view("/usr/bin:/bin") : std::string_view(path_env));
    if (!bin) return false;

    std::string arg0 = "xdg-open";
    std::string arg1 = dir.native();
    char* argv_ptrs[] = {arg0.data(), arg1.data(), nullptr};

    std::vector<std::string> owned_env;
    std::vector<char*> env_ptrs;
    env_map_to_envp(clean_host_env(), owned_env, env_ptrs);

    return spawn_detached_posix(bin->c_str(), argv_ptrs, env_ptrs.data(), {}, std::nullopt) == 0;
#endif
}

bool open_protonplus(const ProtonPlusInfo& info) {
#ifdef _WIN32
    (void)info;
    return false;
#else
    std::string path_env = get_clean_host_path();
    std::string_view psv = path_env.empty() ? std::string_view("/usr/bin:/bin") : std::string_view(path_env);
    std::vector<std::string> cmd = info.installed && !info.launch_cmd.empty()
                                       ? info.launch_cmd
                                       : std::vector<std::string>{"xdg-open", info.flathub_url};
    fs::path bin_path(cmd[0]);
    if (!bin_path.is_absolute()) {
        auto found = find_in_path_sv(cmd[0], psv);
        if (!found) return false;
        bin_path = std::move(*found);
    }

    std::vector<char*> argv_ptrs;
    argv_ptrs.reserve(cmd.size() + 1);
    for (auto& a : cmd) argv_ptrs.push_back(a.data());
    argv_ptrs.push_back(nullptr);

    std::vector<std::string> owned_env;
    std::vector<char*> env_ptrs;
    env_map_to_envp(clean_host_env(), owned_env, env_ptrs);

    return spawn_detached_posix(bin_path.c_str(), argv_ptrs.data(), env_ptrs.data(), {}, std::nullopt) == 0;
#endif
}

}  // namespace gowc
