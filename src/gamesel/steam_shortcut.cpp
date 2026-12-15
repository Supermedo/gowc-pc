// SuperMedo God of War Collection PC - PC feature: Add to Steam (see steam_shortcut.h).
#include "gamesel/steam_shortcut.h"

#include <windows.h>
#include <tlhelp32.h>
#include <wincodec.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <cwctype>

#include "gowc/arena.h"

namespace gowc::gamesel::steam {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr const char* kName = "God of War Collection PC";
enum { kIdle, kWorking, kDone, kFailed };

ReadFile g_read = nullptr;
fs::path g_root;          // Steam's folder
uint32_t g_account = 0;   // the account's 32-bit id (userdata/<id>)
bool g_test = false;      // GOWC_STEAM_DIR: a copy of a Steam folder (no running Steam is closed for it)
std::atomic<int> g_state{kIdle};
std::atomic<const char*> g_msg{""};
std::atomic<bool> g_in_library{false};
std::mutex g_ask_lock;
Clock::time_point g_ask_until;   // Steam is running: a second press before this closes it

std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = wchar_t(std::towlower(c));
    return s;
}

std::wstring reg_string(HKEY root, const wchar_t* key, const wchar_t* name) {
    wchar_t buf[1024];
    DWORD size = sizeof buf;
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return {};
    return buf;
}
DWORD reg_dword(HKEY root, const wchar_t* key, const wchar_t* name) {
    DWORD v = 0, size = sizeof v;
    if (RegGetValueW(root, key, name, RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS) return 0;
    return v;
}

bool read_all(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

// ---- Steam's text files (config/loginusers.vdf): "key" "value" and "key" { ... }

struct Text {
    std::string key, value;
    std::vector<Text> kids;
};
bool parse_text(const std::string& s, size_t& i, std::vector<Text>& out) {
    auto token = [&](std::string& t) -> int {   // 0 end, 1 string, '{', '}'
        for (;;) {
            while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
            if (i + 1 < s.size() && s[i] == '/' && s[i + 1] == '/') {
                while (i < s.size() && s[i] != '\n') ++i;
                continue;
            }
            break;
        }
        if (i >= s.size()) return 0;
        if (s[i] == '{' || s[i] == '}') return s[i++];
        if (s[i] != '"') return 0;
        t.clear();
        for (++i; i < s.size() && s[i] != '"'; ++i) {
            if (s[i] == '\\' && i + 1 < s.size()) ++i;
            t += s[i];
        }
        ++i;
        return 1;
    };
    std::string t;
    for (;;) {
        const int k = token(t);
        if (k == 0 || k == '}') return true;
        if (k != 1) return false;
        Text n;
        n.key = t;
        const int v = token(t);
        if (v == 1) n.value = t;
        else if (v == '{') { if (!parse_text(s, i, n.kids)) return false; }
        else return false;
        out.push_back(std::move(n));
    }
}
const Text* child(const std::vector<Text>& v, const char* key) {
    for (const Text& t : v)
        if (lower(t.key) == lower(key)) return &t;
    return nullptr;
}

// ---- the non-Steam games list (userdata/<id>/config/shortcuts.vdf), Steam's binary key-values: a type byte (0 a
// block, 1 a string, 2 a 32-bit number, 8 the block's end), the key, the value

struct Node {
    uint8_t type = 0;
    std::string key, str;
    uint32_t num = 0;
    std::vector<Node> kids;
};
bool parse_bin(const std::string& b, size_t& i, std::vector<Node>& out) {
    while (i < b.size()) {
        Node n;
        n.type = uint8_t(b[i++]);
        if (n.type == 8) return true;
        size_t e = b.find('\0', i);
        if (e == std::string::npos) return false;
        n.key = b.substr(i, e - i);
        i = e + 1;
        if (n.type == 0) {
            if (!parse_bin(b, i, n.kids)) return false;
        } else if (n.type == 1) {
            e = b.find('\0', i);
            if (e == std::string::npos) return false;
            n.str = b.substr(i, e - i);
            i = e + 1;
        } else if (n.type == 2) {
            if (i + 4 > b.size()) return false;
            std::memcpy(&n.num, b.data() + i, 4);
            i += 4;
        } else {
            return false;   // (not in this file)
        }
        out.push_back(std::move(n));
    }
    return false;
}
void write_bin(const std::vector<Node>& v, std::string& o) {
    for (const Node& n : v) {
        o += char(n.type);
        o += n.key;
        o += '\0';
        if (n.type == 0) {
            write_bin(n.kids, o);
            o += char(8);
        } else if (n.type == 1) {
            o += n.str;
            o += '\0';
        } else {
            o.append(reinterpret_cast<const char*>(&n.num), 4);
        }
    }
}
Node* field(Node& entry, const char* key) {
    for (Node& n : entry.kids)
        if (lower(n.key) == lower(key)) return &n;
    return nullptr;
}
Node str_node(const char* key, std::string v) { Node n; n.type = 1; n.key = key; n.str = std::move(v); return n; }
Node num_node(const char* key, uint32_t v) { Node n; n.type = 2; n.key = key; n.num = v; return n; }

uint32_t crc32(const std::string& s) {
    uint32_t c = 0xffffffffu;
    for (unsigned char ch : s) {
        c ^= ch;
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return ~c;
}

fs::path config_dir() { return g_root / "userdata" / std::to_string(g_account) / "config"; }

std::wstring exe_path() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return exe;
}
std::string quoted_exe() { return "\"" + utf8(exe_path()) + "\""; }
// (the same exe, written with or without quotes)
bool same_exe(const std::string& a, const std::string& b) {
    auto bare = [](std::string s) {
        s.erase(std::remove(s.begin(), s.end(), '"'), s.end());
        return lower(s);
    };
    return bare(a) == bare(b);
}

bool load_list(std::vector<Node>& root, bool& had_file) {
    std::string b;
    had_file = read_all(config_dir() / "shortcuts.vdf", b) && !b.empty();
    if (!had_file) {
        Node s;
        s.key = "shortcuts";
        root.push_back(std::move(s));
        return true;
    }
    size_t i = 0;
    return parse_bin(b, i, root) && !root.empty() && root[0].type == 0;
}
Node* find_entry(std::vector<Node>& root) {
    for (Node& e : root[0].kids) {
        Node* x = e.type == 0 ? field(e, "exe") : nullptr;
        if (x && x->type == 1 && same_exe(x->str, quoted_exe())) return &e;
    }
    return nullptr;
}

// adds (or keeps) the entry; appid: the one Steam files its pictures under. nullptr, or what went wrong
const char* add_entry(uint32_t& appid) {
    std::vector<Node> root;
    bool had_file = false;
    if (!load_list(root, had_file)) return "Steam's game list could not be read";
    if (Node* e = find_entry(root)) {
        Node* id = field(*e, "appid");
        if (id && id->type == 2) {
            appid = id->num;
            return nullptr;   // (already there, as the player left it)
        }
        Node* name = field(*e, "AppName");
        appid = crc32(quoted_exe() + (name ? name->str : std::string())) | 0x80000000u;
        return nullptr;
    }
    const std::string exe = quoted_exe();
    appid = crc32(exe + kName) | 0x80000000u;
    const std::wstring dir = fs::path(exe_path()).parent_path().wstring();
    Node e;
    e.key = std::to_string(root[0].kids.size());
    e.kids = {num_node("appid", appid), str_node("AppName", kName), str_node("Exe", exe),
              str_node("StartDir", "\"" + utf8(dir) + "\\\""), str_node("icon", exe), str_node("ShortcutPath", ""),
              str_node("LaunchOptions", ""), num_node("IsHidden", 0), num_node("AllowDesktopConfig", 1),
              num_node("AllowOverlay", 1), num_node("OpenVR", 0), num_node("Devkit", 0), str_node("DevkitGameID", ""),
              num_node("DevkitOverrideAppID", 0), num_node("LastPlayTime", 0), str_node("FlatpakAppID", ""),
              str_node("sortas", "")};
    Node tags;
    tags.key = "tags";
    e.kids.push_back(std::move(tags));
    root[0].kids.push_back(std::move(e));
    std::string out;
    write_bin(root, out);
    out += char(8);
    const fs::path list = config_dir() / "shortcuts.vdf", tmp = config_dir() / "shortcuts.vdf.gowc-new";
    std::error_code ec;
    fs::create_directories(config_dir(), ec);
    if (had_file && !CopyFileW(list.c_str(), (config_dir() / "shortcuts.vdf.gowc-backup").c_str(), FALSE))
        return "Steam's game list could not be kept";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f.write(out.data(), std::streamsize(out.size()))) return "Steam's game list could not be written";
    }
    if (!MoveFileExW(tmp.c_str(), list.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return "Steam's game list could not be written";
    gowc::log("[gamesel] steam: added %s (appid %u) to %s\n", kName, appid, utf8(list.wstring()).c_str());
    return nullptr;
}

// ---- the pictures (Windows Imaging Component): premultiplied B, G, R, A

template <class T> struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
};
struct Pic {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
};

bool decode(IWICImagingFactory* f, const std::vector<uint8_t>& data, Pic& out) {
    Com<IWICStream> s;
    Com<IWICBitmapDecoder> d;
    Com<IWICBitmapFrameDecode> fr;
    Com<IWICFormatConverter> cv;
    if (data.empty() || FAILED(f->CreateStream(&s.p)) ||
        FAILED(s->InitializeFromMemory(const_cast<BYTE*>(data.data()), DWORD(data.size()))) ||
        FAILED(f->CreateDecoderFromStream(s.p, nullptr, WICDecodeMetadataCacheOnDemand, &d.p)) ||
        FAILED(d->GetFrame(0, &fr.p)) || FAILED(f->CreateFormatConverter(&cv.p)) ||
        FAILED(cv->Initialize(fr.p, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                              WICBitmapPaletteTypeCustom)))
        return false;
    UINT w = 0, h = 0;
    cv->GetSize(&w, &h);
    out.w = int(w);
    out.h = int(h);
    out.px.resize(size_t(w) * h * 4);
    return w && h && SUCCEEDED(cv->CopyPixels(nullptr, w * 4, UINT(out.px.size()), out.px.data()));
}
Pic scale(IWICImagingFactory* f, const Pic& in, int w, int h) {
    Pic out;
    Com<IWICBitmap> b;
    Com<IWICBitmapScaler> sc;
    if (FAILED(f->CreateBitmapFromMemory(UINT(in.w), UINT(in.h), GUID_WICPixelFormat32bppPBGRA, UINT(in.w * 4),
                                         UINT(in.px.size()), const_cast<BYTE*>(in.px.data()), &b.p)) ||
        FAILED(f->CreateBitmapScaler(&sc.p)))
        return out;
    // (4: HighQualityCubic, Windows 10, not named in the MinGW headers; Fant before that)
    if (FAILED(sc->Initialize(b.p, UINT(w), UINT(h), WICBitmapInterpolationMode(4))) &&
        FAILED(sc->Initialize(b.p, UINT(w), UINT(h), WICBitmapInterpolationModeFant)))
        return out;
    out.px.resize(size_t(w) * h * 4);
    if (FAILED(sc->CopyPixels(nullptr, UINT(w * 4), UINT(out.px.size()), out.px.data()))) return Pic{};
    out.w = w;
    out.h = h;
    return out;
}
Pic scale_w(IWICImagingFactory* f, const Pic& in, int w) { return scale(f, in, w, std::max(1, in.h * w / in.w)); }
Pic crop(const Pic& in, int x0, int y0, int x1, int y1) {
    x0 = std::clamp(x0, 0, in.w), x1 = std::clamp(x1, x0, in.w), y0 = std::clamp(y0, 0, in.h), y1 = std::clamp(y1, y0, in.h);
    Pic out;
    out.w = x1 - x0;
    out.h = y1 - y0;
    out.px.resize(size_t(out.w) * out.h * 4);
    for (int y = 0; y < out.h; ++y)
        std::memcpy(&out.px[size_t(y) * out.w * 4], &in.px[(size_t(y0 + y) * in.w + x0) * 4], size_t(out.w) * 4);
    return out;
}
// the picture trimmed to what is not see-through
Pic trim(const Pic& in) {
    int x0 = in.w, y0 = in.h, x1 = 0, y1 = 0;
    for (int y = 0; y < in.h; ++y)
        for (int x = 0; x < in.w; ++x)
            if (in.px[(size_t(y) * in.w + x) * 4 + 3]) x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
    return x1 > x0 ? crop(in, x0, y0, x1, y1) : in;
}
// darkened toward black: `a0` before `start`, `a1` after `end` (rows, or columns with cols), a ramp between
void shade(Pic& p, bool cols, float a0, float a1, int start, int end) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const int at = cols ? x : y;
            const float t = at <= start ? 0.0f : at >= end ? 1.0f : float(at - start) / float(end - start);
            const float keep = 1.0f - (a0 + (a1 - a0) * t);
            uint8_t* c = &p.px[(size_t(y) * p.w + x) * 4];
            for (int i = 0; i < 3; ++i) c[i] = uint8_t(float(c[i]) * keep + 0.5f);
        }
}
void over(Pic& dst, const Pic& src, int ox, int oy) {
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            const int dx = ox + x, dy = oy + y;
            if (dx < 0 || dy < 0 || dx >= dst.w || dy >= dst.h) continue;
            const uint8_t* s = &src.px[(size_t(y) * src.w + x) * 4];
            uint8_t* d = &dst.px[(size_t(dy) * dst.w + dx) * 4];
            const int inv = 255 - s[3];
            for (int i = 0; i < 4; ++i) d[i] = uint8_t(std::min(255, s[i] + (d[i] * inv + 127) / 255));
        }
}
bool save_png(IWICImagingFactory* f, const Pic& p, const fs::path& file) {
    if (!p.w || !p.h) return false;
    std::vector<uint8_t> px = p.px;   // (to straight alpha)
    for (size_t i = 0; i < px.size(); i += 4)
        if (px[i + 3] && px[i + 3] < 255)
            for (int k = 0; k < 3; ++k) px[i + k] = uint8_t(std::min(255, px[i + k] * 255 / px[i + 3]));
    const fs::path tmp = file.wstring() + L".gowc-new";
    {
        Com<IWICStream> s;
        Com<IWICBitmapEncoder> e;
        Com<IWICBitmapFrameEncode> fr;
        Com<IPropertyBag2> props;
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        if (FAILED(f->CreateStream(&s.p)) || FAILED(s->InitializeFromFilename(tmp.c_str(), GENERIC_WRITE)) ||
            FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e.p)) ||
            FAILED(e->Initialize(s.p, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr.p, &props.p)) ||
            FAILED(fr->Initialize(props.p)) || FAILED(fr->SetSize(UINT(p.w), UINT(p.h))) ||
            FAILED(fr->SetPixelFormat(&fmt)) || fmt != GUID_WICPixelFormat32bppBGRA ||
            FAILED(fr->WritePixels(UINT(p.h), UINT(p.w * 4), UINT(px.size()), px.data())) || FAILED(fr->Commit()) ||
            FAILED(e->Commit()))
            return false;
    }
    return MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// Steam's custom pictures for the entry (config/grid/<appid>...): p the cover (600x900), none the banner (920x430),
