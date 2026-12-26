#include "updater.hpp"
#include "game_copy.hpp"
#include "paths.hpp"
#include "util.hpp"
#include "version.hpp"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_FAILURE_STRINGS
#include "../third_party/stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif
#else
#include "proton.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#endif

namespace fs = std::filesystem;

namespace gowc::updater {
namespace {
using namespace gowc::util;

// ---- Minimal strict JSON parser for GitHub release descriptions ----

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    double num = 0.0;
    bool flag = false;
    std::string str;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;

    const Json* get(const char* key) const {
        for (const auto& f : fields) {
            if (f.first == key) return &f.second;
        }
        return nullptr;
    }
    std::string text(const char* key) const {
        const Json* v = get(key);
        return (v && v->type == String) ? v->str : std::string();
    }
    double number(const char* key) const {
        const Json* v = get(key);
        return (v && v->type == Number) ? v->num : -1.0;
    }
};

class JsonReader {
public:
    explicit JsonReader(std::string_view s) : p_(s.data()), end_(s.data() + s.size()) {}

    bool read(Json& out) {
        const bool ok = value(out, 0);
        ws();
        return ok && p_ == end_;
    }

private:
    const char* p_;
    const char* end_;

    void ws() {
        while (p_ < end_ && (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r')) ++p_;
    }
    bool word(const char* w) {
        const size_t n = std::strlen(w);
        if (static_cast<size_t>(end_ - p_) < n || std::memcmp(p_, w, n) != 0) return false;
        p_ += n;
        return true;
    }
    bool hex4(unsigned& v) {
        if (end_ - p_ < 4) return false;
        v = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = *p_++;
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else return false;
        }
        return true;
    }
    static void append_utf8(std::string& s, unsigned c) {
        if (c < 0x80) {
            s.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            s.push_back(static_cast<char>(0xc0 | (c >> 6)));
            s.push_back(static_cast<char>(0x80 | (c & 0x3f)));
        } else if (c < 0x10000) {
            s.push_back(static_cast<char>(0xe0 | (c >> 12)));
            s.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
            s.push_back(static_cast<char>(0x80 | (c & 0x3f)));
        } else {
            s.push_back(static_cast<char>(0xf0 | (c >> 18)));
            s.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
            s.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
            s.push_back(static_cast<char>(0x80 | (c & 0x3f)));
        }
    }
    bool string(std::string& s) {
        ++p_;
        while (p_ < end_ && *p_ != '"') {
            const char c = *p_++;
            if (c != '\\') {
                s.push_back(c);
                continue;
            }
            if (p_ >= end_) return false;
            switch (*p_++) {
                case '"': s.push_back('"'); break;
                case '\\': s.push_back('\\'); break;
                case '/': s.push_back('/'); break;
                case 'b': s.push_back('\b'); break;
                case 'f': s.push_back('\f'); break;
                case 'n': s.push_back('\n'); break;
                case 'r': s.push_back('\r'); break;
                case 't': s.push_back('\t'); break;
                case 'u': {
                    unsigned c1 = 0;
                    if (!hex4(c1)) return false;
                    if (c1 >= 0xd800 && c1 < 0xdc00 && end_ - p_ >= 6 && p_[0] == '\\' && p_[1] == 'u') {
                        p_ += 2;
                        unsigned c2 = 0;
                        if (!hex4(c2)) return false;
                        if (c2 >= 0xdc00 && c2 < 0xe000) {
                            c1 = 0x10000 + ((c1 - 0xd800) << 10) + (c2 - 0xdc00);
                        }
                    }
                    append_utf8(s, c1);
                    break;
                }
                default: return false;
            }
        }
        if (p_ >= end_) return false;
        ++p_;
        return true;
    }
    bool value(Json& v, int depth) {
        if (depth > 64) return false;
        ws();
        if (p_ >= end_) return false;
        if (*p_ == '{' || *p_ == '[') {
            const bool obj = (*p_ == '{');
            const char close = obj ? '}' : ']';
            v.type = obj ? Json::Object : Json::Array;
            ++p_;
            ws();
            if (p_ < end_ && *p_ == close) {
                ++p_;
                return true;
            }
            for (;;) {
                Json item;
                std::string key;
                if (obj) {
                    ws();
                    if (p_ >= end_ || *p_ != '"' || !string(key)) return false;
                    ws();
                    if (p_ >= end_ || *p_ != ':') return false;
                    ++p_;
                }
                if (!value(item, depth + 1)) return false;
                if (obj) v.fields.emplace_back(std::move(key), std::move(item));
                else v.items.push_back(std::move(item));
                ws();
                if (p_ < end_ && *p_ == ',') {
                    ++p_;
                    continue;
                }
                if (p_ < end_ && *p_ == close) {
                    ++p_;
                    return true;
                }
                return false;
            }
        }
        switch (*p_) {
            case '"': v.type = Json::String; return string(v.str);
            case 't': v.type = Json::Bool; v.flag = true; return word("true");
            case 'f': v.type = Json::Bool; return word("false");
            case 'n': return word("null");
            default: {
                std::string num_buf;
                const char* q = p_;
                while (q < end_ && ((*q >= '0' && *q <= '9') || *q == '-' || *q == '+' || *q == '.' || *q == 'e' || *q == 'E')) {
                    num_buf.push_back(*q++);
                }
                if (num_buf.empty()) return false;
                char* stop = nullptr;
                v.num = std::strtod(num_buf.c_str(), &stop);
                if (stop != num_buf.c_str() + num_buf.size()) return false;
                v.type = Json::Number;
                p_ = q;
                return true;
            }
        }
    }
};

std::vector<int> parse_version_numbers(std::string_view v) {
    std::vector<int> out;
    int cur = -1;
    for (char c : v) {
        if (c >= '0' && c <= '9') {
            cur = (cur < 0 ? 0 : cur) * 10 + (c - '0');
        } else if (c == '.' && cur >= 0) {
            out.push_back(cur);
            cur = -1;
        } else if (cur >= 0 || !out.empty()) {
            break;
        }
    }
    if (cur >= 0) out.push_back(cur);
    return out;
}

uint32_t le16(std::string_view z, size_t o) {
    return static_cast<uint8_t>(z[o]) | (static_cast<uint32_t>(static_cast<uint8_t>(z[o + 1])) << 8);
}

uint32_t le32(std::string_view z, size_t o) {
    return le16(z, o) | (le16(z, o + 2) << 16);
}

bool is_protected_user_rel(std::string_view rel) {
    if (iequals_ascii(rel, "gowc.ini") || iequals_ascii(rel, "settings.ini")) return true;
    if (istarts_with_ascii(rel, "userdata/")) return true;
    return false;
}

#ifdef _WIN32

constexpr const wchar_t* kDialogTitle = L"God of War Collection PC";
constexpr const wchar_t* kLatestUrl = L"https://api.github.com/repos/Supermedo/gowc-pc/releases/latest";
constexpr const wchar_t* kReleasePageUrl = L"https://github.com/Supermedo/gowc-pc/releases/latest";

std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(std::wstring_view w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring get_win_env(const wchar_t* name) {
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(name, buf, static_cast<DWORD>(std::size(buf)));
    return (n > 0 && n < std::size(buf)) ? std::wstring(buf, n) : std::wstring();
}

struct WinHttpHandle {
    HINTERNET h = nullptr;
    ~WinHttpHandle() {
        if (h) WinHttpCloseHandle(h);
    }
};

bool http_get(const std::wstring& url, const wchar_t* headers, std::string& out,
              const std::function<bool(uint64_t)>& progress, std::wstring& err) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[2048]{};
    wchar_t extra[2048]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = static_cast<DWORD>(std::size(host));
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = static_cast<DWORD>(std::size(path));
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = static_cast<DWORD>(std::size(extra));
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) {
        err = L"invalid update address";
        return false;
    }

