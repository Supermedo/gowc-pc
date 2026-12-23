// SuperMedo God of War Collection PC - PC feature: the launcher's updater (see updater.h).
#include "gamesel/updater.h"

#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gowc/arena.h"
#include "platform/data_dir.h"

#ifndef GOWC_VERSION
#define GOWC_VERSION "0.0.0"
#endif
#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

namespace fs = std::filesystem;

namespace gowc::updater {
namespace {

constexpr const wchar_t* kTitle = L"God of War Collection PC";
constexpr const wchar_t* kLatest = L"https://api.github.com/repos/Supermedo/gowc-pc/releases/latest";
constexpr const wchar_t* kReleasePage = L"https://github.com/Supermedo/gowc-pc/releases/latest";

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

std::wstring env(const wchar_t* name) {
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(name, buf, 2048);
    return n && n < 2048 ? std::wstring(buf, n) : std::wstring();
}

fs::path exe_path() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(buf);
}

// ---- a small JSON reader (GitHub's release description)

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    double num = 0;
    bool flag = false;
    std::string str;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;

    const Json* get(const char* key) const {
        for (const auto& f : fields)
            if (f.first == key) return &f.second;
        return nullptr;
    }
    std::string text(const char* key) const {
        const Json* v = get(key);
        return v && v->type == String ? v->str : std::string();
    }
    double number(const char* key) const {
        const Json* v = get(key);
        return v && v->type == Number ? v->num : -1;
    }
};

class JsonReader {
public:
    explicit JsonReader(const std::string& s) : p_(s.c_str()), end_(s.c_str() + s.size()) {}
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
        if (size_t(end_ - p_) < n || std::memcmp(p_, w, n) != 0) return false;
        p_ += n;
        return true;
    }
    bool hex4(unsigned& v) {
        if (end_ - p_ < 4) return false;
        v = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = *p_++;
            v <<= 4;
            if (c >= '0' && c <= '9') v |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') v |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= unsigned(c - 'A' + 10);
            else return false;
        }
        return true;
    }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) {
            s += char(c);
        } else if (c < 0x800) {
            s += char(0xc0 | c >> 6);
            s += char(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            s += char(0xe0 | c >> 12);
            s += char(0x80 | (c >> 6 & 0x3f));
            s += char(0x80 | (c & 0x3f));
        } else {
            s += char(0xf0 | c >> 18);
            s += char(0x80 | (c >> 12 & 0x3f));
            s += char(0x80 | (c >> 6 & 0x3f));
            s += char(0x80 | (c & 0x3f));
        }
    }
    bool string(std::string& s) {
        ++p_;   // the opening quote
        while (p_ < end_ && *p_ != '"') {
            const char c = *p_++;
            if (c != '\\') {
                s += c;
                continue;
            }
            if (p_ >= end_) return false;
            switch (*p_++) {
            case '"': s += '"'; break;
            case '\\': s += '\\'; break;
            case '/': s += '/'; break;
            case 'b': s += '\b'; break;
            case 'f': s += '\f'; break;
            case 'n': s += '\n'; break;
            case 'r': s += '\r'; break;
            case 't': s += '\t'; break;
            case 'u': {
                unsigned c1;
                if (!hex4(c1)) return false;
                if (c1 >= 0xd800 && c1 < 0xdc00 && end_ - p_ >= 6 && p_[0] == '\\' && p_[1] == 'u') {
                    p_ += 2;
                    unsigned c2;
                    if (!hex4(c2)) return false;
                    if (c2 >= 0xdc00 && c2 < 0xe000) c1 = 0x10000 + ((c1 - 0xd800) << 10) + (c2 - 0xdc00);
                }
                utf8(s, c1);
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
            const bool obj = *p_ == '{';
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
            char* stop = nullptr;
            v.num = std::strtod(p_, &stop);   // (the text is a std::string: there is a 0 after it)
            if (stop == p_) return false;
            v.type = Json::Number;
            p_ = stop;
            return true;
        }
        }
    }
};

// ---- versions: "v0.1.10" -> 0, 1, 10 (anything after the numbers, like "-beta", is ignored)

