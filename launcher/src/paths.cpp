#include "embedded_assets.hpp"
#include "paths.hpp"
#include "util.hpp"
#include "version.hpp"

#include <algorithm>
#include <atomic>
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
#include <shlobj.h>
#else
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

std::atomic<uint64_t> g_tmp_seq{0};

std::string_view get_env_sv(const char* name) {
    const char* v = std::getenv(name);
    if (!v) return {};
    return trim_sv(std::string_view(v));
}

bool is_win_drive_path(std::string_view s) {
    return s.size() >= 2 && std::isalpha(static_cast<unsigned char>(s[0])) && s[1] == ':';
}

bool is_wine_z_path(std::string_view s) {
    return s.size() >= 2 && (s[0] == 'Z' || s[0] == 'z') && s[1] == ':';
}

std::string normalize_posix(std::string_view raw) {
    if (raw.empty()) return ".";
    bool abs = raw[0] == '/';

    constexpr size_t kStackMax = 64;
    std::string_view stack_parts[kStackMax];
    size_t stack_cnt = 0;
    std::vector<std::string_view> heap_parts;
    bool on_heap = false;

    auto push_part = [&](std::string_view seg) {
        if (on_heap) {
            heap_parts.push_back(seg);
        } else if (stack_cnt < kStackMax) {
            stack_parts[stack_cnt++] = seg;
        } else {
            heap_parts.reserve(kStackMax * 2);
            for (size_t k = 0; k < kStackMax; ++k) heap_parts.push_back(stack_parts[k]);
            heap_parts.push_back(seg);
            on_heap = true;
        }
    };
    auto empty_parts = [&]() -> bool {
        return on_heap ? heap_parts.empty() : (stack_cnt == 0);
    };
    auto back_part = [&]() -> std::string_view {
        return on_heap ? heap_parts.back() : stack_parts[stack_cnt - 1];
    };
    auto pop_part = [&]() {
        if (on_heap) heap_parts.pop_back();
        else --stack_cnt;
    };

    size_t i = 0;
    const size_t n = raw.size();
    while (i < n) {
        while (i < n && raw[i] == '/') ++i;
        size_t start = i;
        while (i < n && raw[i] != '/') ++i;
        if (i == start) break;
        std::string_view seg = raw.substr(start, i - start);
        if (seg == ".") continue;
        if (seg == "..") {
            if (!empty_parts() && back_part() != "..") {
                pop_part();
            } else if (!abs) {
                push_part("..");
            }
        } else {
            push_part(seg);
        }
    }

    const std::string_view* data = on_heap ? heap_parts.data() : stack_parts;
    const size_t count = on_heap ? heap_parts.size() : stack_cnt;
    if (count == 0) return abs ? "/" : ".";

    size_t total = abs ? 1 : 0;
    for (size_t k = 0; k < count; ++k) total += data[k].size();
    if (count > 1) total += count - 1;

    std::string out;
    out.reserve(total);
    if (abs) out.push_back('/');
    for (size_t k = 0; k < count; ++k) {
        if (k > 0) out.push_back('/');
        out.append(data[k].data(), data[k].size());
    }
    return out;
}

bool path_is_dir(const fs::path& p) {
#ifndef _WIN32
    return fast_is_dir_cstr(p.c_str());
#else
    std::error_code ec;
    return fs::is_directory(p, ec);
#endif
}

bool path_is_file(const fs::path& p) {
#ifndef _WIN32
    return fast_is_file_cstr(p.c_str());
#else
    std::error_code ec;
    return fs::is_regular_file(p, ec);
#endif
}

std::optional<std::string> read_text_stripped(const fs::path& p) {
    std::string raw;
    if (!read_file_to_string(p, raw, 4096)) return std::nullopt;
    std::string_view sv = trim_sv(raw);
    if (sv.empty()) return std::nullopt;
    return std::string(sv);
}

std::optional<std::vector<int>> parse_version_tuple(std::string_view v) {
    v = trim_sv(v);
    if (!v.empty() && (v.front() == 'v' || v.front() == 'V')) v.remove_prefix(1);
    if (v.empty()) return std::nullopt;

    std::vector<int> nums;
    nums.reserve(4);
    size_t i = 0;
    while (i <= v.size()) {
        size_t dot = v.find('.', i);
        std::string_view part = (dot == std::string_view::npos) ? v.substr(i) : v.substr(i, dot - i);
        int val = 0;
        size_t digits = 0;
        while (digits < part.size() && std::isdigit(static_cast<unsigned char>(part[digits]))) {
            val = val * 10 + (part[digits] - '0');
            ++digits;
        }
        if (digits == 0) return std::nullopt;
        nums.push_back(val);
        if (dot == std::string_view::npos) break;
        i = dot + 1;
    }
    if (nums.empty()) return std::nullopt;
    return nums;
}

bool is_newer_version(const std::optional<std::string>& cand, const std::optional<std::string>& inst) {
    if (!cand || !inst) return false;
    auto c = parse_version_tuple(*cand);
    auto i = parse_version_tuple(*inst);
    if (!c || !i) return false;
    size_t n = std::max(c->size(), i->size());
    for (size_t k = 0; k < n; ++k) {
        int cv = k < c->size() ? (*c)[k] : 0;
        int iv = k < i->size() ? (*i)[k] : 0;
        if (cv != iv) return cv > iv;
    }
    return false;
}

