# Environment variables

The port has 189 `GOWC_*` environment variables: the agent harness switches, the game copy override, and the
debug and test aids left in the source while decompiling both games. The machine-readable copy of this catalog
is [tools/harness/env_catalog.json](../tools/harness/env_catalog.json).

Most of these variables are read **once** at start or on first use and cached in a `static`, so you have to set
them when launching the game:

```sh
gowc-harness launch gow1 --env GOWC_HITLOG=1 --env GOWC_GOD=1
```

You can also pass them straight in the shell when starting `gow1.exe`, `gow2.exe`, or `gamesel.exe` (under
Windows or Wine/Proton). Note that `gowc-harness launch` strips inherited `GOWC_*` variables from the caller's
shell so stray exports cannot leak into the game; pass any desired `GOWC_*` variables explicitly with `--env`.

### Run-time harness variables and startup parsing

Several `GOWC_*` variables back live `harness::Var` integer variables that can also be changed while the game is
running via `var_set` (plus `GOWC_SCRIPT_ONLY`, which initializes `input_mode`):

- **Both games**: `GOWC_FIXED_STEP` (`fixed_step`), `GOWC_FPS_LIMIT` (`fps_limit`), `GOWC_GOD` (`god`), `GOWC_MAGIC` (`magic`), `GOWC_HEROLOG`
  (`hero_log`), `GOWC_PLAYER_DMG` (`player_dmg`, in percent).
- **GOW1**: `GOWC_AUTOQTE` (`auto_qte`), `GOWC_FLOWLOG` (`flow_log`), `GOWC_VARGET` (`var_log`), `GOWC_CD_HOLD`
  (`countdown_hold`).
- **GOW2**: `GOWC_MOVIE_SKIP` (`movie_skip`), `GOWC_ENEMY_IDLE` (`enemy_idle`), `GOWC_FOE_HP` (`foe_hp`),
  `GOWC_FOE_HP_HURT` (`foe_hp_hurt`), `GOWC_NO_CHECKPOINT` (`no_checkpoint`), `GOWC_NO_LOAD` (`no_load`).

Default `harness::Var` startup parsing (`src/platform/harness/harness.cpp`):

- Unset, empty (`""`), or whitespace-only: uses the variable's default (`0`, or `100` for `player_dmg`).
- Base-10 integer (e.g. `"0"`, `"1"`, `"30"`): uses that integer (`"0"` is off).
- Any other non-empty string: `1`.

Because of this rule, the eight switches that used to be presence-only (`GOWC_GOD`, `GOWC_MAGIC`, `GOWC_AUTOQTE`,
`GOWC_VARGET`, `GOWC_CD_HOLD`, `GOWC_ENEMY_IDLE`, `GOWC_FOE_HP_HURT`, and `GOWC_NO_LOAD`) now treat **`"0"` and
`""` as off**.

Exceptions that keep their older startup parsing:

- `GOWC_FIXED_STEP` (`fixed_step`), `GOWC_NO_CHECKPOINT` (`no_checkpoint`), `GOWC_MOVIE_SKIP` (`movie_skip`): on
  only when the first character is `'1'` (`"1"` on, anything else off).
- `GOWC_SCRIPT_ONLY` (`input_mode`): on when non-empty and the first character is not `'0'`; `input_mode` with
  `script_only: false` can turn it back off at run time.
- `GOWC_PLAYER_DMG` (`player_dmg`): parsed as a floating-point multiplier (`atof`), multiplied by `100` and
  rounded to an integer percent (`"2.5"` -> `250`; in GOW2 non-finite or out-of-range values fall back to `100`).
  At run time `var_set player_dmg` takes an integer percent directly (`100` = 1.0x).
- `GOWC_HEROLOG` (`hero_log`): in GOW1, any non-empty value uses `atoi` and falls back to `30` when `< 1` or
  non-numeric (including `"0"`; use `var_set hero_log 0` at run time to turn off); in GOW2, uses `atoi` directly
  (`<= 0` or non-numeric is `0` = off). The `padlog read` line in `src/sdk/pad.cpp` still checks env presence
  only.
- `GOWC_FLOWLOG` (`flow_log`, GOW1): parsed with `atoi` (`<= 0` or non-numeric is `0` = off).
- `GOWC_FOE_HP` (`foe_hp`, GOW2): parsed with `atof` (`<= 0` or non-numeric is `0` = off; positive floats are
  rounded to an integer with minimum `1`, clamped to `INT_MAX`).

Where output goes:

- **stderr**: almost all gameplay, script, combat, and physics logs (`std::fprintf(stderr, ...)`).
- **stdout**: a few GOW2 logs (`GOWC_CAMLOG`, `GOWC_FADELOG`, and the rope-drop line of `GOWC_ROPELOG`).
- **gowc.log**: platform, RSX/D3D12, upscaler, audio, and harness logs (`gowc::log`, also visible through the
  harness `log_tail` command).
- **files**: screenshots, video recordings, checkpoint dumps, shader/texture dumps, and frame-time logs.

---

## Harness

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_HARNESS` | gow1, gow2, gamesel | port (`1..65535`, `1` = 28771) or `0` | Starts the TCP JSON-line harness server on `127.0.0.1:<port>` and writes `gowc_harness.json` beside the exe. |
| `GOWC_HARNESS_NATIVE` | gow1, gow2 | `1` (non-zero; `0` off) | Host-side harness switch on Linux: defaults `gowc-harness build`, `launch`, `doctor`, and MCP build/launch to native Linux ELF binaries under `build/linux/` instead of Windows/Proton. |
| `GOWC_HARNESS_PAUSED` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | With `GOWC_HARNESS`, parks the game thread at its first pad tick so a tool can attach before anything runs. |
| `GOWC_OFFSCREEN` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | Only with `GOWC_HARNESS`: the window is shown right of every monitor, without a taskbar button or Alt+Tab entry, and never active, so a test run on a Windows desktop is never seen and gets no keyboard input; Direct3D 12 presents and screenshots work as usual. Fullscreen and window sizes stay off-screen (any size up to 16384), message boxes are skipped. `gowc-harness launch` sets it on Windows hosts unless `--visible` / `--headless`. |
| `GOWC_CRASHDUMP` | gow1, gow2, gamesel | `1` (non-zero; `0` off) \| `full` | On a crash, writes `gowc_crash.json` (exception, faulting module+offset, registers, stack, recent log lines and harness commands) and the minidump `gowc_crash.dmp` (`full`: all memory) beside the exe. Always on with `GOWC_HARNESS`; read it with `gowc-harness crash`. |

## Start

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_MOVIE_SKIP` | gow2 | `1` (first char `'1'`) | Marks every GOW2 cutscene movie as skippable even on a first viewing. Also backs GOW2 harness var `movie_skip`. |
| `GOWC_NO_CHECKPOINT` | gow2 | `1` (first char `'1'`) | Skips the automatic checkpoint save on new-game / level start. Also backs GOW2 harness var `no_checkpoint`. |
| `GOWC_NO_LOAD` | gow2 | `1` (non-zero; `0`/empty off) | Turns a Load Game pick on GOW2's main menu into New Game (keeps scripted boots out of the load flow). Also backs GOW2 harness var `no_load`. |
| `GOWC_START_FROM` | gow1 | source level name | With `GOWC_START_LEVEL`, picks the target level's kind-2 entry point coming from this level and its camera volume. |
| `GOWC_START_LEVEL` | gow1, gow2 | level WAD name (`<8` chars gow1, `<16` gow2) | Overrides the starting level of a New Game, unlocks controls in GOW1, logs the start/entry point to stderr, and rearms `GOWC_WARP` in GOW2. |

