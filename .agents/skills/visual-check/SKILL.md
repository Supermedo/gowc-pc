---
name: visual-check
description: Capture and compare what God of War Collection PC draws, such as screenshots at chosen resolutions, before/after comparisons between two builds, contact sheets and frame-by-frame recordings, with the agent harness. Use for rendering, UI, HUD, aspect ratio, effects or animation work, and for PR screenshots.
---

# Check what the game draws

## Taking good pictures

- **Launch at the size you care about:** `gowc-harness launch gow1 --fixed-step --size 3440x1440`. A plain launch goes
  back to 1280x720.
- **Wait for a picture that's actually ready:** `goto <level> --shot out.png`, or `goto --snapshot <name> --shot
  out.png`, waits until the level is playable (no fade, no camera fly-in, controls unlocked) before shooting. For other
  moments, wait a few frames (`wait --frames N`) and check `state` (`screen_cover`, `menu_open`, `movie_playing`).
- **Look at every image.** A black, mid-fade or still-loading frame means the wait was too short, not that the game is
  broken. Retake it.
- **Exact moments:** `pause`, then `step N` between shots. A screenshot while paused lets the game run just until the
  next frame is shown.
- **Motion and effects:** `record --frames N --every K --out DIR --mp4`. It keeps numbered PNGs too. It can skip a frame or
  two between captures, so don't use it to prove a single-frame glitch.

## Before and after two builds

1. Make a second checkout of the base (for example `git worktree add ../base main`) and build it there. Each checkout
   builds and runs from its own `build/harness/`.
2. Run the **same** scenario in both, at the same size and settings, on different ports (`--port`, or `suite
   --base-port`).
3. Pair the images side by side (for example ImageMagick `montage`), and say what each pair shows.

## Making it repeatable

- Put the shots in a scenario (the `write-scenario` skill). Make the size a variable, so one file covers every
  resolution: `gowc-harness run file.json --set size=5120x1440`.
- Add picture checks to the shot steps: `not_black` with `retry`, `expect_brightness`, `size`, `pixel` probes, or a
  `region` compared with a reference image.

## For a pull request

Put the images on a separate assets branch of your fork, not in the code diff, and link them by commit. Say how each
image was taken (build, size, settings).