bool is_protected_relpath(const fs::path& rel) {
    auto it = rel.begin();
    if (it == rel.end()) return true;
    std::string first = to_lower_ascii(it->string());
    if (first == "userdata") return true;
    auto next = std::next(it);
    if (next == rel.end()) {
        if (first == "gowc.ini" || first == "settings.ini" || first == "gowc.log" ||
            first == ".gowc_version" || first == ".gowc_native_version" || first == "version") {
            return true;
        }
    }
    return false;
}

bool should_sync_bundled_file(const fs::path& rel) {
    if (is_protected_relpath(rel)) return false;
    std::string ext = to_lower_ascii(rel.extension().string());
    std::string name = to_lower_ascii(rel.filename().string());
    if (name == "gowc-launcher.exe" || name == "gowc-launcher") return false;
    std::string first = to_lower_ascii(rel.begin()->string());
    if (name.find("license") != std::string::npos || first == "licenses") return true;
    return ext == ".exe" || ext == ".dll";
}

#ifndef _WIN32
bool should_sync_native_file(const fs::path& rel) {
    if (is_protected_relpath(rel)) return false;
    auto it = rel.begin();
    if (it == rel.end()) return false;
    std::string first = to_lower_ascii(it->string());
    std::string name = rel.filename().string();
    std::string lower_name = to_lower_ascii(name);
    if (lower_name == "gowc-launcher" || lower_name == "gowc-launcher.exe") return false;
    auto next = std::next(it);
    if (next == rel.end()) {
        for (const char* req : kRequiredNativeBinaries) {
            if (name == req) return true;
        }
        return false;
    }
    if (first == "lib") {
        // Sync shared libraries (lib*.so or lib*.so.*) inside lib/
        return name.find(".so") != std::string::npos;
    }
    if (first == "licenses" || lower_name.find("license") != std::string::npos) return true;
    return false;
}
#endif

#ifdef _WIN32
std::optional<fs::path> first_existing_dir(const std::vector<fs::path>& cands) {
    for (const auto& c : cands) {
        if (!c.empty() && path_is_dir(c)) return c;
    }
    return std::nullopt;
}
#endif

#ifndef _WIN32
template <typename Container>
bool read_fd_into(int fd, Container& out, size_t max_bytes) {
    out.clear();
    if (max_bytes == 0) return true;

    // Fast path: single read into stack buffer avoids fstat() for small config/VDF/INI files!
    constexpr size_t kStackChunk = 8192;
    char stack_buf[kStackChunk];
    size_t first_want = std::min(kStackChunk, max_bytes);
    ssize_t n = 0;
    do {
        n = ::read(fd, stack_buf, first_want);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        return false;  // Also cleanly rejects directories (EISDIR)
    }
    size_t got = static_cast<size_t>(n);
    if (got < first_want || got == max_bytes) {
        out.resize(got);
        if (got > 0) std::memcpy(out.data(), stack_buf, got);
        return true;
    }

    // Larger file (>= 8KB): fstat once to reserve exact remaining size.
    struct stat st;
    if (::fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > static_cast<off_t>(got)) {
        size_t total_want = static_cast<size_t>(std::min<uint64_t>(static_cast<uint64_t>(st.st_size), max_bytes));
        out.resize(total_want);
        std::memcpy(out.data(), stack_buf, got);
        size_t pos = got;
        while (pos < total_want) {
            ssize_t r = ::read(fd, out.data() + pos, total_want - pos);
            if (r < 0) {
                if (errno == EINTR) continue;
                out.clear();
                return false;
            }
            if (r == 0) break;
            pos += static_cast<size_t>(r);
        }
        out.resize(pos);
        return true;
    }

    // Unknown size or virtual file > 8KB
    out.resize(got);
    std::memcpy(out.data(), stack_buf, got);
    while (out.size() < max_bytes) {
        size_t want = std::min(kStackChunk, max_bytes - out.size());
        ssize_t r = ::read(fd, stack_buf, want);
        if (r < 0) {
            if (errno == EINTR) continue;
            out.clear();
            return false;
        }
        if (r == 0) break;
        size_t old = out.size();
        out.resize(old + static_cast<size_t>(r));
        std::memcpy(out.data() + old, stack_buf, static_cast<size_t>(r));
    }
    return true;
}

bool write_all_fd(int fd, const void* data, size_t size) {
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    size_t left = size;
    while (left > 0) {
        ssize_t n = ::write(fd, ptr, left);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        ptr += static_cast<size_t>(n);
        left -= static_cast<size_t>(n);
    }
    return true;
}
#else
template <typename Container>
bool read_win_file_into(const fs::path& src, Container& out, size_t max_bytes) {
    out.clear();
    HANDLE h = CreateFileW(src.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER fsz{};
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart < 0) {
        CloseHandle(h);
        return false;
    }
    size_t want = static_cast<size_t>(std::min<uint64_t>(static_cast<uint64_t>(fsz.QuadPart), max_bytes));
    out.resize(want);
    size_t total = 0;
    while (total < want) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(want - total, 1u << 24));
        DWORD got = 0;
        if (!ReadFile(h, out.data() + total, chunk, &got, nullptr)) {
            CloseHandle(h);
            out.clear();
            return false;
        }
        if (got == 0) break;
        total += got;
    }
    CloseHandle(h);
    out.resize(total);
    return true;
}

bool write_win_file_all(HANDLE h, const void* data, size_t size) {
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    size_t left = size;
    while (left > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(left, 1u << 24));
        DWORD written = 0;
        if (!WriteFile(h, ptr, chunk, &written, nullptr) || written == 0) {
            return false;
        }
        ptr += written;
        left -= written;
    }
    return true;
}
#endif

}  // namespace

