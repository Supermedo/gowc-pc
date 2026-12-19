cmake_minimum_required(VERSION 3.20)

# Auto-sync GOWC_VERSION from parent repository CMakeLists.txt when not explicitly provided.
if(NOT DEFINED GOWC_VERSION OR "${GOWC_VERSION}" STREQUAL "")
    set(_gowc_default_ver "0.1.15")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../CMakeLists.txt")
        file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../CMakeLists.txt" _parent_cmake)
        if(_parent_cmake MATCHES "set\\([ \t]*GOWC_VERSION[ \t]+\"([^\"]+)\"")
            set(_gowc_default_ver "${CMAKE_MATCH_1}")
        endif()
    endif()
    set(GOWC_VERSION "${_gowc_default_ver}" CACHE STRING "Launcher release version")
endif()

# Strip optional prerelease/hotfix suffix for CMake project(VERSION) while keeping full GOWC_APP_VERSION.
string(REGEX REPLACE "^[vV]" "" _gowc_ver_full "${GOWC_VERSION}")
if(_gowc_ver_full MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)")
    set(_gowc_cmake_ver "${CMAKE_MATCH_1}")
elseif(_gowc_ver_full MATCHES "^([0-9]+\\.[0-9]+)")
    set(_gowc_cmake_ver "${CMAKE_MATCH_1}.0")
else()
    set(_gowc_cmake_ver "0.1.15")
endif()

project(gowc-launcher VERSION ${_gowc_cmake_ver} LANGUAGES CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MINGW)
    enable_language(RC)
endif()

option(GOWC_BUILD_TESTS "Build standalone C++ unit tests" ON)
option(GOWC_ENABLE_LTO "Enable Link-Time Optimization in Release builds" OFF)
set(GOWC_SDL2_STATIC_PREFIX "" CACHE PATH "Optional prefix with static libSDL2.a for zero-dependency Linux builds")

