# SuperMedo God of War Collection PC: architecture

A **source port by decompilation**: every function of the PS3 executables `GOW1.self` and `GOW2.self`
(Bluepoint's 2009 remaster, BCUS98229) is reverse-engineered into hand-written, readable C++ and built as
a normal Windows x64 program. No emulator, no JIT, no machine-translated code in the shipped program.

## Inputs
- `work/bin/GOW1.elf`, `GOW2.elf`: decrypted PPU executables (from the user's own disc dump).
  Each is ~4.4 MB of PowerPC code, ~12,900 functions, no symbols.
- Game data stays in the user's dump (`PS3_GAME/USRDIR/GOW1/...psarc`); the port reads it in place, read-only.

## Code organisation
| Folder | What goes there |
|---|---|
| `src/engine/` | code shared by both games (Bluepoint layer, common GoW engine). One C++ function covers both binaries; `tools/match.py` finds the pairs (45% of GOW1 code is identical in GOW2). |
| `src/gow1/`, `src/gow2/` | game-specific code. |
| `src/sdk/` | PC replacements for the PS3 SDK libraries the games link statically (libc, FIOS, Edge zlib, SPURS jobs, libgcm command helpers). These are *re-implemented*, not decompiled. |
| `src/platform/` | Windows layer: window, D3D12 renderer, audio, input, files, threads, timers. Replaces the 149 system imports (cellGcm, cellAudio, cellPad, sys_fs, ...). |
| `include/gowc/` | core types (`be<T>`, `bep<T>`), memory arena, asserts. |

Every decompiled function carries an address tag so progress can be measured and the original code found:

```cpp
// @gow1 0016670c  @gow2 001a2b10
int main(int argc, char** argv) { ... }
```

`tools/progress.py` scans `src/` for these tags against `work/<game>/functions.tsv`.

## Memory model
PS3 code uses **32-bit pointers** and **big-endian** data, and the games load asset files whose pointer
fields are fixed up in place. To read the original assets unchanged and keep struct layouts identical:

- **Arena below 4 GB.** All game-managed memory (the game's own heaps, loaded files) comes from one region
  reserved at a fixed low address (`gowc::arena`). The exe is linked at a low base too. So any address the
  game stores in a 32-bit field is a real native address when zero-extended.
- **`be<T>`** wraps a big-endian scalar field (implicit conversion both ways).
- **`bep<T>`** is a big-endian 32-bit pointer field; it behaves like `T*`.
- Structs that are file-backed (or shared with former SPU/GPU data) use `be`/`bep` with static_asserts on
  size and field offsets taken from the PS3 code. Runtime-only structs use plain native types.

## SPU and GPU
- The four SPU programs embedded in each executable (and any SPU jobs in the data) are decompiled to C++
  and run as ordinary CPU tasks (thread pool), or replaced by the library they implement (Edge zlib → zlib).
- The renderer issues RSX work through GCM command buffers. The decompiled renderer calls a native D3D12
  backend instead; the RSX shaders (`.cfx`) are converted to HLSL by an offline tool.

## Verification
- Reading aids: our annotated disassembler (`tools/ppudis.py`) and Ghidra pseudo-C (`work/<game>/ghidra_c/`).
- Leaf/pure functions: differential tests that run the original PPU code in our PPU interpreter (test tool
  only) against the C++ version on generated inputs.
- Whole-program: boot and play, compare against the PS3 behaviour.
