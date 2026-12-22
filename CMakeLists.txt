# SuperMedo God of War Collection PC - native source port (decompiled C++).
cmake_minimum_required(VERSION 3.24)
project(gowc_pc CXX)
# the release version: raise it for every release (the launcher offers a GitHub release whose tag is higher;
# src/gamesel/updater.h)
set(GOWC_VERSION "0.1.15")
# the exe icons (res/*.rc, res/*.ico: tools/make_icons.py)
if(WIN32)
  enable_language(RC)
  set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -I${CMAKE_SOURCE_DIR}/res")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

add_compile_options(-Wall -Wno-unused-variable -Wno-unused-function -fno-strict-aliasing)
if(NOT WIN32)
  add_compile_options(-fno-pie -mcmodel=small -fno-strict-overflow -fno-toplevel-reorder -fstack-reuse=none -Wno-unknown-pragmas -Wno-invalid-offsetof)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Match tools/linux/build_linux.py: prevent GCC DSE/loop miscompiles on decompiled PS3 code
    add_compile_options(-fno-tree-dse -fno-dse -fno-aggressive-loop-optimizations)
  endif()
endif()

# Game data structures hold 32-bit addresses; the exe image (globals, functions) and the game arena must
# live below 4 GB (see docs/ARCHITECTURE.md).
if(WIN32)
  set(GOWC_LINK_LOW -Wl,--image-base,0x10000000 -Wl,--disable-dynamicbase -Wl,--disable-high-entropy-va)
else()
  set(GOWC_LINK_LOW -no-pie -rdynamic "-Wl,-rpath,$ORIGIN/lib")
endif()
# While code is mid-way (it may name functions nobody has written yet), the link may
# leave such names unresolved: a call to one jumps to address 0 and crashes (lldb shows who called it).
# Turn it OFF once every folder is integrated, so a missing function fails the link again.
option(GOWC_ALLOW_UNDEFINED "link with unresolved symbols (work in progress)" OFF)
if(GOWC_ALLOW_UNDEFINED)
  list(APPEND GOWC_LINK_LOW -Wl,-Xlink=-force:unresolved)
endif()