fs::path get_executable_path() {
    static const fs::path cached = []() -> fs::path {
#ifdef _WIN32
        wchar_t buf[MAX_PATH * 4];
        DWORD len = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
        if (len > 0 && len < std::size(buf)) {
            return fs::path(buf);
        }
        return fs::current_path() / "gowc-launcher.exe";
#else
        char buf[PATH_MAX];
        ssize_t len = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (len > 0) {
            buf[len] = '\0';
            return fs::path(buf);
        }
        std::error_code ec;
        return fs::current_path(ec) / "gowc-launcher";
#endif
    }();
    return cached;
}

fs::path get_home_dir() {
#ifdef _WIN32
    if (auto up = get_env_sv("USERPROFILE"); !up.empty()) return fs::path(up);
    wchar_t* path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &path)) && path) {
        fs::path out(path);
        CoTaskMemFree(path);
        return out;
    }
    return fs::current_path();
#else
    if (auto home = get_env_sv("HOME"); !home.empty()) return fs::path(home);
    if (struct passwd* pw = ::getpwuid(::getuid()); pw && pw->pw_dir) {
        return fs::path(pw->pw_dir);
    }
    return fs::path("/tmp");
#endif
}

bool under_recomplauncher() { return !get_env_sv("RECOMPLAUNCHER").empty(); }

fs::path native_binary_dir(const AppPaths& paths) {
    return under_recomplauncher() && paths.bundled_native_dir ? *paths.bundled_native_dir : paths.game_dir;
}

AppPaths get_paths() {
    AppPaths p;
    fs::path exe_path = get_executable_path();
    p.exe_dir = exe_path.parent_path();

    std::error_code ec;
#ifdef _WIN32
    fs::path local_app;
    if (auto la = get_env_sv("LOCALAPPDATA"); !la.empty()) {
        local_app = fs::path(la);
    } else {
        local_app = get_home_dir() / "AppData" / "Local";
    }
    fs::path app_local_dir = local_app / "gowc-pc";

    bool portable = has_windows_binaries(p.exe_dir) ||
                    path_is_file(p.exe_dir / "gowc.ini") ||
                    path_is_file(p.exe_dir / "portable.txt");
    if (portable) {
        p.data_dir = p.exe_dir;
        p.config_dir = p.exe_dir;
        p.cache_dir = app_local_dir / "cache";
        p.game_dir = p.exe_dir;
    } else {
        p.data_dir = app_local_dir;
        p.config_dir = p.data_dir;
        p.cache_dir = p.data_dir / "cache";
        p.game_dir = p.data_dir / "game";
    }
    // Windows runs native binaries directly (no Wine prefix or umu-run); keep generated Steam icons under LocalAppData.
    p.icons_dir = app_local_dir / "icons";

    p.bundled_win_dir = first_existing_dir({p.exe_dir / "win"});
    p.bundled_icons_dir = first_existing_dir({
        p.exe_dir / "icons",
        p.exe_dir / "assets",
        p.exe_dir / "res",
        p.exe_dir.parent_path() / "res",
        p.exe_dir.parent_path().parent_path() / "res",
    });
    fs::path cwd = fs::current_path(ec);
    p.assets_dir = first_existing_dir({
        p.exe_dir / "assets",
        p.exe_dir.parent_path() / "assets",
        p.exe_dir.parent_path() / "launcher" / "assets",
        cwd / "assets",
        cwd / "launcher" / "assets",
    });
#else
    fs::path home = get_home_dir();
    auto xdg_or = [&](const char* env, const fs::path& fb) {
        auto val = get_env_sv(env);
        return val.empty() ? fb : fs::path(val);
    };
    p.data_dir = xdg_or("XDG_DATA_HOME", home / ".local" / "share") / "gowc-pc";
    p.config_dir = xdg_or("XDG_CONFIG_HOME", home / ".config") / "gowc-pc";
    p.cache_dir = xdg_or("XDG_CACHE_HOME", home / ".cache") / "gowc-pc";
    p.game_dir = p.data_dir / "game";
    p.prefix_dir = p.data_dir / "prefix";
    p.icons_dir = p.data_dir / "icons";
    p.umu_dir = p.data_dir / "umu";

    if (auto ad = get_env_sv("APPDIR"); !ad.empty()) p.appdir = fs::path(ad);
    if (auto ai = get_env_sv("APPIMAGE"); !ai.empty()) p.appimage_path = fs::path(ai);

    fs::path exe_parent = p.exe_dir.parent_path();
    fs::path exe_grand = exe_parent.parent_path();

    auto find_first_dir = [](std::initializer_list<fs::path> list) -> std::optional<fs::path> {
        for (const auto& c : list) {
            if (!c.empty() && fast_is_dir_cstr(c.c_str())) return c;
        }
        return std::nullopt;
    };

    if (auto nd = get_env_sv("GOWC_NATIVE_DIR"); !nd.empty()) {
        fs::path c(nd);
        if (fast_is_dir_cstr(c.c_str())) p.bundled_native_dir = std::move(c);
    }

    if (p.appdir) {
        fs::path share = *p.appdir / "usr" / "share" / "gowc";
        if (fast_is_dir_cstr((share / "win").c_str())) p.bundled_win_dir = share / "win";
        if (!p.bundled_native_dir && fast_is_dir_cstr((share / "native").c_str())) {
            p.bundled_native_dir = share / "native";
        }
        if (fast_is_dir_cstr((share / "icons").c_str())) p.bundled_icons_dir = share / "icons";
        if (fast_is_dir_cstr((share / "umu").c_str())) p.bundled_umu_dir = share / "umu";
        if (fast_is_dir_cstr((share / "assets").c_str())) p.assets_dir = share / "assets";
    }

    if (!p.bundled_win_dir) {
        fs::path c = exe_parent / "share" / "gowc" / "win";
        if (fast_is_dir_cstr(c.c_str())) p.bundled_win_dir = std::move(c);
    }
    if (!p.bundled_native_dir) {
        fs::path c = exe_parent / "share" / "gowc" / "native";
        if (fast_is_dir_cstr(c.c_str())) {
            p.bundled_native_dir = std::move(c);
        } else {
            fs::path cwd = fs::current_path(ec);
            for (const fs::path& dev_c : {
                     p.exe_dir,
                     exe_parent / "build" / "linux",
                     exe_grand / "build" / "linux",
                     cwd / "build" / "linux",
                 }) {
                if (!dev_c.empty() && has_native_binaries(dev_c)) {
                    p.bundled_native_dir = dev_c;
                    break;
                }
            }
        }
    }
    if (!p.bundled_umu_dir) {
        fs::path c = exe_parent / "share" / "gowc" / "umu";
        if (fast_is_dir_cstr(c.c_str())) p.bundled_umu_dir = std::move(c);
    }
    if (!p.bundled_icons_dir) {
        p.bundled_icons_dir = find_first_dir({
            exe_parent / "share" / "gowc" / "icons",
            p.exe_dir / "icons",
            p.exe_dir / "res",
            exe_parent / "res",
            exe_grand / "res",
        });
        if (!p.bundled_icons_dir) {
            fs::path cwd = fs::current_path(ec);
            p.bundled_icons_dir = find_first_dir({cwd / "res", cwd.parent_path() / "res"});
        }
    }
    if (!p.assets_dir) {
        p.assets_dir = find_first_dir({
            p.exe_dir / "assets",
            exe_parent / "share" / "gowc" / "assets",
            exe_parent / "assets",
            exe_grand / "assets",
        });
        if (!p.assets_dir) {
            fs::path cwd = fs::current_path(ec);
            p.assets_dir = find_first_dir({cwd / "assets", cwd / "launcher" / "assets"});
        }
    }

    // RecompLauncher keeps the game's files in a folder of its own; the games write into it too (platform/data_dir.h).
    if (auto rd = get_env_sv("RECOMPLAUNCHER_DATA"); !rd.empty()) {
        p.data_dir = p.config_dir = p.game_dir = fs::path(rd);
        p.cache_dir = p.data_dir / "cache";
        p.prefix_dir = p.data_dir / "prefix";
        p.icons_dir = p.data_dir / "icons";
        p.umu_dir = p.data_dir / "umu";
    }
#endif
    return p;
}

