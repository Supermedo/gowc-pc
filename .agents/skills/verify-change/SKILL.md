---
name: verify-change
description: Prove a change to God of War Collection PC works in the running game with the agent harness. Use for any bug fix, feature or behaviour change in the games (gow1, gow2, gamesel), before calling the work done.
---

# Verify a change in the running game

A change is done when you have seen it work in the game, not when it compiles. Follow these steps in order.

## 1. Know the tools

- `tools/harness/gowc-harness --help` lists every command, and `<command> --help` gives its options. With a game running,
  `gowc-harness help-commands` lists the game's own commands.
- The same features are MCP tools of the `gowc-harness` server in `.mcp.json`.
- The full guide is `docs/AGENT_HARNESS.md`. Read the section for whatever you are about to touch.

## 2. Reproduce before you change anything

1. Build: `gowc-harness build gow1 gow2 gamesel`, or only the game you need.
2. Launch off-screen: `gowc-harness launch gow1 --fixed-step`. Use `--size WxH` when resolution matters, `--fps 60` when
   timing matters (QTE windows, button mashing, animation smoothness), and `--headless` when you need no pictures.
3. Go straight to the moment, instead of playing up to it:
   - a level: `goto <level>` (it waits until the level is playable);
   - a save point with story state: `goto --snapshot <name>` (`snapshot list` shows them);
   - a cutscene: `raw movie_play name=<movie>`;
   - a menu or input: `press`, `pad`, `key` or `xpad`;
   - a state change: `var`, `hero`, `warp`, `poke`, or the game's own commands.
4. Capture the problem: `shot -o before.png`, `state --pretty`, `logs`, `record --frames N --mp4`. Look at every image you
   take. A command that succeeds can still show a black or mid-fade frame.

## 3. Change, rebuild, check again

1. Make the change.
2. `stop`, `build`, `launch`, then reach the same moment the same way.
3. Capture the same evidence. Compare before and after, and say what changed.
4. Check the obvious neighbours of the change: the other game if the code is shared (`src/gow2/shared_files.txt`),
   another resolution, the same scene with the harness off if you touched a hook.

## 4. Leave something others can re-run

- Write the steps as a scenario in `tools/harness/scenarios/`, using the `write-scenario` skill, so the reviewer can
  run `gowc-harness run <file>`.
- Run the harness's own tests if you touched `tools/harness/`: `python3 -m unittest discover -s tools/harness/tests`.

## 5. Clean up

- `gowc-harness stop` for every game you launched. Use one instance unless the task needs more, each on its own
  `--port`.
- Never write to the player's install, saves or disc dump. Everything the harness makes stays under `build/harness/`.

## When the harness can't do something you need

Don't work around it or guess. Add the capability with the `harness-extend` skill, then use it.