## Cheat

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_AUTOQTE` | gow1 | `1` (non-zero; `0`/empty off) | Auto-solves GOW1 RepeatPress, TimedPress, and stick shake-out prompts. Also backs GOW1 harness var `auto_qte`. |
| `GOWC_CD_HOLD` | gow1 | `1` (non-zero; `0`/empty off) | Freezes all four script countdown timers. Also backs GOW1 harness var `countdown_hold`. |
| `GOWC_CRATEGOD` | gow1 | any | Drops hit/health-gone/used-up messages on `pushpull` push objects so crates cannot be broken. |
| `GOWC_ENEMY_IDLE` | gow2 | `1` (non-zero; `0`/empty off) | Skips `enemy_ai_think_body2` so Enemy1 foes stand where placed. Also backs GOW2 harness var `enemy_idle`. |
| `GOWC_FOE_HP` | gow2 | float (`> 0`, rounded to int, min `1`) | Caps every Enemy1 creature's HP at this value each tick. Also backs GOW2 harness var `foe_hp`. |
| `GOWC_FOE_HP_HURT` | gow2 | `1` (non-zero; `0`/empty off) | Makes `GOWC_FOE_HP` cut HP through damage vcall slot 10 instead of a raw write, triggering health marks/grab prompts. Also backs GOW2 harness var `foe_hp_hurt`. |
| `GOWC_FORCE_TRIGGER` | gow2 | exact trigger name | Forces the named script trigger to count as enabled even when its condition is false. |
| `GOWC_GOD` | gow1, gow2 | `1` (non-zero; `0`/empty off) | Refills hero HP while alive (to max below 30 in GOW1; to 100 below 50 in GOW2). Also backs harness var `god` (and GOW2 warp `god 0|1`). |
| `GOWC_KILLHERO` | gow1, gow2 | frame number (`>= 0`) | Sets hero HP to 0 once at brain frame N (GOW1) or in-play player frame N (GOW2), logging to stderr. |
| `GOWC_MAGIC` | gow1, gow2 | `1` (non-zero; `0`/empty off) | Refills hero magic to its level cap whenever below half. Also backs harness var `magic`. |
| `GOWC_PLAYER_DMG` | gow1, gow2 | float multiplier (default `1.0`) | Multiplies damage dealt by all player combat hits. Also backs harness var `player_dmg` (in percent) in both games. |
| `GOWC_S71_KEY` | gow1 | integer move key | *(TEMP)* Pressing R3 makes Kratos immediately play this combat-file move key. |
| `GOWC_S77_TGT` | gow1 | any | *(TEMP)* Forces Kratos's move 800 to lock onto the touched creature when its target handle is 0. |
| `GOWC_S79_HEADKEY` | gow1 | integer move key | *(TEMP)* Pressing R3 arms the main Hydra head (listener 250) to play this combat-file move key. |
| `GOWC_WARP` | gow1, gow2 | path to command file | File-driven warp and world-inspection console, polled every 60 frames (or `GOWC_WARP_EVERY`); output to stderr. See [File-driven consoles](#file-driven-consoles). |
| `GOWC_WARP_EVERY` | gow2 | N player frames (default `60`) | Sets how often GOW2 polls the `GOWC_WARP` file. |

## Input

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_ICON_MODE` | gow1, gow2, gamesel | `auto` \| `xbox` \| `keyboard` \| `ps` | Overrides the displayed button-icon set without changing `settings.ini`. |
| `GOWC_NO_PS_PAD` | gow1, gow2 | `1` (non-zero) | Disables native DualShock/DualSense HID controller polling in `ps_pad.cpp`. |
| `GOWC_PADFILE` | gow1, gow2, gamesel | path to script file | Live pad script re-read whenever the file changes (checked every 50 ms), echoing reloads to stderr; disables default 60 FPS cap. |
| `GOWC_PADSCRIPT` | gow1, gow2, gamesel | `[f\|t]N[+M]:input[,...];...` | Startup pad script using fixed PS3 button names (bypassing remappings); disables default 60 FPS cap. |
| `GOWC_RAWPADSCRIPT` | gow1, gow2, gamesel | `[f]N[+M]:input[,...];...` | Startup raw XInput pad script fed before PC bindings and the F1 menu (works even with `GOWC_SCRIPT_ONLY`). |
| `GOWC_SCRIPT_ONLY` | gow1, gow2, gamesel | `1` (non-empty, first char != `'0'`) | Ignores real keyboard and XInput controller input on port 0 so only scripts drive the game. Also toggleable in either direction via harness `input_mode`. |
| `GOWC_SDL_PAD` | gow1, gow2 | `0` (off; default on) | Controls SDL3 gamepad input and rumble on PC (`0` disables the SDL3 pad backend). |

## Timing

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_FIXED_STEP` | gow1, gow2 | `1` (first char `'1'`) | Steps every game frame by a fixed 1/60 s regardless of wall-clock time (`60 / GOWC_FPS_LIMIT` sixtieths when that is below 60). Also backs harness var `fixed_step`. |
| `GOWC_FPS_LIMIT` | gow1, gow2, gamesel | frames a second (`0` off) | Shows at most this many frames a second on top of the port's own pacing, lifted while the game is loading. The harness runner sets `30` for rendered runs. Also backs harness var `fps_limit`. |
| `GOWC_FPS_CAP` | gow1, gow2, gamesel | `0` \| `1` | Overrides the default 60 FPS cap on HSYNC flips (default on unless `GOWC_PADSCRIPT`, `GOWC_PADFILE`, or `GOWC_HEADLESS` is set). |
| `GOWC_FPS_FILE` | gow1, gow2 | path to file (`0` or `1`) | Polled every 5 game frames; sets `UnlockedFps` to `0` or `1` from the file's first character (logs to gowc.log in GOW1, stderr in GOW2). |
| `GOWC_FRAMETIME` | gow1, gow2, gamesel | path to output file | Writes `<frame> <dt_ms> <overlay_ms> <icons> <max_icon_px>` for every shown frame, flushed every 30 frames. |
| `GOWC_NO_VSYNC` | gow1, gow2, gamesel | any | Disables waiting for vertical blank on RSX VSYNC flips. |
| `GOWC_OLD_HVBLEND` | gow2 | any | Uses the unscaled PS3 `0.1` hit-volume blend factor instead of frame-rate-scaled `pc_ease2(0.1)`. |
| `GOWC_STEP_JITTER` | gow1 | float percent | Randomizes each unlocked-FPS step by `+-percent%` to simulate uneven PC frame times. |
| `GOWC_VSYNC_INTERVAL` | gow1, gow2, gamesel | integer `>= 1` (default `1`) | Holds each RSX VSYNC flip for at least N vertical blanks. |

## Capture

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_CAPTURE` | gow1, gow2 | `frame:first:last[:step]` | Saves BMPs of bound render targets after every `step`-th draw from `first` to `last` on `frame` (`0` = `GOWC_DRAWLOG` frame). |
| `GOWC_CAPTURE_CLEAR` | gow1, gow2 | `frame:draw` | Clears bound color render targets to zero immediately before `draw` on `frame`. |
| `GOWC_DRAWLOG_FILE` | gow1, gow2 | path to command file | Polled every 30 flips; writing `k` (or `k first last step`) schedules a draw log, screenshot, and optional draw capture `k` flips later. |
| `GOWC_RECORD` | gow1, gow2, gamesel | output path base | Pipes shown BGRA frames (with PC overlay) into `ffmpeg` (`hevc_nvenc`, 60 fps) to write `<base>_<seg>.mkv`; logs `[rec]` to gowc.log. |
| `GOWC_RECORD_AT` | gow1, gow2, gamesel | frame number (default `1`) | First shown frame at which `GOWC_RECORD` begins recording. |
| `GOWC_RECORD_EXIT` | gow1, gow2, gamesel | `1` | Closes ffmpeg and exits with code 0 once `GOWC_RECORD_N` frames are written. |
| `GOWC_RECORD_FFMPEG` | gow1, gow2, gamesel | path or command (default `ffmpeg`) | Overrides the `ffmpeg` binary invoked by `GOWC_RECORD`. |
| `GOWC_RECORD_FILE` | gow1, gow2, gamesel | path to gate file | Records only while this file exists (polled every 10 frames); each stretch starts a new segment file. |
| `GOWC_RECORD_N` | gow1, gow2, gamesel | frame count (default unlimited) | Maximum number of frames recorded by `GOWC_RECORD`. |
| `GOWC_RECORD_QP` | gow1, gow2, gamesel | integer (default `16`) | NVENC constant quantizer (`-qp`) passed to ffmpeg. |
| `GOWC_SHOT` | gow1, gow2, gamesel | `frame[:count]` | Saves 32-bit BMPs (`shot_<flip>.bmp`) starting at `frame` for `count` frames (default `1`); logs to gowc.log. |
| `GOWC_SHOT_EVERY` | gow1, gow2, gamesel | N frames | Saves a BMP screenshot (`shot_<flip>.bmp`) every N shown frames. |
| `GOWC_SHOT_FILE` | gow1, gow2, gamesel | path to gate file | While this file exists (polled every 10 flips), saves a BMP (`shot_f<frame>_<flip>.bmp`) every 100 ms. |
| `GOWC_SHOT_MS` | gow1, gow2, gamesel | N milliseconds | Saves a BMP (`shot_t<ms>_<flip>.bmp`) every N ms of wall time. |
| `GOWC_SHOT_SURF` | gow1, gow2 | any | On every shot frame, also dumps all 32-bit color targets (`surf_<addr>_c_*.bmp`) and D24S8 depth/stencil targets (`_z_`, `_s_`). |
| `GOWC_TEXDUMP` | gow1, gow2 | any | During a `GOWC_DRAWLOG` frame, dumps top mip levels of 2D DXT/A8R8G8B8 textures into `texdump/<addr>_<fmt>_<w>x<h>.bin`. |