find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# Optimization & Linker Flags
# ---------------------------------------------------------------------------
set(GOWC_OPT_COMPILE_FLAGS "")
set(GOWC_OPT_LINK_FLAGS "")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    list(APPEND GOWC_OPT_COMPILE_FLAGS
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Release>:-fno-rtti>
        $<$<CONFIG:Release>:-fvisibility=hidden>
        $<$<CONFIG:Release>:-ffunction-sections>
        $<$<CONFIG:Release>:-fdata-sections>
    )
    list(APPEND GOWC_OPT_LINK_FLAGS
        $<$<CONFIG:Release>:-Wl,--gc-sections>
    )
    if(NOT MINGW AND NOT APPLE)
        list(APPEND GOWC_OPT_COMPILE_FLAGS
            $<$<CONFIG:Release>:-fstack-protector-strong>
            $<$<CONFIG:Release>:-U_FORTIFY_SOURCE>
            $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=3>
        )
        list(APPEND GOWC_OPT_LINK_FLAGS
            $<$<CONFIG:Release>:-Wl,--as-needed>
            $<$<CONFIG:Release>:-Wl,-z,relro>
            $<$<CONFIG:Release>:-Wl,-z,now>
        )
    endif()
    if(GOWC_ENABLE_LTO AND NOT (MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU"))
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            list(APPEND GOWC_OPT_COMPILE_FLAGS $<$<CONFIG:Release>:-flto=thin>)
            list(APPEND GOWC_OPT_LINK_FLAGS $<$<CONFIG:Release>:-flto=thin>)
        else()
            list(APPEND GOWC_OPT_COMPILE_FLAGS $<$<CONFIG:Release>:-flto=auto>)
            list(APPEND GOWC_OPT_LINK_FLAGS $<$<CONFIG:Release>:-flto=auto>)
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# Core Library (Zero SDL2 / SDL2_ttf / SDL2_image dependency!)
# ---------------------------------------------------------------------------
add_library(gowc_core STATIC
    src/controls.cpp
    src/paths.cpp
    src/game_copy.cpp
    src/game_settings.cpp
    src/proton.cpp
    src/steam.cpp
    src/steam_art.cpp
    src/theme.cpp
    src/updater.cpp
    src/embedded_assets.S
    third_party/fpng.cpp
)
target_include_directories(gowc_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
)
target_compile_definitions(gowc_core PUBLIC GOWC_APP_VERSION="${_gowc_ver_full}")

set_source_files_properties(src/embedded_assets.S PROPERTIES
    COMPILE_OPTIONS "-Wa,-I${CMAKE_CURRENT_SOURCE_DIR}"
    OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Cinzel.ttf;${CMAKE_CURRENT_SOURCE_DIR}/assets/backdrop.png;${CMAKE_CURRENT_SOURCE_DIR}/../res/gamesel_256.png;${CMAKE_CURRENT_SOURCE_DIR}/../res/gow1_256.png;${CMAKE_CURRENT_SOURCE_DIR}/../res/gow2_256.png"
)

set(FPNG_FLAGS -fno-strict-aliasing -w)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64|i[3-6]86")
    list(APPEND FPNG_FLAGS -msse4.1 -mpclmul)
else()
    list(APPEND FPNG_FLAGS -DFPNG_NO_SSE=1)
endif()
set_source_files_properties(third_party/fpng.cpp PROPERTIES
    COMPILE_OPTIONS "${FPNG_FLAGS}"
)

target_link_libraries(gowc_core PUBLIC Threads::Threads)
if(MINGW)
    target_compile_definitions(gowc_core PUBLIC UNICODE _UNICODE)
    target_link_libraries(gowc_core PUBLIC comdlg32 shell32 ole32 uuid advapi32 winhttp bcrypt)
elseif(UNIX)
    target_link_libraries(gowc_core PUBLIC m)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gowc_core PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
        $<$<COMPILE_LANGUAGE:CXX>:${GOWC_OPT_COMPILE_FLAGS}>
    )
    # Keep -O3 on pixel/artwork hot paths (theme.cpp, steam_art.cpp, fpng.cpp);
    # use -Os on syscall-bound I/O modules for leaner binary & AppImage size.
    set_source_files_properties(
        src/controls.cpp
        src/paths.cpp
        src/game_copy.cpp
        src/game_settings.cpp
        src/proton.cpp
        src/steam.cpp
        src/updater.cpp
        PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>"
    )
endif()

# ---------------------------------------------------------------------------
# Main Launcher Executable (links ONLY SDL2 + gowc_core)
# ---------------------------------------------------------------------------
set(GOWC_LAUNCHER_SOURCES
    src/ui.cpp
    src/main.cpp
)
if(MINGW AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../res/gamesel.rc")
    list(APPEND GOWC_LAUNCHER_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../res/gamesel.rc")
endif()

add_executable(gowc-launcher ${GOWC_LAUNCHER_SOURCES})
target_link_libraries(gowc-launcher PRIVATE gowc_core)

if(MINGW)
    set(SDL2_MINGW_PREFIX "/opt/sdl2-mingw" CACHE PATH "Path to x86_64-w64-mingw32 SDL2 devel prefix")
    target_compile_definitions(gowc-launcher PRIVATE SDL_MAIN_HANDLED UNICODE _UNICODE)
    target_include_directories(gowc-launcher PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../res")
    if(SDL2_MINGW_PREFIX AND EXISTS "${SDL2_MINGW_PREFIX}/lib/libSDL2.a")
        target_include_directories(gowc-launcher PRIVATE
            "${SDL2_MINGW_PREFIX}/include"
            "${SDL2_MINGW_PREFIX}/include/SDL2"
        )
        target_link_libraries(gowc-launcher PRIVATE
            "${SDL2_MINGW_PREFIX}/lib/libSDL2.a"
            m
            dinput8
            dxguid
            user32
            gdi32
            winmm
            imm32
            ole32
            oleaut32
            version
            uuid
            advapi32
            setupapi
            shell32
            comdlg32
        )
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL2 REQUIRED sdl2)
        target_include_directories(gowc-launcher PRIVATE ${SDL2_STATIC_INCLUDE_DIRS})
        set(_gowc_sdl2_static_libs ${SDL2_STATIC_LIBRARIES})
        list(REMOVE_ITEM _gowc_sdl2_static_libs "SDL2main" "mingw32")
        target_link_directories(gowc-launcher PRIVATE ${SDL2_STATIC_LIBRARY_DIRS})
        target_link_libraries(gowc-launcher PRIVATE
            ${_gowc_sdl2_static_libs}
            user32
            gdi32
            ole32
            uuid
            advapi32
            shell32
            comdlg32
        )
    endif()
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_link_options(gowc-launcher PRIVATE
            -mwindows
            -static
            -Wl,--dynamicbase
            -Wl,--nxcompat
            -Wl,--high-entropy-va
            -Wl,--icf=safe
        )
    else()
        target_link_options(gowc-launcher PRIVATE
            -mwindows
            -static
            -static-libgcc
            -static-libstdc++
            -Wl,--dynamicbase
            -Wl,--nxcompat
            -Wl,--high-entropy-va
        )
    endif()
elseif(GOWC_SDL2_STATIC_PREFIX AND EXISTS "${GOWC_SDL2_STATIC_PREFIX}/lib/libSDL2.a")
    target_include_directories(gowc-launcher PRIVATE
        "${GOWC_SDL2_STATIC_PREFIX}/include"
        "${GOWC_SDL2_STATIC_PREFIX}/include/SDL2"
    )
    target_link_libraries(gowc-launcher PRIVATE
        "${GOWC_SDL2_STATIC_PREFIX}/lib/libSDL2.a"
        ${CMAKE_DL_LIBS}
        m
        Threads::Threads
    )
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    target_link_libraries(gowc-launcher PRIVATE PkgConfig::SDL2)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gowc-launcher PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
        $<$<COMPILE_LANGUAGE:CXX>:${GOWC_OPT_COMPILE_FLAGS}>
        $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:-Os>
    )
    target_link_options(gowc-launcher PRIVATE ${GOWC_OPT_LINK_FLAGS})
endif()

# ---------------------------------------------------------------------------
# Unit Tests (CTest)
# ---------------------------------------------------------------------------
if(GOWC_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(test_launcher tests/test_launcher.cpp)
    target_link_libraries(test_launcher PRIVATE gowc_core)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_launcher PRIVATE -Wall -Wextra -Wpedantic ${GOWC_OPT_COMPILE_FLAGS})
        target_link_options(test_launcher PRIVATE ${GOWC_OPT_LINK_FLAGS})
    endif()
    if(MINGW)
        target_link_options(test_launcher PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME gowc_launcher_unit_tests COMMAND test_launcher)
endif()

# ---------------------------------------------------------------------------
# Install & CPack Packaging
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS gowc-launcher RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

set(CPACK_PACKAGE_NAME "gowc-launcher")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "God of War Collection Cross-Platform Launcher (C++20 + SDL2)")
if(WIN32)
    set(CPACK_GENERATOR "ZIP")
else()
    set(CPACK_GENERATOR "TGZ")
endif()
include(CPack)
