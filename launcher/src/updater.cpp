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

}  // namespace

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
    (void)game_dir;
#endif
}

std::string newer_version() {
#ifdef _WIN32
    if (g_state.load(std::memory_order_acquire) != 1) return {};
    std::lock_guard<std::mutex> lk(g_release_mtx);
    return g_release.version;
#else
    return {};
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
    (void)out_status;
    return false;
#endif
}

}  // namespace gowc::updater
