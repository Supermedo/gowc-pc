// SuperMedo God of War Collection PC - the player's own copy of the game (platform/game_copy.h).
#include "platform/game_copy.h"

#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#else
#include <cstdlib>
#include <fstream>
#include <unistd.h>
#include "platform/linux_compat.h"
#endif

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "gowc/arena.h"
#include "platform/data_dir.h"
#include "sdk/iso_image.h"

namespace fs = std::filesystem;

namespace gowc::game_copy {

namespace {

constexpr const char* kTitleId = "BCUS98229";   // the US disc the port was made from
constexpr const wchar_t* kAppTitle = L"God of War Collection";
// a fixed copy for development builds (CMake: -DGOWC_DEV_COPY=<folder>), so test runs from any build folder need
// no gowc.ini; release builds have none
#ifdef GOWC_DEV_COPY
constexpr const wchar_t* kDevCopy = L"" GOWC_DEV_COPY;
#else
constexpr const wchar_t* kDevCopy = nullptr;
#endif

#ifdef _WIN32
fs::path exe_dir() {
    std::wstring buf(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    buf.resize(n);
    return fs::path(buf).parent_path();
}

std::wstring widen(const std::string& s) {   // UTF-8 (or, when it isn't, the system code page)
    if (s.empty()) return {};
    UINT cp = CP_UTF8;
    DWORD fl = MB_ERR_INVALID_CHARS;
    int n = MultiByteToWideChar(cp, fl, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) {
        cp = CP_ACP;
        fl = 0;
        n = MultiByteToWideChar(cp, fl, s.data(), int(s.size()), nullptr, 0);
    }
    std::wstring w(size_t(std::max(n, 0)), L'\0');
    if (n > 0) MultiByteToWideChar(cp, fl, s.data(), int(s.size()), w.data(), n);
    return w;
}

std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(std::max(n, 0)), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

bool same_name(const std::wstring& a, const wchar_t* b) {
    return CompareStringOrdinal(a.c_str(), int(a.size()), b, -1, TRUE) == CSTR_EQUAL;
}

bool is_iso(const fs::path& p) { return same_name(p.extension().wstring(), L".iso"); }

bool read_whole(const fs::path& p, std::string& out, size_t max = 1 << 20) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    out.assign(max, '\0');
    DWORD got = 0;
    const bool ok = ReadFile(h, out.data(), DWORD(max), &got, nullptr);
    CloseHandle(h);
    out.resize(ok ? got : 0);
    return ok;
}
#else
fs::path exe_dir() { return gowc::linux_compat::exe_dir(); }

std::wstring widen(const std::string& s) {
    std::wstring w;
    w.reserve(s.size());
    for (unsigned char c : s) w.push_back(wchar_t(c));
    return w;
}

std::string utf8(const std::wstring& w) {
    std::string s;
    s.reserve(w.size());
    for (wchar_t c : w) s.push_back(c < 0x80 ? char(c) : '?');
    return s;
}

bool same_name(const std::wstring& a, const wchar_t* b) {
    const std::string sa = utf8(a), sb = utf8(b ? std::wstring(b) : std::wstring());
    return ::strcasecmp(sa.c_str(), sb.c_str()) == 0;
}

bool is_iso(const fs::path& p) { return ::strcasecmp(p.extension().string().c_str(), ".iso") == 0; }

bool read_whole(const fs::path& p, std::string& out, size_t max = 1 << 20) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(max, '\0');
    f.read(out.data(), std::streamsize(max));
    out.resize(size_t(f.gcount()));
    return true;
}
#endif

// ---- looking into a copy: a folder or an image, by disc path ("PS3_GAME/USRDIR/data/x")

struct Copy {
    Location loc;
    iso::Image img;

