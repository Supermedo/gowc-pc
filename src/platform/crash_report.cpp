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

void put_thread(bool safe_heap) {
    const DWORD tid = GetCurrentThreadId();
    putf("  \"thread\": {\"id\": %lu, \"main\": %s", static_cast<unsigned long>(tid),
         tid == g_main_thread ? "true" : "false");
    if (safe_heap && g_thread_desc) {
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
    put_thread(ep->ExceptionRecord->ExceptionCode != 0xc0000374u);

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
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord || !active()) return false;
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
        const UINT code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 1u;
        TerminateProcess(GetCurrentProcess(), code);
    }
}

void register_harness_commands() {
    harness::add_command("crash_test", harness::kGameThread, cmd_crash_test,
                         "crash the game thread on purpose to test crash reports (kind=read|write|div0|null_call)");
}

}  // namespace gowc::platform::crash_report
#else
// Linux PC harness (no PS3 counterpart): signal-safe crash report writing gowc_crash.json beside the ELF binary.
// Uses static buffers, raw POSIX open/read/write/close, and preloaded libgcc_s unwind tables so no heap allocation
// occurs inside the signal handler.
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <atomic>
#include <string>

#include <elf.h>
#include <execinfo.h>
#include <fcntl.h>
#include <limits.h>
#include <link.h>
#include <pthread.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <unistd.h>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/harness/history.h"
#include "platform/harness/internal.h"

namespace gowc::platform::crash_report {
namespace {

bool g_env_dump = false;
bool g_env_harness = false;
long g_main_tid = 0;
uint64_t g_start_ms = 0;
uintptr_t g_exe_base = 0;            // dlpi_addr load bias (0 for non-PIE ET_EXEC)
uintptr_t g_exe_lo = 0;              // lowest mapped PT_LOAD address
uintptr_t g_exe_hi = 0;              // highest mapped PT_LOAD address
uintptr_t g_exe_preferred_base = 0;  // lowest PT_LOAD p_vaddr
char g_exe_path[PATH_MAX] = "";
char g_exe_dir[PATH_MAX] = "";       // with trailing '/'
char g_exe_name[64] = "?";
char g_build_id[96] = "";
uint64_t g_exe_file_size = 0;
uint64_t g_exe_mtime = 0;

bool env_on(const char* name) {
    const char* v = std::getenv(name);
    return v && *v && std::strcmp(v, "0") != 0;
}

bool active() { return g_env_dump || harness::enabled(); }

long current_tid() {
#ifdef SYS_gettid
    return ::syscall(SYS_gettid);
#else
    return static_cast<long>(::getpid());
#endif
}

uint64_t mono_ms() {
    struct timespec ts {};
    ::clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000ull + uint64_t(ts.tv_nsec) / 1000000ull;
}

const char* basename_of(const char* path) {
    if (!path || !*path) return "?";
    const char* base = path;
    for (const char* p = path; *p; ++p)
        if (*p == '/') base = p + 1;
    return *base ? base : path;
}

// ---------------------------------------------------------------- log ring (fixed, no heap)
constexpr size_t kLogLines = 64;
constexpr size_t kLogLen = 240;
constexpr size_t kLogReport = 50;
constinit char g_log[kLogLines][kLogLen]{};
constinit size_t g_log_head = 0;
constinit size_t g_log_size = 0;
constinit std::atomic_flag g_log_lock = ATOMIC_FLAG_INIT;

// ---------------------------------------------------------------- readable memory snapshot (/proc/self/maps)
struct MapRange {
    uintptr_t start;
    uintptr_t end;
};
constexpr size_t kMaxReadableMaps = 1024;
MapRange g_readable[kMaxReadableMaps];
size_t g_nreadable = 0;

bool parse_hex_u64(const char*& p, uint64_t& out) {
    uint64_t v = 0;
    size_t digits = 0;
    while (*p) {
        unsigned d = 0;
        if (*p >= '0' && *p <= '9') d = unsigned(*p - '0');
        else if (*p >= 'a' && *p <= 'f') d = unsigned(*p - 'a' + 10);
        else if (*p >= 'A' && *p <= 'F') d = unsigned(*p - 'A' + 10);
        else break;
        v = (v << 4) | d;
        ++digits;
        ++p;
    }
    if (digits == 0) return false;
    out = v;
    return true;
}

void snapshot_readable_maps() {
    g_nreadable = 0;
    const int fd = ::open("/proc/self/maps", O_RDONLY);
    if (fd < 0) return;
    char buf[4096];
    char line[1024];
    size_t llen = 0;
    bool discard = false;
    while (g_nreadable < kMaxReadableMaps) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n <= 0) break;
        for (ssize_t i = 0; i < n; ++i) {
            const char c = buf[i];
            if (c == '\n') {
                if (!discard && llen > 0) {
                    line[llen] = '\0';
                    const char* p = line;
                    uint64_t s = 0, e = 0;
                    if (parse_hex_u64(p, s) && *p == '-' && (++p, parse_hex_u64(p, e)) && *p == ' ' && p[1] == 'r') {
                        g_readable[g_nreadable++] = MapRange{uintptr_t(s), uintptr_t(e)};
                        if (g_nreadable >= kMaxReadableMaps) break;
                    }
                }
                llen = 0;
                discard = false;
            } else if (!discard) {
                if (llen + 1 < sizeof line) line[llen++] = c;
                else discard = true;
            }
        }
    }
    ::close(fd);
}

