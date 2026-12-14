---
name: benchmark
description: Check whether a change to God of War Collection PC made the games slower, by comparing frame times before and after with the agent harness's benchmark. Use for renderer, engine, threading or other performance-sensitive changes, and before opening a PR that touches hot code.
---

# Check performance

`gowc-harness benchmark` (MCP `gowc_benchmark`) runs a fixed set of scenes uncapped, at a fixed size and with fixed
game steps, and measures each frame: total frame time, game-thread time, render-thread time and GPU time. It saves
the results as a baseline, or compares them with one and gives a verdict. `--help` lists every option; the default
scene list is in `tools/harness/benchmarks/`.

## The before/after check

1. **Measure the base.** Check out the code without your change (your branch's base, or `main`), build it, then:
   ```
   gowc-harness benchmark --save-baseline base --repeat 3
   ```
   A second checkout (`git worktree add`) lets you keep both builds; baselines are stored per checkout under
   `build/harness/benchmarks/`, so copy the baseline file across, or run both from the same checkout one after the
   other.
2. **Measure the change.** Build with your change, then:
   ```
   gowc-harness benchmark --compare base --repeat 3
   ```
   It exits non-zero when a scene's median frame time got slower than the threshold (`--threshold`, in percent).
3. **Read the table, not just the verdict:**
   - **Spread** is how much the repeats differed. A delta smaller than the spread is noise. Re-run with more
     `--repeat` or `--frames` before believing it.
   - **Which column moved** says where the cost is: Game (game logic), RSX (turning PS3 draw commands into D3D12),
     GPU (the graphics card's own time). A change that only moves GPU time matters less on fast cards.
   - **Hitches** are frames over the hitch threshold. The first run after a fresh shader cache has some; run again.

## Keep the measurement fair

- **Quiet machine.** Close heavy programs and don't build while it runs. The tool warns when the machine is busy.
- **Same everything.** Same size (`--size`), same scenes, same settings, same machine for both runs.
- **Focus with `--scene`** to re-run only the scenes your change affects.
- **Missing snapshots.** A scene falls back to loading its level when its snapshot is missing; the table notes it.
  Build the snapshots first (the `snapshots` skill) so both runs use the same starting point.

## Prove the tool catches a slowdown

`gowc-harness benchmark --compare base --spin-us 1500` adds 1.5 ms of busy work per frame. Every scene should come
back as a regression. Use it when you doubt the setup.

## Report it

In a PR, give the two commands you ran, the comparison table, the machine (CPU, GPU, OS), and how many repeats. Say
plainly when a difference is within the noise.