std::vector<int> numbers(const std::string& v) {
    std::vector<int> out;
    int cur = -1;
    for (const char c : v) {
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

bool is_newer(const std::string& tag, const std::string& mine) {
    std::vector<int> a = numbers(tag), b = numbers(mine);
    if (a.empty()) return false;
    const size_t n = std::max(a.size(), b.size());
    a.resize(n, 0);
    b.resize(n, 0);
    return a > b;
}

// ---- HTTP(S) through WinHTTP (the system's proxy settings and certificates)

struct Handle {
    HINTERNET h = nullptr;
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
};

// GETs `url` into `out`; `progress(bytes so far)` returning false stops it. `err`: why it failed, for the player
bool http_get(const std::wstring& url, const wchar_t* headers, std::string& out,
              const std::function<bool(uint64_t)>& progress, std::wstring& err) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof uc;
    wchar_t host[256], path[2048], extra[2048];
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) {
        err = L"the address " + url + L" is not valid";
        return false;
    }
    const std::wstring object = std::wstring(path, uc.dwUrlPathLength) + std::wstring(extra, uc.dwExtraInfoLength);
    const std::wstring agent = L"gowc-pc-launcher/" + widen(GOWC_VERSION);
    Handle session, connect, request;
    session.h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.h)   // (before Windows 8.1)
        session.h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.h) {
        err = L"WinHTTP did not start (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) {
        tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;   // (no TLS 1.3 before Windows 11)
        WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
    }
    WinHttpSetTimeouts(session.h, 15000, 15000, 30000, 60000);
    connect.h = WinHttpConnect(session.h, std::wstring(host, uc.dwHostNameLength).c_str(), uc.nPort, 0);
    if (connect.h)
        request.h = WinHttpOpenRequest(connect.h, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request.h) {
        err = L"could not open the connection (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    if (!WinHttpSendRequest(request.h, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS, headers ? DWORD(-1L) : 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr)) {
        err = L"no connection to " + std::wstring(host, uc.dwHostNameLength) + L" (error " +
              std::to_wstring(GetLastError()) + L")";
        return false;
    }
    DWORD code = 0, len = sizeof code;
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &code, &len, WINHTTP_NO_HEADER_INDEX);
    if (code != 200) {
        err = L"the server answered " + std::to_wstring(code);
        return false;
    }
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(request.h, &avail)) {
            err = L"the download broke off (error " + std::to_wstring(GetLastError()) + L")";
            return false;
        }
        if (avail == 0) break;
        const size_t at = out.size();
        out.resize(at + avail);
        DWORD got = 0;
        if (!WinHttpReadData(request.h, out.data() + at, avail, &got)) {
            err = L"the download broke off (error " + std::to_wstring(GetLastError()) + L")";
            return false;
        }
        out.resize(at + got);
        if (out.size() > (uint64_t(1) << 30)) {
            err = L"the download is far bigger than expected";
            return false;
        }
        if (progress && !progress(out.size())) {
            err = L"cancelled";
            return false;
        }
    }
    return true;
}

std::string sha256_hex(const std::string& data) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return hex;
    unsigned char digest[32];
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        if (BCryptHashData(h, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), ULONG(data.size()), 0) == 0 &&
            BCryptFinishHash(h, digest, sizeof digest, 0) == 0) {
            char t[3];
            for (const unsigned char b : digest) {
                std::snprintf(t, sizeof t, "%02x", b);
                hex += t;
            }
        }
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex;
}

// ---- the release zip: every file of it in memory, its top folder (GOWC-PC/) taken off the names

struct File {
    std::string rel;    // '/'-separated, inside the game folder
    std::string data;
};

uint32_t le16(const std::string& z, size_t o) { return uint8_t(z[o]) | uint32_t(uint8_t(z[o + 1])) << 8; }
uint32_t le32(const std::string& z, size_t o) { return le16(z, o) | le16(z, o + 2) << 16; }

bool safe_name(const std::string& rel) {
    if (rel.empty() || rel[0] == '/' || rel[0] == '\\' || rel.find(':') != std::string::npos) return false;
    size_t s = 0;
    while (s <= rel.size()) {
        size_t e = rel.find_first_of("/\\", s);
        if (e == std::string::npos) e = rel.size();
        const std::string part = rel.substr(s, e - s);
        if (part.empty() || part == "." || part == "..") return false;
        s = e + 1;
    }
    return true;
}