    fs::path host(std::string rel) const {
        if (loc.flat && rel.size() >= 8 && _strnicmp(rel.c_str(), "PS3_GAME", 8) == 0 && (rel.size() == 8 || rel[8] == '/'))
            rel.erase(0, rel.size() == 8 ? 8 : 9);
#ifdef _WIN32
        return loc.root / fs::path(widen(rel));
#else
        return gowc::linux_compat::resolve_case_insensitive(loc.root, rel);
#endif
    }
    bool read(const std::string& rel, size_t max, std::vector<uint8_t>& out) const {
        if (loc.iso) {
            const iso::Entry* e = img.find(rel);
            if (!e || e->dir) return false;
#ifdef _WIN32
            HANDLE h = HANDLE(img.open_handle());
            if (h == INVALID_HANDLE_VALUE) return false;
            out.assign(size_t(std::min<uint64_t>(max, e->size)), 0);
            const int64_t got = img.read(h, *e, 0, out.data(), out.size());
            CloseHandle(h);
#else
            void* h = img.open_handle();
            if (int(intptr_t(h)) < 0) return false;
            out.assign(size_t(std::min<uint64_t>(max, e->size)), 0);
            const int64_t got = img.read(h, *e, 0, out.data(), out.size());
            ::close(int(intptr_t(h)));
#endif
            if (got < 0) return false;
            out.resize(size_t(got));
            return true;
        }
        std::string s;
        if (!read_whole(host(rel), s, max)) return false;
        out.assign(s.begin(), s.end());
        return true;
    }
    bool is_dir(const std::string& rel) const {
        if (loc.iso) {
            const iso::Entry* e = img.find(rel);
            return e && e->dir;
        }
        std::error_code ec;
        return fs::is_directory(host(rel), ec);
    }
    // a file, or (in a folder dumped to a FAT32 drive) the first of its .66600, .66601, ... pieces
    bool has_file(const std::string& rel) const {
        if (loc.iso) {
            const iso::Entry* e = img.find(rel);
            return e && !e->dir;
        }
        std::error_code ec;
        fs::path p = host(rel);
        if (fs::is_regular_file(p, ec)) return true;
        p += L".66600";
        return fs::is_regular_file(p, ec);
    }
};

// PARAM.SFO: the TITLE_ID and TITLE strings
void parse_sfo(const std::vector<uint8_t>& s, std::string& id, std::string& title) {
    if (s.size() < 20 || std::memcmp(s.data(), "\0PSF", 4) != 0) return;
    auto le16 = [&](size_t o) { return uint32_t(s[o] | s[o + 1] << 8); };
    auto le32 = [&](size_t o) { return uint32_t(s[o] | s[o + 1] << 8 | s[o + 2] << 16 | uint32_t(s[o + 3]) << 24); };
    const size_t keys = le32(8), data = le32(12), count = le32(16);
    for (size_t i = 0; i < count && 20 + (i + 1) * 16 <= s.size(); ++i) {
        const size_t e = 20 + i * 16, ko = keys + le16(e), len = le32(e + 4), dof = data + le32(e + 12);
        if (ko >= s.size() || dof > s.size() || len > s.size() - dof) continue;
        const std::string key(reinterpret_cast<const char*>(&s[ko]), strnlen(reinterpret_cast<const char*>(&s[ko]), s.size() - ko));
        std::string val(reinterpret_cast<const char*>(&s[dof]), len);
        if (const size_t z = val.find('\0'); z != std::string::npos) val.resize(z);
        for (char& c : val)
            if (c == '\n' || c == '\r') c = ' ';
        if (key == "TITLE_ID") id = val;
        else if (key == "TITLE") title = val;
    }
}

// the launcher picture every copy has (data/gow_i1080.gtf): a 1280x720 A8R8G8B8 texture; anything else in its
// header means the data is encrypted
bool gtf_ok(const std::vector<uint8_t>& f) {
    if (f.size() < 0x2c) return false;
    auto u16be = [&](size_t o) { return uint32_t(f[o] << 8 | f[o + 1]); };
    auto u32be = [&](size_t o) { return uint32_t(f[o]) << 24 | uint32_t(f[o + 1]) << 16 | uint32_t(f[o + 2]) << 8 | f[o + 3]; };
    return f[0x18] == 0xa5 && u16be(0x20) == 1280 && u16be(0x22) == 720 && u32be(0x28) == 5120;
}

struct Check {
    bool ok = false;
    Location loc;
    std::wstring problem;          // why it can't be used (for the player)
    std::string title_id, title;   // from PARAM.SFO, when it has one
};

Check check(const Location& loc) {
    Check c;
    c.loc = loc;
    Copy cp;
    cp.loc = loc;
    if (loc.iso) {
        std::string err;
        if (!cp.img.open(loc.root, &err)) {
            c.problem = widen(err);
            return c;
        }
    }
    std::vector<uint8_t> b;
    if (cp.read("PS3_GAME/PARAM.SFO", 1 << 16, b)) parse_sfo(b, c.title_id, c.title);
    if (!cp.read("PS3_GAME/USRDIR/data/gow_i1080.gtf", 0x30, b)) {
        if (!c.title.empty())
            c.problem = L"It is \"" + widen(c.title) + L"\" (" + widen(c.title_id) +
                        L") and it does not have the game's files (PS3_GAME\\USRDIR\\data\\gow_i1080.gtf). Is it "
                        L"God of War Collection, and is the copy complete?";
        else if (!cp.is_dir("PS3_GAME/USRDIR"))
            c.problem = L"It has no PS3_GAME\\USRDIR folder.";
        else
            c.problem = L"The game's files are missing (PS3_GAME\\USRDIR\\data\\gow_i1080.gtf). Is the copy complete?";
        return c;
    }
    if (!gtf_ok(b)) {
        c.problem = L"Its game files are encrypted. Use a decrypted copy: a folder dumped from a PS3, or an .iso "
                    L"decrypted with the disc's key.";
        return c;
    }
    for (const char* d : {"GOW1", "GOW2"}) {
        if (!cp.is_dir(std::string("PS3_GAME/USRDIR/") + d)) {
            c.problem = L"It has no PS3_GAME\\USRDIR\\" + widen(d) + L" folder. Is the copy complete?";
            return c;
        }
    }
    // each game's data is one big archive (6 to 7 GB); a copy that lost it can't start that game
    for (const char* a : {"GOW1/exec/gow1.psarc", "GOW2/exec/gow2.psarc"}) {
        if (!cp.has_file(std::string("PS3_GAME/USRDIR/") + a)) {
            std::wstring w = widen(a);
            std::replace(w.begin(), w.end(), L'/', L'\\');
            c.problem = L"It is missing PS3_GAME\\USRDIR\\" + w + L", the game's data archive (6 to 7 GB). The copy "
                        L"is not complete: copy that file over again from your dump.";
            return c;
        }
    }
    c.ok = true;
    return c;
}

// ---- from a picked path to the copy: an .iso; a file in the copy (PS3_DISC.SFB, PARAM.SFO, EBOOT.BIN...): its
// folder; a folder in the copy (PS3_GAME, USRDIR, ...): up to the copy; a folder above copies: two levels down

bool copy_root(const fs::path& d, Location& out) {
    std::error_code ec;
    if (fs::is_directory(d / L"PS3_GAME", ec)) {   // (the usual: the folder holding PS3_GAME)
        out = {d, false, false};
        return true;
    }
    if (same_name(d.filename().wstring(), L"PS3_GAME") && d.has_parent_path() && d.parent_path() != d) {
        out = {d.parent_path(), false, false};
        return true;
    }
    if (fs::is_directory(d / L"USRDIR", ec) && fs::is_regular_file(d / L"PARAM.SFO", ec)) {
        out = {d, false, true};
        return true;
    }
    return false;
}

void find_below(const fs::path& dir, int depth, std::vector<Location>& out) {
    if (out.size() >= 64) return;
    Location l;
    if (copy_root(dir, l)) {
        out.push_back(l);
        return;
    }
    if (depth <= 0) return;
    std::vector<fs::path> subdirs;
    std::error_code ec;
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
        std::error_code e2;
        if (it->is_directory(e2)) subdirs.push_back(it->path());
        else if (is_iso(it->path()) && out.size() < 64) out.push_back({it->path(), true, false});
    }
    for (const fs::path& s : subdirs) find_below(s, depth - 1, out);
}