## Render

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_BLEND_DITHER` | gow1, gow2 | `0` (off; default on) | Controls additive/blended pass ordered dithering in D3D12 and Vulkan to smooth 8-bit haze banding (`0` disables it). |
| `GOWC_CHAIN_SHADOW_GUARD` | gow1, gow2 | `0` (off; default on) | Guards blade-chain shadow projection from stretching into a long band when no ground is hit (`0` restores PS3 behavior). |
| `GOWC_D3DDEBUG` | gow1, gow2, gamesel | any | Enables the Direct3D 12 debug validation layer at device creation. |
| `GOWC_DRED` | gow1, gow2, gamesel | any | Enables D3D12 DRED auto-breadcrumbs at device creation (for GPU device-removed diagnostics in gowc.log). |
| `GOWC_FP_DEBUG` | gow1, gow2 | `1..9` | Overrides newly translated fragment shader outputs: `1` magenta, `2` tc0, `3` tc1, `4` tc5, `5` col0, `6` rgb, `7` alpha, `8` tex0, `9` tex0 LOD. |
| `GOWC_FP_DEBUG_ONLY` | gow1, gow2 | 16-char hex FP hash(es) | Limits `GOWC_FP_DEBUG` to fragment programs whose 64-bit hash appears in this string. |
| `GOWC_FXC_OPT` | gow1, gow2 | `skip` \| `0`..`3` (default `2`) | Selects the FXC `D3DCompile` optimization level. |
| `GOWC_HEADLESS` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | No window, null RSX backend (no GPU/screenshots), silent null audio device, auto-accepted dialogs, no fatal MessageBox, no default 60 FPS cap. |
| `GOWC_ICONS_CPU` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | Draws PC button icons on the CPU overlay canvas instead of GPU atlas quads. |
| `GOWC_NOACTIVATE` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | Creates the window with `WS_EX_NOACTIVATE` so automated runs do not steal focus. |
| `GOWC_NOVIEWCULL` | gow2 | any | Disables view frustum culling in GOW2's model server and model drawing. |
| `GOWC_NO_CULL` | gow1, gow2 | any | Forces D3D12 face culling off (`D3D12_CULL_MODE_NONE`) on all RSX draws. |
| `GOWC_NO_DEPTH` | gow1, gow2 | any | Forces D3D12 depth testing off on all RSX draws. |
| `GOWC_NO_IDXCACHE` | gow1, gow2 | any | Disables the D3D12 hashed index-buffer cache. |
| `GOWC_NULL_GPU` | gow1, gow2, gamesel | any | Uses the null RSX backend instead of D3D12 (without disabling window/audio). |
| `GOWC_NULL_TEX` | gow1, gow2 | comma-separated 8-digit hex addresses | Samples a zero/null texture for RSX textures at the listed addresses. |
| `GOWC_NULL_TEXFMT` | gow1, gow2 | hex format byte | Samples a zero/null texture for every RSX texture with this format byte. |
| `GOWC_OTHER_MONITOR` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | Opens the window on the first non-primary monitor's work area. |
| `GOWC_OVERLAY_CAP` | gow1, gow2 | pixel count (float `> 0`, default `3840*2160`) | Overrides the maximum pixel budget of the 2D HUD/menu overlay target in D3D12 and Vulkan. |
| `GOWC_PCMENU_AT` | gow1, gow2, gamesel | shown frame (`>= 0`) | Auto-opens the F1 PC controls/options overlay menu at that shown frame. |
| `GOWC_PROMPT_TEST` | gow1, gow2 | `a[-b]` (gow1) \| `name[,name...]` without `PB_` (gow2) | Force-displays HUD button prompts when none are active, cycling every 120 calls. |
| `GOWC_ROTATE_ICON` | gow1, gow2 | float `> 0` (default `0.27`) | Test aid overriding the size ratio of the stick icon inside a stick-rotation QTE disc prompt. |
| `GOWC_SKIP_FP` | gow1, gow2 | 16-char hex FP hash(es) | Drops all RSX draws whose fragment program hash appears in this string. |
| `GOWC_SYNC_SHADERS` | gow1, gow2 | any | Compiles shaders and PSOs synchronously on the RSX thread (no background workers, no skipped frames waiting on shaders). |
| `GOWC_TEX_HASH` | gow1, gow2 | `0` (off; default on) | Disables texture memory content-change hashing (trusts uploaded textures forever). |
| `GOWC_UPS_CAMOFS` | gow1, gow2 | signed int (default `0`) | Uses frame `n + offset`'s camera for frame `n` in the upscaler. |
| `GOWC_UPS_CUT` | gow1, gow2 | `deg,dist,mult,fov` (default `30,120,8,1.25`) | Overrides DLSS/FSR camera-cut detection thresholds. |
| `GOWC_UPS_CUTTEST` | gow1, gow2 | signed int `N` | Shoots `|N|` consecutive frames from each camera cut; negative values also skip the upscaler history reset. |
| `GOWC_UPS_CYCLE` | gow1, gow2 | N frames | Cycles upscaler presets (Off, DLSS/FSR modes) every N frames to test live switching. |
| `GOWC_UPS_JFLIP` | gow1, gow2 | N frames | Flips both DLSS/FSR jitter signs every N frames. |
| `GOWC_UPS_JSIGN` | gow1, gow2 | `x,y` (e.g. `-1,1`) | Overrides X and Y jitter signs passed to DLSS/FSR. |
| `GOWC_UPS_MIPBIAS` | gow1, gow2 | `off` \| float offset | Disables upscaling texture mip bias (`off`) or adds an extra float offset. |
| `GOWC_UPS_SHARP` | gow1, gow2 | `variant,levels,strength` (default `1,1,1`) | Overrides DLSS sharpening shader parameters. |
| `GOWC_VIDEOOUT` | gow1, gow2 | `1080` \| `720` \| `480` \| `576` (default `720`) | Selects the PS3 `cellVideoOut` display resolution reported to the game. |
| `GOWC_VK_CPU` | gow1, gow2 | `1` (non-zero; `0` off) | On native Linux Vulkan builds, prefers a CPU/software Vulkan device (such as llvmpipe/lavapipe) over a discrete GPU. |
| `GOWC_VK_OFFSCREEN` | gow1, gow2 | `1` (non-zero; `0` off) | On native Linux builds, runs full Vulkan GPU rendering offscreen without opening an SDL window or requiring a display server. |
| `GOWC_VK_SHADER_CACHE` | gow1, gow2 | `0` (disable) \| path | Controls the Vulkan pipeline/shader cache on native Linux builds (`0` disables caching; a path overrides the cache location). |

## Audio

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_AUDIOLOG` | gow1, gow2 | any | Logs `[audio]` mix/port stats (running ports, peak, clipping, stale blocks, limiter) to gowc.log every ~1 s. |
| `GOWC_AUDIO_DENORMALS` | gow1, gow2 | `1` | Keeps x86 SSE FTZ/DAZ off on the SCREAM synth thread (by default denormals are flushed to zero like on SPU). |
| `GOWC_MUTE` | gow1, gow2, gamesel | `1` (non-zero; `0` off) | Runs the audio thread without opening an output device while keeping audio clock pacing; `gamesel` skips its menu music. The harness runner sets it for every run unless launched with `--audio`. |
| `GOWC_WAVDUMP` | gow1, gow2 | output path prefix | Writes `<prefix>_port.wav` (first active port) and `<prefix>_mix.wav` (stereo mix), syncing headers every ~1 s. |