bool readable(uintptr_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    const uintptr_t end = p + n;
    for (size_t i = 0; i < g_nreadable; ++i) {
        if (p >= g_readable[i].start && end <= g_readable[i].end) return true;
    }
    return false;
}

// ---------------------------------------------------------------- ELF modules (static table via dl_iterate_phdr)
struct Module {
    uintptr_t base;   // dlpi_addr (0 for non-PIE exe)
    uintptr_t lo;     // lowest PT_LOAD vaddr + base
    uintptr_t hi;     // highest PT_LOAD vaddr + memsz + base
    char name[64];
};
constexpr size_t kMaxModules = 64;
Module g_mods[kMaxModules];
size_t g_nmods = 0;

void extract_build_id(const struct dl_phdr_info* info, char* out, size_t cap) {
    if (!out || cap < 3) return;
    out[0] = '\0';
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_NOTE || ph.p_memsz == 0) continue;
        const uintptr_t start = info->dlpi_addr + ph.p_vaddr;
        const uintptr_t end = start + ph.p_memsz;
        uintptr_t cur = start;
        while (cur + sizeof(ElfW(Nhdr)) <= end) {
            const auto* nh = reinterpret_cast<const ElfW(Nhdr)*>(cur);
            cur += sizeof(ElfW(Nhdr));
            const uintptr_t name_sz = (uintptr_t(nh->n_namesz) + 3u) & ~uintptr_t(3u);
            const uintptr_t desc_sz = (uintptr_t(nh->n_descsz) + 3u) & ~uintptr_t(3u);
            if (cur + name_sz + desc_sz > end) break;
            const char* name = reinterpret_cast<const char*>(cur);
            const auto* desc = reinterpret_cast<const uint8_t*>(cur + name_sz);
            if (nh->n_type == NT_GNU_BUILD_ID && nh->n_namesz == 4 && std::memcmp(name, "GNU", 4) == 0 &&
                nh->n_descsz > 0 && nh->n_descsz <= 32) {
                static const char kHex[] = "0123456789abcdef";
                size_t pos = 0;
                for (uint32_t j = 0; j < nh->n_descsz && pos + 2 < cap; ++j) {
                    out[pos++] = kHex[(desc[j] >> 4) & 0xf];
                    out[pos++] = kHex[desc[j] & 0xf];
                }
                out[pos] = '\0';
                return;
            }
            cur += name_sz + desc_sz;
        }
    }
}