std::string linux_to_wine_path(const fs::path& p) {
#ifdef _WIN32
    std::string raw_owner = p.string();
    std::string_view raw = trim_sv(raw_owner);
#else
    std::string_view raw = trim_sv(p.native());
#endif
    if (raw.empty()) return {};

    if (is_win_drive_path(raw)) {
        char drive = static_cast<char>(std::toupper(static_cast<unsigned char>(raw[0])));
        std::string_view rest = raw.size() > 2 ? raw.substr(2) : std::string_view("\\");
        bool need_slash = rest.empty() || (rest[0] != '\\' && rest[0] != '/');
        std::string out;
        out.reserve(2 + (need_slash ? 1 : 0) + rest.size());
        out.push_back(drive);
        out.push_back(':');
        if (need_slash) out.push_back('\\');
        for (char c : rest) out.push_back(c == '/' ? '\\' : c);
        return out;
    }

    std::string expanded_buf;
    std::string_view expanded = raw;
    if (raw == "~") {
        expanded_buf = get_home_dir().string();
        expanded = expanded_buf;
    } else if (raw.size() >= 2 && raw[0] == '~' && raw[1] == '/') {
        expanded_buf = (get_home_dir() / raw.substr(2)).string();
        expanded = expanded_buf;
    } else if (raw[0] != '/') {
        std::error_code ec;
        expanded_buf = (fs::current_path(ec) / raw).string();
        expanded = expanded_buf;
    }

    std::string norm = normalize_posix(expanded);
    if (norm == "/") return "Z:\\";
    std::string out;
    out.reserve(2 + norm.size());
    out.append("Z:", 2);
    for (char c : norm) out.push_back(c == '/' ? '\\' : c);
    return out;
}

fs::path wine_to_linux_path(const std::string& raw_in) {
    std::string_view raw = trim_sv(raw_in);
    if (is_wine_z_path(raw)) {
        std::string_view rest = raw.size() > 2 ? raw.substr(2) : std::string_view("/");
        std::string slash;
        slash.reserve(rest.size() + 1);
        if (rest.empty() || (rest[0] != '/' && rest[0] != '\\')) slash.push_back('/');
        for (char c : rest) slash.push_back(c == '\\' ? '/' : c);
        return fs::path(normalize_posix(slash));
    }
    return fs::path(raw);
}

std::string format_disc_path_for_ini(const fs::path& p) {
#ifdef _WIN32
    return p.string();
#else
    return linux_to_wine_path(p);
#endif
}