## Memory

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_BPLOG` | gow1 | any | Records 8-frame native call stacks for live BP mspace allocations (dumped via `GOWC_WARP` `bpdump`). |
| `GOWC_FORCE_CUT` | gow2 | `<level>:<bytes>` | Test aid reducing the named GOW2 level heap's available space by `<bytes>` to exercise low-headroom fallback paths. |
| `GOWC_HEAPLOG` | gow2 | `1` (any presence) | Logs every GOW2 level heap creation and its before/after free space during level object construction. |
| `GOWC_HEAPWATCH` | gow1 | N frames (default `1`) | Walks boundary-tag heaps every N frames checking headers/footers, records alloc stacks, and installs a null-call VEH (stderr). |
| `GOWC_NO_RESERVE` | gow2 | `1` (any presence) | Disables the PC level-heap reserve guard in GOW2 so tight level heaps are trimmed the original PS3 way. |
| `GOWC_TEXDR` | gow1 | N (`>= 1`) | With `GOWC_HEAPWATCH`, logs id-`0x4000000c` textures to stderr and sets a hardware write watch on the N-th one's data pointer. |
| `GOWC_WATCHARM` | gow2 | trigger name substring | Arms `gowc_watch_arm2` (LLDB hardware write watchpoint addresses for hero node/actor position) when a matching trigger fires. |

## Files

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_CP_DUMP` | gow2 | directory path | Dumps every checkpoint's 40 KB (`0xa000`) save buffer to `<dir>/cp_<zone>_<id>_<k>.bin` (logs path to stderr). |
| `GOWC_CP_LOAD` | gow2 | `.bin` file path | Replaces the save buffer on the first step-0 checkpoint load with the contents of this file (logs to stderr). |
| `GOWC_DISC` | gow1, gow2, gamesel | folder or `.iso` path | Overrides the PS3 God of War Collection game copy location (takes priority over `gowc.ini`). |

