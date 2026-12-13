# Aspect-ratio fix and reproducible Windows build

This note describes the aspect-ratio work and the build configuration used for the Windows executables.

## What changed

The renderer now uses the game window's client-area aspect ratio rather than assuming a 16:9 display. The aspect is tracked by the RSX/D3D12 platform layer and used by game projection, presentation, overlays, upscaling, and related GOW1/GOW2 rendering paths. This lets non-16:9 windows use their available display area correctly.

The performance regression after this change was caused by the build configuration, not by the aspect-ratio calculations. CMake was selecting `RelWithDebInfo` after the compiler had initialized its configuration flags, leaving the build without optimization flags. The default build type is now set before `project()`, so a default single-configuration build uses the expected `-O2 -g -DNDEBUG` flags. An optimized build restored the expected performance in the same game scene.

## Build requirements

- Windows 10/11, 64-bit
- MSYS2 with the **CLANG64** environment
- Clang, CMake, Ninja, and zlib packages

Open the **MSYS2 CLANG64** shell and install the dependencies if needed:

```sh
pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-zlib
```

From the repository root, configure and build all three executables:

```sh
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build --target gow1 gow2 gamesel
```

The executables are `build/gow1.exe`, `build/gow2.exe`, and `build/gamesel.exe`. CMake defaults to `RelWithDebInfo`, which enables optimization while retaining debug information. A plain `cmake --build build` builds `gow1` only; name the targets explicitly to build the other executables too.

## Check optimization flags

In the CLANG64 shell, inspect the generated Ninja rules:

```sh
grep -m 1 'FLAGS = ' build/build.ninja
```

The flags should include:

```text
-O2 -g -DNDEBUG
```

If reusing an existing build directory that was configured before this fix, its CMake cache may contain an empty `CMAKE_CXX_FLAGS_RELWITHDEBINFO` value. Clear that cached value and reconfigure:

```sh
cmake -U CMAKE_CXX_FLAGS_RELWITHDEBINFO -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build --target gow1 gow2 gamesel
```

Alternatively, configure into a new build directory to avoid any old cached settings:

```sh
cmake -S . -B build-optimized -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build-optimized --target gow1 gow2 gamesel
```

The resulting executables are functionally equivalent when built from the same source and settings. Exact binary bytes can differ with compiler/toolchain versions or build paths; the verified local build used MSYS2 CLANG64 Clang 22.1.8.