std::vector<Location> candidates(fs::path pick) {
    std::vector<Location> out;
    std::error_code ec;
    pick = fs::absolute(pick, ec).lexically_normal();
    if (!pick.has_filename() && pick.has_relative_path()) pick = pick.parent_path();   // (a trailing separator)
    if (!fs::is_directory(pick, ec)) {
        if (is_iso(pick)) {
            out.push_back({pick, true, false});
            return out;
        }
        pick = pick.parent_path();
    }
    fs::path p = pick;
    for (int up = 0; up < 5; ++up) {
        Location l;
        if (copy_root(p, l)) {
            out.push_back(l);
            return out;
        }
        if (!p.has_relative_path()) break;
        p = p.parent_path();
    }
    find_below(pick, 2, out);
    // the likely ones first (named like the game), folders before images (an image is read whole to be checked)
    auto rank = [](const Location& l) {
        std::wstring n = l.root.filename().wstring();
        for (wchar_t& c : n) c = wchar_t(std::towlower(c));
        const bool named = n.find(L"god") != std::wstring::npos || n.find(L"gow") != std::wstring::npos ||
                           n.find(L"bcus98229") != std::wstring::npos;
        return (named ? 0 : 2) + (l.iso ? 1 : 0);
    };
    std::stable_sort(out.begin(), out.end(), [&](const Location& a, const Location& b) { return rank(a) < rank(b); });
    return out;
}