## Logging

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_ACTLOG` | gow2 | definition name substring | Logs `[act]` + 12-frame backtrace to stderr whenever a matching instance activates. |
| `GOWC_ARROWLOG` | gow2 | `1` \| `drop` | Logs `[arrow]` `odbArrow` reservations and alloc/free counts to stderr; `drop` (starting with `d`) forces null allocations. |
| `GOWC_BTNLOG` | gow1, gow2 | any | Logs `[btn]` / `[k3]` HUD button-prompt icon replacement diagnostics to stderr. |
| `GOWC_CALLLOG` | gow2 | any | Logs `[call]` queued script calls and reached flow triggers to stderr on each change. |
| `GOWC_CAMLOG` | gow1, gow2 | any (gow1) \| N frames (gow2) | *(TEMP)* Logs hero/Ares camera state every 60 frames to stderr in GOW1 (`s81cam`/`s81ares`), or follow camera every N frames to stdout (`[cam]`) in GOW2. |
| `GOWC_CAMVOLLOG` | gow2 | any | Logs `[camvol]` camera volumes overlapping the hero to stderr whenever the set changes. |
| `GOWC_CHOICELOG` | gow2 | hex move hash(es) | Logs `[choice]`/`[shake]` follow-up move evaluation for listed move hashes and `[hevent]` hero move events to stderr. |
| `GOWC_CLINGLOG` | gow2 | any | Logs `[cling]` hero ledge-grab raycast segments and hits to stderr. |
| `GOWC_CPLOG` | gow2 | `1` | Logs `cplog:` checkpoint save and read step sizes to stderr. |
| `GOWC_CRLOG` | gow2 | any | Logs `[clr]` first 40 clear-radius calls and actor pushes to stderr. |
| `GOWC_CRWATCH` | gow2 | hex instance addr \| name substring | Logs `crwatch` position, states, and HP to stderr every 60 updates for matching creatures. |
| `GOWC_DEACTLOG` | gow2 | empty (all) \| name substring (with backtrace) | Logs `[deact]` every deactivated instance to stderr; non-empty substring adds a 12-frame backtrace for matches. |
| `GOWC_DEADLOG` | gow2 | any | Logs `[gone]` 0x405 enemy removals and `[dead]` death-effect start/done to stderr. |
| `GOWC_DRAWLOG` | gow1, gow2 | `frame` \| `auto[:draws[:after]]` | Logs full per-draw RSX/D3D12 state to gowc.log and saves a screenshot for that frame. |
| `GOWC_DUMPFRAME` | gow1, gow2, gamesel | frame number | Logs every RSX FIFO method (`[fifo]`) to gowc.log for that frame and the next. |
| `GOWC_EN1LOG` | gow2 | any | Logs `en1 at` positions, HP, states, and move codes to stderr every ~120 frames for Enemy1 foes in wait state. |
| `GOWC_ENDLOG` | gow2 | any | Logs `[end]` script instances ending and the listeners notified to stderr. |
| `GOWC_EVLOG` | gow1 | any | Logs GOW1 level enters, `SCR_Entities`, triggers (`firelog`/`s69why`), script calls (`evlog`), anim clips (`animclip`), and messages (`s71msg`) to stderr. |
| `GOWC_EYEDUMP` | gow2 | any | With `GOWC_EYELOG`, re-runs changed eye zone queries with verbose hull/candidate logging to stderr. |
| `GOWC_EYELOG` | gow2 | any | Logs `[eye]` camera zone changes, `[camreset]`, `[camdef]` switches, and `[cutlook]` blends to stderr. |
| `GOWC_FADELOG` | gow2 | any | Logs `[fade]` meshes drawn with `alpha < 1.0` to stdout every 600th frame. |
| `GOWC_FIREBT` | gow2 | trigger name substring | Logs `[firebt]` 16-frame backtraces to stderr when matching triggers fire. |
| `GOWC_FIRELOG` | gow2 | object name substring (or any for QTEs) | Logs `[fire]`, `[timer]`, `[parts]`, `[clip]` for matching names plus all `[rpt]`/`[tnf]` QTE events to stderr. |
| `GOWC_FLOWLOG` | gow1 | N frames (`<= 0` or non-numeric off) | Logs `flowlog`/`flowlog-script` every N frames and `loadlog` on checkpoint loads to stderr. Also backs GOW1 harness var `flow_log`. |
| `GOWC_FOEHIT` | gow2 | any | Logs `[foehit]` hero attacks on foes and non-hero hit processing to stderr. |
| `GOWC_FOELOG` | gow2 | any | Logs `en1 at` every ~120 frames to stderr for all non-hero creatures with a brain (including bosses). |
| `GOWC_FPLOG` | gow1, gow2 | any | Dumps newly translated VP/FP microcode + HLSL into `fpdump/` and logs `[fp]` summaries to gowc.log. |
| `GOWC_FXCLOG` | gow1, gow2 | any | Logs `[fxc]` shader compile times and `[pso]` creations over 5 ms to gowc.log. |
| `GOWC_GRABLOG` | gow2 | `1` (any) \| `2` (+ grabfit sides) | Logs grab searches, holds, shoves, unties, carried-box collisions, and post-grab frame traces to stderr. |
| `GOWC_GRAPLOG` | gow2 | any | Logs `[grap]` targeted grapple-point marker changes to stderr. |
| `GOWC_GRPLOG` | gow2 | any | Logs `[grp]` script-group claim/reclaim, entity respawn, and save/load counts to stderr. |
| `GOWC_HEROLOG` | gow1, gow2, gamesel | N frames (`< 1`/non-numeric -> `30` in gow1; `<= 0`/non-numeric -> off in gow2) | Logs hero state/position/velocity/HP/move every N frames (`herolog`, GOW1 `herolog-pad`) and `padlog read` every 1000 pad reads (env presence only) to stderr. Also backs harness var `hero_log` (both games). |
| `GOWC_HFSMLOG` | gow2 | any | Logs `hfsmdef` constructions and `io_misc` starts to stderr. |
| `GOWC_HITLOG` | gow1, gow2 | `1` \| `2` (gow1: all creatures) | Logs combat hits, moves, events, scripts, QTEs, and (GOW2) hero damage/HP drops/kill-surface hits and lethal backtraces to stderr. |
| `GOWC_IODOT` | gow2 | any | Logs `[iodot]` crank/winding dot products and actor velocity to stderr. |
| `GOWC_IOLOG` | gow2 | any | Logs `[io]` interactive-object progress percentages and winding-goal stops to stderr. |
| `GOWC_KEEPLOG` | gow2 | handler/trigger substring | Logs `[keep]` trigger enable checks, handler saves, and saved-delay messages to stderr. |
| `GOWC_LIFTLOG` | gow2 | N frames | Logs `liftlog` TandF door/lift state, speed, and position to stderr every N frames. |
| `GOWC_LISTENLOG` | gow1, gow2 | any | Logs `listeners level` to stderr whenever a level's active listener count changes. |
| `GOWC_LVLLOG` | gow1, gow2 | any | Logs level-queue commands (`lvlq`/`[lvlq]`), script level calls (`lvlfn`), level swaps, countdowns (GOW1), movie evictions (`[movie]`), and script-group transitions (`[group]`) to stderr. |
| `GOWC_LVLQBT` | gow2 | any | With `GOWC_LVLLOG`, prints a 10-frame backtrace (`[lvlq] bt`) to stderr for every posted level command. |
| `GOWC_MAGICLOG` | gow2 | any | Logs `[magic]` button presses, selected/owned magic, meter, and flags to stderr. |
| `GOWC_MARKLOG` | gow2 | any | Logs `[mark]` overhead minigame/circle marker on/off calls with caller address to stderr. |
| `GOWC_MEVLOG` | gow2 | hex move hash | Logs `[mevtie]`, `[mevclk]`, and `[mev]` per-frame tie, clock, and move events for that move hash to stderr. |
| `GOWC_MOVEEND` | gow2 | hex move hash | Logs `[moveend]` clip progress when a move with that hash ends to stderr. |
| `GOWC_MOVEEND_BT` | gow2 | any | With `GOWC_MOVEEND`, prints a 10-frame backtrace (`[moveend] bt`) to stderr showing what ended the move. |
| `GOWC_MOVELOG` | gow2 | comma-separated move names | Logs `[move]` every move start (`0x40b`) and end (`0x417`) with hash, instance, and matched name to stderr. |
| `GOWC_MOVENAMES` | gow2 | any | Logs `[movedata]` move header bytes and nearby `MOV_` strings on every move start to stderr. |
| `GOWC_MOVIETIME` | gow2 | any | Logs `[movietime]` per-stage movie decode/display timings to stderr every 60 pictures. |
| `GOWC_MSGLOG` | gow1, gow2 | any | Logs queued hit/used-up/make-again messages (`msglog`, GOW1) or script message objects (`[msg]`, GOW2) to stderr. |
| `GOWC_NANWATCH` | gow2 | `1` (player) \| `all` (every creature) | Logs `nanwatch:` to stderr on the first non-finite creature position/velocity checkpoint. |
| `GOWC_NEARLOG` | gow2 | radius (float `> 0`) | Logs `[near]` creatures within radius of the hero to stderr every 60 frames. |
| `GOWC_PADMAP` | gow2 | any | Logs `padmap desc` input-channel button mapping tables once per descriptor to stderr. |
| `GOWC_PAIRLOG` | gow2 | any | Logs `rootlog` synch-joint poses and `pairlog` paired-creature alignment matrices/blends to stderr. |
| `GOWC_PEGDIE` | gow2 | any | Logs `[pegdie]` Pegasus/Enemy1 death-sequence leaf states, templates, effect clocks, and `hfsm_used_up2` to stderr. |
| `GOWC_PEGLOG` | gow2 | any | Logs `peg: path set` and `peg: next path` Pegasus flight spline transitions to stderr. |
| `GOWC_PLACELOG` | gow2 | any | Logs `[place]` level instance-hierarchy parent-joint attachments to stderr. |
| `GOWC_RAILLOG` | gow2 | any | Logs `[rail]` every 20th rail-camera evaluation to stderr. |
| `GOWC_ROPELOG` | gow2 | N frames (any for drops) | Logs `[ropedrop]` callers to stdout on rope release, and `[rope]` skinned-rope coordinates every N frames to stderr. |
| `GOWC_RUMBLELOG` | gow1, gow2 | `1` (non-zero; `0` off) | Logs every controller vibration motor change along with the current shown frame. |
| `GOWC_S47` | gow1 | any | Logs collision/visibility sheet updates and `s47box` zone-box tables to stderr. |
| `GOWC_S78_TGT` | gow1 | any | *(TEMP)* Logs auto-aim rejections (`s78rej`), candidates (`s78pick`), and picks (`s78tgt`) every 10th frame to stderr. |
| `GOWC_SCALELOG` | gow1, gow2 | any | Logs `scalelog` / `scalelog fix` to stderr when a model part's world joint scale exceeds `1e4` or is non-finite on a billboard. |
| `GOWC_SCRIPTCODE` | gow2 | any | Appends full hex bytecode blocks to `GOWC_WARP`'s `scripts` command output on stderr. |
| `GOWC_SCRLOG` | gow2 | any | Logs `[scr]` combat move scripts requested by `move_script2` to stderr. |
| `GOWC_SEMLOG` | gow1, gow2, gamesel | any | Logs `[sem]` RSX semaphore writes to gowc.log. |
| `GOWC_SPAWNLOG` | gow2 | any | Logs `spawn:` / `spawn2:` enemy spawns and `pegasus: create/enter` to stderr. |
| `GOWC_TICKLOG` | gow1, gow2 | any | Logs `[tick]` game-frame timing every 300 frames to gowc.log (GOW1) and `[ticklog]` SCREAM audio synth timing to stderr (GOW1 & GOW2). |
| `GOWC_TRIGLOG` | gow2 | listener name substring | Logs `triglog` trigger queries/sweeps reaching matching listeners to stderr. |
| `GOWC_TRIGNEAR` | gow2 | `"x y z r"` (4 floats) | Logs `trignear` every 20th hit when any entity's trigger point is within `r` of `(x, y, z)` to stderr. |
| `GOWC_UPS_CAMLOG` | gow1, gow2 | `1` \| `2` | Logs `[cam]` upscaler camera-cut checks (`1`) and every camera report (`2`) to gowc.log. |
| `GOWC_UPS_LOG` | gow1, gow2 | any | Logs `[ups]` GPU time, motion-vector matches, resets, cuts, and mip-bias stats to gowc.log every 120 upscaled frames. |
| `GOWC_VARGET` | gow1 | `1` (non-zero; `0`/empty off) | Logs `varget LD` changed LevelData reads and `varput LD` writes to stderr. Also backs GOW1 harness var `var_log`. |
| `GOWC_VARLOG` | gow1, gow2 | any | Logs `varset` every script VM variable write (table, index, value) to stderr. |
| `GOWC_VCDELTA` | gow1, gow2 | any | During a `GOWC_DRAWLOG` frame, logs `[vcd]` changed vertex-shader constant rows to gowc.log. |
| `GOWC_VDECTIME` | gow1, gow2 | any | Logs `[vdectime]` MPEG-2 AU decode and YUV-to-RGBA32 times every 60 pictures to stderr. |
| `GOWC_WALLLOG` | gow2 | `1` \| `2` \| `3` | Logs `[ray]`, `[bpush]`, `[step]`, `[wall]` hero wall/body hits (`1` wall, `2` all hero rays, `3` carried box) to stderr. |

## Other

| Name | Games | Value | What it does |
|---|---|---|---|
| `GOWC_FREECAM` | gow1, gow2 | `1` (toggle F3/R3) \| `2` (always on) \| `0` (off) | Enables the PC debug free camera (never exposed in the player menu): `1` toggles with F3 or R3 in photo mode; `2` forces it on. |
| `GOWC_NO_UPDATE` | gamesel | any non-empty string | Turns off the launcher's startup GitHub release check. |
| `GOWC_UPDATE_URL` | gamesel | HTTP(S) URL | Overrides the GitHub release JSON URL queried by the launcher (and enables update checks in dev builds). |

---

## File-driven consoles

Several aids take a path to a file on disk and poll it while the game runs, acting like a live command console.
All of them cache the **path** once at first use, so the environment variable must be set at launch, and then
react whenever the file's contents (or existence) change.

### `GOWC_WARP` (GOW1)

Implementation: `src/gow1/game/player.cpp` (`player_brain_after`).

Set `GOWC_WARP=<path>`. Every 60 brain frames, if the file's text (up to 127 bytes) differs from the last command
run, the game runs it and prints its output to `stderr`. To run the same command twice, append a space or
comment/newline so the text changes.

| Command | What it does |
|---|---|
| `x y z` | Teleports Kratos to `(x, y, z)`, clears velocity, exits swim/water states (`0x80..0x200`), and skips landing damage for 3 frames. |
| `glide x0 y0 z0 x1 y1 z1 n` | Moves Kratos linearly from `(x0,y0,z0)` to `(x1,y1,z1)` over `n` brain frames with script follow-sweep kept on so trigger planes crossed along the line fire in order. Stops early if the game relocates Kratos by more than 150 units. |
| `where TEXT [TEXT ...]` | Lists up to 40 class-1 instances whose definition name contains any `TEXT` substring: address, header, `iflags`, `kflags` (`+0xec`), local/world coords, and (if it has a model) flags, anim pointer, visibility mask, and up to 16 joint world positions. |
| `probe x z ytop` | Casts a downward solid-floor segment 600 units deep from `(x, ytop, z)` (skipping water and the hero) and prints hit Y, owning instance, group, material, and joint. |
| `map x0 x1 z0 z1 step ytop [mask_hex]` | Prints an XZ grid of floor Y heights (`-` = no hit) 600 units deep from `ytop` using collision mask `0x02000002` by default (optional 7th hex argument overrides the mask, e.g. `2000042` also skips `0x40` sheets). |
| `seg x0 y0 z0 x1 y1 z1 [dx dy dz n]` | Casts a segment (or up to 64 segments shifted by `dx dy dz` each step) and prints hit point, normal, owner instance, material bitfields `bf0`/`bf1` (marking `CLIMB` if `bf0 & 0x18`), joint, and part. |
| `seg cx cy cz r -1 n` | Ring mode of `seg`: casts `n` (up to 64) inward radial segments from radius `r` toward vertical axis `(cx, cy, cz)`. |
| `rings cx y0 cz r n m dy` | Casts `m` stacked rings (at `y0`, `y0+dy`, ..., up to 128 rings of up to 360 rays) inward from radius `r` toward `(cx, cz)`, printing angles (degrees) whose first hit has material bitfield0 bit 24 (roller horns in `hdes01c`). |
| `trig x0 x1 z0 z1 step y0 y1 ystep` | Runs trigger point queries over a 3D grid (capped at 200,000 points) and prints each trigger shape's name/part, hit count, and bounding box. |
| `orbs N DX DY DZ` | Spawns orbs from the `N`-th existing `OrbEmitter` template at `hero + (DX, DY, DZ)`. `N >= 1000` uses emitter `N - 1000` forced to 10 red orbs moving to Kratos; `N >= 2000` uses `N - 2000` forced to 10 stationary red orbs at the offset point. |
| `give STAT N` | Adds `N` to player stat/item `STAT` (magics are `3..7`) via `player_item_add` and prints the new level. |
| `sheets` | Lists the default level's entered collision/visibility sheets (up to 16 entries with shape and owner). |
| `bpdump` | Calls `mem::bp_watch_dump` to print BP mspace heap totals and all live blocks (pair with `GOWC_BPLOG=1` for allocating call stacks). |
| `anim ADDR_HEX` | Dumps an animation player's state, channels, tracks, and evaluators (time, direction, weights, rates, flags, clip length). |
| `gdump` | Lists every named `GlobalData` script variable (`0..127`), its integer value, and its type. |
| `gset NAME V` | Sets the `GlobalData` script variable named `NAME` to integer `V`. |
| `lset SLOT V` | Sets the `LevelData` script variable at absolute slot `SLOT` (`0..0x4ff`, matching `GOWC_VARGET` slot numbers) to integer `V`. |

### `GOWC_WARP` and `GOWC_WARP_EVERY` (GOW2)

Implementation: `src/gow2/game/player2.cpp` (`player_frame2`), `src/gow2/game/script_handlers2.cpp`
(`script_test_command2`), and `src/gow2/engine/instance2.cpp` (`instance_log2`).

Set `GOWC_WARP=<path>` (and optionally `GOWC_WARP_EVERY=<frames>`, default `60`). Presence of `GOWC_WARP` also
turns on `instance_log2()` in `instance2.cpp`, which records up to 65,536 created instances so `find`, `joints`,
and `post` can search them. Buffer size is 1023 bytes. When `GOWC_START_LEVEL` is set, entering a start point
clears `last` so the file's command re-applies after a restart/reload.

| Command | What it does |
|---|---|
| `x y z [fx fz]` | Teleports Kratos to `(x, y, z)` and zeroes velocity. With `fx fz`, also rotates him around Y to face `(fx, fz)`. |
| `@n x y z` | Same teleport, waited until at least player frame `n`. |
| `god 1` / `god 0` | Switches GOW2 god mode on or off at runtime. |
| `hero [items_hex [rage [magic]]]` | Prints the hero's owned items bitmask (`+0x54`), rage (`+0x68`), and flags (`+0xa0`). Optional arguments OR bits into items and set rage / magic (`+0x60`). |
| `sethp NAME HP` | Sets the health of the next updated creature with definition name `NAME` to `HP` once (plain write, does not fire health-mark callbacks). |
| `find NAME [...]` | Looks up each token in the level registry, world level (`_DC` and plain hash), definition table, instance cache, and `instance_log2()` (printing world and local coordinates). Prefix a token with `~` (e.g. `find ~colossus`) for case-insensitive substring matching on instance names. |
| `joints NAME [first count]` | For every logged instance with definition name `NAME`, prints world positions of its model's joints `first..first+count-1` (default `0..63`) with script time and frame. |
| `msg ID [count]` | Prints `count` (default `1`) localized game message strings starting at message id `ID` (tutorial hints are `500 + n`). |
| `post NAME TYPE_HEX [a [b]]` | Posts a script message `(type, a, b)` to every logged instance with definition name `NAME` (e.g. `post gopegasus 427 60 2`). |
| `scripts PATTERN` | Prints script variable table slots and every level script object matching `PATTERN` (`-` for all): record, name, type, enabled state, picking mode, position, entity id, `fired_at`, spawn fields, linked object names, and first 40 bytes of `on-code`. Set `GOWC_SCRIPTCODE=1` to also dump the full bytecode block. |
| `fire NAME[,NAME...]` | Immediately schedules (`script_timer_add2` at current script time) every script object whose name matches one of the comma-separated names (case-insensitive). |
| `var T I_HEX [V]` / `varr R T I_HEX [V]` | Reads (and if `V` is given, writes first) script variable index `I_HEX` in table `T` (`0..7`), evaluated using the first script object of record `1` (`var`) or record `R` (`varr`). |
| `trigat x y z [v]` | Runs the trigger point query (table 3) at `(x, y, z)` and prints every hit's owner instance, material id, and listeners. Trailing ` v` turns on verbose per-shape point-query debug output. |
| `trigall PATTERN` | Lists entries in the default level's trigger sphere table (table 3) whose owner definition name matches `PATTERN` (`-` for all), with center, radius, and masks. |
| `trigrid x0 x1 z0 z1 y step` | Runs `trigat` across an XZ grid at height `y` (`step >= 10`), printing every point that hits any trigger. |
| `climbscan cx cz y0 y1 dy r [qmask_hex]` | Casts 24 horizontal rays (every 15 degrees, length `r`) outward from `(cx, y, cz)` at heights `y0..y1` by `dy`, printing hits, normals, surface/ground flags (`CLIMB` when `sf & 0x18`), and owner. Default skip mask `0x49030042`. |
| `floorgrid x0 x1 z0 z1 ytop step` | Casts downward rays (3000 units deep from `ytop`) on an XZ grid (`step >= 5`), printing hit Y (`c` suffix if climbable) or `-`. |
| `ceilgrid x0 x1 z0 z1 ybot step` | Casts upward rays (3000 units up from `ybot`) on an XZ grid (`step >= 5`), printing `y/sf_hex` or `-`. |
| `collobjs x z r` | Calls `engine::coll_dump_near2(x, z, r)` to list collision objects near `(x, z)`. |
| `entities ID` | Dumps all script entities (`entities -`) or the entity with integer id `ID`. |
| `grapples` | Lists every grapple point on the inactive and active grapple rings with instance name, joint, position, reach, cone, flags, and active state. |

### `GOWC_PADSCRIPT`, `GOWC_RAWPADSCRIPT`, and `GOWC_PADFILE`

Implementation: `src/sdk/pad.cpp`.

All three share the same script syntax: a list of steps separated by `;` or newlines:

```text
[f|t]N[+M]:input[,input...] [# comment]
```

- **Clock prefix**:
  - None (`1100+6:cross`): counted in **pad reads** of port 0 (roughly one per game frame in play, much faster
    during level loads).
  - `f` (`f5000+400:ls_up`): counted in **shown frames** (flips — the same clock as `GOWC_SHOT`).
  - `t` (`t2500+500:r1`): counted in **milliseconds** since the first pad read (supported in `GOWC_PADSCRIPT` and
    harness `pad`, not `GOWC_RAWPADSCRIPT`).
- **Duration**: `+M` holds the inputs for `M` units starting at `N` (default `M = 1`).
- **Inputs** (comma-separated, lowercase):
  - PS3 buttons: `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `start`, `select`,
    `up`, `down`, `left`, `right`.
  - XInput aliases (mainly for `GOWC_RAWPADSCRIPT`): `a`, `b`, `x`, `y`, `lb`, `rb`, `menu`, `view`.
  - Full-deflection sticks: `ls_up`, `ls_down`, `ls_left`, `ls_right`, `rs_up`, `rs_down`, `rs_left`, `rs_right`.
  - Exact stick axes (`-32768..32767`, Y up): `lx=<n>`, `ly=<n>`, `rx=<n>`, `ry=<n>`.
- **Comments**: `#` starts a comment that runs to the next `;` or newline.

Differences between the three variables:

- **`GOWC_PADSCRIPT`**: parsed once at startup, mapped through the port's fixed PS3 button map (player key
  bindings never apply). Disables the default 60 FPS HSYNC cap unless `GOWC_FPS_CAP=1`.
