// SuperMedo God of War Collection PC - game-select launcher (gamesel.exe).
//
// On the PS3 the disc boots EBOOT.BIN, which spawns GAMESEL.self: a small PSGL sample-framework app that shows
// the collection's menu and then exitspawns GOW1.self or GOW2.self (docs/GAMESEL_SURVEY.md). This is not a
// decompile of GAMESEL: it is a PC launcher that draws the same screen from the same disc files and follows the
// same menu logic, read from GAMESEL's GameSelectApp (onUpdate 0x11528, onRender 0x11b50 in GAMESEL.elf):
//
//   - four full-screen pictures, one per menu item (data/gow_i1080.gtf, gow_ii1080.gtf, gow_bonus1080.gtf,
//     gow_credits1080.gtf; each is the whole menu drawn with that item highlighted); the picked item's picture
//     fades in (1/15 per frame) while the others fade out;
//   - item 2 (bonus) shows data/gow_bonusoverlay1080.gtf added over a 90 % darkened menu, circle closes it;
//   - item 3 (credits) plays data/BonusCredits.m2v on the PS3. (PC feature, k20) Here it is SETTINGS: the word
//     is rebuilt from the disc's own letters in the pictures (gamesel/settings_item.h) and the pick opens the PC
//     Settings screen (platform/pc_menu.h);
//   - items 0 / 1 fade the pictures out (1 s), then fade to black (0.5 s), then start the game;
//   - the music is data/bootloader.wav (48 kHz 16-bit stereo PCM), its volume follows the fade to black.
//   The menu blips (GENERAL.bnk, a SCREAM bank) are not played.
//
// Drawing goes through the port's own RSX path: two 1280x720 ARGB8 display buffers in RSX local memory, written
// by the CPU and shown with a GCM flip (the Direct3D 12 backend shows guest memory when the GPU drew nothing
// there), so the window, full screen toggle and the GOWC_SHOT_* screenshot aids are the games' own.
// Picking a game starts gow1.exe / gow2.exe from this exe's folder with the same working directory (the games
// find the player's game copy like this launcher: platform/game_copy.h), then the launcher exits.
// (PC feature) Square changes the game copy: the copy dialogs, then the launcher starts again with the new one.
// (PC feature) Select installs a newer release when there is one (gamesel/updater.h).
// (PC feature) PC Settings has one more row here, Add to Steam (gamesel/steam_shortcut.h).
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "gamesel/settings_item.h"
#include "gamesel/steam_shortcut.h"
#include "gamesel/updater.h"
#include "gowc/arena.h"
#include "platform/data_dir.h"
#include "platform/game_copy.h"
#include "platform/harness/harness.h"
#include "platform/input_bindings.h"
#include "platform/pc_menu.h"
#include "platform/pc_overlay.h"
#include "platform/pc_ui.h"
#include "platform/window.h"
#include "sdk/gcm_inline.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"