// the best copy at a picked path: the US one, else any usable one, else why none is
Check check_pick(const fs::path& pick) {
    std::error_code ec;
    if (!fs::exists(pick, ec)) {   // (gone, or a drive not connected: nothing near it is looked at)
        Check c;
        c.problem = L"It is not there. Is the drive connected?";
        return c;
    }
    const std::vector<Location> cands = candidates(pick);
    if (cands.empty()) {
        Check c;
        c.problem = L"No PS3_GAME folder or .iso file was found there.";
        return c;
    }
    std::optional<Check> first_ok, gow_bad, first_bad;
    for (const Location& l : cands) {
        Check c = check(l);
        if (c.ok && c.title_id == kTitleId) return c;
        if (c.ok && !first_ok) first_ok = c;
        if (!c.ok && !first_bad) first_bad = c;
        std::string t = c.title;
        for (char& ch : t) ch = char(std::tolower(static_cast<unsigned char>(ch)));
        if (!c.ok && !gow_bad && t.find("god of war") != std::string::npos) gow_bad = c;
    }
    if (first_ok) return *first_ok;
    if (cands.size() == 1) return *first_bad;
    if (gow_bad) {
        gow_bad->problem = gow_bad->loc.root.wstring() + L":\n" + gow_bad->problem;
        return *gow_bad;
    }
    Check c;
    c.problem = L"None of the " + std::to_wstring(cands.size()) + L" game copies there is God of War Collection.";
    return c;
}

// ---- where it is set up

std::optional<fs::path> env_disc() {
#ifdef _WIN32
    std::wstring buf(32768, L'\0');
    const DWORD n = GetEnvironmentVariableW(L"GOWC_DISC", buf.data(), DWORD(buf.size()));
    if (n == 0 || n >= buf.size()) return std::nullopt;
    buf.resize(n);
    return fs::path(buf);
#else
    const char* e = std::getenv("GOWC_DISC");
    if (!e || !*e) return std::nullopt;
    return fs::path(e);
#endif
}

bool is_disc_line(const std::string& l, std::string* value) {
    size_t i = l.find_first_not_of(" \t");
    if (i == std::string::npos || _strnicmp(l.c_str() + i, "disc", 4) != 0) return false;
    i = l.find_first_not_of(" \t", i + 4);
    if (i == std::string::npos || l[i] != '=') return false;
    if (value) {
        std::string v = l.substr(i + 1);
        const size_t a = v.find_first_not_of(" \t\""), b = v.find_last_not_of(" \t\"\r");
        *value = a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
    }
    return true;
}

std::optional<fs::path> ini_disc() {
    std::string text;
    fs::path ini_base = data_dir::path();
    if (!read_whole(ini_base / L"gowc.ini", text)) {
#ifndef _WIN32
        std::error_code ec;
        fs::path cwd = fs::current_path(ec);
        if (ec || cwd.empty() || cwd == ini_base || !read_whole(cwd / "gowc.ini", text)) return std::nullopt;
        ini_base = std::move(cwd);
#else
        return std::nullopt;
#endif
    }
    if (text.rfind("\xef\xbb\xbf", 0) == 0) text.erase(0, 3);
    size_t s = 0;
    while (s <= text.size()) {
        size_t e = text.find('\n', s);
        if (e == std::string::npos) e = text.size();
        std::string v;
        if (is_disc_line(text.substr(s, e - s), &v)) {
            if (v.empty()) return std::nullopt;
#ifdef _WIN32
            fs::path p(widen(v));
#else
            // Accept Wine Z:\ paths written by gowc-launcher so Native Linux and Proton share one gowc.ini.
            if (v.size() >= 2 && (v[0] == 'Z' || v[0] == 'z') && v[1] == ':') {
                std::string posix = v.substr(2);
                std::replace(posix.begin(), posix.end(), '\\', '/');
                if (posix.empty() || posix[0] != '/') posix.insert(posix.begin(), '/');
                v = std::move(posix);
            }
            fs::path p(v);
#endif
            return p.is_relative() ? ini_base / p : p;
        }
        s = e + 1;
    }
    return std::nullopt;
}

