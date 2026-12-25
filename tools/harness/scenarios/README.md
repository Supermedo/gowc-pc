# Agent Harness Scenarios

Scenarios are scripted, repeatable runs of God of War Collection PC (`gow1.exe` / `gow2.exe`) with assertions, screenshot capture/comparison, and JSON reports. They are designed so coding agents and developers can turn a bug report or feature check into a self-contained regression test and re-run it after every change.

All commands and reply fields follow [docs/AGENT_HARNESS_PROTOCOL.md](../../../docs/AGENT_HARNESS_PROTOCOL.md).

---

## Running Scenarios

Via the harness CLI:

```bash
tools/harness/gowc-harness run tools/harness/scenarios/smoke_gow1.json
tools/harness/gowc-harness run tools/harness/scenarios/ultrawide_gow1.json --set size=5120x1440 --out-dir /tmp/uw

# Run a suite of scenarios on per-scenario ports (base-port + i) with aggregate report.json & report.md
tools/harness/gowc-harness suite tools/harness/scenarios/smoke_gow1.json tools/harness/scenarios/screenshot_title.json --parallel 2 --base-port 28805
```

Directly through the `scenario` module (no other CLI needed):

```bash
# Validate one or more scenario files without starting or connecting to the game
python3 tools/harness/gowc_harness/scenario.py --validate-only tools/harness/scenarios/*.json

# Run one or more scenario files against the default port (28771) or a custom port
python3 tools/harness/gowc_harness/scenario.py tools/harness/scenarios/smoke_gow1.json
python3 tools/harness/gowc_harness/scenario.py --port 28771 --set size=5120x1440 --out-dir /tmp/runs tools/harness/scenarios/ultrawide_gow1.json
```

From Python:

```python
from gowc_harness.client import HarnessClient
from gowc_harness import scenario

client = HarnessClient()
try:
    ok = scenario.run_file("tools/harness/scenarios/smoke_gow1.json", client)
finally:
    client.close()
```

### Output Directory & Reports

Each run writes screenshots and a JSON summary report to:

```text
<out_dir>/<scenario-name-slug>/
  report.json
  <shot-name>.png
```

`out_dir` precedence (highest to lowest):

