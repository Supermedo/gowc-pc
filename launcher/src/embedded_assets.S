/* Embedded read-only binary assets via GNU assembler .incbin.
 * Supports Linux ELF, Windows MinGW-w64 PE/COFF (x86_64 & i386), and macOS Mach-O.
 * Assemble with: -Wa,-I${CMAKE_CURRENT_SOURCE_DIR}
 */

#if defined(__ELF__)

.macro GOWC_ASSET sym, path
    .section .rodata
    .globl \sym\()_start
    .hidden \sym\()_start
    .type \sym\()_start, @object
    .balign 16
\sym\()_start:
    .incbin "\path"
    .globl \sym\()_end
    .hidden \sym\()_end
    .type \sym\()_end, @object
\sym\()_end:
    .size \sym\()_start, \sym\()_end - \sym\()_start
.endm

#elif defined(_WIN32)

#if defined(__x86_64__) || defined(__aarch64__)
.macro GOWC_ASSET sym, path
    .section .rdata,"dr"
    .globl \sym\()_start
    .balign 16
\sym\()_start:
    .incbin "\path"
    .globl \sym\()_end
\sym\()_end:
.endm
#else
.macro GOWC_ASSET sym, path
    .section .rdata,"dr"
    .globl _\sym\()_start
    .balign 16
_\sym\()_start:
    .incbin "\path"
    .globl _\sym\()_end
_\sym\()_end:
.endm
#endif

#elif defined(__APPLE__)

.macro GOWC_ASSET sym, path
    .section __TEXT,__const
    .globl _\sym\()_start
    .private_extern _\sym\()_start
    .balign 16
_\sym\()_start:
    .incbin "\path"
    .globl _\sym\()_end
    .private_extern _\sym\()_end
_\sym\()_end:
.endm

#else
#error "Unsupported object format for embedded_assets.S"
#endif

GOWC_ASSET gowc_asset_cinzel_ttf,   assets/fonts/Cinzel.ttf
GOWC_ASSET gowc_asset_backdrop_png, assets/backdrop.png
GOWC_ASSET gowc_asset_gamesel_png,  ../res/gamesel_256.png
GOWC_ASSET gowc_asset_gow1_png,     ../res/gow1_256.png
GOWC_ASSET gowc_asset_gow2_png,     ../res/gow2_256.png

#if defined(__ELF__)
.section .note.GNU-stack,"",@progbits
#endif
