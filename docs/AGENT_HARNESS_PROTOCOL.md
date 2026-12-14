# Agent harness: protocol and module contract

The agent harness lets a tool or a coding agent drive the running game: pause it, step it, press buttons, take
pictures, read and write memory and settings, and ask each game about its state. This file is the contract
between its parts. The user guide is [AGENT_HARNESS.md](AGENT_HARNESS.md).

```
 agent ── MCP (stdio) ──► tools/harness/gowc_harness/mcp_server.py ─┐
 agent ── shell ────────► tools/harness/gowc-harness (cli.py) ──────┤  HarnessClient
                                                                    ▼
                                   TCP 127.0.0.1:28771, one JSON object per line
                                                                    ▼
          gow1.exe / gow2.exe (Windows, or under Wine / Proton): src/platform/harness (server, core commands)
                                 + src/gow1/harness, src/gow2/harness (each game's own commands)
```

## 1. Turning it on

The game side is off unless the environment variable `GOWC_HARNESS` is set when the exe starts.

| Variable | Meaning |
|---|---|
| `GOWC_HARNESS=<port>` | start the server on `127.0.0.1:<port>`; `1` means the default port **28771** |
| `GOWC_HARNESS_PAUSED=1` | park the game thread at its first tick (tick 1), so a tool can attach before anything happens |

At start each game registers its game-specific commands (`register_game_commands()`) before `harness::start()` binds the TCP socket and writes `gowc_harness.json` beside the exe (`{"port":28771,"pid":1234,"game":"gow1","protocol":1}`), so every command is available as soon as the port answers. The file is removed at a clean exit. The server listens on the loopback address only. Under Wine / Proton the loopback address is the host's, so a Linux tool connects to `127.0.0.1:<port>` directly.

## 2. Wire format

- TCP. UTF-8. One JSON object per line (`\n`) in each direction. A line is at most 1 MiB.
- Request: `{"id": <any scalar, optional>, "cmd": "<name>", ...arguments}`.
- Reply: `{"id": <the request's id>, "ok": true, ...results}` or `{"id": ..., "ok": false, "error": "<message>"}`.
- One reply per request, in order, per connection. Several connections may be open at once.
- Addresses and other large numbers may be sent as JSON numbers or as strings (`"0x10a4f000"`, `"42"`).
  The game sends addresses as strings `"0x%08x"`.
- A malformed line gets `{"ok":false,"error":"bad request: ..."}` and the connection stays open.
- Core commands check argument types strictly: a present non-null value of the wrong type fails (e.g. `ticks must be a number`, `path must be a string`, `append must be a boolean`) instead of falling back to defaults.
- All `timeout_ms` values are clamped to `0 .. 86400000` ms (24 hours).

### Ticks and frames

- A **tick** is one read of pad port 0 by the game thread: once per game frame in play, many times while a
  level loads. Pause, step and the game-thread commands happen at ticks.
- A **frame** is one shown picture (a flip, the number `GOWC_SHOT` counts). Screenshots happen at frames.

Commands marked **game** run on the game thread at a tick (at once while the game is parked by `pause`). When
no tick comes within the timeout (default 10 s; `"timeout_ms"` overrides it on any game command) they fail
with `the game thread is not ticking`. Commands marked **any** answer at once from the connection's thread.

## 3. Core commands (both games and the launcher)

