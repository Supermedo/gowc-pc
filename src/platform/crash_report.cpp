// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): the crash report.
//
// When the process crashes (exit_trace's unhandled-exception filter) with the agent harness on (GOWC_HARNESS) or
// GOWC_CRASHDUMP=1 set, this writes beside the exe:
//   - gowc_crash.json: the exception (code, name, faulting module + offset, for an access violation read/write and
//     its target), the crashing thread (id, name), its registers, its stack unwound from the exception context as
//     module + offset, candidate return addresses found on the stack, the harness tick and frame, the last log
//     lines and the last harness commands. `gowc-harness crash` reads it and names every frame (tools/harness).
//   - gowc_crash.dmp: a minidump (dbghelp's MiniDumpWriteDump, loaded at run time; GOWC_CRASHDUMP=full: with all
//     memory) for a debugger, when the JSON is not enough.
// With both off nothing here runs and nothing is written: a normal run is exactly what it was.
//
// The handler runs on a thread that just crashed: it builds the report in static buffers (no heap), reads memory
// only after VirtualQuery says it is readable, takes no lock it could wait on forever, and never calls game code.
#include "platform/crash_report.h"
#ifdef _WIN32

#include <windows.h>
#include <dbghelp.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/harness/history.h"
#include "platform/harness/internal.h"

namespace gowc::platform::crash_report {
namespace {

// ---------------------------------------------------------------- what install() noted
bool g_env_dump = false;      // GOWC_CRASHDUMP set (and not "0")
bool g_env_full = false;      // GOWC_CRASHDUMP=full: a minidump with all memory
bool g_env_harness = false;   // GOWC_HARNESS set (the harness starts a little later)
DWORD g_main_thread = 0;
ULONGLONG g_start_ms = 0;
uintptr_t g_exe_base = 0;
uintptr_t g_exe_size = 0;
wchar_t g_exe_dir[MAX_PATH] = L"";   // with the trailing backslash
char g_exe_name[64] = "?";

using MiniDumpWriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
using GetThreadDescriptionFn = HRESULT(WINAPI*)(HANDLE, PWSTR*);
std::atomic<MiniDumpWriteDumpFn> g_minidump{nullptr};
GetThreadDescriptionFn g_thread_desc = nullptr;

bool env_on(const char* name) {
    const char* v = std::getenv(name);
    return v && *v && std::strcmp(v, "0") != 0;
}

bool active() { return g_env_dump || harness::enabled(); }

void load_dbghelp() {
    if (g_minidump.load(std::memory_order_acquire)) return;
    HMODULE h = LoadLibraryW(L"dbghelp.dll");
    if (h) g_minidump.store(reinterpret_cast<MiniDumpWriteDumpFn>(GetProcAddress(h, "MiniDumpWriteDump")));
}

// ---------------------------------------------------------------- log ring (fixed, no heap)
constexpr size_t kLogLines = 64;
constexpr size_t kLogLen = 240;
constexpr size_t kLogReport = 50;   // lines put in the report
constinit char g_log[kLogLines][kLogLen]{};
constinit size_t g_log_head = 0;
constinit size_t g_log_size = 0;
constinit std::atomic_flag g_log_lock = ATOMIC_FLAG_INIT;

// ---------------------------------------------------------------- memory
bool readable(uintptr_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(reinterpret_cast<const void*>(p), &mi, sizeof mi)) return false;
    if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    constexpr DWORD kRead = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                            PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (!(mi.Protect & kRead)) return false;
    return p + n <= reinterpret_cast<uintptr_t>(mi.BaseAddress) + mi.RegionSize;
}

uint32_t image_size(uintptr_t base) {
    if (!readable(base, sizeof(IMAGE_DOS_HEADER))) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    const uintptr_t nt = base + uint32_t(dos->e_lfanew);
    if (!readable(nt, sizeof(IMAGE_NT_HEADERS64))) return 0;
    return reinterpret_cast<const IMAGE_NT_HEADERS64*>(nt)->OptionalHeader.SizeOfImage;
}

const IMAGE_NT_HEADERS64* exe_headers() {
    if (!g_exe_base || !readable(g_exe_base, sizeof(IMAGE_DOS_HEADER))) return nullptr;
    const uintptr_t nt = g_exe_base + uint32_t(reinterpret_cast<const IMAGE_DOS_HEADER*>(g_exe_base)->e_lfanew);
    return readable(nt, sizeof(IMAGE_NT_HEADERS64)) ? reinterpret_cast<const IMAGE_NT_HEADERS64*>(nt) : nullptr;
}

void wide_to_utf8(const wchar_t* w, char* out, size_t cap) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, int(cap), nullptr, nullptr);
    if (n <= 0) out[0] = '\0';
    out[cap - 1] = '\0';
}