// GOWC_DISC, gowc.ini, the development copy (if built in), one next to the exe; *problem: why a set-up one can't be used
std::optional<Location> resolve(std::wstring* problem) {
    if (auto e = env_disc()) {
        const Check c = check_pick(*e);
        if (c.ok) return c.loc;
        *problem = L"The copy set in GOWC_DISC cannot be used:\n" + e->wstring() + L"\n" + c.problem;
        return std::nullopt;
    }
    if (auto i = ini_disc()) {
        const Check c = check_pick(*i);
        if (c.ok) return c.loc;
        *problem = L"The copy set in gowc.ini cannot be used:\n" + i->wstring() + L"\n" + c.problem;
        return std::nullopt;
    }
    std::error_code ec;
    if (kDevCopy && fs::is_directory(kDevCopy, ec)) {
        const Check c = check(Location{kDevCopy, false, false});
        if (c.ok) return c.loc;
    }
    std::vector<Location> beside;
    find_below(exe_dir(), 1, beside);
    std::optional<Location> found;
    for (const Location& l : beside) {
        const Check c = check(l);
        if (c.ok && c.title_id == kTitleId) return c.loc;
        if (c.ok && !found) found = c.loc;
    }
    return found;
}

#ifdef _WIN32
// the choice kept: GOWC_DISC for the processes this one starts; gowc.ini's disc= line (the other lines kept)
void save(const Location& loc) {
    SetEnvironmentVariableW(L"GOWC_DISC", loc.root.c_str());
    const fs::path ini = data_dir::path() / L"gowc.ini", tmp = data_dir::path() / L"gowc.ini.new";
    std::string text, out;
    read_whole(ini, text);
    const std::string line = "disc=" + utf8(loc.root.wstring());
    bool done = false;
    size_t s = 0;
    while (s < text.size()) {
        size_t e = text.find('\n', s);
        if (e == std::string::npos) e = text.size();
        std::string l = text.substr(s, e - s);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (is_disc_line(l, nullptr)) {
            if (!done) out += line + "\r\n";
            done = true;
        } else {
            out += l + "\r\n";
        }
        s = e + 1;
    }
    if (!done) out += line + "\r\n";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD put = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, out.data(), DWORD(out.size()), &put, nullptr) &&
              put == out.size();
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    ok = ok && MoveFileExW(tmp.c_str(), ini.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(tmp.c_str());
    gowc::log("[disc] %s gowc.ini: %s\n", ok ? "kept in" : "could not write", line.c_str());
    std::fprintf(stderr, "[disc] %s gowc.ini: %s\n", ok ? "kept in" : "could not write", line.c_str());
}

// ---- the dialogs

void dpi_aware() {   // as the game window does (platform/window.cpp), before the first window
    using SetDpiCtx = BOOL(WINAPI*)(HANDLE);
    if (auto set_ctx = reinterpret_cast<SetDpiCtx>(reinterpret_cast<void*>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"))))
        set_ctx(reinterpret_cast<HANDLE>(LONG_PTR(-4)));   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
}

// comctl32 6 (the exes' manifest, res/gowc.manifest, asks for it): the task dialog and the large icon
using TaskDialogIndirectFn = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);
using LoadIconMetricFn = HRESULT(WINAPI*)(HINSTANCE, PCWSTR, int, HICON*);

HMODULE comctl() {
    static HMODULE m = LoadLibraryW(L"comctl32.dll");
    return m;
}

TaskDialogIndirectFn task_dialog() {
    return comctl() ? reinterpret_cast<TaskDialogIndirectFn>(
                          reinterpret_cast<void*>(GetProcAddress(comctl(), "TaskDialogIndirect")))
                    : nullptr;
}

HICON game_icon() {   // the exe's icon (resource 1), at the size a task dialog shows
    auto fn = comctl() ? reinterpret_cast<LoadIconMetricFn>(
                             reinterpret_cast<void*>(GetProcAddress(comctl(), "LoadIconMetric")))
                       : nullptr;
    HICON icon = nullptr;
    if (fn) fn(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), 1 /* LIM_LARGE */, &icon);
    return icon;
}