namespace {

constexpr u32 kW = 1280, kH = 720, kPitch = kW * 4;   // the GTFs are 1280x720 (GAMESEL scales them to 1920x1080)
constexpr const char* kData = "/dev_bdvd/PS3_GAME/USRDIR/data/";

// ---- disc files (read only, through the SDK's cellFs: /dev_bdvd is the disc dump)

bool read_file(const std::string& ps3_path, std::vector<u8>& out) {
    CellFsStat st{};
    if (cellFsStat(ps3_path.c_str(), &st) != 0) return false;
    const u32 size = u32(st.st_size_lo);
    be<s32> fd;
    if (cellFsOpen(ps3_path.c_str(), 0, &fd, nullptr, 0) != 0) return false;
    out.resize(size);
    be<u64> got;
    const s32 r = cellFsRead(fd, out.data(), size, &got);
    cellFsClose(fd);
    return r == 0 && u64(got) == size;
}

// A GTF holding one linear A8R8G8B8 texture (format 0xa5): the texels as stored, big-endian A,R,G,B bytes,
// which is also the display buffer's format.
struct Image {
    std::vector<u8> texels;   // kH rows of kPitch bytes
};

bool load_gtf(const char* name, Image& img) {
    std::vector<u8> f;
    if (!read_file(std::string(kData) + name, f) || f.size() < 0x30) return false;
    auto u16be = [&](size_t o) { return u32(f[o] << 8 | f[o + 1]); };
    auto u32be = [&](size_t o) { return u32(f[o]) << 24 | u32(f[o + 1]) << 16 | u32(f[o + 2]) << 8 | f[o + 3]; };
    // header: version, size, texture count; attribute 0: id, offset, size; then the CellGcmTexture
    const u32 off = u32be(0x10), fmt = f[0x18], w = u16be(0x20), h = u16be(0x22), pitch = u32be(0x28);
    if (fmt != 0xa5 || w != kW || h != kH || pitch != kPitch || f.size() < off + size_t(kPitch) * kH) {
        std::fprintf(stderr, "gamesel: %s: unexpected texture (format %02x %ux%u pitch %u)\n", name, fmt, w, h, pitch);
        return false;
    }
    img.texels.assign(f.begin() + off, f.begin() + off + size_t(kPitch) * kH);
    return true;
}

// ---- the menu state (GameSelectApp fields: +0x320 index, +0x328 / +0x32c / +0x330 fades, item table 0x14659a4)

constexpr float kAlmostMinusOne = -0.99999988f;   // TOC 0x2b05f0 (0xbf7ffffe): a fade that starts "just short of 1"
constexpr float kTiny = 1.1920929e-7f;            // TOC 0x2b066c (0x34000000): a fade that has just started

struct Menu {
    int index = 0;                       // 0 GOD OF WAR, 1 GOD OF WAR II, 2 bonus, 3 credits (PC: settings)
    float item_alpha[4] = {1, 0, 0, 0};  // the pictures' fade
    float black = kAlmostMinusOne;       // +0x328: <0 fading in from black, >0 fading out to black, 0 none
    float leave = 0;                     // +0x32c: the pictures fading out after a pick (0..1)
    float overlay = 0;                   // +0x330: bonus overlay (>0 opening up to 1, <0 closing up to 0)
    bool stick_up = false, stick_down = false, dpad_up = false, dpad_down = false;   // +0x324..+0x327 edges
    bool lx_left = false, lx_right = false, dpad_left = false, dpad_right = false;   // (PC: left/right too)
    bool quit = false;                   // +0x344
    int launch = -1;                     // the game to start (the exitspawn path at 0x1f00d00)
    bool change_copy = false;            // (PC feature) square: choose another game copy
    bool do_update = false;              // (PC feature) select: install the newer release
};

struct Input {
    float ly = 0, lx = 0;
    bool up = false, down = false, left = false, right = false;
    bool cross = false, circle = false, quit_key = false;   // pressed this frame (edges)
    bool controls = false;                                  // (PC feature) triangle: the CONTROLS screen
    bool copy = false;                                      // (PC feature) square: change the game copy
    bool update = false;                                    // (PC feature) select: update the port
};

bool edge(bool now, bool& was) {
    const bool e = now && !was;
    was = now;
    return e;
}

// GameSelectApp::onUpdate (0x11528), one 60 Hz step
void update(Menu& m, const Input& in) {
    if (m.overlay == 1.0f) {
        if (in.circle) m.overlay = kAlmostMinusOne;   // close the bonus overlay
    } else if (m.overlay == 0 && m.black == 0 && m.leave == 0) {
        int dir = 0;
        if (edge(in.ly < -0.5f, m.stick_up)) dir = -1;
        if (edge(in.ly > 0.5f, m.stick_down)) dir = 1;
        if (edge(in.up, m.dpad_up)) dir = -1;
        if (edge(in.down, m.dpad_down)) dir = 1;
        // (PC: left / right move too, the PS3 menu reads up / down only)
        if (edge(in.lx < -0.5f, m.lx_left)) dir = -1;
        if (edge(in.lx > 0.5f, m.lx_right)) dir = 1;
        if (edge(in.left, m.dpad_left)) dir = -1;
        if (edge(in.right, m.dpad_right)) dir = 1;
        if (dir) m.index = (m.index + dir + 4) % 4;
        if (in.controls) {
            gowc::platform::pc_menu::open(gowc::platform::pc_menu::kBindings);   // (PC feature) the CONTROLS screen: the bindings; the pad reads idle while it is open
        } else if (in.copy) {
            m.change_copy = true;              // (PC feature) the game-copy dialogs (main loop)
        } else if (in.update) {
            m.do_update = true;                // (PC feature) the update, when there is one (main loop)
        } else if (in.cross) {
            if (m.index == 2) m.overlay = kTiny;
            else if (m.index == 3) gowc::platform::pc_menu::open(gowc::platform::pc_menu::kSettings);   // (PC feature, k20) SETTINGS, in place of the credits movie
            else m.leave = kTiny;   // 0, 1: start a game
        } else if (in.circle || in.quit_key) {
            m.quit = true;          // (PC) circle / Esc on the menu quits; the PS3 menu had no way out
        }
    }
    // the pictures: the picked one fades in, the others out
    for (int i = 0; i < 4; ++i) {
        if (i == m.index) m.item_alpha[i] = std::min(1.0f, m.item_alpha[i] + 1 / 15.0f);
        else m.item_alpha[i] = std::max(0.0f, m.item_alpha[i] - 1 / 15.0f);
    }
    if (m.overlay < 0) m.overlay = std::min(0.0f, m.overlay + 1 / 15.0f);
    else if (m.overlay > 0) m.overlay = std::min(1.0f, m.overlay + 1 / 15.0f);
    if (m.leave > 0 && m.leave < 1) {
        m.leave += 1 / 60.0f;
        if (m.leave >= 1) {
            m.leave = 1;
            m.black = 0.0333335f;   // then fade to black
            return;
        }
    }
    if (m.black < 0) {
        m.black = std::min(0.0f, m.black + 1 / 30.0f);
    } else if (m.black > 0) {
        m.black += 1 / 30.0f;
        if (m.black > 1) {
            m.black = 1;
            if (m.index == 0 || m.index == 1) {
                m.launch = m.index;
                m.quit = true;
            }
        }
    }
}

// GameSelectApp::onRender (0x11b50): blended full-screen quads, done per pixel on the CPU
void render(const Menu& m, const Image* items, const Image& overlay, u8* dst) {
    const float keep = 1.0f - m.leave;   // glColor4f(1, 1, 1, alpha * (1 - leave)), SRC_ALPHA / ONE_MINUS_SRC_ALPHA
    float a[4];
    for (int i = 0; i < 4; ++i) a[i] = m.item_alpha[i] * keep;
    const float ov = std::fabs(m.overlay), dark = 1.0f - 0.9f * ov;   // black quad at 0.9 * overlay, then add
    const float fade = 1.0f - std::fabs(m.black);                    // black quad at |black|
    for (u32 y = 0; y < kH; ++y) {
        u8* d = dst + size_t(y) * kPitch;
        const size_t row = size_t(y) * kPitch;
        for (u32 x = 0; x < kW; ++x) {
            float c[3] = {0, 0, 0};   // cleared to black (onInit sets the clear colour to 0)
            for (int i = 0; i < 4; ++i) {
                if (a[i] <= 0) continue;
                const u8* t = items[i].texels.data() + row + x * 4;
                const float s = a[i] * (t[0] / 255.0f);
                for (int k = 0; k < 3; ++k) c[k] = t[k + 1] * s + c[k] * (1 - s);
            }
            if (ov != 0) {
                const u8* t = overlay.texels.data() + row + x * 4;
                const float s = ov * (t[0] / 255.0f);
                for (int k = 0; k < 3; ++k) c[k] = std::min(255.0f, c[k] * dark + t[k + 1] * s);
            }
            d[0] = 0xff;
            for (int k = 0; k < 3; ++k) d[k + 1] = u8(std::lround(std::clamp(c[k] * fade, 0.0f, 255.0f)));
            d += 4;
        }
    }
}

// ---- (PC feature) the button hints: the pictures' baked "(cross) = SELECT" line is painted over with the
// art around it (a soft band filled from the rows above and below) and drawn again by the PC overlay with the PC
// icons of the current bindings, followed by "(triangle) = CONTROLS". With the PlayStation icon set (settings.ini
// ButtonIcons=3) the pictures are shown as they are.

constexpr int kHintX0 = 118, kHintX1 = 326, kHintY0 = 612, kHintY1 = 652;   // the baked line's box (1280x720)

void erase_hint(Image& img) {
    auto px = [&](int x, int y) { return img.texels.data() + size_t(y) * kPitch + size_t(x) * 4; };
    // the rows above and below, averaged over 6 rows and blurred along the row (17 px)
    const int n = kHintX1 - kHintX0, k = 8;
    std::vector<float> top(size_t(n) * 3), bot(size_t(n) * 3);
    for (int side = 0; side < 2; ++side) {
        std::vector<float>& out = side ? bot : top;
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 3; ++c) {
                float acc = 0;
                int cnt = 0;
                for (int dx = -k; dx <= k; ++dx)
                    for (int r = 0; r < 6; ++r) {
                        const int x = std::clamp(kHintX0 + i + dx, 0, int(kW) - 1);
                        const int y = side ? kHintY1 + r : kHintY0 - 6 + r;
                        acc += px(x, y)[c + 1];
                        ++cnt;
                    }
                out[size_t(i) * 3 + c] = acc / float(cnt);
            }
    }
    u32 seed = 12345;
    for (int y = kHintY0; y < kHintY1; ++y) {
        float t = float(y - kHintY0 + 1) / float(kHintY1 - kHintY0 + 1);
        t = t * t * (3 - 2 * t);
        const float fy = std::min({1.0f, float(y - kHintY0 + 1) / 4.0f, float(kHintY1 - y) / 4.0f});
        for (int i = 0; i < n; ++i) {
            seed = seed * 1664525u + 1013904223u;
            const float grain = 1.0f + (float(seed >> 8 & 0xffff) / 65535.0f - 0.5f) * 0.06f;
            const float f = std::min(1.0f, float(std::min(i, n - 1 - i)) / 8.0f) * fy;
            u8* d = px(kHintX0 + i, y);
            for (int c = 0; c < 3; ++c) {
                const float v = (top[size_t(i) * 3 + c] * (1 - t) + bot[size_t(i) * 3 + c] * t) * grain;
                d[c + 1] = u8(std::clamp(v * f + d[c + 1] * (1 - f), 0.0f, 255.0f));
            }
        }
    }
}