bool unzip(const std::string& z, std::vector<File>& out, std::wstring& err) {
    err = L"the download is not a readable zip";
    if (z.size() < 22) return false;
    size_t eocd = std::string::npos;   // the end record: in the last 64 KB (its comment can be that long)
    for (size_t i = z.size() - 22;; --i) {
        if (le32(z, i) == 0x06054b50) {
            eocd = i;
            break;
        }
        if (i == 0 || z.size() - i > 0x10000 + 22) break;
    }
    if (eocd == std::string::npos) return false;
    const uint32_t count = le16(z, eocd + 10), cd_size = le32(z, eocd + 12), cd_off = le32(z, eocd + 16);
    if (uint64_t(cd_off) + cd_size > eocd) return false;
    size_t p = cd_off;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 46 > z.size() || le32(z, p) != 0x02014b50) return false;
        const uint32_t flags = le16(z, p + 8), method = le16(z, p + 10), crc = le32(z, p + 16),
                       csize = le32(z, p + 20), usize = le32(z, p + 24), nlen = le16(z, p + 28),
                       xlen = le16(z, p + 30), clen = le16(z, p + 32), loff = le32(z, p + 42);
        if (p + 46 + nlen > z.size()) return false;
        const std::string name = z.substr(p + 46, nlen);
        p += 46 + size_t(nlen) + xlen + clen;
        if (flags & 1) return false;                        // encrypted
        if (name.empty() || name.back() == '/') continue;   // a folder
        const size_t slash = name.find('/');
        const std::string rel = slash == std::string::npos ? name : name.substr(slash + 1);
        if (!safe_name(rel)) return false;
        if (uint64_t(loff) + 30 > z.size() || le32(z, loff) != 0x04034b50) return false;
        const uint64_t data = uint64_t(loff) + 30 + le16(z, loff + 26) + le16(z, loff + 28);
        if (data + csize > z.size()) return false;
        File f;
        f.rel = rel;
        if (method == 0) {
            if (csize != usize) return false;
            f.data = z.substr(size_t(data), csize);
        } else if (method == 8) {
            f.data.resize(usize);
            z_stream s{};
            if (inflateInit2(&s, -MAX_WBITS) != Z_OK) return false;
            s.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(z.data() + data));
            s.avail_in = csize;
            s.next_out = reinterpret_cast<Bytef*>(f.data.data());
            s.avail_out = usize;
            const int rc = inflate(&s, Z_FINISH);
            const uLong total = s.total_out;
            inflateEnd(&s);
            if (rc != Z_STREAM_END || total != usize) return false;
        } else {
            return false;
        }
        if (crc32(0, reinterpret_cast<const Bytef*>(f.data.data()), uInt(f.data.size())) != crc) {
            err = L"the download is damaged (" + widen(rel) + L" fails its check)";
            return false;
        }
        out.push_back(std::move(f));
    }
    err.clear();
    return !out.empty();
}

// ---- putting the files in: every one written as <name>.new first; then each old one renamed to <name>.old and the
// new one put in its place; any failure puts the old files back

bool write_all(const fs::path& p, const std::string& data) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(h, data.data(), DWORD(data.size()), &put, nullptr) && put == data.size();
    CloseHandle(h);
    return ok;
}

fs::path with(const fs::path& p, const wchar_t* ext) {
    fs::path q = p;
    q += ext;
    return q;
}

