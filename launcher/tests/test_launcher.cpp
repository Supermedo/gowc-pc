#include "controls.hpp"
#include "embedded_assets.hpp"
#include "game_copy.hpp"
#include "game_settings.hpp"
#include "paths.hpp"
#include "proton.hpp"
#include "steam.hpp"
#include "steam_art.hpp"
#include "theme.hpp"
#include "updater.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

int g_tests_run = 0;
int g_tests_failed = 0;

#define CHECK(cond)                                                                         \
    do {                                                                                    \
        if (!(cond)) {                                                                      \
            std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "] " #cond << "\n";     \
            ++g_tests_failed;                                                               \
            return;                                                                         \
        }                                                                                   \
    } while (0)

#define RUN_TEST(fn)                                                \
    do {                                                            \
        int before = g_tests_failed;                                \
        ++g_tests_run;                                              \
        fn();                                                       \
        if (g_tests_failed == before) {                             \
            std::cout << "  [PASS] " #fn "\n";                      \
        } else {                                                    \
            std::cout << "  [FAIL] " #fn "\n";                      \
        }                                                           \
    } while (0)

std::atomic<uint64_t> g_temp_seq{0};

struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& name) {
        const uint64_t seq = g_temp_seq.fetch_add(1, std::memory_order_relaxed);
#ifndef _WIN32
        const long pid = static_cast<long>(::getpid());
#else
        const long pid = 0;
#endif
        path = fs::temp_directory_path() /
               ("gowc_cpp_test_" + name + "_" + std::to_string(pid) + "_" + std::to_string(seq));
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

std::vector<uint8_t> make_sfo(const std::string& title_id, const std::string& title) {
    // Minimal valid PARAM.SFO binary
    std::string keys;
    uint16_t k0 = 0;
    keys += "TITLE";
    keys.push_back('\0');
    uint16_t k1 = static_cast<uint16_t>(keys.size());
    keys += "TITLE_ID";
    keys.push_back('\0');
    while (keys.size() % 4 != 0) keys.push_back('\0');

    std::string vals;
    uint32_t d0 = 0;
    vals += title;
    vals.push_back('\0');
    uint32_t len0 = static_cast<uint32_t>(title.size() + 1);
    while (vals.size() % 4 != 0) vals.push_back('\0');

    uint32_t d1 = static_cast<uint32_t>(vals.size());
    vals += title_id;
    vals.push_back('\0');
    uint32_t len1 = static_cast<uint32_t>(title_id.size() + 1);
    while (vals.size() % 4 != 0) vals.push_back('\0');

    uint32_t keys_off = 20 + 2 * 16;
    uint32_t data_off = keys_off + static_cast<uint32_t>(keys.size());
    std::vector<uint8_t> out(data_off + vals.size(), 0);

    auto w16 = [&](size_t o, uint16_t v) { out[o] = v & 0xFF; out[o + 1] = (v >> 8) & 0xFF; };
    auto w32 = [&](size_t o, uint32_t v) {
        out[o] = v & 0xFF; out[o + 1] = (v >> 8) & 0xFF;
        out[o + 2] = (v >> 16) & 0xFF; out[o + 3] = (v >> 24) & 0xFF;
    };

    out[0] = 0x00; out[1] = 'P'; out[2] = 'S'; out[3] = 'F';
    w32(4, 0x00000101);
    w32(8, keys_off);
    w32(12, data_off);
    w32(16, 2);

    // Entry 0: TITLE
    w16(20 + 0, k0); w16(20 + 2, 0x0204); w32(20 + 4, len0); w32(20 + 8, len0); w32(20 + 12, d0);
    // Entry 1: TITLE_ID
    w16(36 + 0, k1); w16(36 + 2, 0x0204); w32(36 + 4, len1); w32(36 + 8, len1); w32(36 + 12, d1);

    std::memcpy(out.data() + keys_off, keys.data(), keys.size());
    std::memcpy(out.data() + data_off, vals.data(), vals.size());
    return out;
}

std::vector<uint8_t> make_valid_gtf() {
    std::vector<uint8_t> gtf(0x30, 0);
    gtf[0x18] = 0xA5;
    gtf[0x20] = (1280 >> 8) & 0xFF; gtf[0x21] = 1280 & 0xFF;
    gtf[0x22] = (720 >> 8) & 0xFF;  gtf[0x23] = 720 & 0xFF;
    gtf[0x28] = 0; gtf[0x29] = 0; gtf[0x2A] = (5120 >> 8) & 0xFF; gtf[0x2B] = 5120 & 0xFF;
    return gtf;
}

void write_bytes(const fs::path& p, const std::vector<uint8_t>& b) {
    fs::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void create_fake_ps3_copy(const fs::path& root, const std::string& title_id, bool valid_gtf = true, bool include_psarc = true) {
    write_bytes(root / "PS3_GAME" / "PARAM.SFO", make_sfo(title_id, "God of War Collection"));
    auto gtf = valid_gtf ? make_valid_gtf() : std::vector<uint8_t>(0x30, 0xDE);
    write_bytes(root / "PS3_GAME" / "USRDIR" / "data" / "gow_i1080.gtf", gtf);
    fs::create_directories(root / "PS3_GAME" / "USRDIR" / "GOW1" / "exec");
    fs::create_directories(root / "PS3_GAME" / "USRDIR" / "GOW2" / "exec");
    if (include_psarc) {
        write_bytes(root / "PS3_GAME" / "USRDIR" / "GOW1" / "exec" / "gow1.psarc", {1, 2, 3, 4});
        write_bytes(root / "PS3_GAME" / "USRDIR" / "GOW2" / "exec" / "gow2.psarc", {5, 6, 7, 8});
    }
}

// Build a valid minimal ISO 9660 disc image containing PS3_GAME tree for unit testing.
void write_synthetic_iso(const fs::path& iso_path) {
    constexpr uint32_t kSec = 2048;
    // Layout:
    // 16: PVD, 17: Terminator
    // 18: root dir (contains PS3_GAME)
    // 19: PS3_GAME dir (contains PARAM.SFO, USRDIR)
    // 20: USRDIR dir (contains data, GOW1, GOW2)
    // 21: data dir (contains gow_i1080.gtf)
    // 22: GOW1 dir (contains exec)
    // 23: GOW1/exec dir (contains gow1.psarc)
    // 24: GOW2 dir (contains exec)
    // 25: GOW2/exec dir (contains gow2.psarc)
    // 26: PARAM.SFO data
    // 27: gow_i1080.gtf data
    // 28: gow1.psarc data
    // 29: gow2.psarc data
    std::vector<uint8_t> img(30 * kSec, 0);

    auto w32le = [&](uint8_t* p, uint32_t v) {
        p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF;
    };
    auto w16le = [&](uint8_t* p, uint16_t v) {
        p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF;
    };

    auto add_dir_entry = [&](uint32_t dir_sec, size_t& off, const std::string& name, uint32_t extent, uint32_t size, bool is_dir) {
        uint8_t len = static_cast<uint8_t>(33 + name.size() + ((name.size() % 2 == 0) ? 1 : 0));
        uint8_t* r = img.data() + dir_sec * kSec + off;
        r[0] = len;
        w32le(r + 2, extent);
        w32le(r + 10, size);
        r[25] = is_dir ? 0x02 : 0x00;
        r[32] = static_cast<uint8_t>(name.size());
        std::memcpy(r + 33, name.data(), name.size());
        off += len;
    };

    // PVD at sector 16
    uint8_t* pvd = img.data() + 16 * kSec;
    pvd[0] = 1;
    std::memcpy(pvd + 1, "CD001", 5);
    pvd[6] = 1;
    w16le(pvd + 128, kSec);
    pvd[156] = 34;
    w32le(pvd + 156 + 2, 18);
    w32le(pvd + 156 + 10, kSec);
    pvd[156 + 25] = 0x02;

    // Terminator at sector 17
    uint8_t* term = img.data() + 17 * kSec;
    term[0] = 255;
    std::memcpy(term + 1, "CD001", 5);

    auto sfo = make_sfo("BCUS98229", "God of War Collection");
    auto gtf = make_valid_gtf();
    std::memcpy(img.data() + 26 * kSec, sfo.data(), sfo.size());
    std::memcpy(img.data() + 27 * kSec, gtf.data(), gtf.size());
    img[28 * kSec] = 0x50;
    img[29 * kSec] = 0x51;

    size_t o = 0;
    add_dir_entry(18, o, "PS3_GAME", 19, kSec, true);

    o = 0;
    add_dir_entry(19, o, "PARAM.SFO;1", 26, static_cast<uint32_t>(sfo.size()), false);
    add_dir_entry(19, o, "USRDIR", 20, kSec, true);

    o = 0;
    add_dir_entry(20, o, "data", 21, kSec, true);
    add_dir_entry(20, o, "GOW1", 22, kSec, true);
    add_dir_entry(20, o, "GOW2", 24, kSec, true);

    o = 0;
    add_dir_entry(21, o, "gow_i1080.gtf;1", 27, static_cast<uint32_t>(gtf.size()), false);

    o = 0;
    add_dir_entry(22, o, "exec", 23, kSec, true);

    o = 0;
    add_dir_entry(23, o, "gow1.psarc;1", 28, 16, false);

    o = 0;
    add_dir_entry(24, o, "exec", 25, kSec, true);

    o = 0;
    add_dir_entry(25, o, "gow2.psarc;1", 29, 16, false);

    write_bytes(iso_path, img);
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

void test_paths_wine_conversion() {
    CHECK(gowc::linux_to_wine_path("/home/deck/Games/GoW") == "Z:\\home\\deck\\Games\\GoW");
    CHECK(gowc::linux_to_wine_path("/") == "Z:\\");
    CHECK(gowc::linux_to_wine_path("D:/Games/GOW") == "D:\\Games\\GOW");
    CHECK(gowc::wine_to_linux_path("Z:\\home\\deck\\Games\\GoW") == fs::path("/home/deck/Games/GoW"));
    CHECK(gowc::wine_to_linux_path("z:/mnt/sd/disc.iso") == fs::path("/mnt/sd/disc.iso"));
}

void test_paths_binaries_and_sync() {
    TempDir td("sync");
    fs::path game_dir = td.path / "game";
    fs::path bundled = td.path / "bundled";
    fs::create_directories(game_dir);
    fs::create_directories(bundled);

    CHECK(!gowc::has_windows_binaries(game_dir));
    write_bytes(bundled / "gamesel.exe", {'M', 'Z'});
    write_bytes(bundled / "gow1.exe", {'M', 'Z'});
    write_bytes(bundled / "gow2.exe", {'M', 'Z'});
    write_bytes(bundled / "gowc-launcher.exe", {'M', 'Z'});  // M3: must NOT sync launcher onto itself
    write_bytes(bundled / "gowc.ini", {'b', 'a', 'd'});      // protected: must NOT overwrite

    write_bytes(game_dir / "gowc.ini", {'k', 'e', 'e', 'p'});

    gowc::AppPaths p;
    p.game_dir = game_dir;
    p.icons_dir = td.path / "icons";
    p.umu_dir = td.path / "umu";
    p.bundled_win_dir = bundled;

    auto res = gowc::sync_bundled_files(p, false);
    CHECK(res.synced);
    CHECK(res.has_binaries);
    CHECK(gowc::has_windows_binaries(game_dir));
    CHECK(!fs::exists(game_dir / "gowc-launcher.exe"));  // M3: launcher exe excluded

    // M3: syncing bundled_win_dir == game_dir is a safe no-op
    p.bundled_win_dir = game_dir;
    auto self_res = gowc::sync_bundled_files(p, true);
    CHECK(!self_res.synced);
    // Verify embedded 256x256 PNG icons were synced even without bundled_icons_dir (M11)
    CHECK(fs::is_regular_file(p.icons_dir / "gamesel_256.png"));
    CHECK(fs::is_regular_file(p.icons_dir / "gow1_256.png"));
    CHECK(fs::is_regular_file(p.icons_dir / "gow2_256.png"));

    std::ifstream in(game_dir / "gowc.ini");
    std::string keep;
    std::getline(in, keep);
    CHECK(keep == "keep");
}

void test_game_copy_folder_validation() {
    TempDir td("folder");
    fs::path valid_dir = td.path / "BCUS98229";
    create_fake_ps3_copy(valid_dir, "BCUS98229", true, true);

    auto r = gowc::validate_pick(valid_dir);
    CHECK(r.ok);
    CHECK(r.title_id == "BCUS98229");
    CHECK(r.title == "God of War Collection");
    CHECK(r.is_expected_region);
    CHECK(r.location && !r.location->is_iso);

    // Selecting PS3_GAME subdirectory resolves to parent
    auto r_sub = gowc::validate_pick(valid_dir / "PS3_GAME");
    CHECK(r_sub.ok);
    CHECK(r_sub.location && r_sub.location->root == fs::weakly_canonical(valid_dir));

    // Encrypted GTF rejected
    fs::path enc_dir = td.path / "Encrypted";
    create_fake_ps3_copy(enc_dir, "BCUS98229", false, true);
    auto r_enc = gowc::validate_pick(enc_dir);
    CHECK(!r_enc.ok);
    CHECK(r_enc.problem.find("encrypted") != std::string::npos);

    // Missing PSARC rejected
    fs::path inc_dir = td.path / "Incomplete";
    create_fake_ps3_copy(inc_dir, "BCUS98229", true, false);
    auto r_inc = gowc::validate_pick(inc_dir);
    CHECK(!r_inc.ok);
    CHECK(r_inc.problem.find("gow1.psarc") != std::string::npos);

    // Non-US region warns
    fs::path eu_dir = td.path / "BCES00791";
    create_fake_ps3_copy(eu_dir, "BCES00791", true, true);
    auto r_eu = gowc::validate_pick(eu_dir);
    CHECK(r_eu.ok);
    CHECK(!r_eu.is_expected_region);
}

void test_game_copy_iso_validation() {
    TempDir td("iso");
    fs::path iso = td.path / "GodOfWarCollection.iso";
    write_synthetic_iso(iso);

    auto r = gowc::validate_pick(iso);
    CHECK(r.ok);
    CHECK(r.location && r.location->is_iso);
    CHECK(r.title_id == "BCUS98229");
    CHECK(r.title == "God of War Collection");
}

void test_gowc_ini_roundtrip() {
    TempDir td("ini");
    fs::path game_dir = td.path / "game";
    fs::create_directories(game_dir);

    // Pre-existing file with UTF-8 BOM and comments
    std::string initial = "\xEF\xBB\xBF# User comment\r\nfullscreen=1\r\ndisc=Z:\\old\\path\r\n";
    gowc::atomic_write_bytes(game_dir / "gowc.ini", initial.data(), initial.size());

#ifdef _WIN32
    fs::path sample_disc("D:\\Games\\GOW");
    auto ini_saved = gowc::save_gowc_ini(game_dir, sample_disc, true);
    CHECK(ini_saved.has_value());
    auto kv = gowc::read_gowc_ini(game_dir);
    CHECK(kv["fullscreen"] == "1");
    CHECK(kv["updates"] == "off");
    CHECK(kv["disc"] == "D:\\Games\\GOW");

    auto configured = gowc::get_configured_disc(game_dir);
    CHECK(configured && *configured == sample_disc);
#else
    auto ini_saved = gowc::save_gowc_ini(game_dir, fs::path("/home/deck/GOW"), true);
    CHECK(ini_saved.has_value());
    auto kv = gowc::read_gowc_ini(game_dir);
    CHECK(kv["fullscreen"] == "1");
    CHECK(kv["updates"] == "off");
    CHECK(kv["disc"] == "Z:\\home\\deck\\GOW");

    auto configured = gowc::get_configured_disc(game_dir);
    CHECK(configured && *configured == fs::path("/home/deck/GOW"));
#endif

    // Verify comment preserved
    std::ifstream in(game_dir / "gowc.ini");
    std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(all.find("# User comment") != std::string::npos);

    // M1 regression: save_gowc_ini reports failure (nullopt) if destination gowc.ini is a directory
    TempDir td_fail("ini_fail");
    fs::create_directories(td_fail.path / "gowc.ini");
    auto bad_save = gowc::save_gowc_ini(td_fail.path, fs::path("/home/deck/GOW"), true);
    CHECK(!bad_save.has_value());
}

void test_game_settings_ini_roundtrip_and_preservation() {
    TempDir td("settings_ini");
    fs::path game_dir = td.path / "game";
    fs::create_directories(game_dir);

    // Defaults when settings.ini does not exist yet
    auto def = gowc::load_game_settings(game_dir);
    CHECK(!def.fullscreen);
    CHECK(def.texture_filter == 2);
    CHECK(def.window_width == 1280 && def.window_height == 720);
    CHECK(def.vsync && !def.unlocked_fps && def.max_fps == 0);
    CHECK(def.render_scale == 1 && def.upscaler == 0 && def.upscale_mode == 1 && def.sharpness == 3);
    CHECK(def.button_icons == 0 && def.vibration && def.background_audio);

    // Pre-existing settings.ini with comments, Bind.* lines, ControlsKey, and DLAA alias
    std::string initial =
        "; God of War Collection PC settings\r\n"
        "Fullscreen=1\r\n"
        "Upscaler=FSR\r\n"
        "UpscaleMode=DLAA\r\n"
        "Sharpness=7\r\n"
        "CustomFutureKey=42\r\n"
        "; controls (PC): Bind.<PS3 input>=key,key,controller\r\n"
        "ButtonIcons=3\r\n"
        "ControlsKey=F2\r\n"
        "Bind.Cross=Space,Enter,A\r\n";
    gowc::atomic_write_bytes(game_dir / "settings.ini", initial.data(), initial.size());

    auto loaded = gowc::load_game_settings(game_dir);
    CHECK(loaded.fullscreen);
    CHECK(loaded.upscaler == 2);
    CHECK(loaded.upscale_mode == 0);  // DLAA alias -> Native (0)
    CHECK(loaded.sharpness == 7);
    CHECK(loaded.button_icons == 3);

    // Modify several values and save back atomically
    loaded.unlocked_fps = true;
    loaded.max_fps = 90;
    loaded.window_width = 1280;
    loaded.window_height = 800;
    loaded.render_scale = 2;
    loaded.upscale_mode = 2;  // Balanced
    CHECK(gowc::save_game_settings(game_dir, loaded));

    auto reloaded = gowc::load_game_settings(game_dir);
    CHECK(reloaded == loaded);

    // Verify comments, ControlsKey, Bind.*, and unknown keys were preserved untouched
    std::ifstream in(game_dir / "settings.ini", std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(raw.find("Upscaler=FSR\r\n") != std::string::npos);
    CHECK(raw.find("UpscaleMode=Balanced\r\n") != std::string::npos);
    CHECK(raw.find("MaxFPS=90\r\n") != std::string::npos);
    CHECK(raw.find("CustomFutureKey=42\r\n") != std::string::npos);
    CHECK(raw.find("ControlsKey=F2\r\n") != std::string::npos);
    CHECK(raw.find("Bind.Cross=Space,Enter,A\r\n") != std::string::npos);
    CHECK(raw.find("; controls (PC)") != std::string::npos);

    // Upscaler availability gating (DLSS requires NVIDIA GPU + gowc_ngx.dll + nvngx_dlss.dll; FSR requires FidelityFX DLLs)
    auto av_none = gowc::detect_upscaler_availability(game_dir, false);
    CHECK(!av_none.dlss && !av_none.fsr);
    CHECK(gowc::available_upscalers(av_none).size() == 1);
    CHECK(gowc::effective_upscaler(1, av_none) == 0);
    CHECK(gowc::effective_upscaler(2, av_none) == 0);

    write_bytes(game_dir / "amd_fidelityfx_loader_dx12.dll", {'M', 'Z'});
    write_bytes(game_dir / "amd_fidelityfx_upscaler_dx12.dll", {'M', 'Z'});
    auto av_fsr = gowc::detect_upscaler_availability(game_dir, false);
    CHECK(!av_fsr.dlss && av_fsr.fsr);
    CHECK(gowc::available_upscalers(av_fsr) == std::vector<int>({0, 2}));
    CHECK(gowc::effective_upscaler(1, av_fsr) == 0);
    CHECK(gowc::effective_upscaler(2, av_fsr) == 2);

    // Even with DLSS DLLs present, non-NVIDIA GPU cannot select DLSS; NVIDIA GPU can
    write_bytes(game_dir / "gowc_ngx.dll", {'M', 'Z'});
    write_bytes(game_dir / "nvngx_dlss.dll", {'M', 'Z'});
    auto av_no_nv = gowc::detect_upscaler_availability(game_dir, false);
    CHECK(!av_no_nv.dlss && av_no_nv.fsr);
    auto av_nv = gowc::detect_upscaler_availability(game_dir, true);
    CHECK(av_nv.dlss && av_nv.fsr);
    CHECK(gowc::available_upscalers(av_nv) == std::vector<int>({0, 1, 2}));

    // Low 13: step_window_size from custom 1920x1200 steps UP to 2560x1440 (not down to 1920x1080)
    gowc::GameSettings custom_res;
    custom_res.window_width = 1920;
    custom_res.window_height = 1200;
    gowc::step_window_size(custom_res, 1);
    CHECK(custom_res.window_width == 2560 && custom_res.window_height == 1440);

    // Low 14: out-of-range ButtonIcons resets to 0 (Auto) like upstream input_bindings.cpp
    std::string bad_bi = "ButtonIcons=9\r\n";
    gowc::atomic_write_bytes(game_dir / "settings.ini", bad_bi.data(), bad_bi.size());
    CHECK(gowc::load_game_settings(game_dir).button_icons == 0);

    // M2 regression: single-key patch updates ONLY that key without reverting concurrent edits to other keys
    std::string concurrent_ini = "Fullscreen=0\r\nVSync=0\r\nBind.Cross=Space,Enter,A\r\n";
    gowc::atomic_write_bytes(game_dir / "settings.ini", concurrent_ini.data(), concurrent_ini.size());
    gowc::GameSettings cached;
    cached.fullscreen = true;
    cached.vsync = true;  // stale cached value
    CHECK(gowc::save_game_setting_patch(game_dir, gowc::serialize_setting_row("gs_fullscreen", cached)));
    auto patched = gowc::load_game_settings(game_dir);
    CHECK(patched.fullscreen == true);
    CHECK(patched.vsync == false);  // Concurrent VSync=0 edit preserved!

    // Custom inline resolution & Max FPS parsers (clamping + flexible separators + validation)
    auto r1 = gowc::parse_custom_window_size("1600x900");
    CHECK(r1 && r1->first == 1600 && r1->second == 900);
    auto r2 = gowc::parse_custom_window_size(" 2560 X 1080 ");
    CHECK(r2 && r2->first == 2560 && r2->second == 1080);
    auto r3 = gowc::parse_custom_window_size("1920, 1200");
    CHECK(r3 && r3->first == 1920 && r3->second == 1200);
    auto r4 = gowc::parse_custom_window_size("100x100");
    CHECK(r4 && r4->first == 320 && r4->second == 240);  // clamped to min bounds
    auto r5 = gowc::parse_custom_window_size("9999x9999");
    CHECK(r5 && r5->first == 7680 && r5->second == 4320);  // clamped to max bounds
    CHECK(!gowc::parse_custom_window_size("1920"));
    CHECK(!gowc::parse_custom_window_size("1920x"));
    CHECK(!gowc::parse_custom_window_size("abcx720"));
    CHECK(!gowc::parse_custom_window_size("1280x720px"));

    auto f1 = gowc::parse_custom_max_fps("75");
    CHECK(f1 && *f1 == 75);
    auto f2 = gowc::parse_custom_max_fps(" 144 fps ");
    CHECK(f2 && *f2 == 144);
    auto f3 = gowc::parse_custom_max_fps("auto");
    CHECK(f3 && *f3 == 0);
    auto f4 = gowc::parse_custom_max_fps("0");
    CHECK(f4 && *f4 == 0);
    auto f5 = gowc::parse_custom_max_fps("9999");
    CHECK(f5 && *f5 == 1000);  // clamped to max bound
    CHECK(!gowc::parse_custom_max_fps(""));
    CHECK(!gowc::parse_custom_max_fps("-60"));
    CHECK(!gowc::parse_custom_max_fps("120hz"));

    // H3 regression: unreadable existing settings.ini is NOT overwritten
    TempDir td_unr("settings_unr");
    fs::create_directories(td_unr.path / "settings.ini");  // directory cannot be opened/read as regular file
    CHECK(!gowc::save_game_settings(td_unr.path, cached));
}

void test_proton_detection_ranking_and_env() {
    TempDir td("proton");
    // Env cleanup restores GOWC_ORIG_* and drops APPDIR
    std::map<std::string, std::string> dirty_env = {
        {"APPDIR", "/tmp/.mount_gowc"},
        {"APPIMAGE", "/home/user/gowc.AppImage"},
        {"PATH", "/tmp/.mount_gowc/usr/bin:/usr/bin:/bin"},
        {"GOWC_ORIG_LD_LIBRARY_PATH", ""},
        {"LD_LIBRARY_PATH", "/tmp/.mount_gowc/usr/lib"},
    };
    auto clean = gowc::clean_host_env(dirty_env);
    CHECK(clean.count("APPDIR") == 0);
    CHECK(clean.count("APPIMAGE") == 0);
    CHECK(clean.count("LD_LIBRARY_PATH") == 0);
    CHECK(clean["PATH"] == "/usr/bin:/bin");

#ifdef _WIN32
    auto runners = gowc::detect_proton_runners();
    CHECK(runners.size() == 1);
    CHECK(runners[0].kind == "native");
    auto lc = gowc::build_launch_command(td.path / "gow1.exe", runners[0], td.path / "prefix",
                                         std::nullopt, std::nullopt, fs::path("D:\\Games\\GOW"));
    CHECK(lc.argv.size() == 1);
    CHECK(lc.argv[0] == (td.path / "gow1.exe").string());
    CHECK(lc.env["GOWC_NO_UPDATE"] == "1");
    CHECK(lc.env.count("STEAM_COMPAT_MOUNTS") == 0);
#else
    fs::path steam = td.path / "Steam";
    fs::path ge = steam / "compatibilitytools.d" / "GE-Proton9-22";
    fs::path cachy = steam / "compatibilitytools.d" / "proton-cachyos-9.0";
    fs::path exp = steam / "steamapps" / "common" / "Proton - Experimental";
    fs::path p9 = steam / "steamapps" / "common" / "Proton 9.0";

    for (const auto& d : {ge, cachy, exp, p9}) {
        fs::create_directories(d);
        write_bytes(d / "proton", {'#', '!'});
    }

    auto runners = gowc::detect_proton_runners(std::vector<fs::path>{steam});
    CHECK(runners.size() == 4);
    CHECK(runners[0].kind == "proton-ge");
    CHECK(runners[0].recommended);
    CHECK(runners[1].kind == "proton-cachyos");
    CHECK(runners[2].compat_tool_id == "proton_experimental");
    CHECK(runners[3].compat_tool_id == "proton_9");

    // Launch command builder + H4 exact colon-delimited STEAM_COMPAT_MOUNTS matching
    const char* prev_scm = std::getenv("STEAM_COMPAT_MOUNTS");
    std::string saved_scm = prev_scm ? prev_scm : "";
    bool had_scm = (prev_scm != nullptr);
    ::setenv("STEAM_COMPAT_MOUNTS", "/opt/disc-backup", 1);
    auto lc = gowc::build_launch_command(td.path / "gow1.exe", runners[0], td.path / "prefix", steam,
                                         std::nullopt, fs::path("/opt/disc/GOW"));
    if (had_scm) ::setenv("STEAM_COMPAT_MOUNTS", saved_scm.c_str(), 1);
    else ::unsetenv("STEAM_COMPAT_MOUNTS");
    CHECK(lc.argv.size() == 3);
    CHECK(lc.argv[1] == "waitforexitandrun");
    CHECK(lc.env["GOWC_NO_UPDATE"] == "1");
    CHECK(lc.env["STEAM_COMPAT_DATA_PATH"] == (td.path / "prefix").string());
    // "/opt/disc-backup" must NOT suppress "/opt/disc"!
    CHECK(lc.env["STEAM_COMPAT_MOUNTS"] == "/opt/disc-backup:/opt/disc");
#endif
}

void test_steam_bvdf_lossless_roundtrip() {
    gowc::BvdfDict root;
    gowc::BvdfDict shortcuts;
    gowc::BvdfDict item;
    item.entries.emplace_back("appid", int32_t(-123456789));
    item.entries.emplace_back("AppName", std::string("God of War"));
    item.entries.emplace_back("Exe", std::string("\"/home/deck/.local/share/gowc-pc/game/gow1.exe\""));
    item.entries.emplace_back("FloatVal", 3.5f);
    item.entries.emplace_back("WideVal", gowc::BvdfWString{u"Sparta"});
    item.entries.emplace_back("ColorVal", gowc::BvdfColor{{255, 128, 64, 255}});
    item.entries.emplace_back("U64Val", uint64_t(0x1122334455667788ULL));
    item.entries.emplace_back("I64Val", int64_t(-9876543210LL));
    gowc::BvdfDict tags;
    tags.entries.emplace_back("0", std::string("God of War Collection"));
    item.entries.emplace_back("tags", std::move(tags));
    shortcuts.entries.emplace_back("0", std::move(item));
    root.entries.emplace_back("shortcuts", std::move(shortcuts));

    auto bytes1 = gowc::dump_shortcuts_vdf(root);
    std::string err;
    auto parsed = gowc::parse_shortcuts_vdf(bytes1, &err);
    CHECK(parsed.has_value());
    auto bytes2 = gowc::dump_shortcuts_vdf(*parsed);
    CHECK(bytes1 == bytes2);  // Exact byte-for-byte lossless round-trip!
}

void test_steam_appid_and_compat_mapping() {
    // Must match Python zlib.crc32((exe + app_name).encode()) | 0x80000000
    uint32_t id = gowc::compute_shortcut_appid("\"/opt/gow1.exe\"", "God of War");
    CHECK((id & 0x80000000u) != 0);

    TempDir td("steam_cfg");
    fs::path steam_root = td.path / "Steam";
    fs::create_directories(steam_root / "config");
    std::string existing_cfg =
        "\"InstallConfigStore\"\n"
        "{\n"
        "\t\"Software\"\n"
        "\t{\n"
        "\t\t\"Valve\"\n"
        "\t\t{\n"
        "\t\t\t\"Steam\"\n"
        "\t\t\t{\n"
        "\t\t\t\t\"AutoUpdateWindowEnabled\"\t\t\"0\"\n"
        "\t\t\t}\n"
        "\t\t}\n"
        "\t}\n"
        "}\n";
    gowc::atomic_write_bytes(steam_root / "config" / "config.vdf", existing_cfg.data(), existing_cfg.size());

    CHECK(gowc::set_compat_tools(steam_root, {{id, "GE-Proton9-22"}}));
    std::ifstream in(steam_root / "config" / "config.vdf");
    std::string updated((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(updated.find("AutoUpdateWindowEnabled") != std::string::npos);
    CHECK(updated.find("CompatToolMapping") != std::string::npos);
    CHECK(updated.find(std::to_string(id)) != std::string::npos);
    CHECK(updated.find("GE-Proton9-22") != std::string::npos);
}

void test_embedded_assets_and_theme() {
    auto font = gowc::embedded_cinzel_ttf();
    auto bg = gowc::embedded_backdrop_png();
    auto ic0 = gowc::embedded_gamesel_icon_png();
    auto ic1 = gowc::embedded_gow1_icon_png();
    auto ic2 = gowc::embedded_gow2_icon_png();
    CHECK(!font.empty() && font.size > 50000);
    CHECK(!bg.empty() && bg.size > 100000);
    CHECK(!ic0.empty() && ic0.size > 10000);
    CHECK(!ic1.empty() && ic1.size > 10000);
    CHECK(!ic2.empty() && ic2.size > 10000);
    CHECK(gowc::embedded_icon_for_name("God of War").data == ic1.data);
    CHECK(gowc::embedded_icon_for_name("God of War II").data == ic2.data);
    CHECK(gowc::embedded_icon_for_name("God of War Collection").data == ic0.data);

    auto decoded_ic = gowc::decode_png_memory(ic0.data, ic0.size);
    CHECK(!decoded_ic.empty() && decoded_ic.w == 256 && decoded_ic.h == 256);

    gowc::FontCache fc;
    CHECK(fc.load_embedded_default());
    CHECK(fc.ready());

    auto metrics = gowc::measure_gow_text(fc, "God of War", 32);
    CHECK(metrics.first > 50 && metrics.second > 15);

    gowc::Image canvas;
    canvas.w = 320;
    canvas.h = 120;
    canvas.pixels.assign(static_cast<size_t>(canvas.w) * canvas.h, 0xFF101018u);
    gowc::draw_gow_text(canvas.view(), fc, 160.0f, 60.0f, "God of War", 28.0f, gowc::kPaletteGold, gowc::TextAlign::Center);

    TempDir td("theme_png");
    fs::path out_png = td.path / "test_out.png";
    CHECK(gowc::save_png_file(canvas.view(), out_png, true));
    CHECK(fs::is_regular_file(out_png) && fs::file_size(out_png) > 100);
    auto reloaded = gowc::load_png_file(out_png);
    CHECK(!reloaded.empty() && reloaded.w == 320 && reloaded.h == 120);
}

void test_steam_grid_artwork_png() {
    TempDir td("steam_art");
    fs::path grid_dir = td.path / "grid";
    auto files = gowc::generate_steam_grid_artwork(grid_dir, 2147483649u, "God of War");
    CHECK(files.size() == 5);
    for (const auto& f : files) {
        CHECK(fs::is_regular_file(f));
        CHECK(fs::file_size(f) > 500);
        // Verify PNG magic signature
        std::ifstream in(f, std::ios::binary);
        uint8_t sig[8]{};
        in.read(reinterpret_cast<char*>(sig), 8);
        CHECK(sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G');
    }

    // H1 regression: existing artwork in any supported format must NOT be overwritten
    fs::path custom_grid = td.path / "custom_grid";
    fs::create_directories(custom_grid);
    fs::path custom_hero = custom_grid / "2147483650_hero.jpg";
    write_bytes(custom_hero, {0xFF, 0xD8, 0xFF, 0xE0, 0x42});
    auto files2 = gowc::generate_steam_grid_artwork(custom_grid, 2147483650u, "God of War II");
    CHECK(files2.size() == 4);
    CHECK(!fs::exists(custom_grid / "2147483650_hero.png"));
    CHECK(fs::file_size(custom_hero) == 5);
    // Re-running writes 0 new files
    auto files3 = gowc::generate_steam_grid_artwork(custom_grid, 2147483650u, "God of War II");
    CHECK(files3.empty());
}

void test_steam_vdf_depth_limit() {
    // M4 regression: deeply nested hostile binary & text VDF inputs are rejected cleanly
    std::vector<uint8_t> deep_bvdf;
    for (int i = 0; i < 80; ++i) {
        deep_bvdf.push_back(0x00);  // dict tag
        deep_bvdf.push_back('a');
        deep_bvdf.push_back(0x00);
    }
    for (int i = 0; i < 81; ++i) deep_bvdf.push_back(0x08);
    std::string berr;
    auto bparsed = gowc::parse_shortcuts_vdf(deep_bvdf, &berr);
    CHECK(!bparsed.has_value());
    CHECK(berr.find("depth") != std::string::npos);

    std::string deep_tvdf;
    for (int i = 0; i < 80; ++i) deep_tvdf += "\"a\" { ";
    for (int i = 0; i < 80; ++i) deep_tvdf += "} ";
    std::string terr;
    auto tparsed = gowc::parse_text_vdf(deep_tvdf, true, &terr);
    CHECK(!tparsed.has_value());
    CHECK(terr.find("depth") != std::string::npos);
}

void test_steam_appimage_upgrade_dedup() {
    // H4 regression: upgrading versioned God_of_War_Collection-*.AppImage updates shortcut in-place
    TempDir td("appimg_dedup");
    fs::path steam_root = td.path / "Steam";
    fs::path user_dir = steam_root / "userdata" / "123456";
    fs::create_directories(user_dir / "config");

    gowc::SteamInstallation inst;
    inst.root = steam_root;
    gowc::SteamUser user{"123456", "Tester", user_dir, user_dir / "config" / "shortcuts.vdf"};

    fs::path app_v1 = td.path / "God_of_War_Collection-0.1.4-x86_64.AppImage";
    fs::path app_v2 = td.path / "God_of_War_Collection-0.1.5-x86_64.AppImage";
    auto r1 = gowc::add_gow_shortcuts(inst, user, td.path / "game", "appimage", std::nullopt,
                                      std::nullopt, std::nullopt, true, app_v1, false);
    CHECK(r1.ok);
    auto r2 = gowc::add_gow_shortcuts(inst, user, td.path / "game", "appimage", std::nullopt,
                                      std::nullopt, std::nullopt, true, app_v2, false);
    CHECK(r2.ok);

    std::ifstream in(user.shortcuts_vdf, std::ios::binary);
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto parsed = gowc::parse_shortcuts_vdf(raw);
    CHECK(parsed.has_value());
    auto* sc = parsed->find_ci("shortcuts");
    CHECK(sc && std::holds_alternative<gowc::BvdfDict>(*sc));
    const auto& sc_dict = std::get<gowc::BvdfDict>(*sc);
    CHECK(sc_dict.entries.size() == 1);  // Updated in-place, not duplicated!
    const auto& entry = std::get<gowc::BvdfDict>(sc_dict.entries[0].second);
    const auto* exe_v = entry.find_ci("Exe");
    CHECK(exe_v && std::get<std::string>(*exe_v).find("0.1.5") != std::string::npos);

    // M1 regression: moving a disc dump outside /home replaces stale STEAM_COMPAT_MOUNTS cleanly
    fs::path game_dir = td.path / "game_sep";
    fs::create_directories(game_dir);
    auto s1 = gowc::add_gow_shortcuts(inst, user, game_dir, "separate", std::string("proton_experimental"),
                                      std::nullopt, fs::path("/srv/dumpA/GOW"), true, std::nullopt, false);
    CHECK(s1.ok);
    auto s2 = gowc::add_gow_shortcuts(inst, user, game_dir, "separate", std::string("proton_experimental"),
                                      std::nullopt, fs::path("/opt/dumpB/GOW"), true, std::nullopt, false);
    CHECK(s2.ok);
    std::ifstream in2(user.shortcuts_vdf, std::ios::binary);
    std::vector<uint8_t> raw2((std::istreambuf_iterator<char>(in2)), std::istreambuf_iterator<char>());
    auto parsed2 = gowc::parse_shortcuts_vdf(raw2);
    CHECK(parsed2.has_value());
    auto* sc2 = parsed2->find_ci("shortcuts");
    CHECK(sc2 && std::holds_alternative<gowc::BvdfDict>(*sc2));
#ifdef _WIN32
    // Windows native shortcuts must NEVER inject Linux STEAM_COMPAT_MOUNTS or Proton CompatToolMapping.
    CHECK(!s1.compat_tool_applied.has_value());
    CHECK(!s2.compat_tool_applied.has_value());
    for (const auto& [k, v] : std::get<gowc::BvdfDict>(*sc2).entries) {
        const auto& d = std::get<gowc::BvdfDict>(v);
        if (const auto* lo = d.find_ci("LaunchOptions"); lo && std::holds_alternative<std::string>(*lo)) {
            CHECK(std::get<std::string>(*lo).find("STEAM_COMPAT_MOUNTS") == std::string::npos);
        }
    }
#else
    bool saw_updated_mount = false;
    for (const auto& [k, v] : std::get<gowc::BvdfDict>(*sc2).entries) {
        const auto& d = std::get<gowc::BvdfDict>(v);
        if (const auto* lo = d.find_ci("LaunchOptions"); lo && std::holds_alternative<std::string>(*lo)) {
            const auto& los = std::get<std::string>(*lo);
            if (los.find("dumpB") != std::string::npos) {
                CHECK(los.find("dumpA") == std::string::npos);
                saw_updated_mount = true;
            }
        }
    }
    CHECK(saw_updated_mount);
#endif

    // M4 regression: Flatpak Steam rejects host "appimage" shortcut mode cleanly
    gowc::SteamInstallation fp_inst = inst;
    fp_inst.is_flatpak = true;
    auto fp_res = gowc::add_gow_shortcuts(fp_inst, user, game_dir, "appimage", std::nullopt,
                                          std::nullopt, std::nullopt, true, app_v2, false);
    CHECK(!fp_res.ok);
    CHECK(fp_res.error.find("Flatpak") != std::string::npos);
}

void test_steam_self_launcher_shortcut() {
    // Windows "self" shortcut mode: adds standalone launcher without Proton mapping and deduplicates version upgrades
    TempDir td("self_shortcut");
    fs::path steam_root = td.path / "Steam";
    fs::path user_dir = steam_root / "userdata" / "987654";
    fs::create_directories(user_dir / "config");

    gowc::SteamInstallation inst;
    inst.root = steam_root;
    gowc::SteamUser user{"987654", "WinTester", user_dir, user_dir / "config" / "shortcuts.vdf"};

    fs::path exe_v1 = td.path / "God_of_War_Collection_Launcher-0.1.5-win64.exe";
    fs::path exe_v2 = td.path / "God_of_War_Collection_Launcher-0.1.6-win64.exe";
    auto r1 = gowc::add_gow_shortcuts(inst, user, td.path / "game", "self", std::string("proton_experimental"),
                                      std::nullopt, fs::path("/opt/disc"), true, exe_v1, false);
    CHECK(r1.ok);
    CHECK(!r1.compat_tool_applied.has_value());

    auto r2 = gowc::add_gow_shortcuts(inst, user, td.path / "game", "self", std::string("proton_experimental"),
                                      std::nullopt, fs::path("/opt/disc"), true, exe_v2, false);
    CHECK(r2.ok);
    CHECK(!r2.compat_tool_applied.has_value());

    std::ifstream in(user.shortcuts_vdf, std::ios::binary);
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto parsed = gowc::parse_shortcuts_vdf(raw);
    CHECK(parsed.has_value());
    auto* sc = parsed->find_ci("shortcuts");
    CHECK(sc && std::holds_alternative<gowc::BvdfDict>(*sc));
    const auto& sc_dict = std::get<gowc::BvdfDict>(*sc);
    CHECK(sc_dict.entries.size() == 1);
    const auto& entry = std::get<gowc::BvdfDict>(sc_dict.entries[0].second);
    const auto* exe_v = entry.find_ci("Exe");
    CHECK(exe_v && std::get<std::string>(*exe_v).find("0.1.6") != std::string::npos);
    const auto* lo_v = entry.find_ci("LaunchOptions");
    CHECK(lo_v && std::get<std::string>(*lo_v).empty());
    CHECK(!fs::exists(steam_root / "config" / "config.vdf"));
}

void test_proton_posix_spawn_launch() {
#ifndef _WIN32
    // H5 regression: isolate from any host /usr/bin/umu-run during unit testing
    const char* prev_dis = std::getenv("GOWC_DISABLE_UMU");
    std::string saved_dis = prev_dis ? prev_dis : "";
    bool had_dis = (prev_dis != nullptr);
    ::setenv("GOWC_DISABLE_UMU", "1", 1);

    TempDir td("spawn");
    fs::path pdir = td.path / "ProtonMock";
    fs::create_directories(pdir);
    fs::path pscript = pdir / "proton";
    {
        std::ofstream ofs(pscript);
        ofs << "#!/bin/sh\necho SPAWN_OK:$1:$2\nexit 0\n";
    }
    ::chmod(pscript.c_str(), 0755);

    fs::path fake_exe = td.path / "gow1.exe";
    write_bytes(fake_exe, {'M', 'Z'});
    fs::path log_file = td.path / "launch.log";

    gowc::ProtonRunner runner;
    runner.name = "ProtonMock";
    runner.compat_tool_id = "ProtonMock";
    runner.path = pdir;
    runner.kind = "proton-ge";

    int rc = gowc::launch_exe(fake_exe, runner, td.path / "pfx", true, std::nullopt, log_file);
    CHECK(rc == 0);
    CHECK(fs::is_regular_file(log_file));
    std::ifstream in(log_file);
    std::string log_text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(log_text.find("SPAWN_OK:waitforexitandrun:") != std::string::npos);

    // Also test non-blocking spawn_exe + poll_process exit tracking
    auto proc = gowc::spawn_exe(fake_exe, runner, td.path / "pfx", std::nullopt, log_file);
    CHECK(proc.valid());
    bool exited = false;
    int exit_code = -1;
    for (int i = 0; i < 100; ++i) {
        if (gowc::poll_process(proc, &exit_code)) {
            exited = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(exited);
    CHECK(exit_code == 0);
    CHECK(!proc.valid());

    if (had_dis) ::setenv("GOWC_DISABLE_UMU", saved_dis.c_str(), 1);
    else ::unsetenv("GOWC_DISABLE_UMU");
#endif
}

void test_controls_bindings_roundtrip() {
    TempDir td("controls");
    fs::path game_dir = td.path / "game";
    fs::create_directories(game_dir);

    // Defaults match upstream src/platform/input_bindings.cpp
    auto def = gowc::load_controls_config(game_dir);
    CHECK(def.menu_key == 0x70);  // VK_F1
    CHECK(def.bindings[0].key[0] == 0x20 && def.bindings[0].key[1] == 'K' && def.bindings[0].pad == gowc::PadInput::A);

    // Token roundtrip including syntax-escaped keys (';' -> "#186")
    CHECK(gowc::vk_from_token("Space") == 0x20);
    CHECK(gowc::vk_from_token("F12") == 0x7B);
    CHECK(gowc::vk_ini_token(0xBA) == "#186");
    CHECK(gowc::vk_from_token("#186") == 0xBA);
    CHECK(gowc::vk_ini_token(0) == "-");

    // Pre-existing settings.ini with graphics settings & comments
    std::string initial = "; keep comment\r\nFullscreen=1\r\nUpscaler=FSR\r\n";
    gowc::atomic_write_bytes(game_dir / "settings.ini", initial.data(), initial.size());

    gowc::ControlBinding custom{{'F', 0xA0}, gowc::PadInput::X};
    CHECK(gowc::save_control_binding_patch(game_dir, gowc::ControlAction::Cross, custom));
    CHECK(gowc::save_controls_menu_key_patch(game_dir, 0x72));  // VK_F3

    auto reloaded = gowc::load_controls_config(game_dir);
    CHECK(reloaded.menu_key == 0x72);
    CHECK(reloaded.bindings[0].key[0] == 'F');
    CHECK(reloaded.bindings[0].key[1] == 0xA0);
    CHECK(reloaded.bindings[0].pad == gowc::PadInput::X);

    // Graphics settings & comments untouched!
    auto gs = gowc::load_game_settings(game_dir);
    CHECK(gs.fullscreen);
    CHECK(gs.upscaler == 2);

    gowc::ControlsConfig reset_cfg;
    CHECK(gowc::reset_controls_to_defaults(game_dir, reset_cfg));
    auto after_reset = gowc::load_controls_config(game_dir);
    CHECK(after_reset.menu_key == 0x70);
    CHECK(after_reset.bindings[0].key[0] == 0x20 && after_reset.bindings[0].pad == gowc::PadInput::A);
    CHECK(gowc::load_game_settings(game_dir).fullscreen);
}

void test_updater_version_json_and_zip() {
    CHECK(gowc::updater::is_newer_version("v0.1.6", "0.1.5"));
    CHECK(gowc::updater::is_newer_version("v0.1.10", "0.1.9"));
    CHECK(!gowc::updater::is_newer_version("v0.1.5", "0.1.5"));
    CHECK(!gowc::updater::is_newer_version("v0.1.4", "0.1.5"));

    CHECK(gowc::updater::is_safe_zip_rel_path("gow1.exe"));
    CHECK(gowc::updater::is_safe_zip_rel_path("licenses/MIT.txt"));
    CHECK(!gowc::updater::is_safe_zip_rel_path("../evil.exe"));
    CHECK(!gowc::updater::is_safe_zip_rel_path("/etc/passwd"));
    CHECK(!gowc::updater::is_safe_zip_rel_path("C:\\evil.exe"));

    std::string release_json = R"({
      "tag_name": "v0.1.6",
      "html_url": "https://github.com/Supermedo/gowc-pc/releases/tag/v0.1.6",
      "assets": [
        {
          "name": "GOWC-PC-v0.1.6.zip",
          "browser_download_url": "https://example.invalid/GOWC-PC-v0.1.6.zip",
          "size": 12345,
          "digest": "sha256:AABBCCDD"
        },
        {
          "name": "God_of_War_Collection_Launcher-0.1.6-win64.exe",
          "browser_download_url": "https://example.invalid/launcher.exe",
          "size": 6789,
          "digest": "sha256:11223344"
        }
      ]
    })";
    auto rel = gowc::updater::parse_github_release_json(release_json, "0.1.5");
    CHECK(rel.has_value());
    CHECK(rel->version == "0.1.6");
    CHECK(rel->game_zip.size == 12345);
    CHECK(rel->game_zip.sha256 == "aabbccdd");
    CHECK(rel->launcher_exe.has_value());
    CHECK(rel->launcher_exe->size == 6789);
    CHECK(rel->launcher_exe->sha256 == "11223344");
    CHECK(!gowc::updater::parse_github_release_json(release_json, "0.1.6").has_value());

    // Build a minimal stored ZIP archive containing GOWC-PC/gow1.exe + protected GOWC-PC/gowc.ini
    auto make_zip = [](const std::vector<std::pair<std::string, std::string>>& items, bool corrupt_crc) {
        std::string z, cd;
        auto put16 = [](std::string& s, uint16_t v) {
            s.push_back(char(v & 0xFF)); s.push_back(char((v >> 8) & 0xFF));
        };
        auto put32 = [](std::string& s, uint32_t v) {
            for (int i = 0; i < 4; ++i) s.push_back(char((v >> (i * 8)) & 0xFF));
        };
        for (const auto& [name, data] : items) {
            uint32_t loff = static_cast<uint32_t>(z.size());
            uint32_t crc = gowc::updater::crc32_ieee(reinterpret_cast<const uint8_t*>(data.data()), data.size());
            if (corrupt_crc) crc ^= 0xFFFFFFFFu;
            put32(z, 0x04034b50u); put16(z, 20); put16(z, 0); put16(z, 0); put16(z, 0); put16(z, 0);
            put32(z, crc); put32(z, static_cast<uint32_t>(data.size())); put32(z, static_cast<uint32_t>(data.size()));
            put16(z, static_cast<uint16_t>(name.size())); put16(z, 0);
            z += name; z += data;

            put32(cd, 0x02014b50u); put16(cd, 20); put16(cd, 20); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0);
            put32(cd, crc); put32(cd, static_cast<uint32_t>(data.size())); put32(cd, static_cast<uint32_t>(data.size()));
            put16(cd, static_cast<uint16_t>(name.size())); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0);
            put32(cd, 0); put32(cd, loff);
            cd += name;
        }
        uint32_t cd_off = static_cast<uint32_t>(z.size());
        z += cd;
        put32(z, 0x06054b50u); put16(z, 0); put16(z, 0);
        put16(z, static_cast<uint16_t>(items.size())); put16(z, static_cast<uint16_t>(items.size()));
        put32(z, static_cast<uint32_t>(cd.size())); put32(z, cd_off); put16(z, 0);
        return z;
    };

    std::string good_zip = make_zip({
        {"GOWC-PC/gow1.exe", "MZ_FAKE_EXE"},
        {"GOWC-PC/gowc.ini", "should_be_skipped"},
        {"GOWC-PC/userdata/save.bin", "should_be_skipped"},
    }, false);
    std::vector<gowc::updater::ZipFileEntry> files;
    std::string err;
    CHECK(gowc::updater::unzip_release_archive(good_zip, files, err));
    CHECK(files.size() == 1);
    CHECK(files[0].rel_path == "gow1.exe");
    CHECK(files[0].data == "MZ_FAKE_EXE");

    std::string bad_zip = make_zip({{"GOWC-PC/gow1.exe", "MZ_FAKE_EXE"}}, true);
    CHECK(!gowc::updater::unzip_release_archive(bad_zip, files, err));
    CHECK(err.find("CRC32") != std::string::npos);
}

void test_native_linux_binaries_and_sync() {
#ifndef _WIN32
    TempDir td("native_sync");
    fs::path game_dir = td.path / "game";
    fs::path bundled_native = td.path / "bundled_native";
    fs::create_directories(game_dir);
    fs::create_directories(bundled_native / "lib");

    CHECK(!gowc::has_native_binaries(game_dir));
    write_bytes(bundled_native / "gow1", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    write_bytes(bundled_native / "gow2", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    write_bytes(bundled_native / "lib" / "libSDL3.so.0", {0x7F, 'E', 'L', 'F'});
    write_bytes(bundled_native / "gowc-launcher", {0x7F, 'E', 'L', 'F'});  // excluded
    write_bytes(bundled_native / "gowc.ini", {'b', 'a', 'd'});            // protected
    write_bytes(game_dir / "gowc.ini", {'k', 'e', 'e', 'p'});

    gowc::AppPaths p;
    p.game_dir = game_dir;
    p.icons_dir = td.path / "icons";
    p.umu_dir = td.path / "umu";
    p.bundled_native_dir = bundled_native;

    auto res = gowc::sync_bundled_files(p, false);
    CHECK(res.ok);
    CHECK(res.synced);
    CHECK(res.native_synced);
    CHECK(res.has_native_binaries);
    CHECK(gowc::has_native_binaries(game_dir));
    CHECK(fs::is_regular_file(game_dir / "lib" / "libSDL3.so.0"));
    CHECK(fs::is_regular_file(game_dir / ".gowc_native_version"));
    CHECK(!fs::exists(game_dir / "gowc-launcher"));

    // Preserve user gowc.ini
    std::ifstream in(game_dir / "gowc.ini");
    std::string keep;
    std::getline(in, keep);
    CHECK(keep == "keep");

    // Re-running without force is a clean no-op
    auto res2 = gowc::sync_bundled_files(p, false);
    CHECK(res2.ok);
    CHECK(!res2.native_synced);
    CHECK(res2.has_native_binaries);
#endif
}

void test_native_linux_runtime_launch_and_steam() {
#ifndef _WIN32
    TempDir td("native_run");
    fs::path game_dir = td.path / "game";
    fs::create_directories(game_dir / "lib");
    fs::path gow1 = game_dir / "gow1";
    fs::path gow2 = game_dir / "gow2";
    {
        std::ofstream ofs(gow1);
        ofs << "#!/bin/sh\necho NATIVE_OK:$GOWC_DISC:$GOWC_NO_UPDATE:$LD_LIBRARY_PATH\nexit 0\n";
    }
    {
        std::ofstream ofs(gow2);
        ofs << "#!/bin/sh\nexit 0\n";
    }
    ::chmod(gow1.c_str(), 0755);
    ::chmod(gow2.c_str(), 0755);

    // Native-only game_dir returns only Native Linux
    auto runners = gowc::detect_runtime_runners(game_dir, std::vector<fs::path>{});
    CHECK(runners.size() == 1);
    CHECK(runners[0].name == "Native Linux");
    CHECK(runners[0].kind == "native");
    CHECK(runners[0].recommended);
    CHECK(runners[0].compat_tool_id == gowc::kNativeLinuxCompatId);

    // Launch command uses direct ELF exec, sets GOWC_DISC, GOWC_VK_SHADER_CACHE, LD_LIBRARY_PATH, and zero Proton vars
    fs::path disc = "/mnt/ps3/God of War Collection";
    auto lc = gowc::build_launch_command(gow1, runners[0], td.path / "pfx", std::nullopt, std::nullopt, disc);
    CHECK(lc.argv.size() == 1 && lc.argv[0] == gow1.string());
    CHECK(lc.cwd == game_dir);
    CHECK(lc.env["GOWC_NO_UPDATE"] == "1");
    CHECK(lc.env["GOWC_DISC"] == disc.string());
    CHECK(lc.env.count("GOWC_VK_SHADER_CACHE") == 1);
    CHECK(lc.env["LD_LIBRARY_PATH"].find((game_dir / "lib").string()) == 0);
    CHECK(lc.env.count("STEAM_COMPAT_DATA_PATH") == 0);
    CHECK(lc.env.count("WINEPREFIX") == 0);

    // Execute native binary directly and verify captured output
    fs::path log_file = td.path / "native.log";
    int rc = gowc::launch_exe(gow1, runners[0], td.path / "pfx", true, disc, log_file);
    CHECK(rc == 0);
    std::ifstream lin(log_file);
    std::string log_text((std::istreambuf_iterator<char>(lin)), std::istreambuf_iterator<char>());
    CHECK(log_text.find("NATIVE_OK:/mnt/ps3/God of War Collection:1:") != std::string::npos);

    // Native Linux Steam shortcuts point directly to gow1 / gow2 with no CompatToolMapping
    fs::path steam_root = td.path / "Steam";
    fs::path user_dir = steam_root / "userdata" / "99999";
    fs::create_directories(user_dir / "config");
    fs::create_directories(steam_root / "config");
    gowc::SteamInstallation inst;
    inst.root = steam_root;
    gowc::SteamUser user{"99999", "LinuxUser", user_dir, user_dir / "config" / "shortcuts.vdf"};
    auto sr = gowc::add_gow_shortcuts(inst, user, game_dir, "separate", std::nullopt,
                                      std::nullopt, disc, true, std::nullopt, false, true);
    CHECK(sr.ok);
    CHECK(sr.added_or_updated.size() == 2);
    CHECK(!sr.compat_tool_applied.has_value());
    CHECK(!fs::exists(steam_root / "config" / "config.vdf"));

    std::ifstream sin(user.shortcuts_vdf, std::ios::binary);
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(sin)), std::istreambuf_iterator<char>());
    auto parsed = gowc::parse_shortcuts_vdf(raw);
    CHECK(parsed.has_value());
    auto* sc = parsed->find_ci("shortcuts");
    CHECK(sc && std::holds_alternative<gowc::BvdfDict>(*sc));
    bool saw_native_gow1 = false;
    for (const auto& [k, v] : std::get<gowc::BvdfDict>(*sc).entries) {
        const auto& d = std::get<gowc::BvdfDict>(v);
        const auto* ex = d.find_ci("Exe");
        const auto* lo = d.find_ci("LaunchOptions");
        if (ex && std::get<std::string>(*ex) == ("\"" + gow1.string() + "\"")) {
            saw_native_gow1 = true;
            CHECK(lo && std::get<std::string>(*lo).find("GOWC_DISC=") != std::string::npos);
            CHECK(lo && std::get<std::string>(*lo).find("STEAM_COMPAT_MOUNTS") == std::string::npos);
        }
    }
    CHECK(saw_native_gow1);
#endif
}

void test_native_migration_prompt_and_prefs() {
#ifndef _WIN32
    TempDir td("mig_prefs");
    gowc::AppPaths p;
    p.config_dir = td.path / "config";
    p.game_dir = td.path / "game";
    p.prefix_dir = td.path / "prefix";
    fs::create_directories(p.game_dir);

    // 1. Fresh install with native + Windows binaries but no gowc.ini / prefix -> do NOT prompt
    write_bytes(p.game_dir / "gow1", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    write_bytes(p.game_dir / "gow2", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    ::chmod((p.game_dir / "gow1").c_str(), 0755);
    ::chmod((p.game_dir / "gow2").c_str(), 0755);
    write_bytes(p.game_dir / "gamesel.exe", {'M', 'Z'});
    write_bytes(p.game_dir / "gow1.exe", {'M', 'Z'});
    write_bytes(p.game_dir / "gow2.exe", {'M', 'Z'});

    auto prefs0 = gowc::load_launcher_prefs(p.config_dir);
    CHECK(!prefs0.native_migration_prompted);
    CHECK(prefs0.preferred_runtime.empty());
    CHECK(!gowc::should_prompt_native_migration(p, prefs0));

    // 2. Existing Proton user (has gowc.ini or Proton prefix) -> MUST prompt
    write_bytes(p.game_dir / "gowc.ini", {'d', 'i', 's', 'c', '=', 'Z', ':', '\\', 'g', 'a', 'm', 'e', '\n'});
    CHECK(gowc::should_prompt_native_migration(p, prefs0));

    // 3. After user answers (Yes -> native, or No -> proton), prefs round-trip and prompt never repeats
    gowc::LauncherPrefs chosen_native{true, "native"};
    CHECK(gowc::save_launcher_prefs(p.config_dir, chosen_native));
    auto loaded_native = gowc::load_launcher_prefs(p.config_dir);
    CHECK(loaded_native.native_migration_prompted);
    CHECK(loaded_native.preferred_runtime == "native");
    CHECK(!gowc::should_prompt_native_migration(p, loaded_native));

    gowc::LauncherPrefs chosen_proton{true, "proton"};
    CHECK(gowc::save_launcher_prefs(p.config_dir, chosen_proton));
    auto loaded_proton = gowc::load_launcher_prefs(p.config_dir);
    CHECK(loaded_proton.native_migration_prompted);
    CHECK(loaded_proton.preferred_runtime == "proton");
    CHECK(!gowc::should_prompt_native_migration(p, loaded_proton));

    // 4. Native-only install (no Windows .exe files) -> never prompts even with gowc.ini
    fs::remove(p.game_dir / "gow1.exe");
    CHECK(!gowc::should_prompt_native_migration(p, prefs0));
#endif
}

void test_v0111_settings_parity_and_render_height() {
    TempDir td("v0111_settings");
    fs::path game_dir = td.path / "game";
    fs::create_directories(game_dir);

    // Verify v0.1.15 defaults match src/platform/settings.cpp
    auto def = gowc::load_game_settings(game_dir);
    CHECK(def.render_height == 0);
    CHECK(!def.show_fps);
    CHECK(def.fps_counter_size == 2);
    CHECK(def.vibration_strength == 3);
    CHECK(def.camera_fov == 100);
    CHECK(def.camera_distance == 100);
    CHECK(!def.photo_mode);
    CHECK(def.control_preset == 0);

    // Load v0.1.15 settings.ini including RenderHeight=1080, FPSCounterSize, Camera/Preset/VibrationStrength, and CustomButtons/CustomFlags
    std::string ini =
        "; God of War Collection PC settings\r\n"
        "Fullscreen=0\r\n"
        "RenderScale=1\r\n"
        "RenderHeight=1080\r\n"
        "ShowFPS=1\r\n"
        "FPSCounterSize=Medium\r\n"
        "Vibration=1\r\n"
        "VibrationStrength=Strong\r\n"
        "CameraFov=125\r\n"
        "CameraDistance=115\r\n"
        "PhotoMode=1\r\n"
        "ControlPreset=ClassicPlus\r\n"
        "CustomButtons=1754760\r\n"
        "CustomFlags=29\r\n"
        "; controls (PC): Bind.<PS3 input>=key,key,controller\r\n"
        "ButtonIcons=3\r\n"
        "ControlsKey=F4\r\n"
        "Bind.Cross=Space,K,A\r\n";
    gowc::atomic_write_bytes(game_dir / "settings.ini", ini.data(), ini.size());

    auto loaded = gowc::load_game_settings(game_dir);
    CHECK(loaded.render_scale == 1);
    CHECK(loaded.render_height == 1080);
    CHECK(loaded.show_fps);
    CHECK(loaded.fps_counter_size == 1);
    CHECK(loaded.vibration_strength == 2);
    CHECK(loaded.camera_fov == 125);
    CHECK(loaded.camera_distance == 115);
    CHECK(loaded.photo_mode);
    CHECK(loaded.control_preset == 1);
    CHECK(gowc::format_render_resolution(loaded.render_scale, loaded.render_height) == "1080p (1.5x)");
    CHECK(gowc::format_control_preset(loaded.control_preset) == "Classic+");
    CHECK(gowc::format_vibration_strength(loaded.vibration_strength) == "Strong");
    CHECK(gowc::summarize_game_settings(loaded, {false, false}).find(" / 1080p") != std::string::npos);

    // Resolution cycle: 1080p -> 1440p -> 2160p -> 720p -> 1080p
    gowc::step_render_resolution(loaded, 1);
    CHECK(loaded.render_height == 0 && loaded.render_scale == 2);
    CHECK(gowc::format_render_resolution(loaded.render_scale, loaded.render_height) == "1440p (2x)");
    // Patching gs_render_scale MUST clear RenderHeight=0 so 1440p actually takes effect in-game!
    CHECK(gowc::save_game_setting_patch(game_dir, gowc::serialize_setting_row("gs_render_scale", loaded)));
    auto after_1440 = gowc::load_game_settings(game_dir);
    CHECK(after_1440.render_scale == 2 && after_1440.render_height == 0);

    gowc::step_render_resolution(loaded, 1);
    CHECK(loaded.render_height == 0 && loaded.render_scale == 3);
    gowc::step_render_resolution(loaded, 1);
    CHECK(loaded.render_height == 0 && loaded.render_scale == 1);
    gowc::step_render_resolution(loaded, 1);
    CHECK(loaded.render_height == 1080 && loaded.render_scale == 1);
    gowc::step_render_resolution(loaded, -1);
    CHECK(loaded.render_height == 0 && loaded.render_scale == 1);
    gowc::step_render_resolution(loaded, -1);
    CHECK(loaded.render_height == 0 && loaded.render_scale == 3);

    // Custom RenderHeight (e.g. 900p) displays cleanly and steps to nearest preset
    gowc::GameSettings custom_h;
    custom_h.render_height = 900;
    CHECK(gowc::format_render_resolution(custom_h.render_scale, custom_h.render_height) == "900p");
    CHECK(gowc::summarize_game_settings(custom_h, {false, false}).find(" / 900p") != std::string::npos);
    gowc::step_render_resolution(custom_h, 1);
    CHECK(custom_h.render_height == 1080);
    custom_h.render_height = 900;
    gowc::step_render_resolution(custom_h, -1);
    CHECK(custom_h.render_height == 0 && custom_h.render_scale == 1);

    // Camera FOV & Distance clamping (75..150 and 80..130, steps of 5%)
    gowc::GameSettings cam;
    cam.camera_fov = 148;
    gowc::step_camera_fov(cam, 1);
    CHECK(cam.camera_fov == 150);
    cam.camera_fov = 77;
    gowc::step_camera_fov(cam, -1);
    CHECK(cam.camera_fov == 75);
    cam.camera_distance = 128;
    gowc::step_camera_distance(cam, 1);
    CHECK(cam.camera_distance == 130);
    cam.camera_distance = 82;
    gowc::step_camera_distance(cam, -1);
    CHECK(cam.camera_distance == 80);

    // Reset Defaults resets all v0.1.11 GameSettings keys while preserving CustomButtons, CustomFlags, ControlsKey, Bind.*
    CHECK(gowc::save_game_settings(game_dir, gowc::GameSettings{}));
    auto reset = gowc::load_game_settings(game_dir);
    CHECK(reset == gowc::GameSettings{});
    std::ifstream in(game_dir / "settings.ini", std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(raw.find("RenderHeight=0\r\n") != std::string::npos);
    CHECK(raw.find("ShowFPS=0\r\n") != std::string::npos);
    CHECK(raw.find("FPSCounterSize=Large\r\n") != std::string::npos);
    CHECK(raw.find("CameraFov=100\r\n") != std::string::npos);
    CHECK(raw.find("CameraDistance=100\r\n") != std::string::npos);
    CHECK(raw.find("PhotoMode=0\r\n") != std::string::npos);
    CHECK(raw.find("ControlPreset=Classic\r\n") != std::string::npos);
    CHECK(raw.find("VibrationStrength=Max\r\n") != std::string::npos);
    CHECK(raw.find("CustomButtons=1754760\r\n") != std::string::npos);
    CHECK(raw.find("CustomFlags=29\r\n") != std::string::npos);
    CHECK(raw.find("ControlsKey=F4\r\n") != std::string::npos);
    CHECK(raw.find("Bind.Cross=Space,K,A\r\n") != std::string::npos);
}

void test_utf8_ellipsize_safety() {
    gowc::FontCache fc;
    CHECK(fc.load_embedded_default());
    // Contains 3-byte UTF-8 em-dashes and 2-byte accented letters
    const std::string sample = "God of War \xE2\x80\x94 \xC3\x89p\xC3\xA9" "e \xE2\x80\x94 ~/.cache/gowc-pc/last-launch.log";

    auto is_valid_utf8 = [](const std::string& s) -> bool {
        for (size_t i = 0; i < s.size();) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            size_t len = 1;
            if (c < 0x80u) len = 1;
            else if ((c & 0xE0u) == 0xC0u) len = 2;
            else if ((c & 0xF0u) == 0xE0u) len = 3;
            else if ((c & 0xF8u) == 0xF0u) len = 4;
            else return false;
            if (i + len > s.size()) return false;
            for (size_t k = 1; k < len; ++k) {
                if ((static_cast<unsigned char>(s[i + k]) & 0xC0u) != 0x80u) return false;
            }
            i += len;
        }
        return true;
    };

    for (float max_w : {40.0f, 80.0f, 110.0f, 140.0f, 180.0f, 240.0f}) {
        std::string out = gowc::ellipsize_to_width(fc, sample, 14.0f, max_w, false, false, 0.02f, true);
        CHECK(is_valid_utf8(out));
        CHECK(out.size() >= 3 && out.substr(out.size() - 3) == "...");
    }
}

void test_launch_failure_diagnostics() {
#ifndef _WIN32
    TempDir td("diag");
    fs::path log_sdl = td.path / "sdl.log";
    {
        std::ofstream ofs(log_sdl);
        ofs << "[window] libSDL3.so.0 not available\n";
    }
    auto d1 = gowc::diagnose_launch_failure("God of War", 1, log_sdl, true);
    CHECK(d1.find("libSDL3.so.0") != std::string::npos);

    fs::path log_sh = td.path / "shaderc.log";
    {
        std::ofstream ofs(log_sh);
        ofs << "[vulkan] libshaderc_shared.so.1 unavailable\n";
    }
    auto d2 = gowc::diagnose_launch_failure("God of War II", 1, log_sh, true);
    CHECK(d2.find("libshaderc_shared.so.1") != std::string::npos);

    fs::path log_ok = td.path / "crash.log";
    {
        std::ofstream ofs(log_ok);
        ofs << "some runtime output\n";
    }
    auto d3 = gowc::diagnose_launch_failure("God of War", 139, log_ok, true);
    CHECK(d3.find("SIGSEGV") != std::string::npos);

    auto d4 = gowc::diagnose_launch_failure("God of War", 42, log_ok, false);
    CHECK(d4.find("code 42") != std::string::npos);
#endif
}

void test_native_sync_heals_missing_libs() {
#ifndef _WIN32
    TempDir td("native_heal");
    fs::path game_dir = td.path / "game";
    fs::path bundled_native = td.path / "bundled_native";
    fs::create_directories(game_dir);
    fs::create_directories(bundled_native / "lib");

    write_bytes(bundled_native / "gow1", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    write_bytes(bundled_native / "gow2", {'#', '!', '/', 'b', 'i', 'n', '/', 's', 'h', '\n'});
    write_bytes(bundled_native / "lib" / "libSDL3.so.0", {0x7F, 'E', 'L', 'F', 1});
    write_bytes(bundled_native / "lib" / "libshaderc_shared.so.1", {0x7F, 'E', 'L', 'F', 2});

    gowc::AppPaths p;
    p.game_dir = game_dir;
    p.icons_dir = td.path / "icons";
    p.umu_dir = td.path / "umu";
    p.bundled_native_dir = bundled_native;

    auto r1 = gowc::sync_bundled_files(p, false);
    CHECK(r1.ok && r1.native_synced);
    CHECK(fs::is_regular_file(game_dir / "lib" / "libshaderc_shared.so.1"));

    // Simulate an older install at the same version that was missing libshaderc_shared.so.1
    fs::remove(game_dir / "lib" / "libshaderc_shared.so.1");
    auto r2 = gowc::sync_bundled_files(p, false);
    CHECK(r2.ok && r2.native_synced);
    CHECK(fs::is_regular_file(game_dir / "lib" / "libshaderc_shared.so.1"));
#endif
}

}  // namespace

int main() {
    std::cout << "Running gowc-launcher C++20 unit tests...\n";
    RUN_TEST(test_paths_wine_conversion);
    RUN_TEST(test_paths_binaries_and_sync);
    RUN_TEST(test_game_copy_folder_validation);
    RUN_TEST(test_game_copy_iso_validation);
    RUN_TEST(test_gowc_ini_roundtrip);
    RUN_TEST(test_game_settings_ini_roundtrip_and_preservation);
    RUN_TEST(test_proton_detection_ranking_and_env);
    RUN_TEST(test_steam_bvdf_lossless_roundtrip);
    RUN_TEST(test_steam_appid_and_compat_mapping);
    RUN_TEST(test_embedded_assets_and_theme);
    RUN_TEST(test_steam_grid_artwork_png);
    RUN_TEST(test_steam_vdf_depth_limit);
    RUN_TEST(test_steam_appimage_upgrade_dedup);
    RUN_TEST(test_steam_self_launcher_shortcut);
    RUN_TEST(test_proton_posix_spawn_launch);
    RUN_TEST(test_controls_bindings_roundtrip);
    RUN_TEST(test_updater_version_json_and_zip);
    RUN_TEST(test_native_linux_binaries_and_sync);
    RUN_TEST(test_native_linux_runtime_launch_and_steam);
    RUN_TEST(test_native_migration_prompt_and_prefs);
    RUN_TEST(test_v0111_settings_parity_and_render_height);
    RUN_TEST(test_utf8_ellipsize_safety);
    RUN_TEST(test_launch_failure_diagnostics);
    RUN_TEST(test_native_sync_heals_missing_libs);

    std::cout << "Summary: " << (g_tests_run - g_tests_failed) << "/" << g_tests_run << " passed.\n";
    return g_tests_failed == 0 ? 0 : 1;
}