fs::path parse_disc_path_from_ini(const std::string& raw_in, const fs::path& game_dir) {
    std::string_view val = trim_sv(raw_in);
    if (val.empty()) return {};

#ifdef _WIN32
    fs::path p(val);
    if (p.is_absolute() || is_win_drive_path(val) || (val.size() >= 2 && val[0] == '\\' && val[1] == '\\')) {
        return p;
    }
    return game_dir / p;
#else
    if (is_wine_z_path(val)) {
        return wine_to_linux_path(std::string(val));
    }
    if (!val.empty() && val[0] == '/') {
        return fs::path(val);
    }
    if (is_win_drive_path(val)) {
        return fs::path(val);
    }
    fs::path cand = game_dir / val;
    if (val.find('\\') != std::string_view::npos) {
        struct stat st;
        if (::stat(cand.c_str(), &st) != 0) {
            std::string slash(val);
            std::replace(slash.begin(), slash.end(), '\\', '/');
            return game_dir / fs::path(slash);
        }
    }
    return cand;
#endif
}

bool has_windows_binaries(const fs::path& game_dir) {
#ifndef _WIN32
    const std::string& base = game_dir.native();
    std::string buf;
    buf.reserve(base.size() + 16);
    for (const char* name : kRequiredWindowsBinaries) {
        buf.assign(base);
        if (!buf.empty() && buf.back() != '/') buf.push_back('/');
        buf.append(name);
        if (!fast_is_file_cstr(buf.c_str())) return false;
    }
    return true;
#else
    std::error_code ec;
    for (const char* name : kRequiredWindowsBinaries) {
        if (!fs::is_regular_file(game_dir / name, ec)) return false;
    }
    return true;
#endif
}

bool has_native_binaries(const fs::path& game_dir) {
#ifndef _WIN32
    const std::string& base = game_dir.native();
    std::string buf;
    buf.reserve(base.size() + 16);
    for (const char* name : kRequiredNativeBinaries) {
        buf.assign(base);
        if (!buf.empty() && buf.back() != '/') buf.push_back('/');
        buf.append(name);
        if (!fast_is_file_cstr(buf.c_str()) || ::access(buf.c_str(), X_OK) != 0) return false;
    }
    return true;
#else
    (void)game_dir;
    return false;
#endif
}

LauncherPrefs load_launcher_prefs(const fs::path& config_dir) {
    LauncherPrefs prefs;
    std::string raw;
    if (!read_file_to_string(config_dir / "launcher.ini", raw, 16384)) {
        return prefs;
    }
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t nl = raw.find('\n', pos);
        if (nl == std::string::npos) nl = raw.size();
        std::string_view line = trim_sv(std::string_view(raw.data() + pos, nl - pos));
        pos = (nl < raw.size()) ? (nl + 1) : raw.size();
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view k = trim_sv(line.substr(0, eq));
        std::string_view v = trim_sv(line.substr(eq + 1));
        if (iequals_ascii(k, "native_migration_prompted")) {
            prefs.native_migration_prompted = (v == "1" || iequals_ascii(v, "true") || iequals_ascii(v, "yes"));
        } else if (iequals_ascii(k, "preferred_runtime")) {
            prefs.preferred_runtime = std::string(v);
        }
    }
    return prefs;
}

bool save_launcher_prefs(const fs::path& config_dir, const LauncherPrefs& prefs) {
    std::string out;
    out.reserve(128);
    out += "; God of War Collection Launcher preferences\n";
    out += "native_migration_prompted=";
    out += prefs.native_migration_prompted ? "1\n" : "0\n";
    if (!prefs.preferred_runtime.empty()) {
        out += "preferred_runtime=";
        out += prefs.preferred_runtime;
        out += "\n";
    }
    return atomic_write_bytes(config_dir / "launcher.ini", out.data(), out.size());
}

bool should_prompt_native_migration(const AppPaths& paths, const LauncherPrefs& prefs) {
#ifdef _WIN32
    (void)paths;
    (void)prefs;
    return false;
#else
    if (prefs.native_migration_prompted) return false;
    if (!has_native_binaries(paths.game_dir)) return false;
    if (!has_windows_binaries(paths.game_dir)) return false;

    const bool had_disc_ini = path_is_file(paths.game_dir / "gowc.ini");
    const bool had_proton_prefix = path_is_dir(paths.prefix_dir / "pfx") ||
                                   path_is_dir(paths.prefix_dir / "drive_c");
    const bool had_userdata = path_is_dir(paths.game_dir / "userdata");
    return had_disc_ini || had_proton_prefix || had_userdata;
#endif
}

std::optional<fs::path> get_icon_path(const std::string& name, const AppPaths& paths) {
    const char* filename = nullptr;
    if (name == "gamesel") filename = "gamesel_256.png";
    else if (name == "gow1") filename = "gow1_256.png";
    else if (name == "gow2") filename = "gow2_256.png";
    else return std::nullopt;

    fs::path installed = paths.icons_dir / filename;
    if (path_is_file(installed)) return installed;
    if (paths.bundled_icons_dir) {
        fs::path bundled = *paths.bundled_icons_dir / filename;
        if (path_is_file(bundled)) return bundled;
    }
    return std::nullopt;
}

std::optional<fs::path> get_asset_path(const std::string& rel_path, const AppPaths& paths) {
    if (paths.assets_dir) {
        fs::path cand = *paths.assets_dir / rel_path;
        if (path_is_file(cand)) return cand;
    }
    std::error_code ec;
    fs::path fallback = fs::current_path(ec) / "assets" / rel_path;
    if (path_is_file(fallback)) return fallback;
    return std::nullopt;
}

