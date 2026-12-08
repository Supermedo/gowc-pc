// SuperMedo God of War Collection PC - decompiled GOW1: the debug reporting helpers next to the asset code
// (assets/debug_report.cpp): assertion / verify failure reports, the hook setters, message
// printing through the log hooks. In this (release) build the "ignore" query always answers 1 and the
// debugger break is empty.
#pragma once
#include <cstdarg>

#include "gowc/types.h"

namespace gowc::assets {

// the hook that takes asset log lines first (0x562734; string_printf.cpp)
extern bfn<s32(const char* line)> g_log_hook_first;
// what a failed verify calls with its message (0x52cf54; default_verify_handler)
extern bfn<s32(const char* msg)> g_verify_handler;

u8 report_ignored();                                                   // 0x10aa40 always 1
void debug_break();                                                    // 0x102c3c (empty)
u32 set_log_hook(u32 hook);                                            // 0x10aa48 the old one
u32 set_log_hook_first(u32 hook);                                      // 0x10aa5c
u32 set_verify_handler(u32 handler);                                   // 0x10aa78
void report_nop_0();                                                   // 0x10aa70
void report_nop_1();                                                   // 0x10aa74
s32 verify_failed(const char* file, s32 line, const char* expr, const char* msg, const char* extra);   // 0x10aa90
void assert_failed(const char* file, s32 line, const char* expr, const char* msg, const char* extra);  // 0x10ab68
s32 default_verify_handler(const char* msg);                           // 0x10ac40
void report_fatal(const char* name, const char* msg);                  // 0x10ac70 msg, then name
void append_bounded(char* dst, s32 cap, be<s32>* len, const char* src);   // 0x10ac9c
void vreport_first(const char* fmt, va_list ap);                       // 0x10ad60
void vreport(const char* fmt, va_list ap);                             // 0x10ae00
void report_first(const char* fmt, ...);                               // 0x10aea0

}  // namespace gowc::assets