bool put_files(const std::vector<File>& files, std::wstring& err) {
    const fs::path dir = exe_path().parent_path();
    std::vector<fs::path> targets;
    for (const File& f : files) {
        const fs::path t = (dir / fs::path(widen(f.rel))).lexically_normal();
        std::error_code ec;
        fs::create_directories(t.parent_path(), ec);
        if (!write_all(with(t, L".new"), f.data)) {
            err = L"could not write " + with(t, L".new").wstring() + L" (error " + std::to_wstring(GetLastError()) +
                  L"). Is the game folder somewhere you can write to?";
            for (const fs::path& w : targets) DeleteFileW(with(w, L".new").c_str());
            DeleteFileW(with(t, L".new").c_str());
            return false;
        }
        targets.push_back(t);
    }
    std::vector<std::pair<fs::path, bool>> done;   // put in; whether an old file was moved aside
    auto undo = [&] {
        for (auto it = done.rbegin(); it != done.rend(); ++it) {
            if (it->second) MoveFileExW(with(it->first, L".old").c_str(), it->first.c_str(), MOVEFILE_REPLACE_EXISTING);
            else DeleteFileW(it->first.c_str());
        }
        for (const fs::path& t : targets) DeleteFileW(with(t, L".new").c_str());
    };
    for (const fs::path& t : targets) {
        const bool had = GetFileAttributesW(t.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (had && !MoveFileExW(t.c_str(), with(t, L".old").c_str(), MOVEFILE_REPLACE_EXISTING)) {
            err = L"could not move " + t.wstring() + L" aside (error " + std::to_wstring(GetLastError()) +
                  L"). Is the game still running?";
            undo();
            return false;
        }
        if (!MoveFileExW(with(t, L".new").c_str(), t.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            err = L"could not put " + t.wstring() + L" in place (error " + std::to_wstring(GetLastError()) + L")";
            if (had) MoveFileExW(with(t, L".old").c_str(), t.c_str(), MOVEFILE_REPLACE_EXISTING);
            undo();
            return false;
        }
        done.push_back({t, had});
    }
    return true;
}

// ---- the check

struct Release {
    std::string version;        // the tag without its "v"
    std::wstring zip_url, page_url;
    uint64_t zip_size = 0;
    std::string sha256;         // lower-case hex; empty when GitHub gave no digest
};

std::atomic<int> g_state{0};    // 0 looking (or not started), 1 a newer release, 2 none (or off, or failed)
Release g_release;              // written before g_state becomes 1
std::once_flag g_started;

bool turned_off() {
    if (!env(L"GOWC_NO_UPDATE").empty()) return true;
    if (data_dir::under_launcher()) return true;   // RecompLauncher installs every release itself
    FILE* f = _wfopen((exe_path().parent_path() / L"gowc.ini").c_str(), L"rb");
    if (f) {
        char line[512];
        bool off = false;
        while (std::fgets(line, sizeof line, f)) {
            std::string l(line);
            l.erase(std::remove_if(l.begin(), l.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }),
                    l.end());
            if (_stricmp(l.c_str(), "updates=off") == 0) off = true;
        }
        std::fclose(f);
        if (off) return true;
    }
#ifdef GOWC_DEV_BUILD
    if (env(L"GOWC_UPDATE_URL").empty()) return true;   // development builds look only when told where
#endif
    return false;
}

void check() {
    if (turned_off()) {
        gowc::log("[update] the update check is off\n");
        g_state = 2;
        return;
    }
    std::wstring url = env(L"GOWC_UPDATE_URL");
    if (url.empty()) url = kLatest;
    std::string body;
    std::wstring err;
    if (!http_get(url, L"Accept: application/vnd.github+json\r\n", body, {}, err)) {
        gowc::log("[update] could not ask %ls: %ls\n", url.c_str(), err.c_str());
        g_state = 2;
        return;
    }
    Json j;
    if (!JsonReader(body).read(j) || j.type != Json::Object) {
        gowc::log("[update] the release description from %ls could not be read\n", url.c_str());
        g_state = 2;
        return;
    }
    const std::string tag = j.text("tag_name");
    if (!is_newer(tag, GOWC_VERSION)) {
        gowc::log("[update] up to date (this is %s, the latest is %s)\n", GOWC_VERSION, tag.c_str());
        g_state = 2;
        return;
    }
    Release r;
    r.version = !tag.empty() && (tag[0] == 'v' || tag[0] == 'V') ? tag.substr(1) : tag;
    r.page_url = widen(j.text("html_url"));
    if (const Json* assets = j.get("assets"); assets && assets->type == Json::Array) {
        for (const Json& a : assets->items) {
            const std::string name = a.text("name");
            if (name.size() > 4 && _strnicmp(name.c_str(), "GOWC-PC", 7) == 0 &&
                _stricmp(name.c_str() + name.size() - 4, ".zip") == 0) {
                r.zip_url = widen(a.text("browser_download_url"));
                const double size = a.number("size");
                r.zip_size = size > 0 ? uint64_t(size) : 0;
                const std::string digest = a.text("digest");
                if (_strnicmp(digest.c_str(), "sha256:", 7) == 0) {
                    r.sha256 = digest.substr(7);
                    for (char& c : r.sha256) c = char(std::tolower(uint8_t(c)));
                }
                break;
            }
        }
    }
    if (r.zip_url.empty()) {
        gowc::log("[update] %s is out but has no GOWC-PC zip\n", tag.c_str());
        g_state = 2;
        return;
    }
    gowc::log("[update] %s is out (this is %s)\n", tag.c_str(), GOWC_VERSION);
    g_release = r;
    g_state = 1;
}

// ---- the install, over a progress window

struct Job {
    Release rel;
    std::atomic<uint64_t> got{0};
    std::atomic<int> stage{0};   // 0 downloading, 1 checking, 2 installing, 3 done, 4 failed (err says why)
    std::atomic<bool> cancel{false};
    bool closing = false;
    std::wstring err;
};

void run(Job* j) {
    std::string zip;
    std::wstring err;
    bool ok = http_get(j->rel.zip_url, nullptr, zip, [j](uint64_t n) {
        j->got = n;
        return !j->cancel;
    }, err);
    if (ok && j->rel.zip_size && zip.size() != j->rel.zip_size) {
        ok = false;
        err = L"the download is incomplete";
    }
    if (ok) {
        j->stage = 1;
        if (!j->rel.sha256.empty() && sha256_hex(zip) != j->rel.sha256) {
            ok = false;
            err = L"the download is damaged (its SHA-256 doesn't match the one GitHub gives)";
        }
    }
    std::vector<File> files;
    if (ok) ok = unzip(zip, files, err);
    if (ok && std::none_of(files.begin(), files.end(), [](const File& f) { return _stricmp(f.rel.c_str(), "gamesel.exe") == 0; })) {
        ok = false;
        err = L"the download doesn't hold the launcher";
    }
    if (ok && j->cancel) {
        ok = false;
        err = L"cancelled";
    }
    if (ok) {
        j->stage = 2;
        ok = put_files(files, err);
    }
    j->err = err;
    j->stage = ok ? 3 : 4;
}

HRESULT CALLBACK progress_cb(HWND h, UINT msg, WPARAM, LPARAM, LONG_PTR ref) {
    Job* j = reinterpret_cast<Job*>(ref);
    switch (msg) {
    case TDN_CREATED:
        SendMessageW(h, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 1000));
        break;
    case TDN_TIMER: {
        const int st = j->stage;
        if (st >= 3) {
            j->closing = true;
            SendMessageW(h, TDM_CLICK_BUTTON, IDCANCEL, 0);
            break;
        }
        wchar_t text[160];
        if (st == 0 && j->cancel) {
            std::swprintf(text, 160, L"Cancelling...");
        } else if (st == 0) {
            const double got = double(j->got) / 1048576.0, total = double(j->rel.zip_size) / 1048576.0;
            if (j->rel.zip_size) {
                SendMessageW(h, TDM_SET_PROGRESS_BAR_POS, WPARAM(std::min<uint64_t>(1000, j->got * 1000 / j->rel.zip_size)), 0);
                std::swprintf(text, 160, L"Downloading: %.1f of %.1f MB", got, total);
            } else {
                std::swprintf(text, 160, L"Downloading: %.1f MB", got);
            }
        } else {
            SendMessageW(h, TDM_SET_PROGRESS_BAR_POS, 1000, 0);
            std::swprintf(text, 160, st == 1 ? L"Checking the download..." : L"Installing...");
        }
        SendMessageW(h, TDM_UPDATE_ELEMENT_TEXT, TDE_CONTENT, LPARAM(text));
        break;
    }
    case TDN_BUTTON_CLICKED:
        if (j->closing) return S_OK;
        if (j->stage < 2) j->cancel = true;
        return S_FALSE;   // open until the job stops (a cancelled download stops at once)
    }
    return S_OK;
}