int collect_module_cb(struct dl_phdr_info* info, size_t, void* data) {
    const bool only_main = (data != nullptr);
    uintptr_t lo = ~uintptr_t(0);
    uintptr_t hi = 0;
    uintptr_t min_vaddr = ~uintptr_t(0);
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD || ph.p_memsz == 0) continue;
        const uintptr_t seg_lo = info->dlpi_addr + ph.p_vaddr;
        const uintptr_t seg_hi = seg_lo + ph.p_memsz;
        if (seg_lo < lo) lo = seg_lo;
        if (seg_hi > hi) hi = seg_hi;
        if (ph.p_vaddr < min_vaddr) min_vaddr = ph.p_vaddr;
    }
    if (hi <= lo) return 0;

    if (only_main) {
        g_exe_base = info->dlpi_addr;
        g_exe_lo = lo;
        g_exe_hi = hi;
        g_exe_preferred_base = (min_vaddr == ~uintptr_t(0)) ? 0 : min_vaddr;
        extract_build_id(info, g_build_id, sizeof g_build_id);
        return 1;
    }
    if (g_nmods >= kMaxModules) return 1;
    Module& m = g_mods[g_nmods++];
    m.base = info->dlpi_addr;
    m.lo = lo;
    m.hi = hi;
    const char* nm = (info->dlpi_name && info->dlpi_name[0]) ? basename_of(info->dlpi_name) : g_exe_name;
    std::snprintf(m.name, sizeof m.name, "%s", nm);
    return 0;
}

const Module* module_of(uintptr_t a) {
    if (!a) return nullptr;
    for (size_t i = 0; i < g_nmods; ++i) {
        if (a >= g_mods[i].lo && a < g_mods[i].hi) return &g_mods[i];
    }
    return nullptr;
}

bool in_exe(uintptr_t a) { return a >= g_exe_lo && a < g_exe_hi; }

bool after_call(uintptr_t a) {
    if (a < 7 || !readable(a - 7, 7)) return false;
    const auto* b = reinterpret_cast<const uint8_t*>(a);
    auto ff2 = [](uint8_t op, uint8_t modrm) { return op == 0xff && ((modrm >> 3) & 7) == 2; };
    return b[-5] == 0xe8 || ff2(b[-2], b[-1]) || ff2(b[-3], b[-2]) || ff2(b[-6], b[-5]) || ff2(b[-7], b[-6]);
}

// ---------------------------------------------------------------- JSON static buffer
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

void put_addr(uintptr_t a) {
    putf("{\"addr\": \"0x%llx\"", static_cast<unsigned long long>(a));
    if (const Module* m = module_of(a)) {
        put(", \"module\": ");
        put_str(m->name);
        put_hex("offset", a - m->base);
    }
    put("}");
}

const char* signal_name(int sig) {
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGBUS: return "SIGBUS";
    case SIGFPE: return "SIGFPE";
    case SIGILL: return "SIGILL";
    case SIGABRT: return "SIGABRT";
    default: return "SIGNAL";
    }
}

// ---------------------------------------------------------------- stacks
constexpr size_t kMaxFrames = 48;
constexpr size_t kMaxScan = 64;

size_t collect_stack(uintptr_t rip, uintptr_t rsp, uintptr_t* out) {
    size_t n = 0;
    uintptr_t match_target = rip;
    if (!rip && readable(rsp, 8)) {
        out[n++] = 0;
        const uintptr_t ret = *reinterpret_cast<const uintptr_t*>(rsp);
        if (ret && n < kMaxFrames) {
            out[n++] = ret;
            match_target = ret;
        }
    } else if (rip) {
        out[n++] = rip;
    }

    static void* raw_bt[64];
    const int nbt = ::backtrace(raw_bt, 64);
    int start = -1;
    if (match_target) {
        for (int i = 0; i < nbt; ++i) {
            const uintptr_t a = reinterpret_cast<uintptr_t>(raw_bt[i]);
            if (a == match_target || a == match_target + 1) {
                start = i + 1;
                break;
            }
        }
    }
    if (start < 0) {
        // Fallback: skip signal-handler frames inside our exe plus the libc
        // signal trampoline (__restore_rt), without ever emitting handler
        // frames as part of the crash stack (e.g. when RIP == 0 stops unwinding).
        bool saw_exe = false;
        start = nbt;
        for (int i = 0; i < nbt; ++i) {
            const uintptr_t a = reinterpret_cast<uintptr_t>(raw_bt[i]);
            if (in_exe(a)) {
                saw_exe = true;
            } else if (saw_exe) {
                start = i + 1;
                break;
            }
        }
    }
    for (int i = start; i < nbt && n < kMaxFrames; ++i) {
        const uintptr_t a = reinterpret_cast<uintptr_t>(raw_bt[i]);
        if (!a) continue;
        if (n > 0 && out[n - 1] == a) continue;
        out[n++] = a;
    }
    return n;
}