void basename_utf8(const wchar_t* path, char* out, size_t cap) {
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; ++p)
        if (*p == L'\\' || *p == L'/') base = p + 1;
    wide_to_utf8(base, out, cap);
}

// ---------------------------------------------------------------- modules (a small fixed cache)
struct Module {
    uintptr_t base;
    uintptr_t size;
    char name[64];
};
constexpr size_t kMaxModules = 24;
Module g_mods[kMaxModules];
size_t g_nmods = 0;

const Module* module_of(uintptr_t a) {
    if (!a) return nullptr;
    for (size_t i = 0; i < g_nmods; ++i)
        if (a >= g_mods[i].base && a < g_mods[i].base + g_mods[i].size) return &g_mods[i];
    HMODULE h = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(a), &h) || !h)
        return nullptr;
    if (g_nmods == kMaxModules) return nullptr;
    Module& m = g_mods[g_nmods];
    m.base = reinterpret_cast<uintptr_t>(h);
    m.size = image_size(m.base);
    if (!m.size || a >= m.base + m.size) m.size = a - m.base + 1;
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(h, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) std::strcpy(m.name, "?");
    else basename_utf8(path, m.name, sizeof m.name);
    ++g_nmods;
    return &m;
}

bool in_exe(uintptr_t a) { return a >= g_exe_base && a < g_exe_base + g_exe_size; }

// the bytes before `a` end with a call instruction (e8 rel32, or ff /2 with any addressing form)
bool after_call(uintptr_t a) {
    if (!readable(a - 7, 7)) return false;
    const auto* b = reinterpret_cast<const uint8_t*>(a);
    auto ff2 = [](uint8_t op, uint8_t modrm) { return op == 0xff && ((modrm >> 3) & 7) == 2; };
    return b[-5] == 0xe8 || ff2(b[-2], b[-1]) || ff2(b[-3], b[-2]) || ff2(b[-6], b[-5]) || ff2(b[-7], b[-6]);
}

// ---------------------------------------------------------------- stacks
constexpr size_t kMaxFrames = 48;
constexpr size_t kMaxScan = 64;

// the faulting thread's stack, unwound from the exception context (RtlVirtualUnwind). A call to address 0 (or to
// any address with no unwind data) is stepped over by taking the return address from [rsp].
size_t unwind(CONTEXT c, uintptr_t* out) {
    size_t n = 0;
    if (!c.Rip && readable(c.Rsp, 8)) {   // a call to address 0: frame 0 is 0, then its return address
        out[n++] = 0;
        c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
        c.Rsp += 8;
    }
    while (n < kMaxFrames && c.Rip) {
        out[n++] = c.Rip;
        const DWORD64 prev_rsp = c.Rsp;
        DWORD64 base = 0;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
        if (!f) {   // a leaf, or a jump into nothing: the return address is on top of the stack
            if (!readable(c.Rsp, 8)) break;
            c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
            c.Rsp += 8;
            continue;
        }
        if (!readable(c.Rsp, 8)) break;   // RtlVirtualUnwind reads the frame's saved registers from here up
        void* handler_data = nullptr;
        DWORD64 frame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &handler_data, &frame, nullptr);
        if (c.Rsp <= prev_rsp && c.Rip == out[n - 1]) break;   // no progress
    }
    return n;
}

// words on the stack (from rsp up, 16 KB at most) that point just after a call instruction in the exe: the frames
// the unwinder could not reach when the stack is damaged (more than the real frames: stale ones too)
size_t scan(uintptr_t rsp, uintptr_t* out) {
    NT_TIB* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
    uintptr_t top = reinterpret_cast<uintptr_t>(tib->StackBase);
    if (top <= rsp || top - rsp > (16u << 10)) top = rsp + (16u << 10);
    size_t n = 0;
    for (uintptr_t p = rsp & ~uintptr_t(7); p + 8 <= top && n < kMaxScan; p += 8) {
        if ((p & 0xfff) == 0 || p == (rsp & ~uintptr_t(7))) {
            if (!readable(p, 8)) break;
        }
        const uintptr_t v = *reinterpret_cast<const uintptr_t*>(p);
        if (in_exe(v) && after_call(v)) out[n++] = v;
    }
    return n;
}