// _hero the library page's top (1920x620, Steam draws _logo over it). Made from PIC1.PNG (the PS3's 1920x1080
// background: Kratos on the right) and ICON0.PNG (the collection's logo); places in PIC1 are by its size.
// The player's own pictures for it are kept. How many were written; -1: they could not be made.
int make_pictures(uint32_t appid, const std::vector<uint8_t>& pic1, const std::vector<uint8_t>& icon0) {
    struct Init {
        bool ok = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        ~Init() { if (ok) CoUninitialize(); }
    } init;
    Com<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f.p)))) return -1;
    Pic bg, logo;
    if (!decode(f.p, pic1, bg) || !decode(f.p, icon0, logo)) return -1;
    logo = trim(logo);
    const fs::path grid = config_dir() / "grid";
    std::error_code ec;
    fs::create_directories(grid, ec);
    const std::string id = std::to_string(appid);
    auto wanted = [&](const char* suffix, fs::path& out) {
        out = grid / (id + suffix + ".png");
        return !fs::exists(out, ec);
    };
    const float sx = float(bg.w) / 1920.0f, sy = float(bg.h) / 1080.0f;
    bool ok = true;
    int made = 0;
    fs::path file;
    auto save = [&](const Pic& p) { const bool done = save_png(f.p, p, file); ok &= done; made += done; };
    if (wanted("p", file)) {   // the cover: Kratos, the logo at the foot
        Pic p = scale(f.p, crop(bg, int(900 * sx), 0, int(1620 * sx), bg.h), 600, 900);
        shade(p, false, 0.0f, 235 / 255.0f, 520, 820);
        const Pic l = scale_w(f.p, logo, 540);
        over(p, l, (600 - l.w) / 2, 900 - l.h - 40);
        save(p);
    }
    if (wanted("", file)) {   // the banner: the logo on the dark left
        Pic w = scale_w(f.p, bg, 920);
        w = crop(w, 0, std::max(0, (w.h - 430) / 2 - 4), 920, std::max(0, (w.h - 430) / 2 - 4) + 430);
        shade(w, true, 200 / 255.0f, 0.0f, 300, 560);
        const Pic l = scale_w(f.p, logo, 420);
        over(w, l, 40, (w.h - l.h) / 2);
        save(w);
    }
    if (wanted("_hero", file)) save(scale(f.p, crop(bg, 0, int(200 * sy), bg.w, int(820 * sy)), 1920, 620));
    if (wanted("_logo", file)) save(scale_w(f.p, logo, 640));
    gowc::log("[gamesel] steam: %d pictures made for %s%s\n", made, id.c_str(), ok ? "" : " (some failed)");
    return ok ? made : -1;
}