using TaskDialogIndirectFn = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);

TaskDialogIndirectFn task_dialog() {   // comctl32 6 (res/gowc.manifest)
    static HMODULE m = LoadLibraryW(L"comctl32.dll");
    return m ? reinterpret_cast<TaskDialogIndirectFn>(reinterpret_cast<void*>(GetProcAddress(m, "TaskDialogIndirect")))
             : nullptr;
}

void show_failure(HWND owner, const Job& j) {
    const std::wstring page = j.rel.page_url.empty() ? std::wstring(kReleasePage) : j.rel.page_url;
    const std::wstring text = L"The update to version " + widen(j.rel.version) + L" stopped: " + j.err +
                              L".\n\nThe game is as it was. You can try again from the launcher, or download the new "
                              L"version yourself from the release page.";
    if (TaskDialogIndirectFn td = task_dialog()) {
        const TASKDIALOG_BUTTON buttons[] = {{200, L"Open the release page"}};
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof tc;
        tc.hwndParent = owner;
        tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        tc.pszWindowTitle = kTitle;
        tc.pszMainIcon = TD_WARNING_ICON;
        tc.pszMainInstruction = L"The update didn't work";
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
    MessageBoxW(owner, text.c_str(), kTitle, MB_ICONWARNING);
}

}  // namespace

