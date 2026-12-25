# God of War Collection PC

A native Windows port of **God of War** and **God of War II**, the versions from the PS3 God of War Collection.

There's no emulator here. Both games were decompiled from the PS3 executables, one function at a time, into
plain C++, and they run on a new Direct3D 12 renderer. The collection's game-select menu came along too, so
you start in the same launcher the PS3 version had.

You need your own copy of the game. Nothing from the disc is in this repo or in the release.

![Launcher](docs/screenshots/launcher.jpg)

| | |
|---|---|
| ![God of War, the ship](docs/screenshots/gow1_ship.jpg) | ![God of War, the cliffs](docs/screenshots/gow1_rain.jpg) |
| ![God of War II, Rhodes](docs/screenshots/gow2_rhodes.jpg) | ![God of War II, the Colossus](docs/screenshots/gow2_colossus.jpg) |

## What you need

- Windows 10 or 11, 64-bit
- A GPU with Direct3D 12
- A controller or a keyboard: Xbox / XInput pads, a DualShock 4 or DualSense (read directly, no Steam or DS4Windows needed), and DirectInput pads such as 8BitDo pads in D-input mode or a Switch Pro controller. A DirectInput pad with the wrong button layout can be fixed by putting a `gamecontrollerdb.txt` (the community SDL controller list) next to the exe
- **Your own God of War Collection, the US PS3 disc (BCUS98229)**, dumped from your console. Either:
  - the folder with `PS3_GAME` in it (the same kind of dump RPCS3 uses), or
  - a decrypted `.iso` of the disc.

A dump made to a FAT32 drive splits the two big game archives into `.66600`, `.66601`... pieces. That's fine,
leave them as they are.

Encrypted dumps won't work. Other regions can be picked but I've only tested the US disc.

## Playing

1. Download the zip from [Releases](../../releases) and unzip it anywhere.
2. Run `gamesel.exe`.
3. The first time, it asks where your copy is. Point it at the folder that has `PS3_GAME` in it, or at your
   `.iso`. It remembers this in `gowc.ini`.
4. Pick God of War or God of War II.

<img src="docs/screenshots/first_start.png" width="460" alt="First start">

To use a different copy later, press Square (X on an Xbox pad, J on the keyboard) in the launcher.
More about this in [docs/GAME_COPY.md](docs/GAME_COPY.md).

Saves go in `userdata` next to the exes.

### Optional Windows Launcher

An optional standalone Windows launcher (`God_of_War_Collection_Launcher-<version>-win64.exe`, single file with no DLLs) is also published on the Releases page. Drop it into your `GOWC-PC` folder next to `gow1.exe` and `gow2.exe` for a controller-friendly setup, direct `settings.ini` editing, and one-click Steam shortcuts with custom grid artwork.

### Linux & Steam Deck

A Linux AppImage launcher is available for Linux desktop and Steam Deck users (runs the Windows port via Proton, with recommended **Proton-GE** or **Proton-CachyOS** installed through **ProtonPlus**, one-click Steam shortcuts for GoW1/GoW2 or the launcher, and built-in updates: the launcher replaces its own AppImage with each new release; Gear Lever's `zsync` updates work too). See [docs/LINUX.md](docs/LINUX.md) for setup and usage.

### Updates

From v0.1.1 on, the launcher checks this page for a newer release when it starts. When there is one it shows
"Update to ..." at the bottom: press Select (View on an Xbox pad, Backspace on the keyboard) and it downloads,
checks and installs it, then starts again. Only the port's own files are replaced; your saves, settings and
game copy stay. To turn the check off, add the line `updates=off` to `gowc.ini`.

On Linux the AppImage launcher does the same for itself: the main menu shows "Update to v..." when a newer
release is out, and selecting it downloads the new AppImage from this page, checks its SHA-256, puts it in place
of the old file (same name and folder, so menu entries and Steam shortcuts keep working) and restarts. It needs
`curl` or `wget`. To turn it off, add `appimage_updates=off` to `~/.local/share/gowc-pc/game/gowc.ini` or set
`GOWC_NO_UPDATE=1`.

## Controls

Controllers just work. Keyboard defaults:

| PS3 | Key |
|---|---|
| Left stick | W A S D |
| Cross | Space or K |
| Square | J |
| Triangle | I |
| Circle | L |
| L1 / R1 | Q / E |
| L2 / R2 | 1 / 3 |
| D-pad | Arrow keys |
| Start / Select | Enter / Backspace |

Press **F1** in game (or Triangle in the launcher) to remap anything; mouse buttons and the wheel can be bound too. The button icons follow whatever you used
last, Xbox, PlayStation or keyboard, or you can pin one in the same screen. **Alt+Enter** or **F11** switches
fullscreen. **F3** shows or hides a frame rate counter.

## Settings

Most things are in each game's own Options menu (V-Sync, anti-aliasing, unlocked frame rate, resolution) and in
the F1 screen (upscaler, sharpness). They're saved to `settings.ini` next to the exes if you'd rather edit by hand. For a render resolution
between the menu's 720p / 1440p / 4K, put `RenderHeight=1080` (or any height) in `settings.ini`; `RenderHeight=0` goes
back to the menu's choice.

**Faster 4K.** The games' own anti-aliasing draws the 3D scene twice as wide (7680x2160 at 2160p). On Windows, set
**Anti-aliasing** to *Off (faster)* or *FXAA only (faster)* on the F1 screen (`GameAA=0` in `settings.ini`) to draw it
at the plain resolution, with see-through effects shaded at a lower rate on GPUs that can.

**Wide screens.** On the F1 screen set **Aspect ratio** to *Fill the screen*: a 21:9 or 32:9 screen shows a wider
view instead of black bars, while the HUD, menus and movies stay 16:9 in the middle. The picture is drawn at the
render resolution's width, so for a sharp image pick one at least as wide as your screen (for 3440x1440, 2160p or
`RenderHeight=1935`).

