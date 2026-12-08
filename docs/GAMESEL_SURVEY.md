# GAMESEL survey (the PS3 game-select menu)

Boot chain on the PS3: `EBOOT.BIN` → `GAMESEL.self` → `GOW1.self` / `GOW2.self` (each step is a
`sys_game_process_exitspawn2`). Inputs: `work/bin/GAMESEL.elf` (21 MB), `work/bin/EBOOT.elf` (4.3 MB).
Survey tables: `work/gamesel/` (functions.tsv, imports.tsv, strings.tsv, match_gow1/2.tsv, dups.tsv, Ghidra C in
`c/`), `work/eboot/`.

I went the fast route here: no full decompile. `gamesel.exe` (src/gamesel/main_pc.cpp) is a PC launcher that
draws the same screen from the same disc files and follows GAMESEL's menu logic.

## GAMESEL.elf

| | |
|---|---|
| entry / TOC | 0x2a2970 / r2 0x2b8588 (TOC section 0x2b0588–0x2b4de0) |
| text | 0x10000–0x29bae0; 6060 functions (5934 code + 126 import stubs), 2,554,140 code bytes |
| data | one 18.5 MB section at 0x2b4f80: the embedded assets (below) |
| imports | cellGcmSys 30, sysPrxForUser 21, sys_io 15 (pad/kb/mouse), cellResc 14, cellSpurs 13, sys_fs 9, libvdec 8, cellAudio 7, cellSysutil 6, cellSysmodule 3 |

**Not the God of War engine.** It is a Sony PSGL (OpenGL ES + Cg + PSGLFX) app on the Sony Sample Framework
(FWApplication / FWGLApplication / FWCellGLWindow / FWInput). Code layout:

- app + framework + crt: 0x10200–0x1e100, 289 functions, 57,088 bytes (the only game-specific code);
- PSGL / Cg / PSGLFX: ~0x1e100–0x1af000 and 0x1e8000–0x217000 (~1.6 MB, Sony library, built -O0);
- C library: ~0x1af000–0x1e8000 and up to 0x26c000;
- SCREAM + snd_stream + wws (build "Jun 24 2008"): ~0x217000–0x23c000, the same sound library as GOW1.

**Shared with the games** (tools/gamesel_dups.py: equal words with addresses masked, same TOC strings/constants,
callees paired to a fixpoint): 1395 functions, 355,152 bytes = 13.9 % of the code, nearly all GOW1 (SCREAM
157 KB, C library 142 KB, wws 34 KB). Address-masked fingerprints alone (tools/match.py): 19.4 % vs GOW1,
19.5 % vs GOW2, 6.2 % vs EBOOT.

### The menu (GameSelectApp, vtable 0x2a1808)

- onInit 0x10f68: loads five GTFs embedded in the ELF, a SCREAM bank (embedded copy of `data/GENERAL.bnk`)
  and streams `data/bootloader.wav`; creates 20 pad filters (sticks, d-pad, face buttons).
- onUpdate 0x11528: index 0..3 (wraps), up/down (stick or d-pad) moves, cross picks:
  0 → `/dev_bdvd/PS3_GAME/USRDIR/GOW1.self`, 1 → `GOW2.self`, 2 → bonus overlay (circle closes),
  3 → plays `data/BonusCredits.m2v` + `.vpk` (cellVdec MPEG-2, 1280x720). Fades: pictures 1/15 per frame,
  leave 1/60, fade to/from black 1/30; music volume = (1 − |black|) × 1024; blips 2/3/4 from the bank.
- onRender 0x11b50: ortho 1920x1080, four full-screen textured quads (one picture per item, alpha-blended by
  their fades), the bonus overlay added over a 90 % black quad, a final black quad. (A sin-driven
  translation is loaded into the modelview but reset by glLoadIdentity before drawing: no visible motion.)
- main 0x1a258: after the loop, unloads modules and calls `sys_game_process_exitspawn2(path, 0, 0, 0, 0,
  0x3e9, 0x10)` with the path stored at 0x1f00d00.

### Assets (all also on the disc, byte-identical)

| ELF data | disc file (`PS3_GAME/USRDIR/data/`) |
|---|---|
| 0xd58a50 | gow_i1080.gtf (menu, GOD OF WAR highlighted) |
| 0x10dcad8 | gow_ii1080.gtf (GOD OF WAR II highlighted) |
| 0x2cc8b8 | gow_bonus1080.gtf (bonus highlighted) |
| 0x9d49c8 | gow_credits1080.gtf (credits highlighted) |
| 0x650940 | gow_bonusoverlay1080.gtf (bonus note + "Return to Main Menu") |
| 0x2b90c0 | GENERAL.bnk (79,856 bytes, menu blips) |
| - | bootloader.wav (48 kHz 16-bit stereo PCM, music), BonusCredits.m2v/.vpk (credits movie) |

Each GTF: 0x80-byte header, one texture, format 0xa5 (A8R8G8B8 linear), 1280x720, pitch 0x1400.

## EBOOT.elf

Bluepoint "Pico" boot: 8345 functions, 4 MB text, ~5 % shared with GOW1/GOW2. Loads sysmodules, boot/content
checks, HDD game dir, NP/network init, pad init, reads `demo.pack` (KROTOS_HIDDEN_COMBO, button behaviour keys),
`defaultSettings.cxml`, a logo sound bank, then exitspawns GAMESEL.self. Nothing the PC needs: gamesel.exe is
the PC entry.

## The PC launcher (src/gamesel/main_pc.cpp, target `gamesel`, built in build_g)

- Pictures and music read from the disc dump through the SDK's cellFs (`/dev_bdvd` = GOWC_DISC / gowc.ini
  `disc=`), read only. Drawn on the CPU into two 1280x720 ARGB8 display buffers in RSX local memory and shown
  with GCM flips, so the window, Alt+Enter and the GOWC_SHOT_* aids are the games' own.
- Same menu logic and fade speeds as onUpdate/onRender (fixed 60 Hz steps). Controls: d-pad / left stick /
  arrows / WASD up-down (left-right too), cross / Space / Enter picks, circle (L) closes the bonus note,
  circle or Esc on the menu quits.
- A pick starts `gow1.exe` / `gow2.exe` from the launcher's folder, same working directory and environment,
  then exits.
- Not done: the credits movie (the pick fades out and back as if it had ended), the menu blips (GENERAL.bnk).