// (PC feature) whether NVIDIA's DLSS runtime ships beside this exe (the release zip): its SDK terms want DLSS
// credited on the first screen
bool dlss_shipped() {
    static const bool has = [] {
        wchar_t exe[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring dir(exe, n);
        dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
        std::error_code ec;
        return std::filesystem::exists(std::filesystem::path(dir + L"nvngx_dlss.dll"), ec);
    }();
    return has;
}

// the hints over the shown picture (overlay boxes in 0..1 of the 1280x720 picture), faded with it; `bonus` the
// bonus overlay's opacity: its own baked "(circle) = Return to Main Menu" gets the PC icon over it
void add_hints(float alpha, float bonus) {
    namespace ov = gowc::platform::overlay;
    namespace bd = gowc::platform::bindings;
    const int set = bd::icon_set();
    const float cy = 632.0f, ih = 34.0f, cap = 15.0f;
    if (set != 3 && bonus > 0.0f) {
        // the bonus picture's circle (centre 426, 632; the picture is black around it: a dark backing hides it)
        const float bh = ih / 1.22f, iw = std::max(ih, gowc::platform::ui::action_icon_width(bd::kCircle, set, ih));
        ov::add_icon(bd::kCircle, (426.0f - iw * 0.5f) / kW, (cy - bh * 0.5f) / kH, (426.0f + iw * 0.5f) / kW,
                     (cy + bh * 0.5f) / kH, bonus, true);
    }
    alpha *= 1.0f - bonus;
    // (PC feature) this build's version, small in the corner, and the update when there is one
    const std::string ver = std::string("v") + gowc::updater::version();
    const float vcap = 11.0f;
    ov::add_text(ver.c_str(), (1240.0f - gowc::platform::ui::text_width(ver.c_str(), vcap)) / kW, 690.0f / kH,
                 vcap / kH, alpha * 0.6f);
    if (dlss_shipped()) {   // (PC feature) the NVIDIA DLSS credit, small in the other corner (overlay text: 47 chars)
        ov::add_text("Uses NVIDIA DLSS. NVIDIA, NVIDIA RTX and DLSS", 40.0f / kW, 674.0f / kH, vcap / kH, alpha * 0.6f);
        ov::add_text("are trademarks of NVIDIA Corporation.", 40.0f / kW, 690.0f / kH, vcap / kH, alpha * 0.6f);
    }
    const std::string newer = gowc::updater::newer_version();
    const std::string update = newer.empty() ? std::string() : "= Update to " + newer;
    if (set == 3) {   // the PlayStation set: the pictures' own line stays; only the CONTROLS hint is added
        ov::add_text("Triangle = Controls    Square = Game Copy", 345.0f / kW, cy / kH, cap / kH, alpha);
        if (!update.empty()) ov::add_text(("Select " + update).c_str(), 345.0f / kW, (cy + 28.0f) / kH, cap / kH, alpha);
        return;
    }
    float x = 126.0f;
    auto item = [&](int action, const char* text) {
        const float iw = std::max(ih, gowc::platform::ui::action_icon_width(action, set, ih));
        // the overlay draws the icon ih high in a box ih / 1.22 high (pc_overlay.cpp), centred
        const float bh = ih / 1.22f;
        ov::add_icon(action, x / kW, (cy - bh * 0.5f) / kH, (x + iw) / kW, (cy + bh * 0.5f) / kH, alpha);
        x += iw + 10.0f;
        ov::add_text(text, x / kW, cy / kH, cap / kH, alpha);
        x += gowc::platform::ui::text_width(text, cap) + 34.0f;
    };
    item(bd::kCross, "= Select");
    item(bd::kTriangle, "= Controls");
    item(bd::kSquare, "= Game Copy");
    if (!update.empty()) item(bd::kSelect, update.c_str());
}

// ---- input: the SDK pad (XInput pad 0, the port's keyboard map, GOWC_PADSCRIPT) plus Esc

bool g_input_resync = false;   // after the game-copy dialogs: what is held now counts as pressed before

Input read_input(Menu& m) {
    static bool was_cross = false, was_circle = false, was_esc = false, was_triangle = false, was_square = false,
                was_select = false;
    Input in;
    // (k20) whether a PC screen was open before this read: the pad read runs it (pc_menu::poll), and the Esc that
    // closes it there must not also quit the launcher below
    const bool screen_was_open = gowc::platform::pc_menu::is_open();
    CellPadData pad{};
    if (cellPadGetData(0, &pad) == 0 && pad.len > 0) {
        const u32 d1 = pad.button[2], d2 = pad.button[3];
        in.up = d1 & 0x10;
        in.right = d1 & 0x20;
        in.down = d1 & 0x40;
        in.left = d1 & 0x80;
        in.lx = (int(pad.button[6]) * 2 - 255) / 255.0f;   // FWInput: (byte * 2 - 255) / 255
        in.ly = (int(pad.button[7]) * 2 - 255) / 255.0f;
        // cross (Space / K on the keyboard), start (Enter) picks; circle (L) goes back
        in.cross = edge((d2 & 0x40) || (d1 & 0x08), was_cross);
        in.circle = edge(d2 & 0x20, was_circle);
        in.controls = edge(d2 & 0x10, was_triangle);   // (PC feature) triangle: the CONTROLS screen
        in.copy = edge(d2 & 0x80, was_square);          // (PC feature) square: change the game copy
        in.update = edge(d1 & 0x01, was_select);        // (PC feature) select: update the port
    }
    const HWND w = HWND(gowc::platform::window::hwnd());
    const bool focus = !gowc::harness::script_only() && w && GetForegroundWindow() == w;
    // (PC feature) Esc closes the controls screen when it is open (platform/pc_menu.cpp), not the launcher
    // PC harness: bindings::key_down(VK_ESCAPE, focus) also honours injected Esc when unfocused / script_only
    const bool esc = gowc::platform::bindings::key_down(VK_ESCAPE, focus);
    if (screen_was_open || gowc::platform::pc_menu::is_open()) {
        was_esc = true;
        // (k20) and the cross / start that closed it (on its Close row) must not pick SETTINGS again: what is
        // held counts as pressed before (edge() above already took it in)
        in.cross = in.circle = in.controls = in.copy = in.update = false;
    }
    in.quit_key = edge(esc, was_esc);
    if (g_input_resync) {   // (a key or button still down from the dialogs starts nothing)
        g_input_resync = false;
        return Input{};
    }
    (void)m;
    return in;
}

// ---- music: bootloader.wav, looped, through the Windows wave mapper

std::vector<u8> g_music;

// PC test aid GOWC_MUTE=1 / GOWC_HEADLESS, as sdk/audio.cpp's: no sound device is touched (the harness runner sets
// GOWC_MUTE for its runs). Off: nothing changes.
bool music_muted() {
    static const bool muted = [] {
        const char* mute = std::getenv("GOWC_MUTE");
        return std::getenv("GOWC_HEADLESS") != nullptr || (mute && *mute && *mute != '0');
    }();
    return muted;
}

void start_music() {
    if (music_muted()) return;
    if (!read_file(std::string(kData) + "bootloader.wav", g_music)) {
        std::fprintf(stderr, "gamesel: no data/bootloader.wav, no music\n");
        return;
    }
    PlaySoundA(reinterpret_cast<LPCSTR>(g_music.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP | SND_NODEFAULT);
}

void set_music_volume(float v) {   // the PS3 set SCREAM groups 1 and 6 to (1 - |black|) * 1024
    if (music_muted()) return;
    const DWORD q = DWORD(std::clamp(v, 0.0f, 1.0f) * 0xffff);
    waveOutSetVolume(nullptr, q | q << 16);
}

// ---- starting a game (the PS3: sys_game_process_exitspawn2("/dev_bdvd/PS3_GAME/USRDIR/GOW1.self", ...))

// `exit_code`: waits for the game and gives its exit code (--launch)
bool start_game(int which, DWORD* exit_code = nullptr) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path(exe);
    path = path.substr(0, path.find_last_of(L"\\/") + 1) + (which == 0 ? L"gow1.exe" : L"gow2.exe");
    std::wstring cmd = L"\"" + path + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    // same working directory and environment as this launcher (nullptr = inherit)
    if (!CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        std::fprintf(stderr, "gamesel: could not start %ls (error %lu)\n", path.c_str(), GetLastError());
        return false;
    }
    std::fprintf(stderr, "gamesel: started %ls (pid %lu)\n", path.c_str(), pi.dwProcessId);
    if (exit_code) {
        AllowSetForegroundWindow(pi.dwProcessId);
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, exit_code);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

// ---- (PC feature) the game copy: this launcher again, which finds the new copy (GOWC_DISC, set by the choice)

[[noreturn]] void restart() {
    PlaySoundA(nullptr, nullptr, 0);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        std::fprintf(stderr, "gamesel: restarted with the new game copy (pid %lu)\n", pi.dwProcessId);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        std::fprintf(stderr, "gamesel: could not restart (error %lu)\n", GetLastError());
    }
    std::fflush(stderr);
    ExitProcess(0);
}

// ---- display: two display buffers in RSX local memory, flipped through the GCM FIFO

struct Display {
    CellGcmContextData* ctx = nullptr;
    u8* buf[2] = {};
    u32 back = 0;
};

bool init_display(Display& d) {
    void* io = gowc::sdk::memalign(0x100000, 0x100000);
    bep<CellGcmContextData> ctx;
    if (!io || _cellGcmInitBody(&ctx, 0x80000, 0x100000, io) != 0) return false;
    d.ctx = ctx.get();
    CellGcmConfig cfg{};
    cellGcmGetConfiguration(&cfg);
    u8* local = static_cast<u8*>(cfg.localAddress.get());
    for (u32 i = 0; i < 2; ++i) {
        const u32 off = i * 0x400000;   // 1280 * 720 * 4 = 0x384000
        d.buf[i] = local + off;
        std::memset(d.buf[i], 0, size_t(kPitch) * kH);
        cellGcmSetDisplayBuffer(u8(i), off, kPitch, kW, kH);
    }
    cellGcmSetFlipMode(1);   // vsync
    return true;
}

void flip(Display& d) {
    cellGcmResetFlipStatus();
    cellGcmSetFlip(d.ctx, d.back);
    cellGcmFlush(d.ctx);
    while (cellGcmGetFlipStatus() != 0) Sleep(1);   // shown (the backend has copied the buffer)
    d.back ^= 1;
}

}  // namespace