**Mods and texture packs.** Both games read a `mods` folder next to the exes: a file there takes the place of the
same file in the game's archive, for example `mods/gow2/wad/r_shell.wad_ps3`. Fan translations and other edited
game files go there. Texture packs go in `textures/gow1/` or `textures/gow2/` (subfolders are fine) as DDS or PNG
files whose names end with the texture's 16-digit code. To get the textures and their codes, put `TextureDump=1`
in `settings.ini`: every texture the game shows is written to `textures/dump/gow1/` or `textures/dump/gow2/`.

The release has NVIDIA DLSS (GeForce RTX cards) and AMD FSR (any card). Pick one on the F1 screen, under
Upscaler. Building it yourself? See [third_party/README.md](third_party/README.md).

This game uses NVIDIA DLSS. NVIDIA, NVIDIA RTX and DLSS are trademarks of NVIDIA Corporation.

## How far it goes

Both games boot, play and save. I've played GOW1 from the start up to Pandora's Temple, and GOW2 through Rhodes,
the Colossus, the Pegasus flights and into the Island of Creation. Neither has been played start to finish on
this port yet, so expect bugs, especially later on.

Things I know about:

- GOW1: some shadows are wrong, far-away scenery can look off, and the red orbs don't look quite like the PS3.
- A couple of GOW1 close-up menus in Pandora's Temple show Kratos with a low-detail model.

If something breaks, open an issue and attach `gowc.log` from the game folder. A save from right before the
problem helps a lot.

## Building

You need [MSYS2](https://www.msys2.org/). In the **CLANG64** shell:

```sh
pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-zlib
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build --target gow1 gow2 gamesel
```

The three exes end up in `build/`. A plain `cmake --build build` builds `gow1` only.

FSR and DLSS are optional. Put the DLLs where [third_party/README.md](third_party/README.md) says and CMake copies
them next to the exes. Without them the game runs fine, the upscaler option just isn't there.

`src/gow1/gen` and `src/gow2/gen` are generated by the scripts in `tools/` from the decrypted executables. They're
checked in so you can build without those.

## Agent harness (development)

An opt-in control channel (`GOWC_HARNESS`) lets scripts and coding agents build the games, launch them off-screen, pause and step them tick by tick, press pad buttons, take pictures, and read or change game state and memory. The host side is in `tools/harness/` (Python 3.9+, standard library only): a JSON command line tool (`tools/harness/gowc-harness`) and an MCP server (`tools/harness/gowc-harness-mcp`, set up in `.mcp.json`). It builds and runs under `build/harness/` and never touches your installed copy, saves or Wine prefix. Run `tools/harness/gowc-harness doctor` (or `tools\harness\gowc-harness.cmd doctor` on Windows) first to verify your setup before building or launching. See [docs/AGENT_HARNESS.md](docs/AGENT_HARNESS.md).

## How it's put together

- `src/engine`: code both games share (most of the engine is the same between GOW1 and GOW2)
- `src/gow1`, `src/gow2`: the per-game code
- `src/sdk`: PC versions of the PS3 libraries the games linked in (file system, pads, audio, SPU jobs, GCM)
- `src/platform`: the Windows side, D3D12 renderer, window, input, settings, the PC menus
- `src/gamesel`: the launcher
- `tools`: the Python scripts I used while decompiling (they need the decrypted ELFs, which aren't here)

Every decompiled function has a tag with its PS3 address, like `// @gow1 0016670c @gow2 001a2b10`, so you can
find the original. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [docs/DECOMP_GUIDE.md](docs/DECOMP_GUIDE.md)
have the details.

## Legal

This is a fan project. It isn't made by or connected to Sony, Santa Monica Studio or Bluepoint Games. God of War
is a trademark of Sony Interactive Entertainment. No game files, art, audio or video are included. You have to
own the game to play it.