// ---- Steam itself

// the running Steam of this folder
bool steam_running() {
    const std::wstring want = lower((g_root / "steam.exe").lexically_normal().wstring());
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    bool found = false;
    for (BOOL more = Process32FirstW(snap, &pe); more && !found; more = Process32NextW(snap, &pe)) {
        if (lower(std::wstring(pe.szExeFile)) != L"steam.exe") continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        if (!h) continue;
        wchar_t path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, path, &n)) found = lower(fs::path(path).lexically_normal().wstring()) == want;
        CloseHandle(h);
    }
    CloseHandle(snap);
    return found;
}
bool start_steam(const wchar_t* args) {
    const fs::path exe = g_root / "steam.exe";
    std::wstring cmd = L"\"" + exe.wstring() + L"\"" + args;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, g_root.c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
bool close_steam() {
    if (!start_steam(L" -shutdown")) return false;
    const auto until = Clock::now() + std::chrono::seconds(45);
    while (Clock::now() < until) {
        Sleep(250);
        if (!steam_running()) {
            Sleep(1000);   // (its last writes)
            return true;
        }
    }
    return false;
}

void work(std::vector<uint8_t> pic1, std::vector<uint8_t> icon0) {
    const char* fail = nullptr;
    const bool there = g_in_library, was_running = !there && steam_running();
    if (was_running && !close_steam()) fail = "Steam did not close";
    uint32_t appid = 0;
    if (!fail) fail = add_entry(appid);
    const int made = fail ? 0 : make_pictures(appid, pic1, icon0);
    if (was_running && !fail) start_steam(L"");
    if (!fail) g_in_library = true;
    g_msg = fail                   ? fail
            : there && made > 0    ? "Pictures added: restart Steam to see them"
            : there                ? "Already in your library"
            : made < 0             ? (was_running ? "Added without pictures: Steam is starting" : "Added without pictures")
            : was_running          ? "Added: Steam is starting"
                                   : "Added: start Steam to see it";
    gowc::log("[gamesel] steam: %s\n", g_msg.load());
    g_state = fail ? kFailed : kDone;
}

}  // namespace

