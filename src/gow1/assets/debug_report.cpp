// SuperMedo God of War Collection PC - decompiled GOW1: debug reporting helpers (see debug_report.h).
#include "gow1/assets/debug_report.h"

#include <cstdio>
#include <cstring>

#include "gow1/core/log.h"

namespace gowc::assets {

namespace {
constexpr const char* kEmpty = "";   // 0x482af0
}  // namespace

// @gow1 00102c3c @gow2 0019490c
void debug_break() {}

// @gow1 0010aa40 @gow2 000442dc @gow2 000c9d20 @gow2 000f76d4 @gow2 000f79ec @gow2 000f7ec8 @gow2 000f825c @gow2 000f8d14 @gow2 000f99c8 @gow2 000f9ebc @gow2 000fa568 @gow2 000fae28 @gow2 000fb378 @gow2 00118534 @gow2 001f1c28
u8 report_ignored() { return 1; }

// @gow1 0010aa48 @gow2 001f1c30  the new log hook (core::g_log_hook) stored, the old one returned
u32 set_log_hook(u32 hook) {
    const u32 old = core::g_log_hook.addr;
    core::g_log_hook.addr = hook;
    return old;
}

// @gow1 0010aa5c @gow2 001f1c44
u32 set_log_hook_first(u32 hook) {
    const u32 old = g_log_hook_first.addr;
    g_log_hook_first.addr = hook;
    return old;
}

// @gow1 0010aa70 @gow2 001f1c58
void report_nop_0() {}
// @gow1 0010aa74 @gow2 001f1c5c
void report_nop_1() {}

// @gow1 0010aa78 @gow2 001f1c60
u32 set_verify_handler(u32 handler) {
    const u32 old = g_verify_handler.addr;
    g_verify_handler.addr = handler;
    return old;
}

namespace {
// "%s(%d): %s%s%s%s%s%s\n": the expression and a space when there is one, the message, then ">>> " and the
// extra text when both are given (an empty extra when not)
void print_failure(const char* fmt, const char* file, s32 line, const char* expr, const char* msg,
                   const char* extra) {
    const char* sep = kEmpty;
    if (expr && *expr) sep = " ";
    else expr = kEmpty;
    if (!msg || !*msg) msg = kEmpty;
    const char* arrow = ">>> ";
    if (!extra || !*extra) {
        extra = kEmpty;
        arrow = kEmpty;
    }
    core::log_printf(fmt, file, line, expr, sep, msg, kEmpty, arrow, extra);
}
}  // namespace

// @gow1 0010aa90 @gow2 001f1c78
s32 verify_failed(const char* file, s32 line, const char* expr, const char* msg, const char* extra) {
    print_failure("****** Verify Failure ******\n%s(%d): %s%s%s%s%s%s\n", file, line, expr, msg, extra);
    return 0;
}

// @gow1 0010ab68 @gow2 001f1d50
void assert_failed(const char* file, s32 line, const char* expr, const char* msg, const char* extra) {
    print_failure("****** Assertion Failure ******\n%s(%d): %s%s%s%s%s%s\n", file, line, expr, msg, extra);
}

// @gow1 0010ac40 @gow2 001f1e28
s32 default_verify_handler(const char* msg) {
    core::log_printf("Press OK to trip the debugger...\n %s", msg);
    return 1;
}

bfn<s32(const char* msg)> g_verify_handler = default_verify_handler;   // @gow1 0052cf54 @gow2 0056c8b8

// @gow1 0010ac70 @gow2 001f1e58  (printed as msg, then name)
void report_fatal(const char* name, const char* msg) { core::log_printf("%s\n%s\n", msg, name); }

// @gow1 0010ac9c @gow2 001f1e84  src appended (strncat) while *len is under cap, cut to the room left; *len grows by it
void append_bounded(char* dst, s32 cap, be<s32>* len, const char* src) {
    const s32 have = *len;
    if (!(have < cap)) return;
    u32 n = u32(std::strlen(src));
    if (n > u32(cap - have)) n = u32(cap - have);
    std::strncat(dst, src, n);   // @lib gow1 00323e0c strncat
    *len = s32(n) + have;
}

// @gow1 0010ad60 @gow2 001f1f48  formatted (16 KB buffer) and given to the first hook, else printed
void vreport_first(const char* fmt, va_list ap) {
    char line[0x4018];
    std::vsprintf(line, fmt, ap);
    if (g_log_hook_first && g_log_hook_first(line)) return;
    core::log_printf("%s", line);
}

// @gow1 0010ae00 @gow2 001f1fe8  the same through core::g_log_hook
void vreport(const char* fmt, va_list ap) {
    char line[0x4018];
    std::vsprintf(line, fmt, ap);
    if (core::g_log_hook && core::g_log_hook(line)) return;
    core::log_printf("%s", line);
}

// @gow1 0010aea0 @gow2 001f2088
void report_first(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vreport_first(fmt, ap);
    va_end(ap);
}

}  // namespace gowc::assets
