---
name: debug-crash
description: Investigate a crash in God of War Collection PC (an access violation, a game exiting with an error code, a user's crash report or stack trace) using the agent harness's crash reports and symbol tools. Use when the game crashes or a crash is reported in an issue.
---

# Debug a crash

## 1. Get a crash report

- **Crash during a harness run:** the game writes a report and a minidump into its run folder. `gowc-harness status` or
  `running` says `"crashed": true` and gives the report path.
- **Reading it:** `gowc-harness crash --text` prints the exception, the faulting address, every stack frame with its
  function, offset, PS3 address tag and source line, the last harness commands and the last log lines. Leave out
  `--text` for JSON.
- **A user's report or stack from an issue:** `gowc-harness crash <report.json> --exe <path to the same build's exe>`.
  Only an exe from the same build gives correct names; the tool warns when they don't match. Release exes have function
  names but no source lines.
- **A bare address** like `gow1.exe+0x2477e0`: `gowc-harness sym --addr <address> --exe <exe>` names the function.

## 2. Reproduce it

Reach the same place with the `verify-change` skill (`goto`, `goto --snapshot`, inputs). Use the report's last
harness commands and log lines to see what led up to it. A crash you can reproduce in a scenario is a crash you can
prove fixed.

## 3. Find the cause

- **The faulting address:** a target like `0x10` or `0x34c` means a null pointer plus a field offset; the frame's
  function shows which object.
- **The PS3 side:** the address tag (`@gow1 0008c3cc`) is the original PS3 function. Compare the port's code with how
  the PS3 code behaves, using `docs/DECOMP_GUIDE.md`.
- **Look at live state just before the crash:** pause there and use `state`, `peek <symbol>[+0xoffset] <type>`, `sym
  --find <text>`, the game's own list commands (`help-commands`), or record the last frames with `record`.
- **Big-endian:** game data is big-endian and pointers are 32-bit, so read memory with the right type.

## 4. Fix and prove

- Fix the cause, keeping PS3 behaviour. Don't just guard the symptom unless the PS3 code also guards it.
- Rebuild, reproduce the same steps, and show the game no longer crashes and behaves correctly afterwards.
- Leave a scenario that went through the crashing path, so it stays fixed.

## Tools for testing the crash path itself

`gowc-harness raw crash_test kind=read|write|div0` crashes on purpose. It's only available with the harness on, for
checking that crash reporting works.