size_t scan_stack(uintptr_t rsp, uintptr_t* out) {
    size_t n = 0;
    if (!rsp) return 0;
    const uintptr_t start = rsp & ~uintptr_t(7);
    const uintptr_t top = start + (16u << 10);
    for (uintptr_t p = start; p + 8 <= top && n < kMaxScan; p += 8) {
        if ((p & 0xfff) == 0 || p == start) {
            if (!readable(p, 8)) break;
        }
        const uintptr_t v = *reinterpret_cast<const uintptr_t*>(p);
        if (in_exe(v) && after_call(v)) out[n++] = v;
    }
    return n;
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

void build_signal_report(int sig, const siginfo_t* si, const ucontext_t* uc) {
    g_len = 0;
    g_json[0] = '\0';

    g_nmods = 0;
    ::dl_iterate_phdr(collect_module_cb, nullptr);
    snapshot_readable_maps();

    struct timespec now_rt {};
    ::clock_gettime(CLOCK_REALTIME, &now_rt);
    struct tm utc {};
    ::gmtime_r(&now_rt.tv_sec, &utc);

    putf("{\n  \"schema\": \"gowc-crash/1\",\n  \"time_utc\": \"%04d-%02d-%02dT%02d:%02d:%02d.%03ldZ\",\n",
         utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec,
         long(now_rt.tv_nsec / 1000000L));
    putf("  \"pid\": %lu, \"uptime_ms\": %llu,\n", static_cast<unsigned long>(::getpid()),
         static_cast<unsigned long long>(mono_ms() - g_start_ms));

    put("  \"game\": ");
    put_str(harness::enabled() ? harness::detail::game_name() : g_exe_name);
    put(",\n");

    put("  \"exe\": {\"name\": ");
    put_str(g_exe_name);
    if (g_exe_path[0]) {
        put(", \"path\": ");
        put_str(g_exe_path);
    }
    put_hex("base", g_exe_base);
    put_hex("size", g_exe_hi > g_exe_lo ? (g_exe_hi - g_exe_lo) : 0);
    put_hex("preferred_base", g_exe_preferred_base);
    if (g_build_id[0]) {
        put(", \"build_id\": ");
        put_str(g_build_id);
    }
    if (g_exe_file_size) put_hex("file_size", g_exe_file_size);
    if (g_exe_mtime) put_hex("mtime", g_exe_mtime);
    put(", \"format\": \"elf\"},\n");

    uintptr_t rip = 0, rsp = 0, rbp = 0;
    uint64_t err_reg = 0;
#if defined(__x86_64__)
    if (uc) {
        const auto& g = uc->uc_mcontext.gregs;
        rip = uintptr_t(g[REG_RIP]);
        rsp = uintptr_t(g[REG_RSP]);
        rbp = uintptr_t(g[REG_RBP]);
        err_reg = uint64_t(g[REG_ERR]);
    }
#endif
    const uintptr_t target = si ? reinterpret_cast<uintptr_t>(si->si_addr) : 0;

    put("  \"exception\": {");
    putf("\"code\": \"0x%08x\", \"name\": ", unsigned(sig));
    put_str(signal_name(sig));
    put_hex("address", rip);
    if (const Module* m = module_of(rip)) {
        put(", \"module\": ");
        put_str(m->name);
        put_hex("offset", rip - m->base);
    }
    putf(", \"flags\": %d, \"params\": [\"0x%x\", \"0x%llx\", \"0x%llx\"]", si ? si->si_code : 0,
         si ? unsigned(si->si_code) : 0u, static_cast<unsigned long long>(target),
         static_cast<unsigned long long>(err_reg));
    if (sig == SIGSEGV || sig == SIGBUS) {
        const char* access = (err_reg & 0x10u) ? "execute" : (err_reg & 0x2u) ? "write" : "read";
        putf(", \"access\": \"%s\"", access);
        put_hex("target", target);
        const char* where = target < 0x10000             ? "null pointer (+offset)"
                            : target >= 0x100000000ull   ? "above 4 GB (not a game address)"
                                                         : "below 4 GB (game arena or system)";
        put(", \"target_kind\": ");
        put_str(where);
        if (const Module* tm = module_of(target)) {
            put(", \"target_module\": ");
            put_str(tm->name);
            put_hex("target_offset", target - tm->base);
        }
    }
    put("},\n");

    const long tid = current_tid();
    putf("  \"thread\": {\"id\": %ld, \"main\": %s", tid, tid == g_main_tid ? "true" : "false");
    {
        char tname[32] = "";
        if (::pthread_getname_np(::pthread_self(), tname, sizeof tname) == 0 && tname[0]) {
            put(", \"name\": ");
            put_str(tname);
        }
    }
    put("},\n");

    put("  \"harness\": {");
    putf("\"enabled\": %s, \"tick\": %llu, \"frame\": %llu", harness::enabled() ? "true" : "false",
         static_cast<unsigned long long>(harness::tick_count()),
         static_cast<unsigned long long>(harness::detail::frame_count()));
    if (harness::enabled())
        putf(", \"port\": %d, \"paused\": %s, \"parked\": %s", harness::detail::listen_port(),
             harness::paused() ? "true" : "false", harness::detail::parked() ? "true" : "false");
    put("},\n");

    put("  \"registers\": {");
#if defined(__x86_64__)
    if (uc) {
        const auto& g = uc->uc_mcontext.gregs;
        struct R {
            const char* n;
            uint64_t v;
        } const regs[] = {
            {"rip", uint64_t(g[REG_RIP])}, {"rsp", uint64_t(g[REG_RSP])}, {"rbp", uint64_t(g[REG_RBP])},
            {"rax", uint64_t(g[REG_RAX])}, {"rbx", uint64_t(g[REG_RBX])}, {"rcx", uint64_t(g[REG_RCX])},
            {"rdx", uint64_t(g[REG_RDX])}, {"rsi", uint64_t(g[REG_RSI])}, {"rdi", uint64_t(g[REG_RDI])},
            {"r8", uint64_t(g[REG_R8])},   {"r9", uint64_t(g[REG_R9])},   {"r10", uint64_t(g[REG_R10])},
            {"r11", uint64_t(g[REG_R11])}, {"r12", uint64_t(g[REG_R12])}, {"r13", uint64_t(g[REG_R13])},
            {"r14", uint64_t(g[REG_R14])}, {"r15", uint64_t(g[REG_R15])}, {"eflags", uint64_t(g[REG_EFL])},
        };
        bool first = true;
        for (const R& r : regs) {
            put_hex(r.n, r.v, !first);
            first = false;
        }
    }
#endif
    put("},\n");
    (void)rbp;

    static uintptr_t frames[kMaxFrames];
    const size_t nf = collect_stack(rip, rsp, frames);
    put("  \"stack\": [");
    for (size_t i = 0; i < nf; ++i) {
        put(i ? ",\n    " : "\n    ");
        put_addr(frames[i]);
    }
    put(nf ? "\n  ],\n" : "],\n");

    static uintptr_t scanned[kMaxScan];
    const size_t ns = scan_stack(rsp, scanned);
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
        put_hex("size", g_mods[i].hi - g_mods[i].lo);
        put("}");
    }
    put("],\n");

    put_log_tail();
    put_commands();

    put("  \"minidump\": {\"file\": \"\", \"state\": \"unavailable (linux)\"}\n}\n");
}

