# GOW2 survey (2026-11-18)

Survey only; no GOW2 code yet. Tool: `tools/gow2_share.py` (outputs work/gow2/share.tsv, share_files.tsv).

## Binary
- PPU: dump USRDIR/GOW2.self (read-only); decrypted copy work/bin/GOW2.elf.
- TOC 0x541128. Segments 0x10000+0x4fbd60 (text), 0x510000+0x462988 (data).
- 13040 functions, 4,975,896 bytes.
- .ctors 0x510004-0x5102a4: 168 entries (GOW1 152). The last entry runs first: 0x25c280 = GOW1 0x166548 (heaps).
- main 0x25c444 (0.971 like GOW1 0x16670c). Imports: the same 149 as GOW1.
- SPU: 3 of 4 ELFs byte-identical to GOW1 (004e5280 = 004a2980 edge zlib, 004ee900 = 004ac000,
  004ffe80 = 004bd580). Renderer SPU 004d7d00 (54544 B) differs from GOW1 00495500 (54304 B).
- work/gow2/tumap.txt: 169 units (tools/tumap.py now knows CTORS 0x5102a0).

## Shared with GOW1 (relocation-insensitive)
| class | funcs | bytes | % of GOW2 |
|---|---|---|---|
| exact (normalized fingerprint) | 8552 | 2,639,664 | 53.0 |
| shape (opcodes, immediates masked) | 859 | 221,732 | 4.5 |
| near (ratio >= 0.85) | 394 | 359,704 | 7.2 |
| new | 3235 | 1,754,796 | 35.3 |

- Exact partners: 7584 done GOW1 functions (2,123,432 B) + 968 SDK/lib (516,232 B). 6056 distinct GOW1 partners.
- 1709 exact functions are tiny (<=16 B, 16,660 B). "Closed" exact (all callees matched too): 7550 / 2,172,404 B.
- At ratio 0.6: near 799 / 518,496 B, new 2830 / 1,596,004 B (32.1%).

## Where (GOW2 addresses)
- 0x10000-0x140000 game code: ~90% new (largest new runs 0x9de08 47.5 KB, 0x346e4, 0x4a478, 0x124a94).
- 0x140000-0x200000 renderer/FIOS/eval/assets (GOW1 0x1fb000-0x2ea000): mostly exact.
- 0x200000-0x2e0000 engine (GOW1 0x112000-0x241000): 40-60% new.
- 0x2e0000-0x3a0000, 0x3c0000-0x4c0000 libs/SCREAM/STL/libc: 95-100% exact.
- 0x3a0000-0x440000 game/AI: 45-52% new.

Per GOW1 source file (583 files): 283 files (1.50 MB) >= 95% shared, 51 not shared at all.
Fully shared files by dir (files, bytes): assets 44/365K, render 29/221K, fx 55/219K, scream 22/167K,
component 25/137K, xml 6/113K, sound 8/71K, xpath 30/65K, engine 23/42K, core 13/27K, wws 5/27K.
Weak: engine 240K exact + 64K shape of 778K; game 58K + 73K of 676K; foe, rope, magic, spu lr1 low;
coll_record 14%, collision 19%, anim_pose 0%. 62 of the 283 fully shared files still use fn_/g_ placeholders
(331 lines) that need names before they can be shared.

## Tool support
- Works for gow2 already: gen_stubs, progress, srcnames, ppudis, who, data, calltree, ghidra_fix, xref, vtables,
  dupes (within one game), match.py, psarc, tumap (fixed).
- GOW1-only (fix): genvars.py, regs.py, levelset.py, spudis/spuemu/survey.
- Missing: work/gow2/vtables.tsv; dual tags (`@gow1 X @gow2 Y` on one function) in gen_stubs/progress.

## Plan
1. Layout: shared code moves into `src/engine/<dir>/` (already in CMake as ENGINE_SRC, compiled once per game
   with GOWC_GAME=1/2). Game-only code stays in `src/gow1/` and goes to `src/gow2/<subsystem>/`. No copying:
   a file moves only when its functions match in both games.
2. Tags: a shared function carries both tags, e.g. `// @gow1 001f3a20 @gow2 00148c10`. gen_stubs/progress
   learn to read the tag for their game; a near function gets `@gow2-near` and `#if GOWC_GAME == 2` branches
   for small differences. Per-game globals (g_XXXXXXXX differ per game) go behind names in a small per-game
   header (`src/gow1/addr.h`, `src/gow2/addr.h`) or are given real names first.
3. Order of moves (most shared first): libs/SDK (lib tags), scream, xml, xpath, component, assets, fx, render,
   sound, core, wws; then engine files >= 95%. Name the placeholders in each file before moving it.
4. Build: target gow2 already exists (`foreach(G 1 2)`); src/gow2/main_pc.cpp is a fatal placeholder.
5. Boot order: crt init, then the 168 .ctors from the last (0x25c280 heaps) down, then main 0x25c444
   (decompile main fresh from GOW1's main_pc). Renderer SPU 004d7d00 needs its own diff against GOW1's.
6. First work: dual-tag support in gen_stubs/progress, vtables.tsv for gow2, fix genvars/regs/levelset for
   gow2, then move scream+xml+xpath (closed, exact, few placeholders) and get gow2 linking with them.

## Update: verified pairs replace the "exact" class
`tools/gow2_pair.py` re-checks every "exact" pair field by field (the survey's normalization also hid li/lis/ori
immediates, branch displacements and TOC constants) and requires globals and callees to agree:
closed 5494 / 1.17 MB (23.6%), open 2873 / 1.43 MB (28.8%, a callee differs), data 185 / 35 KB, shape 859,
near 394, new 3235. All 168 .ctors thunks are equal, but their bodies are mostly new. Dual tags, the gow2
target, the boot path and the per-game mechanism: docs/DECOMP_GUIDE.md "Code both games share".
`work/gow2/file_split.tsv`: per GOW1 .cpp the closed / open / changed / GOW1-only bytes; 61 files are fully
closed (shared now), 319 hold 589 KB of closed code next to other code (split candidates once moves are allowed).
