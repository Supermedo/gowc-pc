# How to decompile a function (SuperMedo God of War Collection PC)

This is a **source port by hand decompilation**: every PS3 PPU function of `GOW1.self` / `GOW2.self` is
rewritten as readable C++ that does exactly what the original does, and built natively for Windows x64.
Read `docs/ARCHITECTURE.md` first. Rules that are never bent:

- **No machine-translated code ships.** Ghidra's pseudo-C and our disassembler are reading aids. Write the
  C++ yourself: real control flow (no gotos unless the original logic needs one), real types, real names.
- **Behaviour must match the PS3 code exactly**, including odd cases (signed/unsigned compares, byte vs
  word reads, float vs double precision, the order of side effects, values left in globals). When the
  pseudo-C and the disassembly disagree, the disassembly wins. Comment genuine quirks instead of "fixing" them.
- Never write into the game dump `<your game copy>`; work on
  `work/bin/*.elf` only. Never touch running RPCS3 processes.

## Reading tools (run from `F:\gowc_pc` with plain `python`, not `python -I`)

| Command | What it shows |
|---|---|
| `python tools/ghidra_fix.py gow1 0016670c [...]` | Ghidra pseudo-C with TOC loads resolved to globals/strings/float constants and our names applied |
| `python tools/ppudis.py gow1 0016670c [n]` | annotated disassembly (TOC slots, strings, call names); `n` = instruction count |
| `python tools/who.py gow1 <addr> [...]` | callers of a function, data words holding its descriptor (vtables, callback tables), functions that load a global's TOC slot |
| `python tools/data.py gow1 <addr> [n]` | initialized data words (hex, float, what they point to); `--vt <addr>` lists a vtable's functions; `--str <addr>` |
| `python tools/calltree.py gow1 <addr> [depth]` | callee tree, `*` = not decompiled yet |
| `python tools/tumap.py gow1` | the code split into source-file units with the strings/imports they use (`work/gow1/tumap.txt`) |
| `python tools/progress.py [--missing gow1 N]` | progress; largest functions not done yet |

