# Your game copy

The port has no game files in it. It plays God of War Collection from your own PS3 copy, the US disc
(BCUS98229), and only ever reads it.

Either kind of copy works:

- **A folder copy**: the folder that has `PS3_GAME` in it (a disc dump, the way RPCS3 uses it).
- **A decrypted `.iso`** of the disc. Encrypted dumps don't work; decrypt them first.

## First start

Start `gamesel.exe` (or `gow1.exe` / `gow2.exe`). If the port doesn't find your copy, it asks:

- **Choose the game folder**: pick the folder that has `PS3_GAME` in it. Picking `PS3_GAME` itself, or the folder
  above your copies, works too.
- **Choose an .iso file**: pick the disc image.

Your choice is kept in `gowc.ini` next to the exe (`disc=<path>`). You can also write that line yourself. A path
relative to the exe's folder works too, for example `disc=GOWC` or `disc=GOWC.iso`.

`--game=<path>` (or `--game <path>`) on the command line uses that copy for one run and saves nothing. It works with
`gamesel.exe`, `gow1.exe` and `gow2.exe`. `gamesel.exe --launch gow1` (or `gow2`) goes straight into that game.

A copy placed next to the exe (in the exe's folder or one folder below) is found without asking.

## Changing it later

In the launcher, press **Square** (keyboard **J**), shown as "= Game Copy". Pick another copy and the launcher
starts again with it.

## Other versions

The port was made from the US disc. Other versions (for example the EU disc) can be picked. You'll be asked to
confirm first, and they may not work right.