- **`GOWC_RAWPADSCRIPT`**: parsed once at startup, injected as a raw XInput controller **before** PC bindings
  and the F1 controls screen (works even when `GOWC_SCRIPT_ONLY=1`).
- **`GOWC_PADFILE`**: points to a file polled every 50 ms. Whenever the file's text changes, all previous file
  steps are replaced and every step's `N` is offset from the **current shown frame** (`flips` is forced on for
  all steps). To keep a writer's truncate-before-write from dropping a held button, an empty file only clears
  active steps if it is still empty on the next check 50 ms later. Each reload is echoed to `stderr` as
  `padfile at flip <n>: ...`. Disables the default 60 FPS HSYNC cap unless `GOWC_FPS_CAP=1`.

Tip: set `GOWC_SCRIPT_ONLY=1` and `GOWC_NOACTIVATE=1` on automated runs so desktop focus and real keyboard/pad
input cannot interfere.

### `GOWC_SHOT*` and `GOWC_DRAWLOG_FILE`

Implementation: `src/platform/rsx/d3d12.cpp`.

All screenshot aids write 32-bit uncompressed `.bmp` files into the working directory (including the PC overlay)
and log `[d3d12] saved <file>` to `gowc.log`. None of them work with `GOWC_HEADLESS` / `GOWC_NULL_GPU`.

