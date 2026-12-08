// SuperMedo God of War Collection PC - FIOS replacement: initialisation, the allocator glue, path
// canonicalisation, cellFs error mapping and the media base class (see fios.h).
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "gowc/arena.h"
#include "sdk/fios/fios_internal.h"

namespace gowc::fios {

namespace {

constexpr u32 kParamsSize = 0x40, kVersion = 0x01324000;
constexpr const char* kVersionString = "1.3.2";

fios_parameters_t g_params;   // the PS3 copy lived at 0x52b8bc
bool g_initialized;           // 0x7fda04

inline bool is_sep(u8 c) { return c == '/' || c == '\\'; }
inline bool ends_component(u8 c) { return c == 0 || is_sep(c); }

}  // namespace

bool initialized() { return g_initialized; }
const fios_parameters_t& params() { return g_params; }
// Every op and filehandle carries its own path buffer. (With shared_paths set the PS3 kept paths in a
// shared pool instead; GOW1 does not set it, and the PC version always uses per-object buffers.)
u32 path_buffer_size() { return u32(g_params.max_path); }

void debug_print(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    log("%s", buf);
}

void* alloc_with(allocator* a, u32 size, u32 flags) {
    if (!a) fatal("FIOS: allocation of %u bytes before FIOSInit", size);
    return a->vt->allocate(a, size, flags, nullptr, 0);
}

void free_with(allocator* a, void* p, u32 flags) {
    if (a && p) a->vt->deallocate(a, p, flags, nullptr, 0);
}

// The allocation helpers FIOS objects use (the game calls the first one to allocate the media objects it
// constructs). align_log2 below 2 means 4-byte alignment.
// @lib gow1 0023fc20 fios @lib gow2 002fa5f0 fios::allocate
void* allocate(u32 size, u32 flags, u32 align_log2) {
    return alloc_with(g_params.alloc, size, flags | 0x100 | (align_log2 > 1 ? align_log2 : 2));
}

// @lib gow1 0023fb18 fios @lib gow2 002fa4e8 fios::deallocate
void deallocate(void* p, u32 flags, u32 align_log2) {
    free_with(g_params.alloc, p, flags | 0x100 | (align_log2 > 1 ? align_log2 : 2));
}

// @lib gow1 00248938 FIOSInit @lib gow2 00303308 FIOSInit
void FIOSInit(const fios_parameters_t* p) {
    if (g_initialized || !p->alloc) return;
    if (u32(p->version) != kVersion || u32(p->size) != kParamsSize) {
        debug_print("FIOSInit: invalid version/size in parameters! Header may not match the compiled library. "
                    "Initialization failed.\n");
        return;
    }
    g_params = *p;
    u16 max_path = g_params.max_path;
    if (u16(max_path - 1) > 0xff) max_path = 0x100;
    if (max_path & 1) max_path++;
    g_params.max_path = max_path;
    debug_print("FIOS %s initialized\n", kVersionString);
    g_initialized = true;
}

// @lib gow1 00248858 FIOSTerminate @lib gow2 00303228 FIOSTerminate
void FIOSTerminate() {
    if (!g_initialized) return;
    debug_print("FIOS %s terminated\n", kVersionString);
    std::memset(&g_params, 0, sizeof g_params);
    g_initialized = false;
}

// Canonical form of a path: '\' becomes '/', one leading '/', no repeated or trailing separators, "."
// components dropped, ".." resolved (failing above the root), DOS drive letters rejected, < 256 bytes.
bool canonical_path(const char* in_path, char out[0x100]) {
    const u8* src = reinterpret_cast<const u8*>(in_path);
    u8* const begin = reinterpret_cast<u8*>(out);
    if (src[0] && src[1] == ':' && u8((src[0] & 0xdf) - 'A') < 26) return false;
    u8* dst = begin;
    u8 c = '/';
    for (;;) {
        const u8* next = src;
        if (is_sep(c)) {
            c = *src;
            if (!ends_component(c)) {
                bool normal = true;
                if (c == '.') {
                    if (ends_component(src[1])) {          // "." component
                        normal = false;
                        next = src + 1;
                    } else if (src[1] == '.' && ends_component(src[2])) {   // ".." component
                        normal = false;
                        next = src + 2;
                        if (dst == begin) return false;
                        do {
                            --dst;
                        } while (dst > begin && *dst != '/');
                    }
                }
                if (normal) *dst++ = '/';
            }
        } else {
            *dst++ = c;
        }
        if (dst >= begin + 0x100) return false;
        c = *next;
        if (c == 0) {
            if (dst == begin) *dst++ = '/';
            *dst = 0;
            return true;
        }
        src = next + 1;
    }
}

// cellFs error -> FIOS error (ps3media); other errors pass through unchanged
s32 map_cellfs_error(s32 e) {
    if (e >= 0) return kErrOk;
    switch (u32(e)) {
    case 0x80010002: case 0x80010006: case 0x80010034: return kErrNotFound;
    case 0x80010003: case 0x8001002b: case 0x8001002d: case 0x8001002f: case 0x8001003a: return kErrMedia;
    case 0x80010004: return kErrNoMem;
    case 0x80010009: case 0x80010029: return kErrAccess;
    case 0x8001001c: return kErrEof;
    case 0x80010026: return kErrReadOnly;
    case 0x8001002a: return kErrBadHandle;
    default: return e;
    }
}

void media_base_construct(media* m, const MediaVt* vt, u32 magic2, media* lower) {
    std::memset(static_cast<void*>(m), 0, sizeof(media));
    m->vt = vt;
    m->magic[0] = kMagicFios;
    m->magic[1] = magic2;
    m->lower = lower;
    if (lower) lower->upper = m;
}

void media_base_destruct(media* m) {
    if (media* l = m->lower) l->upper = nullptr;
    m->magic[1] = 0;
}

// FIOS's static constructors and destructors (the _GLOBAL__I / _GLOBAL__D entries of its five units in
// .ctors/.dtors). They built FIOS's global objects: named locks, the media list, the default platform
// table. The PC version's globals are native statics, so there is nothing left to do; the boot sequence
// may call these in place of the PS3 entries.
// @lib gow1 00248e4c @lib gow1 0024ac70 @lib gow1 0024da64 @lib gow1 002559c0 @lib gow1 0025903c
// @lib gow2 0030381c @lib gow2 00305640 @lib gow2 00308434 @lib gow2 00310390 @lib gow2 00313a0c
void static_init() {}
// @lib gow1 00248e5c @lib gow1 002559b0 @lib gow2 00310380 @lib gow2 0030382c
void static_term() {}

bool media_valid(const media* m) {
    return m && u32(m->magic[0]) == kMagicFios && u32(m->magic[1]) == kMagicMedia;
}

}  // namespace gowc::fios
