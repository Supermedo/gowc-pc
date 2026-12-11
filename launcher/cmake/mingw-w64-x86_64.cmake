# CMake toolchain for cross-compiling Windows x86_64 binaries from Linux via MinGW-w64
# Prefers llvm-mingw (Clang + libc++ + lld) when available for smallest zero-DLL .exe,
# falling back cleanly to GNU MinGW-w64 POSIX-threads compilers.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

option(GOWC_PREFER_LLVM_MINGW "Prefer llvm-mingw Clang+libc++ toolchain when installed" ON)

if(GOWC_PREFER_LLVM_MINGW AND EXISTS "/opt/llvm-mingw/bin/x86_64-w64-mingw32-clang++")
    set(MINGW_CC "/opt/llvm-mingw/bin/x86_64-w64-mingw32-clang")
    set(MINGW_CXX "/opt/llvm-mingw/bin/x86_64-w64-mingw32-clang++")
    set(MINGW_RC "/opt/llvm-mingw/bin/x86_64-w64-mingw32-windres")
    set(CMAKE_FIND_ROOT_PATH /opt/llvm-mingw/x86_64-w64-mingw32 /opt/sdl2-llvm-mingw-lean /opt/sdl2-mingw)
else()
    find_program(MINGW_CC NAMES x86_64-w64-mingw32-gcc-posix x86_64-w64-mingw32-gcc REQUIRED)
    find_program(MINGW_CXX NAMES x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-g++ REQUIRED)
    find_program(MINGW_RC NAMES x86_64-w64-mingw32-windres)
    set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32 /opt/sdl2-mingw /opt/sdl2-mingw-lean)
endif()

set(CMAKE_C_COMPILER "${MINGW_CC}")
set(CMAKE_CXX_COMPILER "${MINGW_CXX}")
set(CMAKE_ASM_COMPILER "${MINGW_CC}")
if(MINGW_RC)
    set(CMAKE_RC_COMPILER "${MINGW_RC}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