- `GOWC_SHOT=frame[:count]`: saves `shot_<flip>.bmp` for `count` consecutive shown frames starting at `frame`
  (default `count = 1`).
- `GOWC_SHOT_EVERY=N`: saves `shot_<flip>.bmp` every `N` shown frames.
- `GOWC_SHOT_MS=N`: saves `shot_t<ms>_<flip>.bmp` every `N` milliseconds of wall time.
- `GOWC_SHOT_FILE=<path>`: polls whether `<path>` exists every 10 flips; while it exists, saves
  `shot_f<frame>_<flip>.bmp` every 100 ms of wall time. Create the file to start capturing, delete it to stop.
- `GOWC_SHOT_SURF=1`: whenever any shot fires (from `GOWC_SHOT*`, `GOWC_DRAWLOG`, or `GOWC_UPS_CUTTEST`), also
  saves every 32-bit color render target (`surf_<addr>_c_<flip>.bmp`) and D24S8 depth/stencil target (`_z_`,
  `_s_`), logging `[surf]` details to `gowc.log`.
- `GOWC_DRAWLOG_FILE=<path>`: polls `<path>` every 30 flips. Write a positive integer `k` to schedule a full
  `GOWC_DRAWLOG` + screenshot `k` flips later, or `k first last step` to also arm `GOWC_CAPTURE` for draws
  `first..last` every `step` draws on that frame.

### `GOWC_RECORD*`

Implementation: `src/platform/rsx/d3d12.cpp` (`rec_writer`, `rec_frame`).

Streams shown BGRA back-buffer frames (with PC overlay) asynchronously via readback buffers and a writer thread
into an `ffmpeg` subprocess encoded with `hevc_nvenc` (`-preset p5 -rc constqp -qp <qp> -pix_fmt yuv420p`, 60
fps):

```sh
gowc-harness launch gow1 \
  --env GOWC_FIXED_STEP=1 \
  --env GOWC_RECORD=out/clip \
  --env GOWC_RECORD_AT=120 \
  --env GOWC_RECORD_N=600 \
  --env GOWC_RECORD_EXIT=1
```

- `GOWC_RECORD=<base>`: turns recording on; writes `<base>_1.mkv`, `<base>_2.mkv`, ... (and
  `<base>_<seg>_<part>.mkv` if window size changes mid-segment).
- `GOWC_RECORD_AT=<frame>`: first shown frame to record (default `1`).
- `GOWC_RECORD_N=<count>`: maximum frames to record (default unlimited). Without `GOWC_RECORD_FILE`, records
  frames `AT .. AT + N - 1`; with `GOWC_RECORD_FILE`, counts total frames recorded across segments.
- `GOWC_RECORD_FILE=<path>`: gate file (polled every 10 frames while active); records only while `<path>` exists,
  starting a new `<base>_<seg>.mkv` each time the file reappears.
- `GOWC_RECORD_EXIT=1`: cleanly flushes ffmpeg and exits the process with code `0` once `GOWC_RECORD_N` frames
  have been written.