bool init(ReadFile read) {
    g_read = read;
    if (const wchar_t* d = _wgetenv(L"GOWC_STEAM_DIR"); d && *d) {
        g_root = d;
        g_test = true;
    } else {
        g_root = reg_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
        if (g_root.empty()) g_root = reg_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    }
    std::error_code ec;
    if (g_root.empty() || !fs::is_directory(g_root / "userdata", ec)) return false;
    g_root = g_root.lexically_normal();
    // the account: the one signed in now, else the last one (config/loginusers.vdf: MostRecent, else the newest)
    if (!g_test) g_account = reg_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser");
    if (!g_account || !fs::is_directory(g_root / "userdata" / std::to_string(g_account), ec)) {
        g_account = 0;
        std::string s;
        std::vector<Text> top;
        size_t i = 0;
        if (read_all(g_root / "config" / "loginusers.vdf", s) && parse_text(s, i, top))
            if (const Text* users = child(top, "users")) {
                unsigned long long best = 0, best_time = 0;
                for (const Text& u : users->kids) {
                    const Text* recent = child(u.kids, "MostRecent");
                    const Text* stamp = child(u.kids, "Timestamp");
                    const unsigned long long t = recent && recent->value == "1" ? ~0ull : stamp ? std::strtoull(stamp->value.c_str(), nullptr, 10) : 0;
                    if (!best || t > best_time) best = std::strtoull(u.key.c_str(), nullptr, 10), best_time = t;
                }
                g_account = uint32_t(best & 0xffffffffu);
            }
    }
    if (!g_account || !fs::is_directory(g_root / "userdata" / std::to_string(g_account), ec)) {
        gowc::log("[gamesel] steam: no signed-in account found in %s\n", utf8(g_root.wstring()).c_str());
        return false;
    }
    std::vector<Node> root;
    bool had_file = false;
    g_in_library = load_list(root, had_file) && find_entry(root);
    gowc::log("[gamesel] steam: %s, account %u, %s\n", utf8(g_root.wstring()).c_str(), g_account,
              g_in_library ? "already in the library" : "not in the library");
    return true;
}