// (PC feature) "--launch gow1" / "--launch gow2" (or --launch=gow1): that game straight away, without the menu; this
// process ends with it and passes on its exit code. -1: not asked for, -2: no such game
static int launch_arg(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const char* v = std::strncmp(argv[i], "--launch=", 9) == 0                ? argv[i] + 9
                        : std::strcmp(argv[i], "--launch") == 0 && i + 1 < argc ? argv[i + 1]
                                                                                 : nullptr;
        if (v) return std::strcmp(v, "gow1") == 0 ? 0 : std::strcmp(v, "gow2") == 0 ? 1 : -2;
    }
    return -1;
}

int main(int argc, char** argv) {
    gowc::game_copy::read_args(argc, argv);   // (PC feature) --game <path>
    if (const int which = launch_arg(argc, argv); which != -1) {
        DWORD code = 1;
        if (which < 0) {
            std::fprintf(stderr, "gamesel: --launch takes gow1 or gow2\n");
            return 2;
        }
        start_game(which, &code);
        return int(code);
    }
    gowc::arena::init();
    gowc::harness::start(0);   // PC harness: TCP control server when GOWC_HARNESS is set
    gowc::log("[gamesel] version %s\n", gowc::updater::version());
    gowc::updater::clean_old();     // (PC feature) what the last update left behind
    gowc::updater::start_check();   // (PC feature) a newer release? (in the background)
    if (!gowc::game_copy::ensure()) return 0;   // the player's game copy (platform/game_copy.h); none: quit
    gowc::sdk::libc_init();

    static const char* kItems[4] = {"gow_i1080.gtf", "gow_ii1080.gtf", "gow_bonus1080.gtf", "gow_credits1080.gtf"};
    static Image items[4], overlay;
    for (int i = 0; i < 4; ++i)
        if (!load_gtf(kItems[i], items[i])) {
            std::fprintf(stderr, "gamesel: cannot read data/%s from the game copy\n", kItems[i]);
            MessageBoxW(nullptr, L"The game-select pictures (PS3_GAME\\USRDIR\\data\\gow_*1080.gtf) could not be read "
                        L"from your game copy. Choose the copy again.", L"God of War Collection", MB_ICONERROR);
            if (gowc::game_copy::choose(nullptr)) restart();
            return 1;
        }
    if (!load_gtf("gow_bonusoverlay1080.gtf", overlay)) {
        std::fprintf(stderr, "gamesel: cannot read data/gow_bonusoverlay1080.gtf from the game copy\n");
        return 1;
    }
    {   // (PC feature, k20) CREDITS becomes SETTINGS in all four pictures (kept as they are when not found)
        uint8_t* pics[4] = {items[0].texels.data(), items[1].texels.data(), items[2].texels.data(), items[3].texels.data()};
        gowc::gamesel::credits_to_settings(pics, kPitch);
    }
    static Image items_pc[4];   // (PC feature) the pictures with their baked button hint painted over
    for (int i = 0; i < 4; ++i) {
        items_pc[i] = items[i];
        erase_hint(items_pc[i]);
    }

    // (PC feature) Add to Steam, a row of the PC Settings screen (gamesel/steam_shortcut.h); no Steam here: no row
    // (not under RecompLauncher, which makes the shortcuts itself: this one writes into Steam's own folder)
    if (!gowc::data_dir::under_launcher() &&
        gowc::gamesel::steam::init([](const char* p, std::vector<uint8_t>& out) { return read_file(p, out); }))
        gowc::platform::pc_menu::add_extra_row({"Add to Steam", gowc::gamesel::steam::value, gowc::gamesel::steam::press});

    cellPadInit(4);
    Display disp;
    if (!init_display(disp)) {
        std::fprintf(stderr, "gamesel: display init failed\n");
        return 1;
    }
    start_music();

    Menu m;
    LARGE_INTEGER freq, t0, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    u64 steps = 0;
    while (!m.quit) {
        // the menu's fades count 60 Hz frames: run as many steps as 60 Hz wall time asks for
        QueryPerformanceCounter(&now);
        const u64 due = u64((now.QuadPart - t0.QuadPart) * 60 / freq.QuadPart) + 1;
        for (int n = 0; steps < due && n < 4 && !m.quit && !m.change_copy && !m.do_update; ++n, ++steps) update(m, read_input(m));
        if (steps < due) steps = due;   // (fell behind: drop the rest)
        if (m.change_copy) {   // (PC feature) square: the game-copy dialogs over the window; a new copy: start again
            m.change_copy = false;
            if (gowc::game_copy::choose(gowc::platform::window::hwnd())) restart();
            g_input_resync = true;
            QueryPerformanceCounter(&t0);   // (the fades go on from where they were)
            steps = 0;
        }
        if (m.do_update) {   // (PC feature) select: download and install the newer release; on success it restarts
            m.do_update = false;
            if (!gowc::updater::newer_version().empty()) {
                gowc::updater::install(gowc::platform::window::hwnd());
                g_input_resync = true;
                QueryPerformanceCounter(&t0);
                steps = 0;
            }
        }
        set_music_volume(1.0f - std::fabs(m.black));
        const bool ps_icons = gowc::platform::bindings::icon_set() == 3;
        render(m, ps_icons ? items : items_pc, overlay, disp.buf[disp.back]);
        // (PC feature) the hints, faded like the pictures (their fade, the bonus overlay's darkening, the black)
        const float fade = 1.0f - std::fabs(m.black);
        add_hints((1.0f - m.leave) * fade, std::fabs(m.overlay) * fade);
        flip(disp);
    }
    PlaySoundA(nullptr, nullptr, 0);
    if (m.launch >= 0 && !start_game(m.launch)) return 1;
    std::fflush(stderr);
    ExitProcess(0);   // the RSX / window threads are still running
}