// ---------------------------------------------------------------- the JSON text (one static buffer)
constexpr size_t kJsonCap = 256u << 10;
char g_json[kJsonCap];
size_t g_len = 0;

void put(const char* s) {
    while (*s && g_len + 1 < kJsonCap) g_json[g_len++] = *s++;
    g_json[g_len] = '\0';
}

void putf(const char* fmt, ...) {
    if (g_len + 1 >= kJsonCap) return;
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(g_json + g_len, kJsonCap - g_len, fmt, ap);
    va_end(ap);
    if (n > 0) g_len += size_t(n) < kJsonCap - g_len ? size_t(n) : kJsonCap - g_len - 1;
}

// a JSON string ("..." with escapes); bytes 0x80 and up are passed on (UTF-8)
void put_str(const char* s, size_t max = size_t(-1)) {
    put("\"");
    for (size_t i = 0; s[i] && i < max; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"') put("\\\"");
        else if (c == '\\') put("\\\\");
        else if (c == '\n') put("\\n");
        else if (c == '\r') put("\\r");
        else if (c == '\t') put("\\t");
        else if (c < 0x20) putf("\\u%04x", c);
        else if (g_len + 1 < kJsonCap) {
            g_json[g_len++] = char(c);
            g_json[g_len] = '\0';
        }
    }
    put("\"");
}

void put_hex(const char* key, uint64_t v, bool comma = true) {
    putf("%s\"%s\": \"0x%llx\"", comma ? ", " : "", key, static_cast<unsigned long long>(v));
}

// {"addr": "0x..", "module": "gow1.exe", "offset": "0x.."}
void put_addr(uintptr_t a) {
    putf("{\"addr\": \"0x%llx\"", static_cast<unsigned long long>(a));
    if (const Module* m = module_of(a)) {
        put(", \"module\": ");
        put_str(m->name);
        put_hex("offset", a - m->base);
    }
    put("}");
}

const char* exception_name(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_BREAKPOINT: return "EXCEPTION_BREAKPOINT";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DENORMAL_OPERAND: return "EXCEPTION_FLT_DENORMAL_OPERAND";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_FLT_INEXACT_RESULT: return "EXCEPTION_FLT_INEXACT_RESULT";
    case EXCEPTION_FLT_INVALID_OPERATION: return "EXCEPTION_FLT_INVALID_OPERATION";
    case EXCEPTION_FLT_OVERFLOW: return "EXCEPTION_FLT_OVERFLOW";
    case EXCEPTION_FLT_STACK_CHECK: return "EXCEPTION_FLT_STACK_CHECK";
    case EXCEPTION_FLT_UNDERFLOW: return "EXCEPTION_FLT_UNDERFLOW";
    case EXCEPTION_GUARD_PAGE: return "EXCEPTION_GUARD_PAGE";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_INT_OVERFLOW: return "EXCEPTION_INT_OVERFLOW";
    case EXCEPTION_INVALID_DISPOSITION: return "EXCEPTION_INVALID_DISPOSITION";
    case EXCEPTION_INVALID_HANDLE: return "EXCEPTION_INVALID_HANDLE";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
    case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_SINGLE_STEP: return "EXCEPTION_SINGLE_STEP";
    case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
    case 0xc0000374: return "STATUS_HEAP_CORRUPTION";
    case 0xc0000409: return "STATUS_STACK_BUFFER_OVERRUN";
    case 0x40000015: return "STATUS_FATAL_APP_EXIT";
    case 0xe06d7363: return "MSVC_CXX_EXCEPTION";
    default: return "UNKNOWN";
    }
}