std::string shorten_home_path(const fs::path& p) {
    std::error_code ec;
    fs::path home = get_home_dir();
    fs::path rel = fs::relative(p, home, ec);
    if (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0) {
        return std::string("~/") + rel.generic_string();
    }
    return p.string();
}

bool read_file_to_string(const fs::path& src, std::string& out, size_t max_bytes) {
#ifndef _WIN32
    int fd = ::open(src.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    bool ok = read_fd_into(fd, out, max_bytes);
    ::close(fd);
    return ok;
#else
    return read_win_file_into(src, out, max_bytes);
#endif
}

bool read_file_to_bytes(const fs::path& src, std::vector<uint8_t>& out, size_t max_bytes) {
#ifndef _WIN32
    int fd = ::open(src.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    bool ok = read_fd_into(fd, out, max_bytes);
    ::close(fd);
    return ok;
#else
    return read_win_file_into(src, out, max_bytes);
#endif
}

bool write_file_bytes_direct(const fs::path& dst, const void* data, size_t size) {
#ifndef _WIN32
    const std::string& dst_str = dst.native();
    int fd = ::open(dst_str.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0 && errno == ENOENT) {
        std::error_code ec;
        if (dst.has_parent_path()) fs::create_directories(dst.parent_path(), ec);
        fd = ::open(dst_str.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    }
    if (fd < 0) return false;
    bool ok = write_all_fd(fd, data, size);
    if (::close(fd) != 0) ok = false;
    return ok;
#else
    HANDLE h = CreateFileW(dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PATH_NOT_FOUND) {
        std::error_code ec;
        if (dst.has_parent_path()) fs::create_directories(dst.parent_path(), ec);
        h = CreateFileW(dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = write_win_file_all(h, data, size);
    CloseHandle(h);
    return ok;
#endif
}

bool atomic_write_bytes(const fs::path& dst, const void* data, size_t size) {
#ifndef _WIN32
    const std::string& dst_str = dst.native();
    auto slash = dst_str.rfind('/');
    std::string tmp_str;
    tmp_str.reserve(dst_str.size() + 36);
    if (slash != std::string::npos) {
        tmp_str.append(dst_str.data(), slash + 1);
        tmp_str.push_back('.');
        tmp_str.append(dst_str.data() + slash + 1, dst_str.size() - slash - 1);
    } else {
        tmp_str.push_back('.');
        tmp_str.append(dst_str);
    }
    static const uint64_t cached_pid = static_cast<uint64_t>(::getpid());
    char suf[64];
    char* sp = suf;
    *sp++ = '.';
    auto r1 = std::to_chars(sp, suf + 24, cached_pid);
    sp = r1.ptr;
    *sp++ = '.';
    auto r2 = std::to_chars(sp, suf + 52, g_tmp_seq.fetch_add(1, std::memory_order_relaxed));
    sp = r2.ptr;
    std::memcpy(sp, ".tmp", 4);
    sp += 4;
    tmp_str.append(suf, static_cast<size_t>(sp - suf));

    int fd = ::open(tmp_str.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0 && errno == ENOENT && slash != std::string::npos) {
        std::error_code ec;
        fs::create_directories(dst.parent_path(), ec);
        fd = ::open(tmp_str.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    }
    if (fd < 0) return false;

    if (!write_all_fd(fd, data, size)) {
        ::close(fd);
        ::unlink(tmp_str.c_str());
        return false;
    }
    (void)::fdatasync(fd);
    if (::close(fd) != 0) {
        ::unlink(tmp_str.c_str());
        return false;
    }
    if (::rename(tmp_str.c_str(), dst_str.c_str()) != 0) {
        ::unlink(tmp_str.c_str());
        return false;
    }
    return true;
#else
    uint64_t seq = g_tmp_seq.fetch_add(1, std::memory_order_relaxed);
    std::wstring suffix = L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(seq) + L".tmp";
    fs::path tmp = dst.parent_path() / (L"." + dst.filename().wstring() + suffix);

    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PATH_NOT_FOUND && dst.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(dst.parent_path(), ec);
        h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = write_win_file_all(h, data, size);
    if (ok) FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
#endif
}

bool atomic_copy_file(const fs::path& src, const fs::path& dst) {
    std::vector<uint8_t> buf;
    if (!read_file_to_bytes(src, buf)) return false;
    return atomic_write_bytes(dst, buf.data(), buf.size());
}

SyncResult sync_bundled_files(const AppPaths& paths, bool force) {
    SyncResult res;
    res.game_dir = paths.game_dir;
    if (under_recomplauncher()) {
        res.has_native_binaries = has_native_binaries(native_binary_dir(paths));
        res.has_binaries = has_windows_binaries(paths.game_dir);
        res.ok = res.has_native_binaries || res.has_binaries;
        res.message = res.ok ? "Started by RecompLauncher: nothing to sync." : "No bundled game binaries found.";
        return res;
    }
    std::error_code ec;
    if (!path_is_dir(paths.game_dir)) {
        fs::create_directories(paths.game_dir, ec);
    }

#ifndef _WIN32
    // Serialize concurrent launcher syncs so two instances never leave a mixed-version install.
    struct SyncLockGuard {
        int fd = -1;
        explicit SyncLockGuard(const fs::path& lock_path) {
            fd = ::open(lock_path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644);
            if (fd >= 0) {
                while (::flock(fd, LOCK_EX) < 0 && errno == EINTR) {}
            }
        }
        ~SyncLockGuard() {
            if (fd >= 0) {
                (void)::flock(fd, LOCK_UN);
                ::close(fd);
            }
        }
    };
    SyncLockGuard sync_lock(paths.game_dir / ".gowc_sync.lock");
#endif

    // Sync icons (prefer bundled directory files when present, otherwise extract embedded 256x256 PNGs)
    {
        if (!path_is_dir(paths.icons_dir)) fs::create_directories(paths.icons_dir, ec);
        struct IconSpec {
            const char* filename;
            EmbeddedAsset embedded;
        };
        const IconSpec icon_specs[] = {
            {"gamesel_256.png", embedded_gamesel_icon_png()},
            {"gow1_256.png", embedded_gow1_icon_png()},
            {"gow2_256.png", embedded_gow2_icon_png()},
        };
        for (const auto& sp : icon_specs) {
            fs::path dst = paths.icons_dir / sp.filename;
            bool copied_from_dir = false;
            if (paths.bundled_icons_dir && path_is_dir(*paths.bundled_icons_dir)) {
                fs::path src = *paths.bundled_icons_dir / sp.filename;
                if (path_is_file(src)) {
                    std::error_code sz_ec;
                    auto src_sz = fs::file_size(src, sz_ec);
                    auto dst_sz = path_is_file(dst) ? fs::file_size(dst, sz_ec) : static_cast<uintmax_t>(-1);
                    if (force || !path_is_file(dst) || src_sz != dst_sz) {
                        atomic_copy_file(src, dst);
                    }
                    copied_from_dir = true;
                }
            }
            if (!copied_from_dir && !sp.embedded.empty()) {
                std::error_code sz_ec;
                auto dst_sz = path_is_file(dst) ? fs::file_size(dst, sz_ec) : static_cast<uintmax_t>(-1);
                if (force || !path_is_file(dst) || dst_sz != sp.embedded.size) {
                    atomic_write_bytes(dst, sp.embedded.data, sp.embedded.size);
                }
            }
        }
    }

#ifndef _WIN32
    // Sync umu-run
    if (paths.bundled_umu_dir && path_is_dir(*paths.bundled_umu_dir)) {
        fs::path src = *paths.bundled_umu_dir / "umu-run";
        if (path_is_file(src)) {
            if (!path_is_dir(paths.umu_dir)) fs::create_directories(paths.umu_dir, ec);
            fs::path dst = paths.umu_dir / "umu-run";
            if (force || !path_is_file(dst) || fs::file_size(src, ec) != fs::file_size(dst, ec)) {
                if (atomic_copy_file(src, dst)) {
                    ::chmod(dst.c_str(), 0755);
                }
            }
        }
    }
#endif

#ifndef _WIN32
    // Sync bundled Native Linux Vulkan binaries (gow1, gow2, and lib/*.so*) into game_dir
    // so Native Linux and Proton seamlessly share gowc.ini, settings.ini, and userdata/.
    bool native_copy_ok = true;
    res.installed_native_version = read_text_stripped(paths.game_dir / ".gowc_native_version");
    if (paths.bundled_native_dir && path_is_dir(*paths.bundled_native_dir)) {
        for (const auto& marker : {
                 *paths.bundled_native_dir / ".gowc_version",
                 *paths.bundled_native_dir / "VERSION",
                 paths.bundled_native_dir->parent_path() / "VERSION",
             }) {
            if (auto v = read_text_stripped(marker)) {
                res.bundled_native_version = v;
                break;
            }
        }
        if (!res.bundled_native_version) res.bundled_native_version = kAppVersion;

        bool same_native_dir = false;
        {
            std::error_code eq_ec;
            same_native_dir = fs::equivalent(*paths.bundled_native_dir, paths.game_dir, eq_ec) && !eq_ec;
        }
        if (!same_native_dir) {
            std::vector<std::pair<fs::path, fs::path>> native_cands;
            std::error_code iter_ec;
            for (auto it = fs::recursive_directory_iterator(
                     *paths.bundled_native_dir, fs::directory_options::skip_permission_denied, iter_ec);
                 !iter_ec && it != fs::recursive_directory_iterator();
                 it.increment(iter_ec)) {
                std::error_code st_ec;
                if (!it->is_regular_file(st_ec) || it->is_symlink(st_ec)) continue;
                fs::path rel = fs::relative(it->path(), *paths.bundled_native_dir, st_ec);
                if (!st_ec && should_sync_native_file(rel)) {
                    native_cands.emplace_back(it->path(), rel);
                }
            }
            std::sort(native_cands.begin(), native_cands.end(),
                      [](const auto& a, const auto& b) { return a.second < b.second; });

            bool currently_has_native = has_native_binaries(paths.game_dir);
            bool need_native_sync = false;
            if (!native_cands.empty()) {
                if (force || !currently_has_native) {
                    need_native_sync = true;
                } else if (res.bundled_native_version) {
                    if (!res.installed_native_version) {
                        need_native_sync = true;
                    } else {
                        need_native_sync = is_newer_version(res.bundled_native_version, res.installed_native_version);
                    }
                }
            }

            if (need_native_sync) {
                size_t copied_native = 0;
                for (const auto& [src, rel] : native_cands) {
                    fs::path dst = paths.game_dir / rel;
                    if (atomic_copy_file(src, dst)) {
                        std::string fname = rel.filename().string();
                        bool is_exec = (rel.parent_path().empty() && (fname == "gow1" || fname == "gow2"));
                        if (is_exec) ::chmod(dst.c_str(), 0755);
                        res.files_copied.push_back(rel.generic_string());
                        ++copied_native;
                    } else {
                        native_copy_ok = false;
                    }
                }
                if (native_copy_ok && copied_native > 0 && res.bundled_native_version) {
                    std::string payload = *res.bundled_native_version + "\n";
                    if (atomic_write_bytes(paths.game_dir / ".gowc_native_version", payload.data(), payload.size())) {
                        res.installed_native_version = res.bundled_native_version;
                    }
                }
                res.native_synced = (copied_native > 0);
            }
        }
    }
    res.has_native_binaries = has_native_binaries(paths.game_dir);
#else
    bool native_copy_ok = true;
    res.has_native_binaries = false;
#endif

    res.installed_version = read_text_stripped(paths.game_dir / ".gowc_version");
    if (paths.bundled_win_dir && path_is_dir(*paths.bundled_win_dir)) {
        for (const auto& marker : {
                 *paths.bundled_win_dir / ".gowc_version",
                 *paths.bundled_win_dir / "VERSION",
                 paths.bundled_win_dir->parent_path() / "VERSION",
             }) {
            if (auto v = read_text_stripped(marker)) {
                res.bundled_version = v;
                break;
            }
        }
        if (!res.bundled_version) res.bundled_version = kAppVersion;
    }

    bool currently_has = has_windows_binaries(paths.game_dir);
    if (!paths.bundled_win_dir || !path_is_dir(*paths.bundled_win_dir)) {
        res.has_binaries = currently_has;
        res.synced = res.native_synced;
        res.ok = native_copy_ok;
        if (res.native_synced) {
            res.message = "Synced " + std::to_string(res.files_copied.size()) +
                          " native Linux file(s) to " + paths.game_dir.string();
        } else if (res.has_native_binaries) {
            res.message = "Native Linux binaries are already up to date.";
        } else {
            res.message = currently_has
                              ? "No bundled Windows binaries directory found; existing installation preserved."
                              : "No bundled game binaries found; download the latest release to install them.";
        }
        return res;
    }

    // Never sync a directory onto itself (e.g. portable Windows mode).
    {
        std::error_code eq_ec;
        if (fs::equivalent(*paths.bundled_win_dir, paths.game_dir, eq_ec) && !eq_ec) {
            res.has_binaries = currently_has;
            res.synced = res.native_synced;
            res.ok = native_copy_ok;
            res.message = res.native_synced
                              ? "Synced " + std::to_string(res.files_copied.size()) +
                                    " native Linux file(s) to " + paths.game_dir.string()
                              : "Windows binaries are already up to date.";
            return res;
        }
    }

    std::vector<std::pair<fs::path, fs::path>> candidates;
    std::error_code iter_ec;
    for (auto it = fs::recursive_directory_iterator(
             *paths.bundled_win_dir, fs::directory_options::skip_permission_denied, iter_ec);
         !iter_ec && it != fs::recursive_directory_iterator();
         it.increment(iter_ec)) {
        std::error_code st_ec;
        if (!it->is_regular_file(st_ec) || it->is_symlink(st_ec)) continue;
        fs::path rel = fs::relative(it->path(), *paths.bundled_win_dir, st_ec);
        if (!st_ec && should_sync_bundled_file(rel)) {
            candidates.emplace_back(it->path(), rel);
        }
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto& a, const auto& b) { return a.second < b.second; });

    if (candidates.empty()) {
        res.has_binaries = currently_has;
        res.synced = res.native_synced;
        res.ok = native_copy_ok;
        res.message = res.native_synced
                          ? "Synced " + std::to_string(res.files_copied.size()) +
                                " native Linux file(s) to " + paths.game_dir.string()
                          : "Bundled Windows directory contains no binaries.";
        return res;
    }

    bool need_sync = false;
    if (force || !currently_has) need_sync = true;
    else if (res.bundled_version) {
        if (!res.installed_version) {
            // Existing binaries have no version marker; sync bundled build so marker and bins stay consistent.
            need_sync = true;
        } else {
            need_sync = is_newer_version(res.bundled_version, res.installed_version);
        }
    }

    if (!need_sync) {
        res.has_binaries = true;
        res.synced = res.native_synced;
        res.ok = native_copy_ok;
        res.message = res.native_synced
                          ? "Synced " + std::to_string(res.files_copied.size()) +
                                " native Linux file(s) to " + paths.game_dir.string()
                          : "Game binaries are already up to date.";
        return res;
    }

    bool all_copied = native_copy_ok;
    size_t win_copied = 0;
    for (const auto& [src, rel] : candidates) {
        fs::path dst = paths.game_dir / rel;
        if (atomic_copy_file(src, dst)) {
            res.files_copied.push_back(rel.generic_string());
            ++win_copied;
        } else {
            all_copied = false;
        }
    }
    if (all_copied && win_copied > 0 && res.bundled_version) {
        std::string payload = *res.bundled_version + "\n";
        if (atomic_write_bytes(paths.game_dir / ".gowc_version", payload.data(), payload.size())) {
            res.installed_version = res.bundled_version;
        }
    }
    res.synced = !res.files_copied.empty();
    res.has_binaries = has_windows_binaries(paths.game_dir);
    res.ok = all_copied && (res.has_binaries || res.has_native_binaries);
    if (!all_copied) {
        res.message = "Partially synced " + std::to_string(res.files_copied.size()) + " file(s) to " +
                      paths.game_dir.string();
    } else {
        res.message = "Synced " + std::to_string(res.files_copied.size()) + " file(s) to " + paths.game_dir.string();
    }
    return res;
}

}  // namespace gowc