    const std::wstring object = std::wstring(path, uc.dwUrlPathLength) + std::wstring(extra, uc.dwExtraInfoLength);
    const std::wstring agent = L"gowc-pc-launcher/" + widen(kAppVersion);
    WinHttpHandle session, connect, request;
    session.h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.h) {
        session.h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session.h) {
        err = L"WinHTTP did not start (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls))) {
        tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls));
    }
    WinHttpSetTimeouts(session.h, 15000, 15000, 30000, 60000);

    std::wstring host_str(host, uc.dwHostNameLength);
    connect.h = WinHttpConnect(session.h, host_str.c_str(), uc.nPort, 0);
    if (connect.h) {
        request.h = WinHttpOpenRequest(connect.h, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    }
    if (!request.h) {
        err = L"could not open connection (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    if (!WinHttpSendRequest(request.h, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS, headers ? DWORD(-1L) : 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr)) {
        err = L"could not connect to " + host_str + L" (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    DWORD code = 0;
    DWORD len = sizeof(code);
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &code, &len, WINHTTP_NO_HEADER_INDEX);
    if (code != 200) {
        err = L"server answered HTTP " + std::to_wstring(code);
        return false;
    }
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(request.h, &avail)) {
            err = L"download interrupted (error " + std::to_wstring(GetLastError()) + L")";
            return false;
        }
        if (avail == 0) break;
        const size_t at = out.size();
        out.resize(at + avail);
        DWORD got = 0;
        if (!WinHttpReadData(request.h, out.data() + at, avail, &got)) {
            err = L"download interrupted (error " + std::to_wstring(GetLastError()) + L")";
            return false;
        }
        out.resize(at + got);
        if (out.size() > (uint64_t(1) << 30)) {
            err = L"download exceeded maximum expected size";
            return false;
        }
        if (progress && !progress(out.size())) {
            err = L"cancelled";
            return false;
        }
    }
    return true;
}

std::string sha256_hex_win(std::string_view data) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return hex;
    unsigned char digest[32]{};
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        if (BCryptHashData(h, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())),
                           static_cast<ULONG>(data.size()), 0) == 0 &&
            BCryptFinishHash(h, digest, sizeof(digest), 0) == 0) {
            char t[3];
            for (unsigned char b : digest) {
                std::snprintf(t, sizeof(t), "%02x", b);
                hex += t;
            }
        }
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex;
}

bool write_all_win(const fs::path& p, std::string_view data) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &put, nullptr) &&
                    put == data.size();
    CloseHandle(h);
    return ok;
}

fs::path append_ext(const fs::path& p, const wchar_t* ext) {
    fs::path q = p;
    q += ext;
    return q;
}