- `GOWC_RECORD_FFMPEG=<cmd>`: overrides the `ffmpeg` command (default `ffmpeg`).
- `GOWC_RECORD_QP=<int>`: overrides the NVENC constant quantizer (default `16`).
- Pair with `GOWC_FIXED_STEP=1` (and optionally `GOWC_SYNC_SHADERS=1`) so the game waits cleanly on the encoder
  queue and outputs smooth 60 fps video regardless of real-time speed.

### `GOWC_START_LEVEL` and `GOWC_START_FROM`

Implementation: `src/gow1/game/game_flow.cpp`, `src/gow2/game/game_flow2.cpp`,
`src/gow2/game/script_frame2.cpp`, `src/gow2/game/script_spawn2.cpp`.

Both games map level names directly to `/wad/<name>.wad_ps3` archives on the disc (case-insensitive). The full
table of WAD filenames built into the executables is `k_wad_names` in `src/gow1/platform/media_file.cpp`
(entries starting with `r_` are character, weapon, magic, shell, and permanent resource WADs, not playable
levels).

- **GOW1**: `GOWC_START_LEVEL=<name>` replaces the default `Athn01A` when starting a New Game and leaves controls
  unlocked. Names must be **7 characters or fewer** (`strlen < 8`, matching the 8-byte buffer `g_00505720`), so
  8-character WAD names (such as `athn01ee` or `atret01c`) cannot be passed to `GOWC_START_LEVEL`. If the target
  level has no start point of its own, or if `GOWC_START_FROM=<source_level>` is set (no 7-character cap on
  `GOWC_START_FROM`), the game places Kratos at the level's kind-2 entry point matching `GOWC_START_FROM` along
  with that entry point's camera volume (for example `GOWC_START_LEVEL=athn08a GOWC_START_FROM=atret01c`).
- **GOW2**: `GOWC_START_LEVEL=<name>` replaces `GBL_Global`'s start level for both the shell's preload and New
  Game (up to **15 characters**, `strlen < 16`). It also logs the chosen start point to `stderr`, rearms
  `GOWC_WARP`, and lets start-point trigger zones run again after reloading the initial start save. Pair with
  `GOWC_NO_LOAD=1` and `GOWC_MOVIE_SKIP=1` for automated starts.

#### GOW1 level names (from `k_wad_names` in `src/gow1/platform/media_file.cpp`)

- **Ship / Aegean Sea & Athens**: `athn01a`, `athn01b`, `athn01c`, `athn01d`, `athn01e`, `athn01f`, `athn02a`,
  `athn02b`, `athn02c`, `athn02d`, `athn03a`, `athn03c`, `athn03d`, `athn03e`, `athn04a`, `athn04b`, `athn04c`,
  `athn04d`, `athn05a`, `athn05b`, `athn05c`, `athn05d`, `athn06a`, `athn06b`, `athn06c`, `athn07`, `athn07b`,
  `athn08a`, `athn08b`, `athn08c`, `sewr01`, `sewr02`
- **Desert of Lost Souls**: `dest00`, `dest01`, `dest02`, `dest03`
- **Pandora's Temple**: `pand00a`, `pand00b`, `pand00c`, `pand00d`, `pand00e`, `pand01a`, `pand01b`, `pand01c`,
  `pand01d`, `pand02a`, `pand02b`, `pand02c`, `pand02d`, `pand02f`, `pand02g`, `pand02h`, `pand02i`, `pand03a`,
  `pand03b`, `pand03c`, `pand03d`, `pand03e`, `pand03f`, `pand03g`, `pand03h`, `pand03i`, `pand03j`, `pand04c`,
  `pand04d`, `pand04e`, `pand04f`, `pand04g`, `pand04h`, `pand04j`, `pand04z`, `pand05a`, `pand05b`
- **Hades & Mount Olympus**: `hdes01a`, `hdes01b`, `hdes01c`, `hdes01d`, `hdes01e`, `hdes01f`, `hdes01g`,
  `olymp01`, `olymp02`, `olymp04`
- **Challenge of the Gods / bonus**: `arena06`, `arena08`, `arena09`, `arena10`, `arena12`, `arena14`, `arena19`,
  `arena20`, `arena26`, `arena27`
- **8-char WADs in `k_wad_names`** (valid as `GOWC_START_FROM` or in-game transitions, rejected by
  `GOWC_START_LEVEL`'s `< 8` check): `athn01ee`, `athn03aa`, `athn05aa`, `athn05bb`, `atret01a`, `atret01b`,
  `atret01c`, `level_01`, `pand01bb`, `pand01cc`, `pand02aa`, `pand02dd`, `pand03gg`, `pand04aa`, `pand04ee`,
  `pand04ib` *(plus unused/test WADs `grab`, `mv_01`)*.

#### GOW2 level names (from `k_wad_names` in `src/gow1/platform/media_file.cpp`)

- **Rhodes**: `rhod10`, `rhod15`, `rhod16`, `rhod20`, `rhod23`, `rhod24`, `rhod25`, `rhod27`, `rhod30`, `rhod40`,
  `rhod45`, `rhod50`, `rhod55`
- **Pegasus / Typhon's Cavern**: `pega10`, `pega30`, `pega35`, `pega40`, `pega42`, `pega45`, `pega47`, `pega50`,
  `pega52`, `pega60`, `pega70`, `pega79`
- **Island of Creation / Steeds & Temple of Lahkesis**: `isle06`, `isle08`, `isle10`, `isle12`, `isle13`,
  `isle14`, `isle15`, `isle16`, `isle20`, `isle30`, `isle40`, `isle42`, `isle44`, `isle45`, `isle46`, `isle47`
- **Bog of the Forgotten / Temple of Euryale**: `bog05`, `bog10`, `bog20`, `bog30`, `bog35`, `bog40`, `bog45`,
  `bog70`, `bog75`, `bog80`, `bog85`, `bog87`, `bog90`, `bog210`, `bog215`, `bog220`, `bog225`, `bog245`,
  `bog250`
- **Atlas / Great Chasm**: `atlas210`, `atlas220`, `atlas230`, `atlas235`, `atlas240`, `atlas247`, `atlas250`
- **Palace of the Fates**: `pal05`, `pal10`, `pal15`, `pal17`, `pal20`, `pal25`, `pal30`, `pal35`, `pal40`,
  `pal43`, `pal45`, `pal50`, `pal55`, `pal60`, `pal70`, `pal80`, `pal85`, `pal90`, `pal95`, `pal97`
- **Temple of the Fates / Loom & Summit**: `spir10`, `spir15`, `spir20`, `spir22`, `spir30`, `spir35`, `spir37`,
  `spir38`, `spir40`, `spir50`, `zeus10`
- **Arena / Challenge of the Titans**: `cmbt11`..`cmbt13`, `cmbt21`..`cmbt23`, `cmbt31`..`cmbt33`,
  `cmbt41`..`cmbt43`, `cmbt51`..`cmbt53`, `cmbt61`..`cmbt63`, `cmbt71`..`cmbt73`, `free11`, `free12`, `free13`

*(Note: `gorock01` also appears in `src/gow2/game/trophy_watch2.cpp` as a level name check, though it is not a
standalone WAD in `k_wad_names`.)*

### `GOWC_FPS_FILE`

Implementation: `src/gow1/engine/subsystems.cpp` (GOW1) and `src/gow2/engine/frame_timing2.cpp` (GOW2).

Set `GOWC_FPS_FILE=<path>`. Every 5 game frames, the game opens `<path>` and reads its first byte:

- `'0'` switches `UnlockedFps` off (60 FPS).
- `'1'` switches `UnlockedFps` on (frames step by real wall-clock delta unless `GOWC_FIXED_STEP=1`).

Whenever the setting changes, GOW1 logs `fpsfile: unlocked <0|1>` to `gowc.log` and GOW2 prints the same line
to `stderr`. This lets a pad-scripted run reach a scene reliably at 60 FPS and then flip to unlocked FPS for
high-frame-rate testing or comparison shots.