const char* version() { return GOWC_VERSION; }

void clean_old() {
    const fs::path dir = exe_path().parent_path();
    for (const fs::path& d : {dir, dir / L"licenses"}) {
        std::error_code ec;
        for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
            const fs::path p = it->path();
            const std::wstring ext = p.extension().wstring();
            if (_wcsicmp(ext.c_str(), L".old") != 0 && _wcsicmp(ext.c_str(), L".new") != 0) continue;
            fs::path base = p;
            base.replace_extension();   // only what an update left: the file it replaced (or was to) is there
            std::error_code e2;
            if (fs::is_regular_file(base, e2) && DeleteFileW(p.c_str()))
                gowc::log("[update] removed %ls\n", p.filename().c_str());
        }
    }
}

void start_check() {
    std::call_once(g_started, [] {
        std::thread([] {
            check();
            // right after an update the old launcher may still be closing: its .old file goes on a later try
            for (int i = 0; i < 5; ++i) {
                Sleep(1000);
                clean_old();
            }
        }).detach();
    });
}

std::string newer_version() { return g_state == 1 ? g_release.version : std::string(); }

void install(void* owner_hwnd) {
    if (g_state != 1) return;
    HWND owner = HWND(owner_hwnd);
    Job job;
    job.rel = g_release;
    gowc::log("[update] downloading %ls\n", job.rel.zip_url.c_str());
    std::thread worker(run, &job);
    const std::wstring title = L"Updating to version " + widen(job.rel.version);
    bool shown = false;
    if (TaskDialogIndirectFn td = task_dialog()) {
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof tc;
        tc.hwndParent = owner;
        tc.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION |
                     (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        tc.pszWindowTitle = kTitle;
        tc.pszMainInstruction = title.c_str();
        tc.pszContent = L"Downloading: 0.0 of 0.0 MB              ";
        tc.pszFooter = L"Your saves, settings and game copy stay as they are.";
        tc.pszFooterIcon = TD_INFORMATION_ICON;
        tc.pfCallback = progress_cb;
        tc.lpCallbackData = LONG_PTR(&job);
        shown = SUCCEEDED(td(&tc, nullptr, nullptr, nullptr));
    }
    worker.join();   // (without the window: just wait)
    (void)shown;
    if (job.stage == 3) {
        gowc::log("[update] version %s installed, starting it\n", job.rel.version.c_str());
        const fs::path exe = exe_path();   // (now the new launcher; this one runs from the .old file)
        std::wstring cmd = L"\"" + exe.wstring() + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            ExitProcess(0);
        }
        MessageBoxW(owner, L"The update is installed. Start the launcher again to use it.", kTitle, MB_ICONINFORMATION);
        ExitProcess(0);
    }
    gowc::log("[update] stopped: %ls\n", job.err.c_str());
    if (job.err != L"cancelled") show_failure(owner, job);
}

}  // namespace gowc::updater