char g_json_path[PATH_MAX + 32];
std::atomic<long> g_owner{0};
bool g_written = false;

bool open_path(bool use_cwd) {
    char dir[PATH_MAX] = "";
    if (use_cwd) {
        if (!::getcwd(dir, sizeof dir - 2)) return false;
        const size_t n = std::strlen(dir);
        if (n == 0 || n + 2 >= sizeof dir) return false;
        if (dir[n - 1] != '/') {
            dir[n] = '/';
            dir[n + 1] = '\0';
        }
    } else {
        if (!g_exe_dir[0]) return false;
        std::snprintf(dir, sizeof dir, "%s", g_exe_dir);
    }
    std::snprintf(g_json_path, sizeof g_json_path, "%sgowc_crash.json", dir);
    return true;
}

bool write_file_raw(const char* path, const char* data, size_t len) {
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    size_t done = 0;
    while (done < len) {
        const ssize_t n = ::write(fd, data + done, len - done);
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        done += size_t(n);
    }
    ::close(fd);
    return true;
}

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
        volatile int one = 1, zero = 0;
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
    g_env_harness = env_on("GOWC_HARNESS");
    if (!g_env_dump && !g_env_harness) return;   // off: nothing to prepare

    g_main_tid = current_tid();
    g_start_ms = mono_ms();

    const ssize_t n = ::readlink("/proc/self/exe", g_exe_path, sizeof(g_exe_path) - 1);
    if (n > 0) {
        g_exe_path[n] = '\0';
        const char* base = basename_of(g_exe_path);
        const size_t blen = std::strlen(base);
        const size_t copy_n = blen < sizeof(g_exe_name) - 1 ? blen : sizeof(g_exe_name) - 1;
        std::memcpy(g_exe_name, base, copy_n);
        g_exe_name[copy_n] = '\0';
        std::memcpy(g_exe_dir, g_exe_path, size_t(n) + 1);
        if (char* slash = std::strrchr(g_exe_dir, '/')) slash[1] = '\0';
        else g_exe_dir[0] = '\0';
        struct stat st {};
        if (::stat(g_exe_path, &st) == 0) {
            g_exe_file_size = uint64_t(st.st_size);
            g_exe_mtime = uint64_t(st.st_mtime);
        }
    }

    int main_only = 1;
    ::dl_iterate_phdr(collect_module_cb, &main_only);

    // Preload libgcc_s unwind tables ahead of time so backtrace() inside a signal handler never calls dlopen/malloc.
    void* dummy[1];
    (void)::backtrace(dummy, 1);
}