Calling convention reminders (PPC64 ELF, 32-bit pointers): args in r3..r10, floats in f1..f13, result in
r3/f1; r2 = TOC (Ghidra's `PTR_PTR_...` noise); a call through a function pointer loads an OPD
descriptor `{u32 code, u32 toc}`. `clrldi rX, rX, 32` is a 32-bit pointer zero-extension, not logic.
`lwz/stw` are 32-bit, `ld/std` 64-bit (`be<u64>`), `lfs` float, `lfd` double, `lha` signed 16, `lhz`
unsigned 16, `lbz` unsigned 8 (`extsb` makes it signed). `fdiv/fmul/fadd` (no `s`) work in double precision.

## Where code goes

- `src/gow1/<subsystem>/<file>.{h,cpp}`; GOW2-only code in `src/gow2/<subsystem>/`. Code both games share
  stays where it is for now (see "Code both games share"); `src/engine/` is for later moves.
- Namespace `gowc::<subsystem>` (e.g. `gowc::xml`, `gowc::fios`, `gowc::snd`).
- One subsystem per directory; you own the directory you were given. Do not edit other subsystems' files.

## Tags (how progress and names are tracked)

Put an address tag on the line right above every decompiled function, and on the line of every global:

```cpp
// @gow1 0016670c
int game_main(int argc, char** argv) { ... }

Registry g_registry;   // @gow1 00698748
```

- Several addresses on one function (identical copies, C1/C2 constructors, thunks): `// @gow1 00165c50 @gow1 00165c60`.
- A function folded into another (an inlined helper, a static-init function the `_GLOBAL__I` wrapper calls):
  `// @gow1-inline 001660c4` above the function that contains its code.
- SDK library code replaced by a PC implementation (not decompiled): `// @lib gow1 0032cf04 malloc`.
- Then run `python tools/srcnames.py` so the tools show your names.
- GOW1 code that is also GOW2 code carries both tags on one line: `// @gow1 001f3a20 @gow2 00148c10`
  (`@gow2-inline`, `@lib gow2 Y name` likewise). `@gow2-open Y` / `@lib gow2-open Y name`: GOW2's function has
  the same code and constants, but a callee differs between the games; not counted as done (progress.py shows
  it apart) and gen_stubs still stubs it for gow2. These tags are written by `tools/gow2_tag.py`; do not
  hand-edit them (see below).

## Code both games share (GOW2)

GOW2 (BCUS98229 `GOW2.self`, `work/bin/GOW2.elf`: entry 0x519570 -> crt 0x10230/0x10354, TOC r2 0x541128,
.ctors 0x510004-0x5102a4 (168, run from the end), main 0x25c444, data 0x510000) contains most of GOW1's
engine and libraries. Nothing is copied: the gow2 target compiles the GOW1 files whose code GOW2 has as it is.

- `python tools/gow2_pair.py` -> `work/gow2/pairs.tsv` + `gmap.tsv`. Every GOW2 function whose normalized words
  equal a GOW1 function's is checked field by field: li/lis/ori immediates, branch displacements, TOC
  constants, strings and rodata values read through TOC pointers must be equal; data addresses become the
  GOW1 -> GOW2 global map; callees must be pairs too. Classes: `closed` (shareable as is), `open` (a callee
  differs), `data` (equal code, different constants or globals: needs `GOWC_PICK` / per-game data),
  `shape` / `near` (similar code: decompile for GOW2 with the GOW1 C++ as a guide), `new`.
- `python tools/gow2_tag.py [--apply]` syncs the `@gow2` / `@gow2-open` tags with pairs.tsv (re-run after
  gow2_pair.py; dry run without --apply).
- `python tools/gow2_files.py` -> `src/gow2/shared_files.txt`: GOW1 .cpp files whose every function is
  `closed`. CMake adds them to gow2. `work/gow2_build.sh` builds gow2 (gen_stubs gow2, compile, then
  `tools/gow2_link_stubs.py` stubs what the gow2 objects call in not-shared GOW1 files: functions stop with
  the GOW2 address, globals are zeroed storage, then link again). gow2 is EXCLUDE_FROM_ALL.
- **Per-game globals.** Code names PS3 globals; each game's executable has its own instance, so a named
  global in a shared file needs nothing. Its GOW2 address goes on its tag line (`@gow1 X @gow2 Y`, Y from
  gmap.tsv) when known. Placeholders keep GOW1 addresses in shared GOW1 files and in `src/engine`
  (`g_<gow1 address>`): gen_stubs gow2 fills their storage with the bytes of the GOW2 counterpart (gmap.tsv;
  inside a mapped constant pool the same offset when the bytes agree). In `src/gow2` placeholders use GOW2
  addresses. A name used in both domains is an error.
- **Per-game values.** A value that is the same operand but differs per game (an address used as a value, a
  size, a constant): `#include "gowc/game.h"` and write `GOWC_PICK(gow1, gow2)` (e.g. the effects DSP image
  `GOWC_PICK(0x4bd580, 0x4ffe80)` in scream/lr1_reverb.cpp). Larger differences: `#if GOWC_GAME == 2`.
  Never in src/sdk or src/platform (built once for both games).
- Several GOW2 copies of one GOW1 function are fine when their globals map alike (gow2_pair.py drops pairs
  whose globals disagree with the map: one native function has one set of globals).
- **Per-game struct layouts.** When GOW2 moved, added or resized fields, the struct keeps one definition
  with the GOW2-only or GOW1-only fields under `#if GOWC_GAME == 1/2` at their place, and array sizes with
  `GOWC_PICK`. Pin every offset the evidence shows with `GOWC_OFFSET(T, field, GOWC_PICK(gow1, gow2))`, so
  both builds check the layout. Then the C++ that names fields is the same for both games. Examples:
  - engine/model.h: ModelDef has one word less before `joint_ids` (+0x30 in GOW2); Model keeps
    `world_joints` at 0x54 in GOW2 instead of 0x8c.
  - sound/smpd.cpp SmpdState: `banks` at 0xf4 and `items` at 0x514 in both games, but the item slots are
    0x10 bytes in GOW1 and 0x20 in GOW2 (id, name[0x18], vol), then a 0x20 pad before `serial_copy` (0x5bc in GOW2);
    GOW2 keeps `collected[8]` at 0x814.
  - engine/level_set.h LevelSet: `top` (+0xc8) is an s32 in GOW1 and an s8 in GOW2 (lbz + extsb).
  - render/shader.h ShaderVt: GOW2 adds the vtable slot `can_batch` at 0x1c. Every vtable definition
    names it with `GOWC_SHADER_CAN_BATCH(fn)`, which is empty in GOW1.

  Evidence comes from the same field read at two displacements: `work/b68_imm.py <gow1> <gow2>` (the
  immediate map) and `b68_sem.py` (`lwz 2c` against `lwz 30`). A function whose GOW2 code differs in more
  than the layout gets its own GOW2 version in src/gow2.
- **Hand-checked pairs (work/gow2/pairs_manual.tsv).** Columns: gow2, gow1, note, and an optional 4th column:
  - `size=<hex>`: the GOW2 function list cut the function short; its words over this size.
  - a callee map `gow2=gow1,...`: GOW2's calls given by hand (code that drops or adds calls under `#if`).
    `gow2=gow1!` also counts that callee pair as closed (the C++ calls a per-game helper there, e.g. GOW1
    mem::alloc against GOW2 string_node_alloc). `gow2=-` is a call only GOW2 makes (`#if GOWC_GAME == 2`).
    A GOW1-only call is left out of the map (gs_frame_end_packet 0x2d6184).
- **GOW2 vtables over shared code.** A GOW1 vtable stays in its GOW1 file; when GOW2 reaches a class whose
  file is not shared, its GOW2 table goes in src/gow2 (e.g. g_world_vt2, g_default_level_vt2, g_clock_vt2 in
  src/gow2/engine/class_manager.cpp) naming the shared C++ for closed slots and fn_ placeholders (GOW2
  addresses) for the rest; a shared constructor picks its table with `#if GOWC_GAME`.
- A GOW1-only version of a function GOW2 has its own copy of goes under `#if GOWC_GAME == 1` (for example
  render_passes.cpp shadow_volume_constants). gow2_files.py ignores names inside such blocks when it checks
  for clashes with src/gow2.

## Types and memory layout

`include/gowc/types.h`: `u8..u64 s8..s64 f32 f64`, `be<T>` (big-endian field), `bep<T>` (big-endian
32-bit pointer field, behaves like `T*`), `ptr<T>(u32)`, `addr_of(p)`, `GOWC_OFFSET`, `GOWC_SIZE`.

**Every game struct keeps its exact PS3 layout**: `be<>` for scalars, `bep<>` for pointers, `u8`/`char`
arrays as is, explicit padding (`u8 _pad[n]`, `u8 _unk_XX[n]` for unknown parts). Comment each field with
its offset and add `GOWC_OFFSET`/`GOWC_SIZE` checks. Reason: assets are loaded in place, many structures
are shared with data/GPU/SPU code, and exact offsets make every function checkable against the binary.
Local variables and function parameters use native types (`u32`, `float`, `T*`).

All game memory is below 4 GB (the arena and the exe image), so a `bep<T>` can hold any game pointer.
Allocate game objects with the game's own allocators (`gowc::mem::alloc`, pools, ...) or, for SDK-level
code, `gowc::sdk::malloc` - never `new`/`std::malloc` for anything a `bep<>` may point to.

### Classes with virtual functions

The PS3 object has a 4-byte vtable pointer at +0 (GCC ABI, no RTTI in these binaries). Keep that layout:
write the vtable as a struct of native function pointers and point to a `static const` instance (it lives in
the exe image, below 4 GB). Comment each slot with its PS3 byte offset (slot n = offset 4*n).

```cpp
struct BehaviorType;
struct BehaviorTypeVt {
    void (*dtor)(BehaviorType* self);          // 0x00
    void (*destroy)(BehaviorType* self);       // 0x04
    void* (*create)(BehaviorType* self);       // 0x08
};
struct BehaviorType { bep<const BehaviorTypeVt> vt; };
const BehaviorTypeVt g_behavior_type_vt = {   // @gow1 004d50d0
    destruct, destroy, pure_virtual_create,
};
```
Derived classes: `struct Derived : Base` (Itanium layout matches the PS3's), a derived vtable struct that
extends the base one (`struct DerivedVt : BaseVt { ...extra slots }`), cast `vt` when calling an extra slot.
Tag the vtable instance with its PS3 address. Constructors/destructors become ordinary functions
(`construct(T*)`, `destruct(T*)`) unless the class is trivially used.

## Globals

Define each global once, in the subsystem that owns it (the code that uses its TOC slot/section anchor),
with its PS3 initial value (`python tools/data.py gow1 <addr>`) and a tag. Group globals that the code
reaches through one anchor register into a struct when they are clearly one object.

## Calling code nobody has decompiled yet

Declare it with C linkage under its address, in your own .cpp, with the best signature you can tell:

```cpp
// not decompiled yet
extern "C" u32 fn_001beabc(u32 size);
extern "C" gowc::bep<Foo> g_00810340;      // a global owned by another subsystem
```

`python tools/gen_stubs.py gow1` generates link stubs (`src/gow1/gen/stubs.cpp`, do not edit): functions
abort with "not decompiled yet", globals get storage holding their PS3 initial bytes. When the real function gets
decompiled, callers are switched to the real name (gen_stubs reports them as `relink:`).

PS3 system functions (cellFs*, sys_lwmutex_*, cellSpurs*, ...): call them by their SDK name, declared in
`src/sdk/ps3_api.h` (add a declaration there if it is missing - one line, the SDK signature). They are
implemented natively in `src/sdk/` (tagged `// @sdk name`); gen_stubs stubs the ones not implemented yet.
Inline system calls (`sc` with r11 = number) also map to their SDK function (e.g. 0x93 =
`sys_time_get_timebase_frequency`).

## SPURS and SPU programs

SPURS is re-implemented natively in `src/sdk/spurs.{h,cpp}` (SDK names, PS3 object sizes; the port keeps its
state in a side table). Every SPU program is decompiled to C++ and described by a `const gowc::ps3::SpuProgram`
(`spu_<name>`, declared in spurs.h); where the PS3 code passed the address of an embedded SPU ELF to
`cellSpursCreateTask`, pass `&spu_<name>`. A task runs on its own host thread; its code calls
`gowc::ps3::spurs_task::*` (task id, argument, exit, LFQueue pop/push) and the same event-flag functions as
the PPU. DMA between local store and main memory becomes `memcpy` (PS3 addresses are host addresses).

## C library and STL

The games link Dinkumware's libc/libstdc++. String/memory functions (`strlen`, `memcpy`, `strncmp`, ...)
become the host C runtime calls. `malloc`/`free` family → `gowc::sdk::malloc` etc. `printf`-style debug
output → `gowc::log`. Template instantiations of std containers inside game code operate on PS3-layout
containers; until `src/sdk/ps3std/` exists, write the container struct out explicitly (e.g. a vector is
`bep<T> first, last, end` - check the offsets in the code).

## Done means

1. Every function in your range is tagged in `src/` (`python tools/progress.py`), including tiny ones,
   dead ones, thunks and static-init wrappers.
2. Your files compile. Several people work at once, so check only your own files (bash):
   `export PATH="/c/msys64/clang64/bin:$PATH"; for f in src/gow1/<yours>/*.cpp; do clang++ -std=c++20 -fsyntax-only -Wall -Wno-unused-variable -Wno-unused-function -fno-strict-aliasing -Iinclude -Isrc -DGOWC_GAME=1 "$f" || echo "FAIL $f"; done`
   Do not run the shared `build/` directory; the full build and link are done centrally.
3. `python tools/srcnames.py` was run.