// 1: choose a folder, 2: choose an .iso, 0: give up (quit, or keep the copy in use)
int ask_kind(HWND owner, const std::wstring& problem, bool changing) {
    std::wstring content =
        L"This port plays the game from your own PS3 copy of God of War Collection (made from the US disc, "
        L"BCUS98229). Choose the copy's folder (the one with PS3_GAME in it) or a decrypted .iso file. "
        L"It is only read, never changed.";
    if (changing && !location().root.empty()) content += L"\n\nIn use now: " + location().root.wstring();
    if (!problem.empty()) content += L"\n\n" + problem;
    if (TaskDialogIndirectFn td = task_dialog()) {
        const TASKDIALOG_BUTTON buttons[] = {
            {101, L"Choose the game folder\nThe folder that holds PS3_GAME (a disc copy, like RPCS3 uses)"},
            {102, L"Choose an .iso file\nA decrypted disc image"},
        };
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof tc;
        tc.hwndParent = owner;
        tc.hInstance = GetModuleHandleW(nullptr);
        tc.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = changing ? TDCBF_CANCEL_BUTTON : TDCBF_CLOSE_BUTTON;
        tc.pszWindowTitle = kAppTitle;
        if (HICON icon = game_icon()) {
            tc.dwFlags |= TDF_USE_HICON_MAIN;
            tc.hMainIcon = icon;
        } else {
            tc.pszMainIcon = TD_INFORMATION_ICON;
        }
        tc.pszMainInstruction = changing ? L"Choose another copy of the game" : L"Where is your God of War Collection?";
        tc.pszContent = content.c_str();
        tc.cButtons = 2;
        tc.pButtons = buttons;
        tc.nDefaultButton = 101;
        tc.pszFooter = L"Your choice is kept in gowc.ini next to the game.";
        tc.pszFooterIcon = TD_INFORMATION_ICON;
        int pressed = 0;
        if (SUCCEEDED(td(&tc, &pressed, nullptr, nullptr))) return pressed == 101 ? 1 : pressed == 102 ? 2 : 0;
    }
    const std::wstring text = content + L"\n\nYes: choose the game folder.\nNo: choose an .iso file.\nCancel: " +
                              (changing ? L"keep the copy in use." : L"quit.");
    const int r = MessageBoxW(owner, text.c_str(), kAppTitle, MB_YESNOCANCEL | MB_ICONINFORMATION);
    return r == IDYES ? 1 : r == IDNO ? 2 : 0;
}

// a copy that isn't the US disc: may work, may not
bool ask_other_version(HWND owner, const Check& k) {
    const std::wstring text = L"This copy is \"" + widen(k.title) + L"\" (" + widen(k.title_id) +
                              L"). The port was made from the US disc (BCUS98229); other versions may not work right.";
    if (TaskDialogIndirectFn td = task_dialog()) {
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof tc;
        tc.hwndParent = owner;
        tc.hInstance = GetModuleHandleW(nullptr);
        tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (owner ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
        tc.dwCommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
        tc.pszWindowTitle = kAppTitle;
        tc.pszMainIcon = TD_WARNING_ICON;
        tc.pszMainInstruction = L"Use this copy anyway?";
        tc.pszContent = text.c_str();
        tc.nDefaultButton = IDNO;
        int pressed = 0;
        if (SUCCEEDED(td(&tc, &pressed, nullptr, nullptr))) return pressed == IDYES;
    }
    return MessageBoxW(owner, (text + L"\n\nUse it anyway?").c_str(), kAppTitle, MB_YESNO | MB_ICONWARNING) == IDYES;
}

std::optional<fs::path> pick_path(HWND owner, bool folder, const fs::path& start) {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog,
                                reinterpret_cast<void**>(&d))))
        return std::nullopt;
    DWORD o = 0;
    d->GetOptions(&o);
    o |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST);
    d->SetOptions(o);
    d->SetTitle(folder ? L"The God of War Collection folder (the one with PS3_GAME in it)"
                       : L"The God of War Collection disc image (.iso)");
    if (!folder) {
        const COMDLG_FILTERSPEC types[] = {{L"Disc images (*.iso)", L"*.iso"}, {L"All files", L"*.*"}};
        d->SetFileTypes(2, types);
    }
    if (!start.empty()) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_IShellItem, reinterpret_cast<void**>(&si)))) {
            d->SetFolder(si);
            si->Release();
        }
    }
    std::optional<fs::path> r;
    if (SUCCEEDED(d->Show(owner))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(d->GetResult(&it))) {
            PWSTR s = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &s))) {
                r = fs::path(s);
                CoTaskMemFree(s);
            }
            it->Release();
        }
    }
    d->Release();
    return r;
}

