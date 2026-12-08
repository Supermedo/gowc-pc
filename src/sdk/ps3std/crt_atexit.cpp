// SuperMedo God of War Collection PC - atexit / bsearch / errno (CRT pieces in the ps3std range).
#include <cstdlib>
#include <vector>

#include "gowc/types.h"

namespace gowc::ps3std {

using atexit_fn = void (*)();

static std::vector<atexit_fn> g_atexit_fns;

// Pack a function (+ optional arg) into the atexit table. Returns next write cursor.
// @gow1 0031ac10 @gow2 003699c8
u32* atexit_pack(u32* dst, u32 fn_bits, u32 arg) {
    u32* p = dst;
    if (arg != 0) {
        fn_bits |= 1;
        *p++ = arg;
    }
    *p++ = fn_bits;
    return p;
}

// Grow the dynamic atexit table. Host port: always succeeds (vector growth).
// @gow1 0031ae08 @gow2 00369bc0
bool atexit_grow(u32 /*extra*/) { return false; }   // false = success (matches binary "iVar3 == 0")

// Register `fn` with optional `arg` (dso-style). 0 = ok, 1 = fail.
// @gow1 0031ae94 @gow2 00369c4c
s32 atexit_register(atexit_fn fn, u32 arg) {
    if (!fn && arg == 0) return 1;
    if (arg != 0) {
        // Tagged entry: call as ((void(*)(void*))fn)(arg) - store via host vector as plain fn for now.
        (void)arg;
    }
    g_atexit_fns.push_back(fn);
    return 0;
}

// atexit(fn) - register with no arg.
// @gow1 0031aff4 @gow2 00369dac
s32 atexit_simple(atexit_fn fn) { return atexit_register(fn, 0); }

// Run registered exit handlers (and C++ dtors table - simplified).
// @gow1 0031ac3c @gow2 003699f4
void run_exit_handlers() {
    while (!g_atexit_fns.empty()) {
        atexit_fn f = g_atexit_fns.back();
        g_atexit_fns.pop_back();
        if (f) f();
    }
}

// Binary search - classic CRT bsearch.
// @gow1 0031b000 @gow2 00369db8
void* bsearch_impl(const void* key, const void* base, u32 n, u32 width,
                   int (*cmp)(const void*, const void*)) {
    if (!cmp || width == 0) return nullptr;
    const u8* p = static_cast<const u8*>(base);
    while (n != 0) {
        u32 mid = n >> 1;
        const u8* pivot = p + mid * width;
        int c = cmp(key, pivot);
        if (c < 0) {
            n = mid;
            if (mid == 0) return nullptr;
        } else if (c == 0) {
            return const_cast<u8*>(pivot);
        } else {
            p = pivot + width;
            n = n - mid - 1;
        }
    }
    return nullptr;
}

static s32 g_errno;

// errno location (TLS on PS3 via r13; single process errno here).
// @gow1 0031b108 @gow2 00369ec0
s32* errno_ptr() { return &g_errno; }

// exit - run handlers then terminate.
// @lib gow1 0031b118 exit @lib gow2 00369ed0 exit
void exit_process(s32 code) {
    run_exit_handlers();
    std::exit(int(code));
}

// Final process exit (noreturn); called at the end of exit().
// @lib gow1 0031f610 _Exit @lib gow2 0036e3c8 _Exit
[[noreturn]] void exit_final(s32 code) { std::_Exit(int(code)); }

}  // namespace gowc::ps3std

extern "C" {
gowc::u32* fn_0031ac10(gowc::u32* dst, gowc::u32 fn_bits, gowc::u32 arg) {
    return gowc::ps3std::atexit_pack(dst, fn_bits, arg);
}
bool fn_0031ae08(gowc::u32 extra) { return gowc::ps3std::atexit_grow(extra); }
gowc::s32 fn_0031ae94(void (*fn)(), gowc::u32 arg) {
    return gowc::ps3std::atexit_register(reinterpret_cast<gowc::ps3std::atexit_fn>(fn), arg);
}
gowc::s32 fn_0031aff4(void (*fn)()) { return gowc::ps3std::atexit_simple(fn); }
void fn_0031ac3c() { gowc::ps3std::run_exit_handlers(); }
void* fn_0031b000(const void* key, const void* base, gowc::u32 n, gowc::u32 width,
                  int (*cmp)(const void*, const void*)) {
    return gowc::ps3std::bsearch_impl(key, base, n, width, cmp);
}
gowc::s32* fn_0031b108() { return gowc::ps3std::errno_ptr(); }
void fn_0031b118(gowc::s32 code) { gowc::ps3std::exit_process(code); }
void fn_0031f610(gowc::s32 code) { gowc::ps3std::exit_final(code); }
}