1. `--out-dir` CLI flag / `out_dir=` keyword argument to `scenario.run()`
2. `"out_dir"` field in the scenario JSON (relative paths resolve against the scenario file's directory)
3. `GOWC_SCENARIO_OUT` environment variable
4. Default: `<repo>/build/harness/scenarios`

`report.json` records: `name`, `slug`, `passed`, `started_at`, `duration_ms`, `steps`, `finally`, `failures`, `shots`, and `vars`.

---

## File Format

Scenario files are **JSON with extensions (JSONC)**:

- Single-line `// ...` comments and block `/* ... */` comments are allowed outside strings.
- Trailing commas before `]` and `}` are allowed.

### Top-Level Fields

| Field | Type | Required | Meaning |
|---|---|---|---|
| `name` | string | no | Human-readable scenario name (defaults to file stem). Used for the output directory slug. |
| `description` | string | no | Optional notes about what the scenario verifies. |
| `game` | string | no | Default game for `launch` (`"gow1"`, `"gow2"`, `"gamesel"`). |
| `launch` | object | no | Launches or restarts the game before running `steps`. If omitted, attaches to an already-running game (failing clearly if none answers `ping`). |
| `defaults` | object | no | Default options inherited by steps: `timeout_ms`, `every_ms`, `max_diff`, `continue_on_fail`. |
| `vars` | object | no | Initial saved variables available as `$name` in steps and expectations. |
| `steps` | list | **yes** | Ordered list of steps to execute. Execution stops on the first failure unless a step sets `"continue_on_fail": true`. |
| `finally` | list | no | Cleanup steps that always run after `steps` (pass or fail), as long as launch/attach succeeded. Errors in `finally` are logged as warnings, not fatal. |
| `stop` | bool | no | When `true`, calls `runner.stop(port=...)` at the end of the run (pass or fail). |
| `out_dir` | string | no | Overrides the output directory for this scenario's report and screenshots. |

### `launch` Block

```json
"launch": {
  "game": "gow1",
  "port": 28771,
  "level": "athn01a",
  "headless": false,
  "visible": false,
  "fixed_step": true,
  "paused": false,
  "env": { "GOWC_GOD": "1" },
  "restart": true,
  "wait": true,
  "timeout": 180,
  "size": "3440x1440"
}
```

- When `launch.port` is set, the runner closes and retargets the client to `launch.port` so all steps talk to the launched port.
- When `restart` is `true`, or no responding instance of the requested `game` is running on the port, the runner calls `runner.stop(port=...)` followed by `runner.launch(...)`.
- When `restart` is `false` (default) and a responding instance of the same `game` is already running on the port, the existing instance is reused.
- `size` (`"WxH"`, default `1280x720`) sets the off-screen gamescope output and the game's `WindowWidth`/`WindowHeight`, so screenshots come out at that size.
- Every field in `launch` (e.g. `"size": "$size"`, `"level": "$level"`, `"fps": "$fps"`, `"env": {"KEY": "$val"}`), as well as top-level `name` and `out_dir`, supports `$var` and `${var}` substitution from `vars` and `--set KEY=VALUE` CLI overrides.
- When `paused` is `true` (`GOWC_HARNESS_PAUSED=1`), the game thread parks at tick 1. Use `step` (not `wait`) while paused.
- Without a `launch` block, the runner sends `ping` to attach to the running game and fails clearly if nothing answers.

---

## Step Kinds

Every step object has exactly one step-kind key, plus optional common fields:

- `"label"`: custom text shown in the log and report instead of the auto-generated description.
- `"continue_on_fail"`: `true` to keep running subsequent steps even if this step fails (the overall scenario still returns `false`).
- `"expect"`: assertions evaluated on the command reply (on command-producing steps).
- `"save"`: `{"var_name": "reply.path"}` mappings extracted from the reply into saved variables.

### 1. `cmd` - Any Protocol Command

```json
{
  "cmd": "game_state",
  "args": {},
  "timeout_ms": 10000,
  "expect": { "hero_present": true, "hero_health": { ">": 0 } },
  "save": { "start_pos": "hero_pos", "hp": "hero_health" }
}
```

Error handling options on `cmd` (also supported on `peek`, `poke`, `mem`, `set`, `var`):

- `"allow_error": true` - do not fail if the game replies `ok: false`; evaluates `expect`/`save` against `{"ok": false, "error": "..."}`.
- `"expect_error": "substring"` - require the command to fail with an error message containing `"substring"`.
- Reserved wire envelope keys (`"id"`, `"cmd"`) are rejected inside `args`.

### 2. `wait` - Wait for Ticks or Frames

```json
{ "wait": { "frames": 600 }, "timeout_ms": 30000 }
{ "wait": { "ticks": 120 } }
{ "wait": { "until_tick": 500 } }
{ "wait": { "until_frame": 300 } }
```

Specify exactly one of `ticks`, `frames`, `until_tick`, `until_frame`. Fails if the reply has `timed_out: true` unless `"allow_timeout": true` or `"expect"` explicitly checks `"timed_out"`. `wait` fails immediately with `"cannot wait while the game is paused"` if the game is paused (use `step` instead). During intro movies or level loads, prefer `frames` / `until_frame` because the game polls the pad thousands of times per frame.

### 3. `step` - Advance While Paused

```json
{ "step": 130 }
{ "step": { "ticks": 10, "timeout_ms": 10000 }, "expect": { "parked": true } }
```

### 4. `pause` and `resume` Shorthands

```json
{ "pause": true }
{ "pause": { "timeout_ms": 5000 }, "expect": { "parked": true } }
{ "resume": true }
```

### 5. `press` - Press Buttons and Wait/Step Through

```json
{ "press": ["cross"], "ticks": 6 }
{ "press": ["ls_up", "r1"], "ticks": 30, "delay": 5, "wait": true }
```

Queues a `pad` script (`"{delay}+{ticks}:{buttons}"`) with `append: true` by default (set `"append": false` to replace any active pad script). Unless `"wait": false`, it checks `status.paused` and advances `delay + ticks + 2` ticks using `step` (when paused) or `wait` (when running). `"press"` may be a single button string or a list of button names from section 5 of the protocol.

### 6. `tap` - Sequential Button Taps

```json
{ "tap": ["down", "down", "cross"], "ticks": 4, "gap": 6 }
{
  "tap": [
    "start",
    { "buttons": ["ls_up", "r1"], "ticks": 20, "gap": 4 },
    ["cross"]
  ],
  "wait": true
}
```

Compiles a sequence of presses into a single `pad` script (`0+4:down;10+4:down;20+4:cross`) and, unless `"wait": false`, advances `total_ticks + 2` ticks via `step` (if paused) or `wait` (if running).

### 7. `pad` - Raw Pad Script

```json
{ "pad": "0+120:ls_up" }
{ "pad": "0+6:cross;30+120:ls_up,r1", "append": true }
{ "pad": { "script": "0+60:ls_right", "append": false } }
```

### 8. `shot` - Screenshot Capture & Picture Assertions

```json
{ "shot": "after_walk" }
{
  "shot": "title_screen",
  "size": [1280, 720],
  "not_black": true,
  "retry": { "times": 3, "wait_frames": 10 },
  "expect_brightness": { ">": 15 },
  "pixel": { "x": 640, "y": 360, "rgb": [180, 120, 60], "tol": 20 },
  "region": { "x": 20, "y": 20, "w": 200, "h": 40, "to": "refs/hud.png", "tol": 0.02 },
  "compare": {
    "to": "refs/title_screen.png",
    "max_diff": 0.02,
    "update": false
  }
}
```

- Asks the game for a BMP at `paths.to_game_path("<out_dir>/<slug>/<name>.bmp")`, converts it to `<out_dir>/<slug>/<name>.png` with `png.bmp_to_png`, and always removes the temporary BMP even if conversion fails (set `"keep_bmp": true` to keep it).
- Right after launch, the harness answers `ping` before D3D12 initializes, so `status.can_shoot` starts `false`; poll `status.can_shoot == true` with `until` before taking a screenshot.
- Picture assertions (all pure-Python stdlib; accepted on the step or inside `"shot": { "name": "...", ... }`):
  - `expect_brightness`: operator object (e.g. `{">": 15}`) or number checked against mean Rec. 601 luma in `0..255`.
  - `not_black`: `true` fails when mean luma `<= 2.0` (or pass a custom numeric luma floor).
  - `retry`: `{"times": N, "wait_frames": F}` re-shoots up to `N` additional times (waiting `F` frames via `wait` when running or `step` when paused) until all picture assertions pass.
  - `size`: `[w, h]` or `"WxH"` string (e.g. `"$size"`) asserting the decoded PNG dimensions.
  - `pixel`: single `{"x", "y", "rgb": [r, g, b], "tol": N}` probe or list of probes; each channel must be within `tol` (default `0`).
  - `region`: single `{"x", "y", "w", "h", "to", "tol"|"max_diff", "update"?}` (or `"rect": [x, y, w, h]`) or list of regions compared against either a pre-cropped `(w, h)` reference PNG or a full-frame reference PNG.
- When `compare` is provided:
  - `to` is resolved relative to the scenario file's directory (unless absolute).
  - Both PNGs are decoded in pure Python (8-bit non-interlaced RGB/RGBA/Grayscale, all five PNG filter types) and compared by **mean absolute per-channel difference** as a fraction in `[0.0, 1.0]`.
  - If the reference image is missing and `compare.update` is `true` or `GOWC_SCENARIO_UPDATE=1`, the captured PNG is copied to the reference path and the step passes.

### 8b. `record` - Frame-Accurate Sequence Capture

```json
{
  "record": {
    "name": "poseidon_rage",
    "frames": 60,
    "every": 1,
    "mp4": true,
    "fps": 30
  },
  "expect": { "count": 60 },
  "save": { "clip_mp4": "mp4" }
}
```

Captures numbered PNGs (`frame_000000.png`, ...) under `<out_dir>/<slug>/<name>/` by pausing the game, taking each screenshot frame-accurately, stepping `every - 1` frames between captures, and restoring the prior paused/running state. When `"mp4": true`, encodes `recording.mp4` via `ffmpeg` if on `PATH` (otherwise keeps the PNGs and sets `mp4_skipped: true`).

### 9. `until` - Poll Until Expectations Hold

```json
{
  "until": {
    "cmd": "game_state",
    "args": {},
    "expect": { "hero_present": true },
    "allow_error": false
  },
  "timeout_ms": 120000,
  "every_ms": 500,
  "save": { "initial_level": "level" }
}
```

Repeatedly sends `until.cmd` every `every_ms` (default `250`) until all expectations pass or `timeout_ms` (default `defaults.timeout_ms` or `30000`) elapses. Set `until.allow_error: true` to keep polling across transient command errors.

### 10. `peek`, `poke`, and `mem` - Memory Access (with Symbol Resolution)

```json
{ "peek": { "addr": "g_0053aaa4+0x5c", "type": "f32" }, "expect": { "values[0]": { ">=": 0 } } }
{ "poke": { "addr": "g_0053aaa4+0x5c", "type": "f32", "values": [100.0] } }
{ "mem": { "addr": "g_0053aaa4", "len": 16 }, "save": { "raw": "hex" } }
{ "mem": { "addr": "0x1053aaa4", "hex": "00000000" } }
```

- `addr` accepts an integer, a hex/decimal string (`"0x1053aaa4"`), a saved variable (`"$ptr"` or `"$ptr+0x10"`), or `"symbol"` / `"symbol+0xoffset"` / `"symbol-0xoffset"`.
- Symbolic addresses query `info.exe`, convert it via `paths.to_host_path`, and look up the symbol via `symbols.load(exe).lookup(name)` (cached per run).
- Valid `type` values: `u8`, `s8`, `u16`, `s16`, `u32`, `s32`, `u64`, `f32`, `f64`, `ptr`, `cstr`. Optional `endian`: `"big"` (default) or `"little"`.
- Note: `peek` replies only `values` (or `value` for `cstr`), with no `addr` field.

### 11. `set` and `var` - Settings and Variables Shorthands

```json
{ "set": { "VSync": 0, "Sharpness": 4 } }
{ "var": { "fixed_step": 1, "god": 1 } }
```

Each key/value pair calls `settings_set` (`set`) or `var_set` (`var`). Note that `Upscaler` and `UpscaleMode` return enum string names (`"Off"`, `"DLSS"`, `"FSR"`, `"Native"`, `"Quality"`, etc.), while all other settings return integers.

### 12. `log` - Assert Over `log_tail`

```json
{ "log": "contains", "text": "[rsx] flip", "since_start": true }
{ "log": "not_contains", "text": "FATAL", "since_last": true }
{ "log": "regex", "pattern": "level\\s+athn\\d+", "since_last": true }
{ "log": "mark" }
```

- Tracks the `log_tail` sequence cursor (`next`) across the run.
- `"since_start": true` fetches from the start of the game's buffered log (sends `since: 0` with default `max: 2000`; omitting `since` in `log_tail` returns only the last `max` lines).
- `"since_last": true` (the default when neither `since_start` nor `since` is set) passes the cursor from the previous `log` step.
- `"since": N` passes an explicit sequence number.
- `"log": "mark"` advances the cursor without asserting anything.

### 13. `sleep_ms` - Wall-Clock Delay

```json
{ "sleep_ms": 100 }
```

### 14. `repeat` - Loop Sub-Steps

```json
{
  "repeat": {
    "times": 3,
    "as": "i",
    "steps": [
      { "step": 10 },
      { "cmd": "status", "expect": { "parked": true } }
    ]
  }
}
```

`"as"` (optional) binds the 0-based iteration index into saved variables.

### 15. `if` / `then` / `else` - Conditional Branching

```json
{
  "if": { "cmd": "status", "expect": { "paused": true } },
  "then": [{ "resume": true }],
  "else": [{ "comment": "already running" }]
}
```

If `"cmd"` is omitted, `"expect"` is evaluated against the current saved variables.

### 16. `comment` - Annotation Step

```json
{ "comment": "Verify hero moved forward along Z" }
```

### 17. `snapshot` - Save or Load a Full Saved-Game Snapshot

```json
{ "snapshot": { "load": "athens" }, "expect": { "ok": true, "state.level": "athn04a" } }
{ "snapshot": { "save": "after_boss", "notes": "Boss defeated" } }
```

Saves or restores a full save-image snapshot under `build/harness/snapshots/<game>/`. `load` accepts optional `game` (`"gow1"`/`"gow2"`), `pos` (`[x, y, z]`), `settle_frames` (default `3`), `timeout` (seconds, default `120`), and `root`; it waits until the game reports ready and returns the restored `state` and `meta` for `expect` / `save`. Works directly from the title menu or mid-play.

---

## Expectations, Paths, and Variables

### Paths

Paths use dot notation and `[index]` brackets (including negative indices):

- `"level"`
- `"hero_pos[2]"`
- `"vars[0].name"`
- `"lines[-1].text"`

### Operators

An expectation entry is either direct equality `{"path": value}` or an operator object `{"path": {op: operand, ...}}` (multiple operators in one object are all checked):

| Operator | Meaning | Example |
|---|---|---|
| `==` | Exact JSON equality (booleans never equal ints) | `{"level": {"==": "athn01a"}}` |
| `!=` | Inequality | `{"hero_pos[2]": {"!=": "$start_pos[2]"}}` |
| `>` `>=` `<` `<=` | Numeric or string ordering | `{"hero_health": {">": 0, "<=": 100}}` |
| `in` | Actual is a member of operand list/str/object | `{"game": {"in": ["gow1", "gow2"]}}` |
| `contains` | Actual str/list/object contains operand | `{"exe": {"contains": "gow1"}}` |
| `matches` | Actual string matches regex (`re.search`) | `{"level": {"matches": "^athn\\d+"}}` |
| `approx` | `[target, tolerance]`: `abs(actual - target) <= tolerance` | `{"hero_pos[0]": {"approx": ["$x0", 0.5]}}` |
| `len` | Length equals int, or satisfies nested operator dict | `{"vars": {"len": {">": 0}}}` |

### Variables (`save` and `$var`)

- `"save": {"start_pos": "hero_pos", "hp": "hero_health"}` extracts values from the step's reply.
- Reference saved variables in expectations or later step arguments with `"$name"`, `"$name[index]"`, or `"$name.field"`.
- `"$name"` whole-string references preserve the original JSON type (int, float, bool, list, object).
- `"${name}"` interpolates a variable inside a larger string (e.g. `"ultrawide gow1 ${size}"`).
- Prefix with `"$$"` to pass a literal `"$"` (`"$$foo"` -> `"$foo"`, `"$${name}"` -> `"${name}"`).

---

## Included Example Scenarios

- [smoke_gow1.json](smoke_gow1.json) - Launch GOW1 headless, check `info`/`status`, round-trip a setting and a variable, and stop cleanly.
- [smoke_gow2.json](smoke_gow2.json) - Same headless smoke check for GOW2.
- [input_pause_step.json](input_pause_step.json) - Attach to a running game, pause, step, press a button while paused, verify ticks advance as expected, and resume in `finally`.
- [screenshot_title.json](screenshot_title.json) - Launch GOW1 with rendering enabled, poll until `can_shoot` is ready, wait for frames, capture a PNG screenshot, and stop.
- [memory_peek.json](memory_peek.json) - Attach to GOW1, peek `g_0053aaa4` via symbol resolution and verify raw memory reads.
- [gow1_tour.json](gow1_tour.json) - Launch GOW1, `level_load` through all six chapters from the title menu, play and skip each chapter's story movie (`movie_play`, `pad "f0+4:cross"`), open the pause menu, frame-step Poseidon's Rage, with a screenshot at every stop (~66 s).
- [gow1_new_game.json](gow1_new_game.json) - Launch GOW1 with `fixed_step`, wait for the title screen, start a New Game, skip intro movies with frame waits, verify gameplay (`hero_health > 0`), capture a screenshot, and stop.
- [gow1_step_walk.json](gow1_step_walk.json) - Attach to a running GOW1 game in play, pause, save `hero_pos`, step 60 ticks holding `ls_up`, verify `hero_pos` changed, and resume in `finally`.
- [ultrawide_gow1.json](ultrawide_gow1.json) - Parameterized GOW1 ultrawide scenario (`--set size=3440x1440` or `5120x1440`, `--set all_chapters=true|false`) with `size` and `not_black` shot assertions.
- [ultrawide_gow2.json](ultrawide_gow2.json) - Parameterized GOW2 ultrawide scenario (`--set size=3440x1440` or `5120x1440`) with `size` and `not_black` shot assertions.
- [game_aa_gow2.json](game_aa_gow2.json) - GOW2 at 2160p with `GameAA` on, off and on again: checks the default, the size of the scene's targets in the log, and a non-black shot of each.
- [windows_offscreen.json](windows_offscreen.json) - Windows hosts only: a default launch keeps the window off every screen and never focused (`GOWC_OFFSCREEN`) through a 3440x1440 resize, fullscreen and back, with a non-black screenshot at each size.