bool swap_files_atomic(const std::vector<std::pair<fs::path, std::string>>& staged, std::wstring& err) {
    std::vector<fs::path> targets;
    targets.reserve(staged.size());
    for (const auto& [t, data] : staged) {
        std::error_code ec;
        fs::create_directories(t.parent_path(), ec);
        if (!write_all_win(append_ext(t, L".new"), data)) {
            err = L"could not write " + append_ext(t, L".new").wstring() + L" (error " +
                  std::to_wstring(GetLastError()) + L"). Is the game folder writable?";
            for (const fs::path& w : targets) DeleteFileW(append_ext(w, L".new").c_str());
            DeleteFileW(append_ext(t, L".new").c_str());
            return false;
        }
        targets.push_back(t);
    }

    std::vector<std::pair<fs::path, bool>> done;
    auto undo = [&] {
        for (auto it = done.rbegin(); it != done.rend(); ++it) {
            if (it->second) MoveFileExW(append_ext(it->first, L".old").c_str(), it->first.c_str(), MOVEFILE_REPLACE_EXISTING);
            else DeleteFileW(it->first.c_str());
        }
        for (const fs::path& t : targets) DeleteFileW(append_ext(t, L".new").c_str());
    };

    for (const fs::path& t : targets) {
        const bool had = GetFileAttributesW(t.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (had && !MoveFileExW(t.c_str(), append_ext(t, L".old").c_str(), MOVEFILE_REPLACE_EXISTING)) {
            err = L"could not replace " + t.filename().wstring() + L" (error " + std::to_wstring(GetLastError()) +
                  L"). Close any running game first.";
            undo();
            return false;
        }
        if (!MoveFileExW(append_ext(t, L".new").c_str(), t.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            err = L"could not install " + t.filename().wstring() + L" (error " + std::to_wstring(GetLastError()) + L")";
            if (had) MoveFileExW(append_ext(t, L".old").c_str(), t.c_str(), MOVEFILE_REPLACE_EXISTING);
            undo();
            return false;
        }
        done.push_back({t, had});
    }
    return true;
}

std::atomic<int> g_state{0};  // 0 = idle/checking, 1 = update available, 2 = up-to-date/off/failed
std::mutex g_release_mtx;
ReleaseInfo g_release;
std::once_flag g_started;

bool updates_disabled(const fs::path& game_dir) {
    if (!get_win_env(L"GOWC_NO_UPDATE").empty() || under_recomplauncher()) return true;
    auto kv = read_gowc_ini(game_dir);
    auto it = kv.find("updates");
    if (it != kv.end() && iequals_ascii(trim_sv(it->second), "off")) return true;
    return false;
}

struct UpdateJob {
    ReleaseInfo rel;
    fs::path game_dir;
    fs::path self_exe;
    std::atomic<uint64_t> got{0};
    uint64_t total_bytes = 0;
    std::atomic<int> stage{0};  // 0 downloading, 1 checking, 2 installing, 3 done, 4 failed
    std::atomic<bool> cancel{false};
    bool closing = false;
    std::wstring err;
};

void run_update_job(UpdateJob* j) {
    std::string zip_data;
    std::wstring err;
    uint64_t base_got = 0;
    bool ok = http_get(widen(j->rel.game_zip.download_url), nullptr, zip_data, [j, base_got](uint64_t n) {
        j->got.store(base_got + n, std::memory_order_relaxed);
        return !j->cancel.load(std::memory_order_relaxed);
    }, err);
    if (ok && j->rel.game_zip.size > 0 && zip_data.size() != j->rel.game_zip.size) {
        ok = false;
        err = L"the game update download is incomplete";
    }

    std::string launcher_data;
    if (ok && j->rel.launcher_exe) {
        base_got = zip_data.size();
        ok = http_get(widen(j->rel.launcher_exe->download_url), nullptr, launcher_data, [j, base_got](uint64_t n) {
            j->got.store(base_got + n, std::memory_order_relaxed);
            return !j->cancel.load(std::memory_order_relaxed);
        }, err);
        if (ok && j->rel.launcher_exe->size > 0 && launcher_data.size() != j->rel.launcher_exe->size) {
            ok = false;
            err = L"the launcher download is incomplete";
        }
    }

    if (ok) {
        j->stage.store(1, std::memory_order_release);
        if (!j->rel.game_zip.sha256.empty() && sha256_hex_win(zip_data) != j->rel.game_zip.sha256) {
            ok = false;
            err = L"game zip failed SHA-256 verification";
        }
        if (ok && j->rel.launcher_exe && !j->rel.launcher_exe->sha256.empty() &&
            sha256_hex_win(launcher_data) != j->rel.launcher_exe->sha256) {
            ok = false;
            err = L"launcher exe failed SHA-256 verification";
        }
    }

    std::vector<ZipFileEntry> files;
    if (ok) {
        std::string uerr;
        if (!unzip_release_archive(zip_data, files, uerr)) {
            ok = false;
            err = widen(uerr);
        }
    }
    if (ok && std::none_of(files.begin(), files.end(), [](const ZipFileEntry& f) {
            return iequals_ascii(f.rel_path, "gow1.exe");
        })) {
        ok = false;
        err = L"the release archive does not contain gow1.exe";
    }
    if (ok && j->cancel.load(std::memory_order_relaxed)) {
        ok = false;
        err = L"cancelled";
    }

    if (ok) {
        j->stage.store(2, std::memory_order_release);
        std::vector<std::pair<fs::path, std::string>> staged;
        staged.reserve(files.size() + (launcher_data.empty() ? 0 : 1));
        for (auto& f : files) {
            staged.emplace_back((j->game_dir / fs::path(widen(f.rel_path))).lexically_normal(), std::move(f.data));
        }
        if (!launcher_data.empty() && !j->self_exe.empty()) {
            staged.emplace_back(j->self_exe, std::move(launcher_data));
        }
        ok = swap_files_atomic(staged, err);
    }

    j->err = std::move(err);
    j->stage.store(ok ? 3 : 4, std::memory_order_release);
}

using TaskDialogIndirectFn = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);

TaskDialogIndirectFn load_task_dialog() {
    static HMODULE m = LoadLibraryW(L"comctl32.dll");
    return m ? reinterpret_cast<TaskDialogIndirectFn>(reinterpret_cast<void*>(GetProcAddress(m, "TaskDialogIndirect")))
             : nullptr;
}

HRESULT CALLBACK progress_cb(HWND h, UINT msg, WPARAM, LPARAM, LONG_PTR ref) {
    auto* j = reinterpret_cast<UpdateJob*>(ref);
    switch (msg) {
        case TDN_CREATED:
            SendMessageW(h, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 1000));
            break;
        case TDN_TIMER: {
            const int st = j->stage.load(std::memory_order_acquire);
            if (st >= 3) {
                j->closing = true;
                SendMessageW(h, TDM_CLICK_BUTTON, IDCANCEL, 0);
                break;
            }
            wchar_t text[160]{};
            if (st == 0 && j->cancel.load(std::memory_order_relaxed)) {
                std::swprintf(text, std::size(text), L"Cancelling...");
            } else if (st == 0) {
                const uint64_t got_b = j->got.load(std::memory_order_relaxed);
                const double got_mb = double(got_b) / 1048576.0;
                const double tot_mb = double(j->total_bytes) / 1048576.0;
                if (j->total_bytes > 0) {
                    SendMessageW(h, TDM_SET_PROGRESS_BAR_POS,
                                 WPARAM(std::min<uint64_t>(1000, got_b * 1000 / j->total_bytes)), 0);
                    std::swprintf(text, std::size(text), L"Downloading: %.1f of %.1f MB", got_mb, tot_mb);
                } else {
                    std::swprintf(text, std::size(text), L"Downloading: %.1f MB", got_mb);
                }
            } else {
                SendMessageW(h, TDM_SET_PROGRESS_BAR_POS, 1000, 0);
                std::swprintf(text, std::size(text), st == 1 ? L"Verifying download..." : L"Installing update...");
            }
            SendMessageW(h, TDM_UPDATE_ELEMENT_TEXT, TDE_CONTENT, LPARAM(text));
            break;
        }
        case TDN_BUTTON_CLICKED:
            if (j->closing) return S_OK;
            if (j->stage.load(std::memory_order_acquire) < 2) j->cancel.store(true, std::memory_order_relaxed);
            return S_FALSE;
    }
    return S_OK;
}

