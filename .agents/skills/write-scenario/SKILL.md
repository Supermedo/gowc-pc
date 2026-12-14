---
name: write-scenario
description: Write, run and debug agent-harness scenarios (repeatable JSON test scripts) for God of War Collection PC, and run many at once with the suite runner. Use to turn a manual check into something others can re-run, or to test a set of scenes in one go.
---

# Write and run scenarios

A scenario is a JSON file (comments and trailing commas allowed) that launches or attaches to the game, runs steps,
checks results and takes pictures. The step reference, with examples, is `tools/harness/scenarios/README.md`. Start by
copying the closest existing scenario in `tools/harness/scenarios/`.

## Writing one

- **Launch block:** the game, `fixed_step: true` (repeatable timing), and `size`, `fps`, `headless` as needed. Set
  `"stop": true` so the game stops at the end.
- **Getting somewhere:** a `cmd` step with `level_load`, or a `snapshot` step, then an `until` step on `game_state`
  expecting `playable: true`. Don't use fixed sleeps for loads.
- **Checks:** `expect` on any command's reply (`==`, `>`, `<`, `!=`, ...), and `save` values into variables for later
  steps.
- **Pictures:** `shot` steps with `not_black` and `retry`, plus `size`, `expect_brightness`, `pixel` or `region` checks.
  A test that only takes pictures, without checks, proves nothing to the next person.
- **Input:** `press`, `tap` and `pad` for PS3 buttons; `key` and `xpad` for real keyboard and controller input through
  the PC bindings.
- **Variables:** use `vars` plus `$name`, so one file covers several sizes or levels. Override them with
  `--set name=value`.
- **Cleanup:** put anything that must always happen (restoring a variable, resuming) in `finally`.

## Timing traps

- **Ticks and frames differ:** a tick is one pad read, a frame is one shown picture. During loads and movies there are
  thousands of ticks per frame. Wait on frames there.
- **Movies end on a released face button**, checked against shown frames: skip one with a frame-timed pad step
  (`"pad": "f0+4:cross"`), not a tick-timed press.
- **Menus fade in.** Wait some frames after opening one before you shoot it.

## Running

- **One scenario:** `gowc-harness run <file> [--set k=v] [--out-dir DIR]`. Reports and pictures go to
  `build/harness/scenarios/<name>/`.
- **Check syntax without the game:** `python3 tools/harness/gowc_harness/scenario.py --validate-only <files>`.
- **Several at once:** `gowc-harness suite <files or folder> --parallel N`. Each scenario gets its own port, and the
  results go into one `report.md` and `report.json`. Keep N small: every scenario is a full game instance.

## When one fails

Read the report: it shows which step failed, the reply, and the pictures taken so far. Re-run the steps by hand from
the CLI to see what the game is doing. If the scenario needs something the harness can't do, use the `harness-extend`
skill instead of adding sleeps.