const char* value() {
    const int s = g_state;
    if (s == kWorking) return "Adding...";
    {
        std::lock_guard lk(g_ask_lock);
        if (Clock::now() < g_ask_until) return "Steam will restart: press again";
    }
    if (s == kDone || s == kFailed) return g_msg;
    return g_in_library ? "In your library" : "Press to add";
}

void press() {
    if (g_state == kWorking) return;
    if (!g_in_library && steam_running()) {   // (an entry already there only gets its missing pictures: Steam stays)
        if (!g_test && reg_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"RunningAppID")) {
            g_msg = "Close your Steam game first";
            g_state = kFailed;
            return;
        }
        std::lock_guard lk(g_ask_lock);
        if (Clock::now() >= g_ask_until) {   // first press: say that Steam restarts
            g_ask_until = Clock::now() + std::chrono::seconds(6);
            return;
        }
        g_ask_until = {};
    }
    std::vector<uint8_t> pic1, icon0;
    if (g_read) {
        g_read("/dev_bdvd/PS3_GAME/PIC1.PNG", pic1);
        g_read("/dev_bdvd/PS3_GAME/ICON0.PNG", icon0);
    }
    g_state = kWorking;
    std::thread(work, std::move(pic1), std::move(icon0)).detach();
}

}  // namespace gowc::gamesel::steam