void show_update_failure(HWND owner, const UpdateJob& j) {
    const std::wstring page = j.rel.page_url.empty() ? std::wstring(kReleasePageUrl) : widen(j.rel.page_url);
    const std::wstring text = L"The update to version " + widen(j.rel.version) + L" stopped: " + j.err +
                              L".\n\nYour existing game files were not changed. You can try again or download the "
                              L"release manually.";
    if (TaskDialogIndirectFn td = load_task_dialog()) {
        const TASKDIALOG_BUTTON buttons[] = {{200, L"Open release page"}};
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof(tc);
        tc.hwndParent = owner;
        tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        tc.pszWindowTitle = kDialogTitle;
        tc.pszMainIcon = TD_WARNING_ICON;
        tc.pszMainInstruction = L"Update did not complete";
        tc.pszContent = text.c_str();
        tc.cButtons = 1;
        tc.pButtons = buttons;
        tc.nDefaultButton = IDCLOSE;
        int pressed = 0;
        if (SUCCEEDED(td(&tc, &pressed, nullptr, nullptr))) {
            if (pressed == 200) ShellExecuteW(nullptr, L"open", page.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
    }
    MessageBoxW(owner, text.c_str(), kDialogTitle, MB_ICONWARNING);
}

#endif

// ---- SHA-256 (FIPS 180-4), used to check the Linux AppImage download ----

struct Sha256 {
    uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                     0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    uint8_t buf[64] = {};
    size_t fill = 0;
    uint64_t bits = 0;

    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

    void block(const uint8_t* p) {
        static const uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
        };
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(p[4 * i]) << 24) | (uint32_t(p[4 * i + 1]) << 16) | (uint32_t(p[4 * i + 2]) << 8) |
                   uint32_t(p[4 * i + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }

    void update(const void* data, size_t n) {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        bits += uint64_t(n) * 8u;
        while (n > 0) {
            if (fill == 0 && n >= 64) {
                block(p);
                p += 64;
                n -= 64;
                continue;
            }
            const size_t take = std::min(n, size_t(64) - fill);
            std::memcpy(buf + fill, p, take);
            fill += take;
            p += take;
            n -= take;
            if (fill == 64) {
                block(buf);
                fill = 0;
            }
        }
    }

    std::string hex() {
        const uint64_t total = bits;
        const uint8_t one = 0x80, zero = 0;
        update(&one, 1);
        while (fill != 56) update(&zero, 1);
        uint8_t len[8];
        for (int i = 0; i < 8; ++i) len[i] = uint8_t(total >> (56 - 8 * i));
        update(len, 8);
        static const char* digits = "0123456789abcdef";
        std::string out;
        out.reserve(64);
        for (uint32_t v : h) {
            for (int s = 28; s >= 0; s -= 4) out.push_back(digits[(v >> s) & 15u]);
        }
        return out;
    }
};

#ifndef _WIN32

// ---- Linux: the AppImage replaces itself from the same GitHub releases ----

constexpr const char* kLatestUrlLinux = "https://api.github.com/repos/Supermedo/gowc-pc/releases/latest";

std::string env_str(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

void lx_log(const std::string& s) { std::fprintf(stderr, "[updater] %s\n", s.c_str()); }

uint64_t lx_now_ms() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
}

struct LinuxUpdate {
    std::mutex mtx;
    ReleaseInfo rel;        // guarded by mtx
    std::string appimage;   // real path of the running AppImage (guarded by mtx)
    std::string error;      // last install error (guarded by mtx)
    bool test_url = false;  // GOWC_UPDATE_URL in use (guarded by mtx)
    std::atomic<int> state{0};  // 0 checking, 1 update offered, 2 none/off/failed
    std::atomic<int> stage{0};  // InstallProgress::stage
    std::atomic<uint64_t> got{0};
    std::atomic<uint64_t> total{0};
};
LinuxUpdate& lx() {
    static LinuxUpdate s;
    return s;
}
std::once_flag g_lx_started;

// Not gowc.ini's "updates=off": this launcher writes that line itself to keep the game picker's own updater
// (gamesel.exe under Wine) quiet, so it says nothing about the AppImage.
bool lx_updates_disabled(const fs::path& game_dir) {
    if (!env_str("GOWC_NO_UPDATE").empty() || under_recomplauncher()) return true;
    auto kv = read_gowc_ini(game_dir);
    auto it = kv.find("appimage_updates");
    return it != kv.end() && iequals_ascii(trim_sv(it->second), "off");
}

std::string lx_dir_of(const std::string& p) {
    const size_t s = p.rfind('/');
    if (s == std::string::npos) return ".";
    return s == 0 ? std::string("/") : p.substr(0, s);
}

std::string lx_base_of(const std::string& p) {
    const size_t s = p.rfind('/');
    return s == std::string::npos ? p : p.substr(s + 1);
}

// The running AppImage, from $APPIMAGE (set by the AppImage runtime), resolved so links to it keep working.
std::string lx_appimage_path() {
    const std::string ai = env_str("APPIMAGE");
    if (ai.empty() || ai[0] != '/') return {};
    char* rp = ::realpath(ai.c_str(), nullptr);
    if (!rp) return {};
    std::string out(rp);
    std::free(rp);
    struct stat st {};
    if (::stat(out.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return {};
    return out;
}

// The user's own environment (the AppImage's library and PATH changes undone), so the system's curl or wget
// runs with the system's own libraries.
std::vector<std::string> lx_host_env() {
    std::vector<std::string> out;
    for (const auto& kv : clean_host_env()) out.push_back(kv.first + "=" + kv.second);
    return out;
}

std::string lx_env_value(const std::vector<std::string>& env, std::string_view key) {
    for (const std::string& e : env) {
        if (e.size() > key.size() && e.compare(0, key.size(), key) == 0 && e[key.size()] == '=') {
            return e.substr(key.size() + 1);
        }
    }
    return {};
}

struct FetchTool {
    std::string exe;
    bool curl = false;
};

std::optional<FetchTool> lx_find_fetch_tool(const std::vector<std::string>& env) {
    std::string path = lx_env_value(env, "PATH");
    if (path.empty()) path = "/usr/local/bin:/usr/bin:/bin";
    for (const char* name : {"curl", "wget"}) {
        size_t i = 0;
        while (i <= path.size()) {
            const size_t c = path.find(':', i);
            const std::string dir = path.substr(i, c == std::string::npos ? std::string::npos : c - i);
            if (!dir.empty() && dir[0] == '/') {
                const std::string p = dir + "/" + name;
                struct stat st {};
                if (::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::access(p.c_str(), X_OK) == 0) {
                    return FetchTool{p, name[0] == 'c'};
                }
            }
            if (c == std::string::npos) break;
            i = c + 1;
        }
    }
    return std::nullopt;
}

// out_file empty = write to stdout. Outside test mode only https is allowed, redirects included.
std::vector<std::string> lx_fetch_argv(const FetchTool& t, const std::string& url, const std::string& out_file,
                                       bool api, bool test) {
    const std::string ua = std::string("gowc-launcher/") + kAppVersion;
    const std::string out = out_file.empty() ? std::string("-") : out_file;
    std::vector<std::string> a{t.exe};
    if (t.curl) {
        a.insert(a.end(), {"--fail", "--location", "--silent", "--show-error", "--retry", "2",
                           "--connect-timeout", "20", "--user-agent", ua});
        if (!test) a.insert(a.end(), {"--proto", "=https", "--proto-redir", "=https"});
        if (api) {
            a.insert(a.end(), {"--max-time", "60", "--header", "Accept: application/vnd.github+json"});
        } else {
            a.insert(a.end(), {"--speed-limit", "1024", "--speed-time", "60"});
        }
        a.insert(a.end(), {"--output", out, url});
    } else {
        a.insert(a.end(), {"--quiet", "--tries=3", "--timeout=30", "--user-agent=" + ua});
        if (!test) a.push_back("--https-only");
        if (api) a.push_back("--header=Accept: application/vnd.github+json");
        a.insert(a.end(), {"--output-document=" + out, url});
    }
    return a;
}

pid_t lx_spawn(const std::vector<std::string>& argv, const std::vector<std::string>& env, int out_fd, int err_fd) {
    std::vector<char*> av, ev;
    for (const std::string& s : argv) av.push_back(const_cast<char*>(s.c_str()));
    av.push_back(nullptr);
    for (const std::string& s : env) ev.push_back(const_cast<char*>(s.c_str()));
    ev.push_back(nullptr);
    const pid_t parent = ::getpid();
    const pid_t pid = ::fork();
    if (pid != 0) return pid;
    // Child: only async-signal-safe calls from here on. It dies with the launcher.
#ifdef __linux__
    ::prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
    if (::getppid() != parent) ::_exit(127);
    const int nul = ::open("/dev/null", O_RDWR);
    if (nul >= 0) ::dup2(nul, 0);
    ::dup2(out_fd >= 0 ? out_fd : nul, 1);
    ::dup2(err_fd >= 0 ? err_fd : nul, 2);
    ::execve(av[0], av.data(), ev.data());
    ::_exit(127);
}

// Runs argv and waits for it. Its stdout goes to *out (at most out_cap bytes, more stops it) or /dev/null, the
// first 4 KiB of its stderr to err. tick() runs about every 200 ms; false stops the child. Returns the exit
// code, -1 when it could not start, -2 when it was stopped.
int lx_run(const std::vector<std::string>& argv, const std::vector<std::string>& env, std::string* out,
           size_t out_cap, std::string& err, const std::function<bool()>& tick) {
    int ep[2] = {-1, -1}, op[2] = {-1, -1};
    if (::pipe2(ep, O_CLOEXEC) != 0) return -1;
    if (out && ::pipe2(op, O_CLOEXEC) != 0) {
        ::close(ep[0]);
        ::close(ep[1]);
        return -1;
    }
    const pid_t pid = lx_spawn(argv, env, out ? op[1] : -1, ep[1]);
    ::close(ep[1]);
    if (out) ::close(op[1]);
    if (pid < 0) {
        ::close(ep[0]);
        if (out) ::close(op[0]);
        return -1;
    }
    int ofd = out ? op[0] : -1;
    int efd = ep[0];
    bool stopped = false;
    auto stop = [&] {
        if (!stopped) ::kill(pid, SIGTERM);
        stopped = true;
    };
    while (ofd >= 0 || efd >= 0) {
        struct pollfd pf[2];
        nfds_t n = 0;
        if (ofd >= 0) pf[n++] = pollfd{ofd, POLLIN, 0};
        if (efd >= 0) pf[n++] = pollfd{efd, POLLIN, 0};
        const int r = ::poll(pf, n, 200);
        if (r < 0 && errno != EINTR) {
            stop();
            break;
        }
        for (nfds_t i = 0; r > 0 && i < n; ++i) {
            if (!(pf[i].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            const bool is_out = (pf[i].fd == ofd);
            char chunk[16384];
            const ssize_t k = ::read(pf[i].fd, chunk, sizeof(chunk));
            if (k < 0 && (errno == EINTR || errno == EAGAIN)) continue;
            if (k <= 0) {
                ::close(pf[i].fd);
                (is_out ? ofd : efd) = -1;
                continue;
            }
            if (is_out) {
                if (out->size() + size_t(k) > out_cap) {
                    stop();
                } else {
                    out->append(chunk, size_t(k));
                }
            } else if (err.size() < 4096) {
                err.append(chunk, std::min(size_t(k), size_t(4096) - err.size()));
            }
        }
        if (!stopped && tick && !tick()) stop();
    }
    if (ofd >= 0) ::close(ofd);
    if (efd >= 0) ::close(efd);
    int st = 0;
    while (::waitpid(pid, &st, 0) < 0 && errno == EINTR) {
    }
    if (stopped) return -2;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}

std::string lx_first_line(std::string s) {
    const size_t e = s.find('\n');
    if (e != std::string::npos) s.resize(e);
    s = std::string(trim_sv(s));
    if (s.size() > 160) s.resize(160);
    return s;
}

std::string lx_tool_error(const FetchTool& t, int rc, const std::string& err) {
    if (!err.empty()) return lx_first_line(err);
    if (rc == -1) return "could not start " + t.exe;
    if (rc == -2) return "timed out";
    return lx_base_of(t.exe) + " exit code " + std::to_string(rc);
}

void lx_install_job() {
    LinuxUpdate& s = lx();
    ReleaseInfo rel;
    std::string ai;
    bool test = false;
    {
        std::lock_guard<std::mutex> lk(s.mtx);
        rel = s.rel;
        ai = s.appimage;
        test = s.test_url;
    }
    const std::string part = ai + ".update-" + std::to_string(long(::getpid())) + ".part";
    auto fail = [&](const std::string& why) {
        ::unlink(part.c_str());
        lx_log("install failed: " + why);
        {
            std::lock_guard<std::mutex> lk(s.mtx);
            s.error = why;
        }
        s.stage.store(4, std::memory_order_release);
    };
    if (!rel.appimage || ai.empty()) return fail("no update is available");
    const ReleaseAsset asset = *rel.appimage;
    const std::vector<std::string> env = lx_host_env();
    const std::optional<FetchTool> tool = lx_find_fetch_tool(env);
    if (!tool) return fail("curl or wget is needed to download it");

    std::string want = asset.sha256;
    if (want.size() != 64 && rel.appimage_sha256) {
        std::string body, err;
        const uint64_t t0 = lx_now_ms();
        if (lx_run(lx_fetch_argv(*tool, rel.appimage_sha256->download_url, "", false, test), env, &body, 64u << 10,
                   err, [t0] { return lx_now_ms() - t0 < 90000u; }) == 0) {
            want = parse_sha256_text(body);
        }
    }
    if (want.size() != 64) return fail("the release has no checksum for the AppImage");

    lx_log("downloading " + asset.name);
    std::string err;
    const int rc = lx_run(lx_fetch_argv(*tool, asset.download_url, part, false, test), env, nullptr, 0, err,
                          [&s, &part] {
                              struct stat st {};
                              if (::stat(part.c_str(), &st) == 0) s.got.store(uint64_t(st.st_size));
                              return true;
                          });
    if (rc != 0) return fail("download failed: " + lx_tool_error(*tool, rc, err));
    s.stage.store(2, std::memory_order_release);

    const int fd = ::open(part.c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) return fail("the download is missing");
    struct stat st {};
    if (::fstat(fd, &st) != 0) {
        ::close(fd);
        return fail("the download is missing");
    }
    s.got.store(uint64_t(st.st_size));
    if (asset.size != 0 && uint64_t(st.st_size) != asset.size) {
        ::close(fd);
        return fail("the download has the wrong size");
    }
    Sha256 sha;
    std::string head;
    std::vector<char> chunk(size_t(1) << 20);
    for (;;) {
        const ssize_t k = ::read(fd, chunk.data(), chunk.size());
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) {
            ::close(fd);
            return fail("could not read the download");
        }
        if (k == 0) break;
        if (head.size() < 16) head.append(chunk.data(), std::min(size_t(k), size_t(16) - head.size()));
        sha.update(chunk.data(), size_t(k));
    }
    (void)::fsync(fd);
    ::close(fd);
    if (sha.hex() != want) return fail("the download is damaged (checksum mismatch)");
    if (!looks_like_appimage(head)) return fail("the download is not an AppImage");

    mode_t mode = 0755;
    struct stat old {};
    if (::stat(ai.c_str(), &old) == 0) mode = (old.st_mode & 0777) | S_IRWXU;
    if (::chmod(part.c_str(), mode) != 0) return fail("could not mark the download as a program");
    // Same folder, so this is one atomic step: the running copy stays mounted until it exits, and desktop
    // entries and Steam shortcuts that name this file start the new version.
    if (::rename(part.c_str(), ai.c_str()) != 0) {
        return fail("could not replace " + ai + ": " + std::strerror(errno));
    }
    const int dfd = ::open(lx_dir_of(ai).c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dfd >= 0) {
        (void)::fsync(dfd);
        ::close(dfd);
    }
    lx_log("installed v" + rel.version + " as " + ai);
    s.stage.store(3, std::memory_order_release);
}

// After a self-update in an unpacked run: the old version's files, which the AppImage runtime never deletes. Only a
// real directory of ours named appimage_extracted_<hex> that holds this launcher, and never the one in use now.
void lx_remove_previous_appdir() {
    const std::string prev = env_str("GOWC_PREVIOUS_APPDIR");
    if (prev.empty() || !is_appimage_extract_dir(prev)) return;
    struct stat st {};
    if (::lstat(prev.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != ::getuid()) return;
    char* rp = ::realpath(prev.c_str(), nullptr);
    if (!rp) return;
    const std::string real_prev(rp);
    std::free(rp);
    if (!is_appimage_extract_dir(real_prev)) return;
    const std::string cur = env_str("APPDIR");
    if (!cur.empty()) {
        if (char* rc = ::realpath(cur.c_str(), nullptr)) {
            const bool same = (real_prev == rc);
            std::free(rc);
            if (same) return;
        }
    }
    struct stat ls {};
    if (::lstat((real_prev + "/usr/bin/gowc-launcher").c_str(), &ls) != 0 || !S_ISREG(ls.st_mode)) return;
    std::error_code ec;
    const auto removed = fs::remove_all(real_prev, ec);
    if (ec) {
        lx_log("could not remove the previous version's unpacked files " + real_prev + ": " + ec.message());
    } else {
        lx_log("removed the previous version's unpacked files " + real_prev + " (" + std::to_string(removed) +
               " entries)");
    }
}

#endif  // !_WIN32

}  // namespace

std::string sha256_hex(std::string_view data) {
    Sha256 h;
    h.update(data.data(), data.size());
    return h.hex();
}

bool is_release_download_url(std::string_view url) {
    static constexpr std::string_view kPrefix = "https://github.com/Supermedo/gowc-pc/releases/download/";
    if (url.size() <= kPrefix.size() || url.compare(0, kPrefix.size(), kPrefix) != 0) return false;
    const std::string_view rest = url.substr(kPrefix.size());
    if (rest.find("..") != std::string_view::npos) return false;
    for (char c : rest) {
        if (c == '?' || c == '#' || c == '@' || c == '\\' || static_cast<unsigned char>(c) <= 0x20) return false;
    }
    return true;
}

bool looks_like_appimage(std::string_view head) {
    return head.size() >= 11 && head.compare(0, 4, "\x7f" "ELF") == 0 && head[8] == 'A' && head[9] == 'I' &&
           head[10] == '\x02';
}

std::string parse_sha256_text(std::string_view text) {
    const std::string_view t = trim_sv(text);
    size_t e = 0;
    while (e < t.size() && t[e] != ' ' && t[e] != '\t' && t[e] != '\r' && t[e] != '\n') ++e;
    if (e != 64) return {};
    std::string out = to_lower_ascii(t.substr(0, 64));
    for (char c : out) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return {};
    }
    return out;
}

bool is_appimage_extract_dir(std::string_view path) {
    static constexpr std::string_view kPrefix = "appimage_extracted_";
    if (path.size() < 2 || path.front() != '/' || path.back() == '/') return false;
    if (path.find("/../") != std::string_view::npos || path.find("/./") != std::string_view::npos) return false;
    const std::string_view name = path.substr(path.rfind('/') + 1);
    if (name.size() <= kPrefix.size() || name.compare(0, kPrefix.size(), kPrefix) != 0) return false;
    const std::string_view hash = name.substr(kPrefix.size());
    if (hash.size() < 8 || hash.size() > 64) return false;
    for (char c : hash) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

bool is_newer_version(std::string_view tag, std::string_view current) {
    std::vector<int> a = parse_version_numbers(tag);
    std::vector<int> b = parse_version_numbers(current);
    if (a.empty()) return false;
    const size_t n = std::max(a.size(), b.size());
    a.resize(n, 0);
    b.resize(n, 0);
    return a > b;
}

bool is_safe_zip_rel_path(std::string_view rel) {
    if (rel.empty() || rel.front() == '/' || rel.front() == '\\' || rel.find(':') != std::string_view::npos) {
        return false;
    }
    size_t s = 0;
    while (s <= rel.size()) {
        size_t e = rel.find_first_of("/\\", s);
        if (e == std::string_view::npos) e = rel.size();
        std::string_view part = rel.substr(s, e - s);
        if (part.empty() || part == "." || part == "..") return false;
        s = e + 1;
    }
    return true;
}

uint32_t crc32_ieee(const uint8_t* data, size_t len) {
    static const uint32_t* table = []() {
        static uint32_t t[256];
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            t[i] = c;
        }
        return t;
    }();
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

std::optional<ReleaseInfo> parse_github_release_json(std::string_view json_text, std::string_view current_version) {
    Json root;
    if (!JsonReader(json_text).read(root) || root.type != Json::Object) return std::nullopt;
    const std::string tag = root.text("tag_name");
    if (!is_newer_version(tag, current_version)) return std::nullopt;

    ReleaseInfo info;
    info.version = (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) ? tag.substr(1) : tag;
    info.page_url = root.text("html_url");

    const Json* assets = root.get("assets");
    if (!assets || assets->type != Json::Array) return std::nullopt;

    auto extract_asset = [](const Json& a) -> ReleaseAsset {
        ReleaseAsset ra;
        ra.name = a.text("name");
        ra.download_url = a.text("browser_download_url");
        const double sz = a.number("size");
        ra.size = (sz > 0.0) ? static_cast<uint64_t>(sz) : 0;
        const std::string digest = a.text("digest");
        if (istarts_with_ascii(digest, "sha256:")) {
            ra.sha256 = to_lower_ascii(digest.substr(7));
        }
        return ra;
    };

    for (const Json& a : assets->items) {
        const std::string name = a.text("name");
        if (info.game_zip.download_url.empty() &&
            istarts_with_ascii(name, "GOWC-PC") && ends_with_ci_ascii(name, ".zip")) {
            info.game_zip = extract_asset(a);
        } else if (!info.launcher_exe &&
                   istarts_with_ascii(name, "God_of_War_Collection_Launcher-") &&
                   ends_with_ci_ascii(name, "-win64.exe")) {
            info.launcher_exe = extract_asset(a);
        } else if (!info.appimage &&
                   istarts_with_ascii(name, "God_of_War_Collection-") &&
                   ends_with_ci_ascii(name, "-x86_64.AppImage")) {
            info.appimage = extract_asset(a);
        } else if (!info.appimage_sha256 &&
                   istarts_with_ascii(name, "God_of_War_Collection-") &&
                   ends_with_ci_ascii(name, "-x86_64.AppImage.sha256")) {
            info.appimage_sha256 = extract_asset(a);
        }
    }

    if (info.game_zip.download_url.empty()) return std::nullopt;
    return info;
}

bool unzip_release_archive(std::string_view z, std::vector<ZipFileEntry>& out_files, std::string& out_error) {
    out_files.clear();
    out_error = "the download is not a readable zip archive";
    if (z.size() < 22) return false;

    size_t eocd = std::string_view::npos;
    for (size_t i = z.size() - 22;; --i) {
        if (le32(z, i) == 0x06054b50u) {
            eocd = i;
            break;
        }
        if (i == 0 || z.size() - i > 0x10000u + 22u) break;
    }
    if (eocd == std::string_view::npos) return false;

    const uint32_t count = le16(z, eocd + 10);
    const uint32_t cd_size = le32(z, eocd + 12);
    const uint32_t cd_off = le32(z, eocd + 16);
    if (static_cast<uint64_t>(cd_off) + cd_size > eocd) return false;

    size_t p = cd_off;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 46 > z.size() || le32(z, p) != 0x02014b50u) return false;
        const uint32_t flags = le16(z, p + 8);
        const uint32_t method = le16(z, p + 10);
        const uint32_t crc = le32(z, p + 16);
        const uint32_t csize = le32(z, p + 20);
        const uint32_t usize = le32(z, p + 24);
        const uint32_t nlen = le16(z, p + 28);
        const uint32_t xlen = le16(z, p + 30);
        const uint32_t clen = le16(z, p + 32);
        const uint32_t loff = le32(z, p + 42);
        if (p + 46 + nlen > z.size()) return false;
        std::string name(z.substr(p + 46, nlen));
        p += 46u + nlen + xlen + clen;

        if (flags & 1u) return false;  // encrypted
        if (name.empty() || name.back() == '/') continue;

        const size_t slash = name.find('/');
        std::string rel = (slash == std::string::npos) ? name : name.substr(slash + 1);
        if (!is_safe_zip_rel_path(rel)) return false;
        if (is_protected_user_rel(rel)) continue;

        if (static_cast<uint64_t>(loff) + 30 > z.size() || le32(z, loff) != 0x04034b50u) return false;
        const uint64_t data_off = static_cast<uint64_t>(loff) + 30 + le16(z, loff + 26) + le16(z, loff + 28);
        if (data_off + csize > z.size()) return false;

        ZipFileEntry entry;
        entry.rel_path = std::move(rel);
        if (method == 0) {
            if (csize != usize) return false;
            entry.data.assign(z.data() + data_off, csize);
        } else if (method == 8) {
            if (csize > static_cast<uint32_t>(INT_MAX) || usize > static_cast<uint32_t>(INT_MAX)) return false;
            entry.data.resize(usize);
            int got = stbi_zlib_decode_noheader_buffer(
                entry.data.data(), static_cast<int>(usize),
                z.data() + data_off, static_cast<int>(csize));
            if (got != static_cast<int>(usize)) return false;
        } else {
            return false;
        }

        if (crc32_ieee(reinterpret_cast<const uint8_t*>(entry.data.data()), entry.data.size()) != crc) {
            out_error = "archive entry failed CRC32 verification (" + entry.rel_path + ")";
            return false;
        }
        out_files.push_back(std::move(entry));
    }

    out_error.clear();
    return !out_files.empty();
}

void clean_old(const fs::path& game_dir) {
#ifdef _WIN32
    fs::path self_dir = get_executable_path().parent_path();
    std::vector<fs::path> dirs = {game_dir, game_dir / L"licenses"};
    if (self_dir != game_dir) dirs.push_back(self_dir);
    for (const fs::path& d : dirs) {
        std::error_code ec;
        for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
            const fs::path p = it->path();
            const std::wstring ext = p.extension().wstring();
            if (_wcsicmp(ext.c_str(), L".old") != 0 && _wcsicmp(ext.c_str(), L".new") != 0) continue;
            fs::path base = p;
            base.replace_extension();
            std::error_code e2;
            if (fs::is_regular_file(base, e2)) {
                DeleteFileW(p.c_str());
            }
        }
    }
#else
    (void)game_dir;
    lx_remove_previous_appdir();
    const std::string ai = lx_appimage_path();
    if (ai.empty()) return;
    const std::string prefix = lx_base_of(ai) + ".update-";
    std::error_code ec;
    for (fs::directory_iterator it(lx_dir_of(ai), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (name.size() <= prefix.size() + 5 || name.compare(0, prefix.size(), prefix) != 0 ||
            name.compare(name.size() - 5, 5, ".part") != 0) {
            continue;
        }
        const std::string pid_text = name.substr(prefix.size(), name.size() - prefix.size() - 5);
        char* endp = nullptr;
        const long pid = std::strtol(pid_text.c_str(), &endp, 10);
        if (pid <= 0 || !endp || *endp != '\0') continue;
        if (pid != long(::getpid()) && (::kill(pid_t(pid), 0) == 0 || errno == EPERM)) continue;  // still downloading
        ::unlink(it->path().c_str());
    }
#endif
}

void start_check(const fs::path& game_dir) {
#ifdef _WIN32
    std::call_once(g_started, [game_dir] {
        std::thread([game_dir] {
            clean_old(game_dir);
            if (!updates_disabled(game_dir)) {
                std::wstring url = get_win_env(L"GOWC_UPDATE_URL");
                if (url.empty()) url = kLatestUrl;
                std::string body;
                std::wstring err;
                if (http_get(url, L"Accept: application/vnd.github+json\r\n", body, {}, err)) {
                    if (auto rel = parse_github_release_json(body, kAppVersion)) {
                        {
                            std::lock_guard<std::mutex> lk(g_release_mtx);
                            g_release = std::move(*rel);
                        }
                        g_state.store(1, std::memory_order_release);
                    } else {
                        g_state.store(2, std::memory_order_release);
                    }
                } else {
                    g_state.store(2, std::memory_order_release);
                }
            } else {
                g_state.store(2, std::memory_order_release);
            }
            for (int i = 0; i < 4; ++i) {
                Sleep(1000);
                clean_old(game_dir);
            }
        }).detach();
    });
#else
    std::call_once(g_lx_started, [game_dir] {
        std::thread([game_dir] {
            LinuxUpdate& s = lx();
            auto none = [&s](const std::string& why) {
                lx_log(why);
                s.state.store(2, std::memory_order_release);
            };
            clean_old(game_dir);
            if (lx_updates_disabled(game_dir)) return none("off (GOWC_NO_UPDATE or appimage_updates=off in gowc.ini)");
            const std::string ai = lx_appimage_path();
            if (ai.empty()) return none("not running from an AppImage, so no self-update");
            const std::string dir = lx_dir_of(ai);
            if (::access(dir.c_str(), W_OK) != 0) return none("can't write to " + dir + ", so no self-update");
            const std::vector<std::string> env = lx_host_env();
            const std::optional<FetchTool> tool = lx_find_fetch_tool(env);
            if (!tool) return none("no curl or wget found, so no update check");
            std::string url = env_str("GOWC_UPDATE_URL");
            const bool test = !url.empty();
            if (!test) url = kLatestUrlLinux;
            std::string body, err;
            const uint64_t t0 = lx_now_ms();
            const int rc = lx_run(lx_fetch_argv(*tool, url, "", true, test), env, &body, size_t(4) << 20, err,
                                  [t0] { return lx_now_ms() - t0 < 90000u; });
            if (rc != 0) return none("check failed: " + lx_tool_error(*tool, rc, err));
            std::optional<ReleaseInfo> rel = parse_github_release_json(body, kAppVersion);
            if (!rel) return none(std::string("up to date (this is ") + kAppVersion + ")");
            if (!rel->appimage) return none("v" + rel->version + " has no AppImage yet");
            if (!test) {
                if (!is_release_download_url(rel->appimage->download_url)) {
                    return none("v" + rel->version + ": unexpected download link, ignored");
                }
                if (rel->appimage_sha256 && !is_release_download_url(rel->appimage_sha256->download_url)) {
                    rel->appimage_sha256.reset();
                }
            }
            if (rel->appimage->sha256.size() != 64 && !rel->appimage_sha256) {
                return none("v" + rel->version + ": the AppImage has no checksum");
            }
            lx_log("v" + rel->version + " is available (this is " + kAppVersion + ")");
            {
                std::lock_guard<std::mutex> lk(s.mtx);
                s.rel = std::move(*rel);
                s.appimage = ai;
                s.test_url = test;
            }
            s.state.store(1, std::memory_order_release);
        }).detach();
    });
#endif
}

std::string newer_version() {
#ifdef _WIN32
    if (g_state.load(std::memory_order_acquire) != 1) return {};
    std::lock_guard<std::mutex> lk(g_release_mtx);
    return g_release.version;
#else
    LinuxUpdate& s = lx();
    if (s.state.load(std::memory_order_acquire) != 1) return {};
    std::lock_guard<std::mutex> lk(s.mtx);
    return s.rel.version;
#endif
}

bool install(const fs::path& game_dir, void* owner_hwnd, std::string* out_status) {
#ifdef _WIN32
    if (g_state.load(std::memory_order_acquire) != 1) return false;
    UpdateJob job;
    {
        std::lock_guard<std::mutex> lk(g_release_mtx);
        job.rel = g_release;
    }
    job.game_dir = game_dir;
    job.self_exe = get_executable_path();
    job.total_bytes = job.rel.game_zip.size + (job.rel.launcher_exe ? job.rel.launcher_exe->size : 0);

    HWND owner = static_cast<HWND>(owner_hwnd);
    std::thread worker(run_update_job, &job);

    const std::wstring title = L"Updating to version " + widen(job.rel.version);
    if (TaskDialogIndirectFn td = load_task_dialog()) {
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof(tc);
        tc.hwndParent = owner;
        tc.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION |
                     (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        tc.pszWindowTitle = kDialogTitle;
        tc.pszMainInstruction = title.c_str();
        tc.pszContent = L"Downloading: 0.0 of 0.0 MB              ";
        tc.pszFooter = L"Your saves, settings, and game copy stay untouched.";
        tc.pszFooterIcon = TD_INFORMATION_ICON;
        tc.pfCallback = progress_cb;
        tc.lpCallbackData = LONG_PTR(&job);
        td(&tc, nullptr, nullptr, nullptr);
    }
    worker.join();

    if (job.stage.load(std::memory_order_acquire) == 3) {
        const fs::path exe = job.self_exe;
        std::wstring cmd = L"\"" + exe.wstring() + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            ExitProcess(0);
        }
        MessageBoxW(owner, L"The update is installed. Restart the launcher to use the new version.",
                    kDialogTitle, MB_ICONINFORMATION);
        ExitProcess(0);
    }

    if (out_status) *out_status = narrow(job.err);
    if (job.err != L"cancelled") {
        show_update_failure(owner, job);
    }
    return false;
#else
    (void)game_dir;
    (void)owner_hwnd;
    if (out_status) *out_status = "use begin_install() on Linux";
    return false;
#endif
}

bool begin_install(std::string* out_error) {
#ifdef _WIN32
    if (out_error) *out_error = "not used on Windows";
    return false;
#else
    LinuxUpdate& s = lx();
    if (s.state.load(std::memory_order_acquire) != 1) {
        if (out_error) *out_error = "no update is available";
        return false;
    }
    int st = s.stage.load(std::memory_order_acquire);
    if (st == 1 || st == 2 || st == 3) return true;  // already downloading, or installed
    if (!s.stage.compare_exchange_strong(st, 1)) return true;
    {
        std::lock_guard<std::mutex> lk(s.mtx);
        s.error.clear();
        s.total.store(s.rel.appimage ? s.rel.appimage->size : 0);
    }
    s.got.store(0);
    std::thread(lx_install_job).detach();
    return true;
#endif
}

InstallProgress install_progress() {
    InstallProgress p;
#ifndef _WIN32
    LinuxUpdate& s = lx();
    p.stage = s.stage.load(std::memory_order_acquire);
    p.got = s.got.load();
    p.total = s.total.load();
    if (p.stage == 4) {
        std::lock_guard<std::mutex> lk(s.mtx);
        p.error = s.error;
    }
#endif
    return p;
}

bool restart_pending() {
#ifdef _WIN32
    return false;
#else
    return lx().stage.load(std::memory_order_acquire) == 3;
#endif
}

void exec_restart(int argc, char** argv) {
#ifdef _WIN32
    (void)argc;
    (void)argv;
#else
    if (!restart_pending()) return;
    std::string ai;
    {
        std::lock_guard<std::mutex> lk(lx().mtx);
        ai = lx().appimage;
    }
    if (ai.empty()) return;
    const std::string owd = env_str("OWD");
    if (!owd.empty() && ::chdir(owd.c_str()) != 0) {
        // keep the current folder
    }
    std::vector<std::string> args{ai};
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    std::vector<std::string> env = lx_host_env();
    env.erase(std::remove_if(env.begin(), env.end(),
                             [](const std::string& e) { return e.rfind("GOWC_PREVIOUS_APPDIR=", 0) == 0; }),
              env.end());
    const std::string appdir = env_str("APPDIR");
    if (is_appimage_extract_dir(appdir)) env.push_back("GOWC_PREVIOUS_APPDIR=" + appdir);  // the new one removes it
    std::vector<char*> av, ev;
    for (const std::string& a : args) av.push_back(const_cast<char*>(a.c_str()));
    av.push_back(nullptr);
    for (const std::string& e : env) ev.push_back(const_cast<char*>(e.c_str()));
    ev.push_back(nullptr);
    // Hand nothing of this run to the new one (this also lets the old AppImage's mount go away).
    if (DIR* d = ::opendir("/proc/self/fd")) {
        const int skip = ::dirfd(d);
        while (struct dirent* de = ::readdir(d)) {
            char* endp = nullptr;
            const long fd = std::strtol(de->d_name, &endp, 10);
            if (!endp || *endp != '\0' || fd < 3 || fd == skip) continue;
            const int fl = ::fcntl(int(fd), F_GETFD);
            if (fl >= 0) (void)::fcntl(int(fd), F_SETFD, fl | FD_CLOEXEC);
        }
        ::closedir(d);
    }
    lx_log("starting the new version");
    std::fflush(stderr);
    std::fflush(stdout);
    ::execve(ai.c_str(), av.data(), ev.data());
    lx_log(std::string("could not start the new AppImage: ") + std::strerror(errno));
#endif
}

}  // namespace gowc::updater
