---
name: snapshots
description: Build, use and add saved-game snapshots for God of War Collection PC with the agent harness, so a test starts at a chosen point of a game, with its items, upgrades and story state, in seconds. Use on a fresh clone, when a test needs a specific chapter or loadout, or when adding a new starting point.
---

# Snapshots

A snapshot is a full save image in the game's own format, plus a small JSON note, stored in
`build/harness/snapshots/<game>/`. Loading one goes through the game's real "load saved game" path, so the level, the
hero's items and upgrades, and the story variables all come back. Snapshots are made on each machine and never
checked in. What each one should contain is checked in: `tools/harness/snapshots/library.json`.

## Build the library (fresh clone, or after a game update)

```
gowc-harness snapshot rebuild
```

It launches the games, builds every snapshot in `library.json`, then checks each one by loading it from a fresh
title screen, and stops the games. `--game gow1` or `--only <name> ...` limits it; `--shots-dir DIR` keeps the check
screenshots. It takes a few minutes for the whole library.

## Use them

- `gowc-harness snapshot list` shows what's there, with each one's level and notes.
- `gowc-harness goto --snapshot <name>` loads one, from the title screen or mid-play, and waits until it is playable.
  Add `--shot out.png` to take a picture.
- In a scenario: `{"snapshot": {"load": "<name>"}}`, then check `game_state`.
- Read the note before relying on story details: each records what is and isn't faithful to a real playthrough
  (for example, rooms skipped on the way there).

## Add a new starting point

1. Prefer adding it to `library.json`, so everyone can rebuild it. Each entry names the level and what to grant:
   stats, items, upgrade levels (`gowc-harness upgrade`, the game's own Power Up rules), and story variables. Use the
   game's own data and variable names, not guesses. Write the honest `faithful` notes.
2. Rebuild just that one: `gowc-harness snapshot rebuild --only <name>`, and look at its screenshot.
3. For a one-off, or a moment `library.json` can't describe (after a boss, mid-puzzle): reach it with the harness,
   wait until `playable`, then `gowc-harness snapshot save <name> --notes "..."`. Never save while controls are
   locked or a fade or cutscene is running: the snapshot would come back that way.
4. A real save from the game (`DATA*.BIN`) can be loaded the same way: copy it into the snapshot folder.

## When one misbehaves

If a snapshot loads but the hero can't move, or the picture is wrong, rebuild it. If rebuilding doesn't fix it, look
at its `library.json` entry and at `game_state` after loading (`playable`, `controls_locked`, `info_popup`), fix the
entry, and rebuild.