file(GLOB_RECURSE PLATFORM_SRC CONFIGURE_DEPENDS src/platform/*.cpp)
file(GLOB_RECURSE SDK_SRC CONFIGURE_DEPENDS src/sdk/*.cpp)
file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS src/engine/*.cpp)
file(GLOB_RECURSE GOW1_SRC CONFIGURE_DEPENDS src/gow1/*.cpp)
file(GLOB_RECURSE GOW2_SRC CONFIGURE_DEPENDS src/gow2/*.cpp)

# work/quarantine.txt: files not integrated yet stay out of the build (tools/gen_stubs.py
# skips them too)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/work/quarantine.txt)
if(EXISTS ${CMAKE_SOURCE_DIR}/work/quarantine.txt)
  file(STRINGS ${CMAKE_SOURCE_DIR}/work/quarantine.txt GOWC_QUARANTINE REGEX "^!?src/")
  set(GOWC_KEEP "")
  foreach(Q ${GOWC_QUARANTINE})
    string(STRIP "${Q}" Q)
    if(Q MATCHES "^!")
      string(SUBSTRING "${Q}" 1 -1 Q)
      list(APPEND GOWC_KEEP ${CMAKE_SOURCE_DIR}/${Q})
    elseif(Q MATCHES "/$")
      list(FILTER GOW1_SRC EXCLUDE REGEX "^${CMAKE_SOURCE_DIR}/${Q}")
    else()
      list(REMOVE_ITEM GOW1_SRC ${CMAKE_SOURCE_DIR}/${Q})
    endif()
  endforeach()
  foreach(K ${GOWC_KEEP})
    if(EXISTS ${K})
      list(APPEND GOW1_SRC ${K})
    endif()
  endforeach()
  list(REMOVE_DUPLICATES GOW1_SRC)
endif()

# src/gow2/shared_files.txt (tools/gow2_files.py): GOW1 files whose code GOW2 has as it is; gow2 compiles them too
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/gow2/shared_files.txt)
if(EXISTS ${CMAKE_SOURCE_DIR}/src/gow2/shared_files.txt)
  file(STRINGS ${CMAKE_SOURCE_DIR}/src/gow2/shared_files.txt GOW2_SHARED REGEX "^src/")
  foreach(S ${GOW2_SHARED})
    string(STRIP "${S}" S)
    if(EXISTS ${CMAKE_SOURCE_DIR}/${S})
      list(APPEND GOW2_SRC ${CMAKE_SOURCE_DIR}/${S})
    endif()
  endforeach()
endif()

add_library(gowc_platform STATIC ${PLATFORM_SRC} ${SDK_SRC})
target_include_directories(gowc_platform PUBLIC include src)
if(WIN32)
  # xinput1_4: the XInput every Windows 8/10/11 has (plain "xinput" is 1_3, which needs the old DirectX runtime);
  # hid + setupapi: PlayStation controllers read directly (src/platform/ps_pad.cpp); ws2_32: the agent harness's
  # local TCP server (src/platform/harness)
  target_link_libraries(gowc_platform PUBLIC d3d12 dxgi d3dcompiler xinput1_4 hid setupapi ole32 uuid shell32 synchronization winmm ws2_32 z)
  # (issue #60) SDL2's game controller layer, linked statically, reads DirectInput controllers (src/platform/sdl_pad.cpp);
  # without the library (pacman -S mingw-w64-clang-x86_64-SDL2) the games build without it
  find_library(GOWC_SDL2_STATIC NAMES libSDL2.a)
  find_path(GOWC_SDL2_INCLUDE NAMES SDL2/SDL.h)
  if(GOWC_SDL2_STATIC AND GOWC_SDL2_INCLUDE)
    target_compile_definitions(gowc_platform PRIVATE GOWC_HAVE_SDL2=1)
    target_include_directories(gowc_platform PRIVATE ${GOWC_SDL2_INCLUDE})
    target_link_libraries(gowc_platform PUBLIC ${GOWC_SDL2_STATIC} dinput8 imm32 version oleaut32 advapi32 gdi32 user32)
  else()
    message(STATUS "SDL2 not found: DirectInput controllers are not read (issue #60)")
  endif()
else()
  target_link_libraries(gowc_platform PUBLIC z pthread dl)
endif()
# development builds only: a game copy found without gowc.ini (src/platform/game_copy.cpp)
set(GOWC_DEV_COPY "" CACHE STRING "folder of a game copy built into development exes (empty for releases)")
if(GOWC_DEV_COPY)
  target_compile_definitions(gowc_platform PRIVATE "GOWC_DEV_COPY=\"${GOWC_DEV_COPY}\"")
endif()

# The engine layer is compiled once per game: the two games share most of it but differ in constants and
# a few struct layouts, selected with GOWC_GAME (1 or 2).
foreach(G 1 2)
  if(WIN32)
    add_executable(gow${G} ${ENGINE_SRC} ${GOW${G}_SRC} res/gow${G}.rc)
    # (issue #99) a Windows program, no console: started from Steam Big Picture, the console window that came
    # with it took the focus when the game window closed and then closed too, so nothing had the focus and the
    # controller did nothing in Big Picture until a mouse click. The log is gowc.log; stdout / stderr still reach a
    # file or pipe they are redirected to.
    target_link_options(gow${G} PRIVATE ${GOWC_LINK_LOW} -static -Wl,--stack,8388608 -mwindows)
  else()
    add_executable(gow${G} ${ENGINE_SRC} ${GOW${G}_SRC})
    target_link_options(gow${G} PRIVATE ${GOWC_LINK_LOW})
  endif()
  target_compile_definitions(gow${G} PRIVATE GOWC_GAME=${G})
  target_link_libraries(gow${G} PRIVATE gowc_platform)
endforeach()
# gow2 links in two steps (tools/gow2_link_stubs.py writes stubs for what its objects miss: work/gow2_build.sh),
# so a plain `cmake --build` builds gow1 only
set_target_properties(gow2 PROPERTIES EXCLUDE_FROM_ALL ON)

# gamesel: the PC game-select launcher (the PS3's GAMESEL.self menu drawn from the disc's own pictures; it
# starts gow1.exe / gow2.exe from its folder). src/gamesel, docs/GAMESEL_SURVEY.md.
if(WIN32)
  file(GLOB_RECURSE GAMESEL_SRC CONFIGURE_DEPENDS src/gamesel/*.cpp)
  add_executable(gamesel ${GAMESEL_SRC} res/gamesel.rc)
  target_link_libraries(gamesel PRIVATE gowc_platform winmm winhttp bcrypt windowscodecs ole32 uuid)   # (Add to Steam's pictures: WIC)
  target_compile_definitions(gamesel PRIVATE "GOWC_VERSION=\"${GOWC_VERSION}\"")
  if(GOWC_DEV_COPY)   # development builds look for updates only with GOWC_UPDATE_URL
    target_compile_definitions(gamesel PRIVATE GOWC_DEV_BUILD)
  endif()
  target_link_options(gamesel PRIVATE ${GOWC_LINK_LOW} -static -Wl,--stack,8388608 -mwindows)   # (issue #99, as the games)
  set_target_properties(gamesel PROPERTIES EXCLUDE_FROM_ALL ON)
endif()

# PC, DLSS / FSR (src/platform/rsx/upscale.h): the upscalers' DLLs beside the exes, loaded at run time
# (without them the option is not offered): gowc_ngx.dll (tools/ngx_shim, our MSVC shim around NVIDIA's NGX
# library; build: work/k5/build_ngx_shim.sh), nvngx_dlss.dll (NVIDIA DLSS SDK) and the AMD FidelityFX loader and
# upscaler (FidelityFX SDK). Versions and licences: third_party/README.md.
set(GOWC_UPSCALER_DLLS "")
foreach(D tools/ngx_shim/bin/gowc_ngx.dll third_party/dlss/lib/nvngx_dlss.dll
          third_party/fsr/bin/amd_fidelityfx_loader_dx12.dll third_party/fsr/bin/amd_fidelityfx_upscaler_dx12.dll)
  if(EXISTS ${CMAKE_SOURCE_DIR}/${D})
    list(APPEND GOWC_UPSCALER_DLLS ${CMAKE_SOURCE_DIR}/${D})
  endif()
endforeach()
if(GOWC_UPSCALER_DLLS)
  foreach(T gow1 gow2 gamesel)
    add_custom_command(TARGET ${T} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GOWC_UPSCALER_DLLS} $<TARGET_FILE_DIR:${T}> VERBATIM)
  endforeach()
endif()