// the dialogs, on a thread of their own (a single-threaded COM apartment for the file dialog, whatever the
// caller's thread has); the chosen copy, saved, or nullopt when the player gave up
std::optional<Location> ask(HWND owner, std::wstring problem, bool changing) {
    dpi_aware();
    std::optional<Location> result;
    std::thread([&] {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        fs::path start;   // (the file dialogs open where the copy in use is)
        if (changing && !location().root.empty())
            start = location().iso ? location().root.parent_path() : location().root;
        for (;;) {
            const int kind = ask_kind(owner, problem, changing);
            if (kind == 0) break;
            const std::optional<fs::path> pick = pick_path(owner, kind == 1, start);
            if (!pick) continue;   // (the file dialog cancelled: back to the first one)
            start = kind == 1 ? *pick : pick->parent_path();
            const Check k = check_pick(*pick);
            if (!k.ok) {
                problem = L"That one cannot be used:\n" + pick->wstring() + L"\n" + k.problem;
                continue;
            }
            problem.clear();
            if (!k.title_id.empty() && k.title_id != kTitleId && !ask_other_version(owner, k)) continue;
            result = k.loc;
            break;
        }
        if (SUCCEEDED(co)) CoUninitialize();
    }).join();
    if (result) save(*result);
    return result;
}
#else
std::optional<Location> ask(void*, std::wstring problem, bool) {
    const std::string p = utf8(problem);
    gowc::log("[disc] no GUI picker on Linux%s%s (set GOWC_DISC or gowc.ini)\n", p.empty() ? "" : ": ", p.c_str());
    std::fprintf(stderr, "[disc] no GUI picker on Linux%s%s (set GOWC_DISC or gowc.ini)\n", p.empty() ? "" : ": ", p.c_str());
    return std::nullopt;
}
#endif

std::once_flag g_once;
Location g_loc;
bool g_set = false;

void log_location(const Location& l) {
#ifdef _WIN32
    const std::string p = utf8(l.root.wstring());
#else
    const std::string p = l.root.string();
#endif
    gowc::log("[disc] game copy: %s (%s)\n", p.c_str(), l.iso ? "disc image" : l.flat ? "folder, flat" : "folder");
    std::fprintf(stderr, "[disc] game copy: %s (%s)\n", p.c_str(), l.iso ? "disc image" : l.flat ? "folder, flat" : "folder");
}

}  // namespace

void read_args(int argc, char** argv) {
#ifdef _WIN32
    (void)argc, (void)argv;   // (main's own are in the system code page)
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 1; w && i < n; ++i) {
        if (std::wcsncmp(w[i], L"--game=", 7) == 0 && w[i][7]) SetEnvironmentVariableW(L"GOWC_DISC", w[i] + 7);
        else if (std::wcscmp(w[i], L"--game") == 0 && i + 1 < n) SetEnvironmentVariableW(L"GOWC_DISC", w[++i]);
    }
    LocalFree(w);
#else
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "--game=", 7) == 0 && argv[i][7]) ::setenv("GOWC_DISC", argv[i] + 7, 1);
        else if (std::strcmp(argv[i], "--game") == 0 && i + 1 < argc) ::setenv("GOWC_DISC", argv[++i], 1);
    }
#endif
}

const Location& location() {
    std::call_once(g_once, [] {
        if (g_set) return;
        std::wstring why;
        if (auto l = resolve(&why)) g_loc = *l;
        else gowc::log("[disc] no game copy set up%s%s\n", why.empty() ? "" : ": ", utf8(why).c_str());
    });
    return g_loc;
}

bool ensure() {
    std::wstring why;
    std::optional<Location> l = resolve(&why);
    if (!l) {
        l = ask(nullptr, why, false);
        if (!l) {
            gowc::log("[disc] no game copy chosen: quitting\n");
            return false;
        }
    }
    g_loc = *l;
    g_set = true;
    location();
    log_location(g_loc);
    return true;
}

bool choose(void* owner) {
#ifdef _WIN32
    const std::optional<Location> l = ask(HWND(owner), std::wstring(), true);
#else
    const std::optional<Location> l = ask(owner, std::wstring(), true);
#endif
    if (l) log_location(*l);
    return l.has_value();
}

}  // namespace gowc::game_copy
