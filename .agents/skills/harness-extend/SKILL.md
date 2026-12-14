---
name: harness-extend
description: Add a new capability to the God of War Collection PC agent harness, such as a game command, a run-time switch, a game_state field, an input, a check or a host-side tool, so it works from both the CLI and MCP. Use when the harness can't yet do what a task needs.
---

# Extend the agent harness

The harness grows with the work. When a task needs something it can't do yet, add it properly, then use it.

## 1. Decide where it belongs

| You need | Put it in |
|---|---|
| To read or change game state (a value, an object, a level, an action) | A **game command** in the game's harness code: `src/gow1/harness/`, `src/gow2/harness/` |
| A switch to turn game behaviour on or off at run time (a debug aid) | A **`harness::Var`** at the place in game code that reads it |
| A new field in `game_state` | That game's `cmd_game_state` |
| Something general: timing, input, capture, files, the server itself | The **harness core**: `src/platform/harness/` |
| A workflow built from existing commands: waiting, comparing, reporting, orchestration | The **host side**: `tools/harness/gowc_harness/` (Python 3.9+, standard library only) |

Read `docs/AGENT_HARNESS.md`, "Extending the harness", for the worked examples, and look at an existing command
of the same kind first and copy its pattern.

## 2. Game-side rules

- **Commands that touch game memory or call game code run on the game thread.** Register them with `kGameThread`, so
  they run between two frames. Use `kAnyThread` only for state that is safe from any thread.
- **Validate everything.** Check argument types and ranges, and refuse in unsafe states: a movie playing, a level
  loading, no hero, a paused harness, or anything else that can crash or hang the game. Return a clear `fail(...)`
  message that says why.
- **Hooks in game code do nothing unless the harness is enabled** (`harness::enabled()`, or a `Var` that defaults
  to 0). Mark them `PC harness`. Never change PS3 behaviour on the normal path.
- **Keep decompiled code faithful.** Keep its PS3 address tags. Prefer a small hook that calls into new harness code
  over editing game logic.
- Names are `lower_snake_case`; `add_command` keeps the name and help strings by pointer, so use string literals.

## 3. Host-side rules

- Every capability is reachable from **both** the CLI (`cli.py`) and the MCP server (`mcp_server.py`). A game command is
  always reachable through `raw <name> key=value` and MCP `gowc_command`; add a dedicated subcommand or tool when it
  will be used often.
- If it's useful in scenarios, add a scenario step in `scenario.py`, with validation.
- No dependencies outside the Python standard library.

## 4. Prove it

1. Build: `gowc-harness build gow1 gow2 gamesel`.
2. Use the new capability live on the task it was made for, following the `verify-change` skill. Show the
   result.
3. Add unit tests in `tools/harness/tests/`, using `mock_game.py` for host logic, and run
   `python3 -m unittest discover -s tools/harness/tests`. The MCP test pins the exact tool list: add new tools there.
4. Check the game still behaves as before with the harness off.

## 5. Document it in the same change

- Add it to the command, variable or tool tables in `docs/AGENT_HARNESS.md`, with an example in the cookbook if it's a
  workflow.
- A new `GOWC_*` variable goes in `docs/HARNESS_ENV.md` and `tools/harness/env_catalog.json`.
- A reusable multi-step workflow deserves its own skill in `.agents/skills/`.