| cmd | where | arguments | result |
|---|---|---|---|
| `ping` | any | | `pong: true` |
| `help` | any | | `commands: [{name, where: "any"/"game", help}]` (every command, each game's own included) |
| `info` | any | | `protocol`, `game` (`"gow1"`, `"gow2"`, `"gamesel"`), `pid`, `port`, `exe`, `cwd`, `headless` (bool) |
| `status` | any | | `tick`, `frame`, `paused`, `parked` (the game thread is waiting in the harness now), `fps` (frames shown in the last second), `uptime_ms`, `script_only`, `can_shoot`, `window_w`, `window_h`, `fullscreen`, `focused`, `offscreen` (the window is kept off every screen: `GOWC_OFFSCREEN`, Windows harness launches) |
| `frame_stats` | any | `frames` = 0 (all in ring, up to 4096), `reset` = false, `hitch_ms` = 33.333 | per-frame timing summary over the last `frames` flips: `frame`, `ring_capacity`, `count`, `hitch_ms`, `hitches`, `fps`, and `{count, min, mean, median, p95, p99, max}` for `frame_ms`, `game_ms`, `rsx_ms`, `gpu_ms` (nulls when GPU timestamps unavailable). With `reset: true`: clears the ring and replies `{reset: true, frame, ring_capacity, count: 0}` |
| `pause` | any | `timeout_ms` = 5000 | asks for a pause, cancels any in-flight `step` budget, and waits until the game thread parks at its next tick: `paused`, `parked` (false when no tick came in time; the pause still holds unless `resume` raced), `tick`, `frame` |
| `resume` | any | | `paused: false`, `tick`, `frame` |
| `step` | any | `ticks` = 1 (`>= 0`), `timeout_ms` = 10000 | pauses if not paused, lets `ticks` ticks run (`0` just parks) and waits until the game is parked again: `tick`, `frame`, `parked`. A concurrent `pause` or `resume` cancels the remaining budget instead of hanging |
| `wait` | any | exactly one of `ticks`, `frames` (from now), `until_tick`, `until_frame`; `timeout_ms` = 30000 | waits: `tick`, `frame`, `timed_out` (bool; still `ok: true`). The game must be running: while it is paused the command fails at once with `cannot wait while the game is paused` (use `step`), unless the target is already reached |
| `screenshot` | any | `path` (as the game sees it; default `harness_shot_<frame>.bmp` beside the exe, using the captured frame number), `timeout_ms` = 5000 | a 32-bit BMP of the next shown frame, PC overlay included: `path` (absolute), `width`, `height`, `frame` (the number of the frame captured). Keeps the game unparked until that frame is captured even if `pause` arrives concurrently, then parks again if paused. Fails with the null backend (`screenshots are not available (headless / null backend)`) |
| `pad` | any | `script` (string, section 5), `append` = false | queues pad steps; they start at the next tick: `ok` |
| `pad_clear` | any | | stops every harness pad step |
| `input_mode` | any | `script_only` (bool; left out: just asks) | when true the keyboard and a real controller are not read; `script_only: false` re-enables real input even if `GOWC_SCRIPT_ONLY=1` was set at launch: `script_only` |
| `settings_get` | any | `name` (optional) | `settings: {Fullscreen: 0, ..., Upscaler: "Off"}` (the names of settings.ini; all of them, or the one). Values are numbers, except `Upscaler` and `UpscaleMode`, which come back by name as in the file |
| `settings_set` | any | `name`, `value` (number, bool, or a value's name such as `"FSR"`) | applied at once and saved, like the Options menu: `name`, `value` |
| `var_list` | any | | `vars: [{name, value, env, help}]` (section 6) |
| `var_get` | any | `name` | `name`, `value` |
| `var_set` | any | `name`, `value` (integer or bool) | `name`, `value` |
| `log_tail` | any | `since` (a sequence number, optional), `max` = 200 (capped at 2000) | lines of gowc.log kept in memory (the last 2000): `lines: [{seq, text}]`, `next` (pass as `since` next time). Without `since`: the last `max` lines; with it: up to `max` lines from that number on |
| `window` | any | `width` (`64..16384`), `height` (`64..16384`), `fullscreen` (all optional) | changes what is given, answers `window_w`, `window_h`, `fullscreen` (bool), `focused` (bool). With no window (`GOWC_HEADLESS`) the sizes are 0 and a change fails (`no window (headless)`) |
| `mem_read` | any | `addr`, `len` (`0..65536`) | `addr`, `hex` (2 lowercase hex characters per byte). Fails without crashing when the range is not readable committed memory (`len: 0` still validates `addr` and replies `hex: ""`) |
| `mem_write` | game | `addr`, `hex` (up to 65536 bytes) | `addr`, `len`. Same check for writable committed memory (empty `hex: ""` still validates `addr` and replies `len: 0`) |
| `peek` | any | `addr`, `type`, `count` = 1, `endian` = `"big"` | `values: [...]` (for `cstr`: `value`, a string of at most 1024 bytes; total read capped at 65536 bytes) |
| `poke` | game | `addr`, `type`, `values` (array or one value), `endian` = `"big"` | `addr`, `len` (total write capped at 65536 bytes, including NUL for `cstr`) |
| `call` | game | `addr`, `args` (up to 4 integers / addresses, default `[]`), `ret` = `"u64"` (`"u32"`, `"f32"`, `"none"`) | validates executable memory at `addr` and calls the native function with integer arguments (Windows x64 convention): `ret` (`null` for `"none"`). A wrong address or signature crashes the game |
| `quit` | any | `code` = 0 | answers (`code`), removes `gowc_harness.json`, then ends the process |
| `crash_test` | game | `kind` = `"read"` (`"write"`, `"div0"`, `"null_call"`), `addr` (read 0x10, write 0x18) | never answers (the connection closes): crashes the game thread on purpose, so `gowc_crash.json` / `gowc_crash.dmp` are written beside the exe (see AGENT_HARNESS.md, Debugging a crash). Fails at once for an unknown `kind` |

`type` is one of `u8 s8 u16 s16 u32 s32 u64 f32 f64 ptr cstr`. `ptr` is a 32-bit game pointer, answered as a
hex string. Game data is **big-endian** (`be<T>` in the source), so `big` is the default; say `"little"` for
plain native variables.

Addresses are native addresses of the running process. The exes are linked at a fixed base (0x10000000, no
ASLR), so a global's address is the same in every run of the same build; `gowc-harness sym <name>` looks one up
in the exe's symbol table.

## 4. Game commands (gow1.exe and gow2.exe)

Each game registers its own commands (`src/gow1/harness`, `src/gow2/harness`) before the server starts; `help` lists what a build has.
Both games answer these (a game that cannot do one says `ok: false`):

| cmd | where | arguments | result |
|---|---|---|---|
| `game_state` | game | | `game`, `level` (the current level's name, `""` when none), `game_paused` (bool), `levels: [{slot, name, ...}]`, `hero_present` (bool), `hero_pos: [x, y, z]`, `hero_facing: [x, y, z]` (when `hero_present` is true; GOW2 also emits `[0, 0, 0]` when absent), `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, and whatever else the game can cheaply tell (documented in AGENT_HARNESS.md) |
| `hero_warp` | game | `x`, `y`, `z` | puts the hero there at his next frame (one tick later): `hero_pos` (the place asked for), `queued: true` |
| `hero_set` | game | any of `health`, `magic`, `red_orbs`, `rage` | sets them (clamped as the game clamps them): `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, `hero_rage` (GOW2 also returns `hero_items`) |

Shared guarantees across both games:
- `game_state` reports `game_paused`, `hero_facing: [x, y, z]`, and `levels: [{slot, name, ...}]`.
- `hero_set` returns the `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, `hero_rage` keys.
- Commands that change game flow or state refuse while a movie is playing (`cannot run while a movie is playing` — in GOW1: `level_load`, `checkpoint_save`, `checkpoint_reload`; in GOW2: `hero_warp`, `hero_set`, `script_var_set`, `script_fire`, `post_message`, `level_load`, `checkpoint_reload`).

## 5. Pad scripts

The syntax of `GOWC_PADSCRIPT` (src/sdk/pad.cpp): steps separated by `;`, each `N+M:input[,input...]`: hold
the inputs for `M` ticks starting `N` ticks from now (`+M` may be left out: 1). `f` before `N` counts shown
frames instead of ticks, `t` milliseconds.

Inputs: `cross circle square triangle l1 r1 l2 r2 l3 r3 start select up down left right`, a stick pushed all
the way `ls_up ls_down ls_left ls_right rs_up rs_down rs_left rs_right`, or an axis value `lx=-12000`
(`lx ly rx ry`, -32768..32767, y up).

`{"cmd":"pad","script":"0+6:cross;30+120:ls_up,r1"}` presses Cross for 6 ticks now, then walks forward
holding R1 for 120 ticks from tick 30. Scripts name PS3 buttons; the player's key bindings do not apply.

## 6. Variables

A variable is a named integer the game reads at a hook site: the run-time form of the port's `GOWC_*` debug
switches (`harness::Var` in src/platform/harness/harness.h). Its first value comes from its environment
variable when it has one. Core variables:

| name | env | meaning |
|---|---|---|
| `fixed_step` | `GOWC_FIXED_STEP` | every game frame steps 1/60 s whatever its real length (runs replay the same way) |
| `mute_paused` | | the sound goes quiet while the game is paused by the harness (default 1) |

Both games have `god`, `magic`, `hero_log` and `player_dmg` (in percent); each adds more of its own: see `var_list` and AGENT_HARNESS.md. Most of the port's older `GOWC_*` aids are still read
once from the environment at start: `tools/harness/env_catalog.json` lists them, and `gowc-harness launch
--env NAME=VALUE` sets them.

## 7. Host side (Python, standard library only, Python 3.9+)

Everything is in `tools/harness/gowc_harness/`. The modules and what the others may rely on:

```python
# __init__.py
PROTOCOL = 1
DEFAULT_PORT = 28771

# paths.py
def to_game_path(host_path: str) -> str    # the path the game process sees (Z:\... under Wine; unchanged on Windows)
def to_host_path(game_path: str) -> str    # the other way

# client.py
class HarnessError(Exception): ...         # the reply had ok false (the message is its "error"), or the link failed
class HarnessClient:
    def __init__(self, host="127.0.0.1", port=None, timeout=30.0)   # port None: $GOWC_HARNESS_PORT or DEFAULT_PORT
    def connect(self) -> "HarnessClient"   # also a context manager; request() connects on first use
    def close(self) -> None
    def request(self, cmd: str, **args) -> dict   # the reply object; raises HarnessError when ok is false
    def advance(self, ticks: int, timeout_ms=None) -> dict   # `step` when the game is paused, else `wait`

# runner.py  (build, deploy, start and stop the game; state under <repo>/build/harness/)
def build(targets=("gow1",), jobs=None, verbose=False) -> int               # 0 on success
def launch(game="gow1", port=DEFAULT_PORT, env=None, headless=False, visible=False, level=None, paused=False,
           fixed_step=False, wait=True, timeout=180.0) -> dict              # {"pid", "port", "run_dir", "log", "game", "display"}
def stop(port=DEFAULT_PORT, force=False) -> bool
def running(port=DEFAULT_PORT) -> dict | None                               # the state of the instance started by launch()
def find_windows_toolchain(env=None) -> dict   # the MSYS2 CLANG64 tools a Windows build uses: {"ok", "source", "bin_dir",
                                               # "tools": {"clang++", "cmake", "ninja", "windres", "zlib"}, "target",
                                               # "missing", "searched", "notes", "error"}; any host

# png.py
def bmp_to_png(bmp_path: str, png_path: str | None = None, max_width=None) -> str   # writes the PNG, returns its path
def bmp_bytes_to_png_bytes(data: bytes, max_width=None) -> bytes            # max_width: made smaller by a whole factor

# symbols.py  (the exe's COFF symbol table)
def load(exe_path: str) -> "SymbolTable"
def parse_address_spec(spec) -> tuple[int | str, int]    # 0x10a4f000, "symbol", "symbol+0x5c": (base, offset)
def resolve_address(spec, get_table) -> int              # the same as a number; get_table() gives the SymbolTable
def scan_tags(src_root: str) -> "TagIndex"               # the source's PS3 address tags (// @gow1 0016670c)
def ps3_to_native(tags, table, game, ps3_addr) -> int | None
class SymbolTable:
    def lookup(self, name: str) -> int | None        # exact name (plain or mangled), then a unique demangled match
    def find(self, text: str, limit=50) -> list[tuple[str, int]]
    def nearest(self, addr: int) -> tuple[str, int] | None   # (symbol, offset): what an address is in

# scenario.py  (scripted runs with checks: tools/harness/scenarios/*.json)
def validate(scenario: dict) -> list[str]            # the problems found without running it
def run(scenario: dict, client, log=print) -> bool
def run_file(path: str, client, log=print) -> bool

# mock_game.py  (a stand-in for the game that speaks this protocol, for tests of the host side)
class MockGame:  # MockGame(port=0).start() -> self; .port; .stop(); also `python -m gowc_harness.mock_game --port N`

# cli.py        main(argv=None) -> int     (tools/harness/gowc-harness runs it)
# mcp_server.py main(argv=None) -> int     (an MCP stdio server: tools/harness/gowc-harness-mcp runs it)
```

Tests are `tools/harness/tests/test_*.py` (unittest): `python3 -m unittest discover -s tools/harness/tests`.