void put_exception(const EXCEPTION_RECORD* r) {
    const uintptr_t at = reinterpret_cast<uintptr_t>(r->ExceptionAddress);
    put("  \"exception\": {");
    putf("\"code\": \"0x%08lx\", \"name\": ", static_cast<unsigned long>(r->ExceptionCode));
    put_str(exception_name(r->ExceptionCode));
    put_hex("address", at);
    if (const Module* m = module_of(at)) {
        put(", \"module\": ");
        put_str(m->name);
        put_hex("offset", at - m->base);
    }
    putf(", \"flags\": %lu, \"params\": [", static_cast<unsigned long>(r->ExceptionFlags));
    for (DWORD i = 0; i < r->NumberParameters && i < EXCEPTION_MAXIMUM_PARAMETERS; ++i)
        putf("%s\"0x%llx\"", i ? ", " : "", static_cast<unsigned long long>(r->ExceptionInformation[i]));
    put("]");
    if ((r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        r->NumberParameters >= 2) {
        const ULONG_PTR op = r->ExceptionInformation[0];
        const uint64_t target = r->ExceptionInformation[1];
        const char* access = op == 0 ? "read" : op == 1 ? "write" : op == 8 ? "execute" : "unknown";
        putf(", \"access\": \"%s\"", access);
        put_hex("target", target);
        // what lies at the target: a near-null pointer, game memory (below 4 GB), or another module
        const char* where = target < 0x10000            ? "null pointer (+offset)"
                            : target >= 0x100000000ull ? "above 4 GB (not a game address)"
                                                       : "below 4 GB (game arena or system)";
        put(", \"target_kind\": ");
        put_str(where);
        if (const Module* m = module_of(target)) {
            put(", \"target_module\": ");
            put_str(m->name);
            put_hex("target_offset", target - m->base);
        }
        if (r->ExceptionCode == EXCEPTION_IN_PAGE_ERROR && r->NumberParameters >= 3)
            put_hex("ntstatus", r->ExceptionInformation[2]);
    }
    put("},\n");
}

void put_thread() {
    const DWORD tid = GetCurrentThreadId();
    putf("  \"thread\": {\"id\": %lu, \"main\": %s", static_cast<unsigned long>(tid),
         tid == g_main_thread ? "true" : "false");
    if (g_thread_desc) {
        PWSTR desc = nullptr;
        if (SUCCEEDED(g_thread_desc(GetCurrentThread(), &desc)) && desc) {
            char name[128];
            wide_to_utf8(desc, name, sizeof name);
            if (name[0]) {
                put(", \"name\": ");
                put_str(name);
            }
            LocalFree(desc);
        }
    }
    put("},\n");
}

void put_registers(const CONTEXT& c) {
    put("  \"registers\": {");
    struct R {
        const char* n;
        DWORD64 v;
    } const regs[] = {{"rip", c.Rip}, {"rsp", c.Rsp}, {"rbp", c.Rbp}, {"rax", c.Rax}, {"rbx", c.Rbx},
                      {"rcx", c.Rcx}, {"rdx", c.Rdx}, {"rsi", c.Rsi}, {"rdi", c.Rdi}, {"r8", c.R8},
                      {"r9", c.R9},   {"r10", c.R10}, {"r11", c.R11}, {"r12", c.R12}, {"r13", c.R13},
                      {"r14", c.R14}, {"r15", c.R15}, {"eflags", c.EFlags}};
    bool first = true;
    for (const R& r : regs) {
        put_hex(r.n, r.v, !first);
        first = false;
    }
    put("},\n");
}

void put_log_tail() {
    put("  \"log_tail\": [");
    bool locked = false;
    for (int i = 0; i < 100000 && !locked; ++i) locked = !g_log_lock.test_and_set(std::memory_order_acquire);
    const size_t size = g_log_size < kLogLines ? g_log_size : kLogLines;
    const size_t n = size < kLogReport ? size : kLogReport;
    for (size_t i = 0; i < n; ++i) {
        const char* line = g_log[(g_log_head + size - n + i) % kLogLines];
        put(i ? ",\n    " : "\n    ");
        put_str(line, kLogLen - 1);
    }
    if (locked) g_log_lock.clear(std::memory_order_release);
    put(n ? "\n  ],\n" : "],\n");
}

void put_commands() {
    static harness::CommandRecord recs[harness::kCommandHistoryCap];
    const size_t n = harness::command_history(recs, 30);
    put("  \"commands\": [");
    for (size_t i = 0; i < n; ++i) {
        const harness::CommandRecord& r = recs[i];
        const char* state = r.state == harness::CommandRecord::kRunning ? "running"
                            : r.state == harness::CommandRecord::kDone  ? "done"
                                                                         : "failed";
        put(i ? ",\n    " : "\n    ");
        putf("{\"seq\": %llu, \"tick\": %llu, \"frame\": %llu, \"count\": %u, \"state\": \"%s\", \"cmd\": ",
             static_cast<unsigned long long>(r.seq), static_cast<unsigned long long>(r.tick),
             static_cast<unsigned long long>(r.frame), r.count, state);
        put_str(r.cmd);
        put(", \"request\": ");
        put_str(r.request);
        put("}");
    }
    put(n ? "\n  ],\n" : "],\n");
}

// the whole report into g_json
void build(EXCEPTION_POINTERS* ep, const char* minidump_state) {
    g_len = 0;
    g_json[0] = '\0';
    const CONTEXT& ctx = *ep->ContextRecord;

    SYSTEMTIME st;
    GetSystemTime(&st);
    putf("{\n  \"schema\": \"gowc-crash/1\",\n  \"time_utc\": \"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ\",\n", st.wYear,
         st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    putf("  \"pid\": %lu, \"uptime_ms\": %llu,\n", static_cast<unsigned long>(GetCurrentProcessId()),
         static_cast<unsigned long long>(GetTickCount64() - g_start_ms));

    put("  \"game\": ");
    if (harness::enabled()) put_str(harness::detail::game_name());
    else {
        char game[64];
        std::snprintf(game, sizeof game, "%s", g_exe_name);
        if (char* dot = std::strrchr(game, '.')) *dot = '\0';
        put_str(game);
    }
    put(",\n");

    // the exe: where it was loaded, and what identifies the build (the host compares these with the file)
    put("  \"exe\": {\"name\": ");
    put_str(g_exe_name);
    {
        wchar_t wpath[MAX_PATH];
        char path[MAX_PATH * 3];
        const DWORD n = GetModuleFileNameW(nullptr, wpath, MAX_PATH);
        if (n && n < MAX_PATH) {
            wide_to_utf8(wpath, path, sizeof path);
            put(", \"path\": ");
            put_str(path);
        }
    }
    put_hex("base", g_exe_base);
    put_hex("size", g_exe_size);
    if (const IMAGE_NT_HEADERS64* nt = exe_headers()) {
        put_hex("preferred_base", nt->OptionalHeader.ImageBase);
        put_hex("timestamp", nt->FileHeader.TimeDateStamp);
        put_hex("checksum", nt->OptionalHeader.CheckSum);
    }
    put("},\n");

    put_exception(ep->ExceptionRecord);
    put_thread();

    put("  \"harness\": {");
    putf("\"enabled\": %s, \"tick\": %llu, \"frame\": %llu", harness::enabled() ? "true" : "false",
         static_cast<unsigned long long>(harness::tick_count()),
         static_cast<unsigned long long>(harness::detail::frame_count()));
    if (harness::enabled())
        putf(", \"port\": %d, \"paused\": %s, \"parked\": %s", harness::detail::listen_port(),
             harness::paused() ? "true" : "false", harness::detail::parked() ? "true" : "false");
    put("},\n");

    put_registers(ctx);

    static uintptr_t frames[kMaxFrames];
    const size_t nf = unwind(ctx, frames);
    put("  \"stack\": [");
    for (size_t i = 0; i < nf; ++i) {
        put(i ? ",\n    " : "\n    ");
        put_addr(frames[i]);
    }
    put(nf ? "\n  ],\n" : "],\n");

    static uintptr_t scanned[kMaxScan];
    const size_t ns = scan(ctx.Rsp, scanned);
    put("  \"stack_scan\": [");
    for (size_t i = 0; i < ns; ++i) {
        put(i ? ",\n    " : "\n    ");
        putf("{\"addr\": \"0x%llx\", \"module\": ", static_cast<unsigned long long>(scanned[i]));
        put_str(g_exe_name);
        put_hex("offset", scanned[i] - g_exe_base);
        put("}");
    }
    put(ns ? "\n  ],\n" : "],\n");

    put("  \"modules\": [");
    for (size_t i = 0; i < g_nmods; ++i) {
        put(i ? ", " : "");
        put("{\"name\": ");
        put_str(g_mods[i].name);
        put_hex("base", g_mods[i].base);
        put_hex("size", g_mods[i].size);
        put("}");
    }
    put("],\n");

    put_log_tail();
    put_commands();

    put("  \"minidump\": {\"file\": \"gowc_crash.dmp\", \"state\": ");
    put_str(minidump_state);
    put("}\n}\n");
}

// ---------------------------------------------------------------- files
wchar_t g_json_path[MAX_PATH + 32];
wchar_t g_dmp_path[MAX_PATH + 32];
char g_json_path_utf8[MAX_PATH * 3];

// the report's folder: beside the exe, or the working directory when that one cannot be written
bool open_paths(bool use_cwd) {
    wchar_t dir[MAX_PATH] = L"";
    if (use_cwd) {
        const DWORD n = GetCurrentDirectoryW(MAX_PATH - 1, dir);
        if (n == 0 || n >= MAX_PATH - 1) return false;
        if (dir[n - 1] != L'\\' && dir[n - 1] != L'/') {
            dir[n] = L'\\';
            dir[n + 1] = L'\0';
        }
    } else {
        if (!g_exe_dir[0]) return false;
        wcscpy(dir, g_exe_dir);
    }
    _snwprintf(g_json_path, MAX_PATH + 32, L"%lsgowc_crash.json", dir);
    _snwprintf(g_dmp_path, MAX_PATH + 32, L"%lsgowc_crash.dmp", dir);
    g_json_path[MAX_PATH + 31] = g_dmp_path[MAX_PATH + 31] = L'\0';
    wide_to_utf8(g_json_path, g_json_path_utf8, sizeof g_json_path_utf8);
    return true;
}

bool write_file(const wchar_t* path, const char* data, size_t len) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const BOOL ok = WriteFile(h, data, DWORD(len), &written, nullptr);
    CloseHandle(h);
    return ok && written == len;
}

bool write_minidump(EXCEPTION_POINTERS* ep) {
    MiniDumpWriteDumpFn fn = g_minidump.load(std::memory_order_acquire);
    if (!fn) {
        load_dbghelp();   // not loaded ahead (GOWC_CRASHDUMP turned on some other way): try now
        fn = g_minidump.load(std::memory_order_acquire);
    }
    if (!fn) return false;
    HANDLE h = CreateFileW(g_dmp_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    MINIDUMP_EXCEPTION_INFORMATION mei{};
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = ep;
    mei.ClientPointers = FALSE;
    const MINIDUMP_TYPE type =
        g_env_full ? MINIDUMP_TYPE(MiniDumpWithFullMemory | MiniDumpWithHandleData | MiniDumpWithThreadInfo |
                                   MiniDumpWithUnloadedModules)
                   : MINIDUMP_TYPE(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo |
                                   MiniDumpWithUnloadedModules);
    const BOOL ok = fn(GetCurrentProcess(), GetCurrentProcessId(), h, type, &mei, nullptr, nullptr);
    CloseHandle(h);
    return ok != FALSE;
}

std::atomic<DWORD> g_owner{0};   // the thread writing the report
bool g_written = false;
bool g_dump_written = false;

// ---------------------------------------------------------------- crash_test (PC harness)
void cmd_crash_test(const harness::Args& in, harness::Reply& out) {
    const std::string kind = in.str("kind", "read");
    const uint64_t addr = uint64_t(in.i64("addr", kind == "write" ? 0x18 : 0x10));
    if (kind != "read" && kind != "write" && kind != "div0" && kind != "null_call") {
        out.fail("kind must be read, write, div0 or null_call");
        return;
    }
    gowc::log("[crash] crash_test %s: crashing the game thread on purpose\n", kind.c_str());
    if (kind == "read") {
        volatile int v = *reinterpret_cast<volatile int*>(uintptr_t(addr));
        (void)v;
    } else if (kind == "write") {
        *reinterpret_cast<volatile int*>(uintptr_t(addr)) = 0x5a5a;
    } else if (kind == "div0") {
        volatile int one = 1, zero = 0;   // both unknown: a real idiv (1 / x alone is folded into a select)
        volatile int r = one / zero;
        (void)r;
    } else {
        void (*volatile f)() = nullptr;
        f();
    }
    out.fail("crash_test did not crash");
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    g_env_dump = env_on("GOWC_CRASHDUMP");
    if (const char* v = std::getenv("GOWC_CRASHDUMP"); v && _stricmp(v, "full") == 0) g_env_full = true;
    g_env_harness = env_on("GOWC_HARNESS");
    if (!g_env_dump && !g_env_harness) return;   // off: nothing to prepare (harness::enabled() stays false too)

    g_main_thread = GetCurrentThreadId();
    g_start_ms = GetTickCount64();
    g_exe_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    g_exe_size = image_size(g_exe_base);
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n && n < MAX_PATH) {
        basename_utf8(path, g_exe_name, sizeof g_exe_name);
        wcscpy(g_exe_dir, path);
        wchar_t* slash = nullptr;
        for (wchar_t* p = g_exe_dir; *p; ++p)
            if (*p == L'\\' || *p == L'/') slash = p;
        if (slash) slash[1] = L'\0';
        else g_exe_dir[0] = L'\0';
    }
    module_of(g_exe_base);   // the exe first in the module list
    for (const wchar_t* dll : {L"kernel32.dll", L"kernelbase.dll"}) {
        if (HMODULE k = GetModuleHandleW(dll)) {
            g_thread_desc = reinterpret_cast<GetThreadDescriptionFn>(GetProcAddress(k, "GetThreadDescription"));
            if (g_thread_desc) break;
        }
    }
    load_dbghelp();   // now, not inside a crash (the loader lock may be held then)
}

bool wanted() { return g_env_dump || g_env_harness || harness::enabled(); }

void on_log(const char* text) {
    if (!text || !wanted()) return;
    // bounded: a thread that crashed holding the lock must not hang the crash handler's own "[crash]" line
    bool locked = false;
    for (int i = 0; i < 1000000 && !locked; ++i) locked = !g_log_lock.test_and_set(std::memory_order_acquire);
    if (!locked) return;
    const char* p = text;
    while (*p) {
        const char* nl = std::strchr(p, '\n');
        size_t len = nl ? size_t(nl - p) : std::strlen(p);
        if (len && p[len - 1] == '\r') --len;
        char* dst = g_log[(g_log_head + g_log_size) % kLogLines];
        if (g_log_size == kLogLines) g_log_head = (g_log_head + 1) % kLogLines;
        else ++g_log_size;
        const size_t n = len < kLogLen - 1 ? len : kLogLen - 1;
        std::memcpy(dst, p, n);
        dst[n] = '\0';
        if (!nl) break;
        p = nl + 1;
    }
    g_log_lock.clear(std::memory_order_release);
}

bool write(EXCEPTION_POINTERS* ep) {
    if (!ep || !active()) return false;
    const DWORD self = GetCurrentThreadId();
    DWORD expected = 0;
    if (!g_owner.compare_exchange_strong(expected, self)) {
        if (expected == self) return false;   // the report itself crashed: leave it to the plain trace
        for (int i = 0; i < 300; ++i) Sleep(100);   // another thread is writing its report: let it finish
        return false;
    }
    if (!open_paths(false)) open_paths(true);
    build(ep, g_minidump.load() ? "pending" : "unavailable (no dbghelp.dll)");
    g_written = write_file(g_json_path, g_json, g_len);
    if (!g_written && open_paths(true)) g_written = write_file(g_json_path, g_json, g_len);
    if (!g_written) return true;
    g_dump_written = write_minidump(ep);
    build(ep, g_dump_written ? "written" : "failed");
    write_file(g_json_path, g_json, g_len);
    return true;
}

bool terminate_after() { return harness::enabled(); }

void finish(EXCEPTION_POINTERS* ep) {
    char buf[MAX_PATH * 3 + 96];
    if (g_written) {
        std::snprintf(buf, sizeof buf, "[crash] report written to %s (minidump %s)\n", g_json_path_utf8,
                      g_dump_written ? "gowc_crash.dmp" : "not written");
    } else {
        std::snprintf(buf, sizeof buf, "[crash] could not write %s\n", g_json_path_utf8);
    }
    gowc::log("%s", buf);
    std::fputs(buf, stderr);
    std::fflush(stderr);
    if (terminate_after()) {
        // PC harness: end the process now, with the exception code as its exit code (what Windows gives an
        // unhandled exception), instead of a system crash dialog or debugger that would keep it hanging
        harness::detail::remove_discovery_file();
        TerminateProcess(GetCurrentProcess(), ep->ExceptionRecord->ExceptionCode);
    }
}

void register_harness_commands() {
    harness::add_command("crash_test", harness::kGameThread, cmd_crash_test,
                         "crash the game thread on purpose to test crash reports (kind=read|write|div0|null_call)");
}

}  // namespace gowc::platform::crash_report
#else
// (Linux, PR #67 with #70's crash report: no minidump or Windows stack walk there; exit_trace prints the crash)
namespace gowc::platform::crash_report {
void install() {}
bool wanted() { return false; }
void on_log(const char*) {}
bool write(_EXCEPTION_POINTERS*) { return false; }
void finish(_EXCEPTION_POINTERS*) {}
bool terminate_after() { return false; }
void register_harness_commands() {}
}  // namespace gowc::platform::crash_report
#endif
