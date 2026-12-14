---
name: setup
description: Get a machine ready to build, run and test God of War Collection PC with the agent harness, on Windows or Linux. Use on a fresh clone, when a build or launch fails for environment reasons, or when someone asks how to get started.
---

# Set up for development

## 1. Run the doctor

```
tools/harness/gowc-harness doctor
```

It checks only what applies to this operating system, and prints `ok`, `warning` or `missing` for each item, with a
one-line fix. Add `--json` to get machine-readable output; the MCP tool is `gowc_doctor`. Work through the `missing`
items first, in the order shown, and run the doctor again until it says **ready**.

What it needs, broadly:
- **Everywhere:**
  - Python 3.9 or newer;
  - the player's own PS3 God of War Collection copy, found the way the launcher finds it, or set with
    `GOWC_HARNESS_DISC`. It's only ever read.
- **Windows:** MSYS2 with the CLANG64 environment, plus its clang++, CMake, Ninja and zlib packages. The doctor prints
  the exact `pacman` command for whatever is missing.
- **Linux:** podman for the build container, gamescope for off-screen runs, and umu-run with a Proton.

## 2. Build, then prove the whole chain

```
tools/harness/gowc-harness build gow1 gow2 gamesel
tools/harness/gowc-harness doctor --live
```

`--live` launches a game headless, waits for the harness to answer and stops it. If that passes, building, launching and
controlling the game all work.

## 3. Connect your agent

The repository's `.mcp.json` registers the `gowc-harness` MCP server (`tools/harness/gowc-harness-mcp`). Tools that read
`.mcp.json` pick it up automatically; others can run the same command as a stdio MCP server, or use the CLI directly.

## 4. Get the saved snapshots

Snapshots let a test start at a chosen point in the game, with items and story state. They are made on each machine,
not downloaded:

```
tools/harness/gowc-harness snapshot rebuild
```

This takes a few minutes. The `snapshots` skill covers using and adding them.

## 5. Check it end to end

Run the GOW1 tour scenario, which visits every chapter, a cutscene, a menu and an effect:

```
tools/harness/gowc-harness run tools/harness/scenarios/gow1_tour.json
```

Then look at its pictures under `build/harness/scenarios/`.

## Rules that never change

- Never write to the player's install, saves or disc dump. The harness keeps its builds, prefix, saves and logs under
  `build/harness/`.
- Stop every game you launch (`gowc-harness stop`).
