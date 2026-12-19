# God of War Collection PC on Linux & Steam Deck

This guide covers running **God of War Collection PC** on Linux desktops and the Steam Deck using the native C++20 + SDL2 **AppImage** launcher.

> **Requirements:** x86_64 Linux with `glibc 2.35+` (Ubuntu 22.04+, SteamOS 3+, Fedora 36+, Arch, Debian 12+, or newer) and a Vulkan 1.3-capable GPU (for Native Linux Vulkan or Proton/VKD3D-Proton).

> **Legal notice:** No PlayStation 3 disc files or extracted game data are included in this repository or in the AppImage. You must supply your own legally obtained PS3 **God of War Collection** dump (US disc `BCUS98229`): either a folder containing `PS3_GAME` or a decrypted `.iso` image.

---

## 1. Quick Start (Recommended: Gear Lever)

1. Download `God_of_War_Collection-*-x86_64.AppImage` from [GitHub Releases](https://github.com/Supermedo/gowc-pc/releases).
2. Install **[Gear Lever](https://flathub.org/apps/it.mijorus.gearlever)** from Flathub (or **Discover** in Steam Deck Desktop Mode):
   ```bash
   flatpak install -y flathub it.mijorus.gearlever
   ```
3. Open the downloaded `.AppImage` with **Gear Lever** and click **Move to the app menu**.
4. Gear Lever automatically detects the embedded `gh-releases-zsync` update metadata and updates the AppImage via `zsync` delta downloads.

> **Updating when launching from Steam:** Gear Lever updates the AppImage itself automatically via `zsync`. If you normally launch the games directly from separate Steam shortcuts, open the AppImage once after a Gear Lever update so it syncs the new Windows binaries into `~/.local/share/gowc-pc/game/` (your saves, settings, and game copy are preserved).

*(Prefer not to use Gear Lever? Make the file executable with `chmod +x God_of_War_Collection-*.AppImage` and run it directly.)*

---

## 2. Runtime Selection: Native Linux & Proton

When bundled native Linux binaries (`gow1`, `gow2`, and `lib/libSDL3.so.0` + `lib/libshaderc_shared.so.1`) are present, the launcher automatically selects **`Native Linux`** as the default recommended runtime. It runs directly on Linux (zero Wine, Proton, Steam, or host SDL3/shaderc packages required) while sharing the exact same `gowc.ini`, `settings.ini`, and `userdata/` saves in `~/.local/share/gowc-pc/game/` as the Windows build.

You can switch between **`Native Linux`** and any installed **Proton-GE / Proton-CachyOS / umu** build at any time under **Options -> Runtime** (when Windows `.exe` binaries are also present). Note that **Collection Menu (`gamesel.exe`)** is a Windows-only binary: when `Native Linux` is active, it launches via Proton if Windows binaries and a Proton runner are installed, and is hidden on native-only installs.

### Optional: Install Proton-GE or Proton-CachyOS via ProtonPlus

If you also want to run the Windows Direct3D 12 binaries via Proton, **Proton-GE** or **Proton-CachyOS** can be installed with **[ProtonPlus](https://flathub.org/apps/com.vysp3r.ProtonPlus)**:

1. Install **ProtonPlus** from Flathub or Steam Deck **Discover**:
   ```bash
   flatpak install -y flathub com.vysp3r.ProtonPlus
   ```
   *(You can also open or install ProtonPlus directly from **Options** in the launcher.)*
2. Open **ProtonPlus**, select **Steam**, and install the latest **Proton-GE** or **Proton-CachyOS** build.
3. Click **Refresh** next to **Proton** in Options. The launcher automatically ranks Proton-GE and Proton-CachyOS at the top.

### Playing without Steam (bundled `umu-launcher`)

Steam and ProtonPlus are **not required** to play on Linux. Release AppImages bundle **`umu-run`** (the self-contained zipapp from [Open-Wine-Components/umu-launcher](https://github.com/Open-Wine-Components/umu-launcher), GPL-3.0), synced into `~/.local/share/gowc-pc/umu/umu-run`:

- When no local Proton-GE or Proton-CachyOS build is installed, the launcher automatically exposes **`GE-Proton (Latest)`** out of the box (powered by the bundled `umu-launcher` with `PROTONPATH=GE-Proton`), which automatically fetches the latest GE-Proton build and Valve's Steam Linux Runtime container on first launch.
- If you already have standalone Proton-GE or Proton-CachyOS builds in `~/.local/share/Steam/compatibilitytools.d`, `~/.local/share/umu/compatibilitytools.d`, or `/usr/share/steam/compatibilitytools.d` (e.g. via ProtonPlus), the launcher detects and prefers them automatically even when Steam is absent.

---

## 3. First-Run Onboarding & Game Copy Setup

1. Launch **God of War Collection** from your application menu (or run the AppImage).
2. On first launch — or whenever a previously configured external drive / SD card is disconnected — the launcher automatically opens the **Onboarding** screen.
3. Choose your PS3 dump using either:
   - **Folder** — pick the folder containing `PS3_GAME` (the same layout RPCS3 uses; FAT32 split `.66600` files are supported as-is), or
   - **ISO** — pick a decrypted `.iso` of the disc.
4. The launcher validates your copy (`PARAM.SFO`, `gow_i1080.gtf`, `gow1.psarc`, `gow2.psarc`) and writes `gowc.ini` automatically using Wine `Z:\` paths with `updates=off` (so updates are handled cleanly by Gear Lever / the AppImage). Once valid, it takes you straight to the main menu to launch **God of War** or **God of War II**.

You can change your game copy at any time from the main menu (press `X` / `□` on a controller, `J` on keyboard, or open **Options**). From **Options -> Game Settings**, you can edit `settings.ini` directly — display mode, window size, resolution (`720p` / `1080p` / `1440p` / `2160p`, syncing both `RenderScale` and `RenderHeight`), DLSS/FSR upscaler, sharpness, anti-aliasing, texture filtering, VSync, unlocked FPS, max FPS, FPS counter (`ShowFPS`), camera FOV & distance, Photo Mode, controller preset (`ControlPreset`), button icons, vibration & vibration strength, and background audio — without touching your custom `CustomButtons`, `CustomFlags`, `ControlsKey`, or `Bind.*` controls. Full keyboard & controller remapping is available under **Options -> Controls**.

---

## 4. Gamepad Navigation & Steam Integration

### First-Party Controller Navigation

The launcher uses `SDL_GameController` for native hotplug support across Steam Deck, Xbox, and PlayStation controllers with automatic glyph switching (`A`/`B`/`X`/`Y` vs `✕`/`○`/`□`/`△`):

| Input | Action |
|---|---|
| **D-Pad / Left Stick** | Navigate menu & cycle options |
| **`A` / `✕`** | Confirm / Launch selected game |
| **`B` / `○`** | Back / Return to Main Menu |
| **`X` / `□`** | Change PS3 Game Copy |
| **`Y` / `△`** | Open Options |

Because the launcher is fully navigable with a controller, Steam Deck users can add the AppImage itself to Steam and use it directly inside **Gaming Mode**.

### Add to Steam (via Options)

Open **Options** (`Y` / `△` or `I`) and choose a **Steam Shortcut** mode. **Close Steam before adding shortcuts** so Steam does not overwrite `CompatToolMapping` when it exits:

- **This Launcher (AppImage)** *(recommended for Steam Deck Gaming Mode and native Steam installs)* — adds the native Linux `.AppImage` directly to Steam (no Proton wrapper on the launcher itself) so you get controller-driven game selection, automatic binary syncing after Gear Lever updates, and Options right inside Gaming Mode. *(Flatpak Steam users should use **GoW I & II Separate** or **Collection (`gamesel.exe`)** below because Flatpak Steam's sandbox cannot execute arbitrary host AppImages cleanly.)*
- **GoW I & II Separate** — adds two standalone Steam library entries (`gow1` and `gow2` directly with `GOWC_DISC` when **Native Linux** is active, or `gow1.exe` and `gow2.exe` with Proton when a Proton runtime is selected) with their own icons.
- **Collection (`gamesel.exe`)** — adds a single **God of War Collection** entry that opens the classic PS3 game-select menu.

For Windows `.exe` shortcuts, the launcher automatically assigns your chosen **Proton-GE** or **Proton-CachyOS** runner (falling back to Proton Experimental if none is visible to that Steam install) in Steam's `config.vdf` compatibility settings and sets `GOWC_NO_UPDATE=1 %command%`.

#### Automatic Steam Library Artwork

When adding shortcuts, the launcher automatically generates and installs matching God of War Steam Library grid artwork into `<Steam>/userdata/<account_id>/config/grid/` so entries look first-party across Steam Desktop, Big Picture, and Steam Deck Gaming Mode:

- Vertical Library Capsule / Poster (`<appid>p.png`, `600x900`)
- Wide Library Capsule / Steam Deck Recent Tile (`<appid>.png`, `920x430`)
- Library Detail Page Hero Banner (`<appid>_hero.png`, `1920x620`)
- Transparent Title Logo (`<appid>_logo.png`, `800x260`)
- Library Icon (`<appid>_icon.png`, `256x256`)

Existing files in `config/grid/` (`.png`, `.jpg`, `.jpeg`, or `.webp`) are **never overwritten**, so any custom artwork you previously set is preserved automatically. Asset and library provenance is documented in [`launcher/assets/README.md`](../launcher/assets/README.md).

---

## 5. Flatpak Steam Filesystem Permissions

If you use the **Flatpak** version of Steam (`com.valvesoftware.Steam`), grant Steam access to the launcher's game data folder and read-only access to where you store your PS3 dump:

```bash
flatpak override --user --filesystem=~/.local/share/gowc-pc com.valvesoftware.Steam
flatpak override --user --filesystem=/path/to/your/gowc-dump:ro com.valvesoftware.Steam
```

Then restart Steam.

---

## 6. Where Saves, Config, and Logs Live

All user data stays outside the AppImage so updates never wipe your progress:

| Purpose | Default Path (respects XDG directories) |
|---|---|
| Game binaries (`gow1`/`gow2`, `lib/*.so*`, `.exe`/`.dll`), saves (`userdata/`), `gowc.ini`, `settings.ini`, `gowc.log` | `~/.local/share/gowc-pc/game/` |
| Proton compatibility prefix (direct launches) | `~/.local/share/gowc-pc/prefix/` |
| Bundled `umu-run` runtime (Steamless GE-Proton) | `~/.local/share/gowc-pc/umu/` |
| Launcher & Steam shortcut icons | `~/.local/share/gowc-pc/icons/` |
| Launcher runtime preferences (`launcher.ini`) | `~/.config/gowc-pc/launcher.ini` |
| Last launch output log & Vulkan shader cache | `~/.cache/gowc-pc/last-launch.log`, `~/.cache/gowc-pc/vk_shader_cache/` |

When the AppImage updates, both bundled Native Linux files (`gow1`, `gow2`, `lib/*.so*`) and Windows binaries (`.exe`, `.dll`) are refreshed (never downgrading a newer local install, and automatically healing any missing bundled library). `userdata/`, `gowc.ini`, `settings.ini`, `gowc.log`, and any user-added DLLs (such as `nvngx_dlss.dll`) are preserved.

---

## 7. CLI Quick Reference

```bash
./God_of_War_Collection-*.AppImage --version
./God_of_War_Collection-*.AppImage --status
./God_of_War_Collection-*.AppImage --setup /path/to/BCUS98229
./God_of_War_Collection-*.AppImage --launch gow1
./God_of_War_Collection-*.AppImage --launch gow1 --native
./God_of_War_Collection-*.AppImage --launch gow1 --proton GE-Proton
./God_of_War_Collection-*.AppImage --add-steam appimage
./God_of_War_Collection-*.AppImage --add-steam separate
./God_of_War_Collection-*.AppImage --smoke-test-gui
```

---

## 8. Building Locally (Linux & Windows) & CI/CD

### Linux native build & AppImage

The launcher is a standalone **C++20 + SDL2** CMake project under [`launcher/`](../launcher) with all UI assets embedded via `.incbin` and zero `SDL2_ttf` or `SDL2_image` dependencies:

```bash
cmake -S launcher -B launcher/build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build launcher/build-release --parallel
ctest --test-dir launcher/build-release --output-on-failure

# Build a zsync-enabled AppImage (requires appimagetool and zsyncmake)
./launcher/packaging/build_appimage.sh \
  --build-dir launcher/build-release \
  --native-dir build/linux \
  --win-dir /path/to/GOWC-PC \
  --bundle-umu \
  --out-dir dist
```

### Windows single-file `.exe` (optional)

`launcher/` compiles cleanly for Windows x86_64 using MSYS2 CLANG64/UCRT64 (GNU assembler `.incbin`) or Linux → Windows MinGW-w64 cross-compile via [`launcher/cmake/mingw-w64-x86_64.cmake`](../launcher/cmake/mingw-w64-x86_64.cmake). On Windows, the launcher hides the Proton row, writes native paths to `gowc.ini`, uses `SDL_GameController` (XInput/DirectInput), and launches `gow1.exe`/`gow2.exe` directly via `CreateProcessW`.

### Automated CI/CD

The GitHub Actions workflow [`.github/workflows/linux-appimage.yml`](../.github/workflows/linux-appimage.yml):

1. Builds `launcher/` on `ubuntu-24.04`, runs CTest unit tests, `xvfb-run --smoke-test-gui`, `shellcheck`, `desktop-file-validate`, and `appstreamcli validate`.
2. Downloads `GOWC-PC*.zip` from the target GitHub Release (polling briefly on newly published releases so asset uploads never race; manual `workflow_dispatch` runs can optionally build Windows binaries via MSYS2 CLANG64).
3. Builds the C++20 launcher, Native Linux Vulkan binaries + bundled `libSDL3.so.0` and `libshaderc_shared.so.1`, and self-contained x86_64 AppImage on `ubuntu-22.04` (bundling `umu-run`, Windows binaries, and `gh-releases-zsync` metadata), verifies `.upd_info`, `.zsync`, `.sha256`, and runs clean `debian:bookworm-slim` container `ldd` and CLI checks.
4. Automatically attaches the `.AppImage`, `.AppImage.zsync`, and `.AppImage.sha256` assets to published GitHub Releases.