bool wanted() { return g_env_dump || g_env_harness || harness::enabled(); }

void on_log(const char* text) {
    if (!text || !wanted()) return;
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

bool write(_EXCEPTION_POINTERS*) { return false; }
void finish(_EXCEPTION_POINTERS*) {}

bool write_signal(int sig, void* siginfo, void* ucontext) {
    if (!active()) return false;
    const long self = current_tid();
    long expected = 0;
    if (!g_owner.compare_exchange_strong(expected, self)) {
        if (expected == self) return false;
        for (int i = 0; i < 300; ++i) ::usleep(100000);
        return false;
    }
    if (!open_path(false)) open_path(true);
    build_signal_report(sig, static_cast<const siginfo_t*>(siginfo), static_cast<const ucontext_t*>(ucontext));
    g_written = write_file_raw(g_json_path, g_json, g_len);
    if (!g_written && open_path(true)) g_written = write_file_raw(g_json_path, g_json, g_len);
    return true;
}

bool terminate_after() { return harness::enabled(); }

void finish_signal(int sig) {
    char buf[PATH_MAX + 96];
    const int n = g_written
                      ? std::snprintf(buf, sizeof buf, "[crash] report written to %s (minidump not written)\n", g_json_path)
                      : std::snprintf(buf, sizeof buf, "[crash] could not write %s\n", g_json_path);
    if (n > 0) {
        gowc::log("%s", buf);
        const ssize_t ignored = ::write(STDERR_FILENO, buf, size_t(n) < sizeof(buf) ? size_t(n) : sizeof(buf) - 1);
        (void)ignored;
    }
    if (terminate_after()) {
        harness::detail::remove_discovery_file();
        ::_exit(128 + (sig & 0x7f));
    }
}

void register_harness_commands() {
    harness::add_command("crash_test", harness::kGameThread, cmd_crash_test,
                         "crash the game thread on purpose to test crash reports (kind=read|write|div0|null_call)");
}

}  // namespace gowc::platform::crash_report
#endif
