# CMake cross-compilation toolchain for gowc-pc using llvm-mingw (x86_64-w64-mingw32, UCRT).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(LLVM_MINGW_ROOT "/opt/llvm-mingw")
set(LLVM_MINGW_SYSROOT "${LLVM_MINGW_ROOT}/x86_64-w64-mingw32")

set(CMAKE_C_COMPILER "${LLVM_MINGW_ROOT}/bin/x86_64-w64-mingw32-clang")
set(CMAKE_CXX_COMPILER "${LLVM_MINGW_ROOT}/bin/x86_64-w64-mingw32-clang++")
set(CMAKE_RC_COMPILER "${LLVM_MINGW_ROOT}/bin/x86_64-w64-mingw32-windres")
set(CMAKE_AR "${LLVM_MINGW_ROOT}/bin/x86_64-w64-mingw32-ar" CACHE FILEPATH "Archiver")
set(CMAKE_RANLIB "${LLVM_MINGW_ROOT}/bin/x86_64-w64-mingw32-ranlib" CACHE FILEPATH "Ranlib")

set(CMAKE_FIND_ROOT_PATH "${LLVM_MINGW_SYSROOT}")
set(CMAKE_PREFIX_PATH "${LLVM_MINGW_SYSROOT}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Match MSYS2 CLANG64's Windows 10 target macros (llvm-mingw defaults _WIN32_WINNT lower,
# which hides Win8+ APIs like GetCurrentThreadStackLimits used in src/sdk/ps3_sync.cpp).
add_compile_definitions(_WIN32_WINNT=0x0A00 WINVER=0x0A00)

# Clang 23's modularized libc++ does not transitively pull <cmath> / <cstdlib> into a handful
# of game translation units (c30_factory.cpp, draw_list.cpp, render_passes.cpp, draw_system.cpp,
# camera_object2.cpp) that rely on MSYS2 CLANG64's transitive includes for std::fma/fmaf/getenv.
string(APPEND CMAKE_CXX_FLAGS_INIT " -include cmath -include cstdlib")


