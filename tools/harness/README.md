# tools/harness

Host-side tooling for the God of War Collection PC agent harness (Python 3.9+, standard library only).

For usage, setup, cookbook recipes, and full command/variable references, see [docs/AGENT_HARNESS.md](../../docs/AGENT_HARNESS.md). For the TCP JSON-lines wire protocol and module APIs, see [docs/AGENT_HARNESS_PROTOCOL.md](../../docs/AGENT_HARNESS_PROTOCOL.md).

## Files

| Path | Purpose |
|---|---|
| `gowc-harness` | Executable CLI entry point (`gowc_harness.cli:main`) |
| `gowc-harness.cmd` | Windows batch wrapper for `gowc-harness` (untested) |
| `gowc-harness-mcp` | Executable MCP stdio server entry point (`gowc_harness.mcp_server:main`), wired in repo-root `.mcp.json` |
| `gowc-harness-mcp.cmd` | Windows batch wrapper for `gowc-harness-mcp` (untested) |
| `env_catalog.json` | Machine-readable catalog of all 173 `GOWC_*` environment variables (human doc: [docs/HARNESS_ENV.md](../../docs/HARNESS_ENV.md)) |
| `harness.local.json` *(optional, untracked)* | Local override for the PS3 game copy path: `{"disc": "/path/to/BCUS98229"}` |
| `build/build.sh` | Cross-compiles `gow1`, `gow2`, `gamesel` on Linux inside podman (`build/harness/cmake/`) |
| `build/Containerfile` | `gowc-harness-builder` image definition (`llvm-mingw` UCRT + static `zlib`) |
| `build/llvm-mingw-toolchain.cmake` | CMake toolchain file for `x86_64-w64-mingw32-clang++` |
| `gowc_harness/__init__.py` | `PROTOCOL` (`1`) and `DEFAULT_PORT` (`28771`) |
| `gowc_harness/client.py` | Thread-safe TCP JSON-lines `HarnessClient` and `HarnessError` |
| `gowc_harness/cli.py` | CLI parser and 36 subcommand handlers |
| `gowc_harness/mcp_server.py` | JSON-RPC 2.0 MCP stdio server exposing 37 `gowc_*` tools |
| `gowc_harness/runner.py` | Build, disc discovery, isolated deployment, launch (Proton/umu-run + gamescope), status, and stop (`build/harness/`) |
| `gowc_harness/paths.py` | Host <-> Wine/game path translation (`Z:\...` and prefix `dosdevices`) |
| `gowc_harness/png.py` | Pure-Python 24/32-bit BMP to 8-bit RGB PNG encoder with optional integer downscaling |
| `gowc_harness/symbols.py` | PE/COFF symbol table parser, Itanium C++ demangler, and `// @gow1`/`@gow2` PS3 tag scanner (also runnable as a CLI) |
| `gowc_harness/crash.py` | Crash reports (`gowc_crash.json`): find, archive, symbolize (COFF names, PS3 tags, `addr2line` source lines) and summarize them for `gowc-harness crash` / `gowc_crash` |
| `gowc_harness/scenario.py` | JSONC scripted scenario runner, assertion engine, pure-Python PNG decoder/differ/picture assertions, and JSON report writer |
| `gowc_harness/suite.py` | Parallel scenario suite runner with per-scenario port assignment, Ctrl-C cleanup, and aggregate JSON/Markdown reports |
| `gowc_harness/record.py` | Frame-accurate PNG sequence recorder and optional `ffmpeg` MP4 encoder |
| `gowc_harness/goto.py` | `goto`: load a level, wait for the game's `ready` signal, settle, warp, screenshot (CLI `goto`, MCP `gowc_goto`) |
| `gowc_harness/mock_game.py` | In-process/CLI stand-in game server implementing the harness protocol for offline tests |
| `scenarios/README.md` | Scenario file format reference ([scenarios/README.md](scenarios/README.md)) |
| `scenarios/*.json` | Example scenarios (`smoke_gow1.json`, `smoke_gow2.json`, `input_pause_step.json`, `screenshot_title.json`, `memory_peek.json`, `gow1_new_game.json`, `gow1_step_walk.json`) |
| `tests/test_*.py` | `unittest` suites covering client, CLI, MCP server, mock game, PNG, runner, scenario, and symbols |

## Running tests

Python host tests (no game binaries or containers required; one optional podman `llvm-nm` cross-check skips if podman is unavailable):

```sh
python3 -m unittest discover -s tools/harness/tests
```

Validate all scenario files offline:

```sh
python3 tools/harness/gowc_harness/scenario.py --validate-only tools/harness/scenarios/*.json
```

Run the mock game manually to test CLI commands without launching a real build:

```sh
PYTHONPATH=tools/harness python3 -m gowc_harness.mock_game --port 28999
# In another shell:
tools/harness/gowc-harness --port 28999 status --pretty
```

Native C++ JSON/Args/Reply unit tests (for `src/platform/harness/json.cpp`):

```sh
g++ -std=c++20 -Wall -Wextra -Isrc src/platform/harness/json.cpp src/platform/harness/tests/json_test.cc -o /tmp/json_test && /tmp/json_test
```
