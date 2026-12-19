// SuperMedo God of War Collection PC: how the process ended (diagnostics only, no game behaviour).
//
// Every way out of the process writes one "[exit]" line to gowc.log and stderr, with the thread and the
// call stack as module offsets (resolve them with
// `llvm-symbolizer --relative-address --obj=build_x/gow1.exe 0x<offset>`):
//   - exit() / return from main: an atexit handler registered first thing (so it runs last);
//   - a crash: the unhandled-exception filter (code, address, stack);
//   - fatal(), the window's WM_CLOSE and sys_process_exit print their own lines.
// With the agent harness on or GOWC_CRASHDUMP=1, a crash also writes gowc_crash.json + gowc_crash.dmp beside the exe
// first (platform/crash_report.cpp, PC harness).
// A run that ends with none of these lines was terminated from outside (TerminateProcess:
// `taskkill /F /IM gow1.exe` gives exit code 1, Stop-Process gives 255, Task Manager 1).
#include "platform/exit_trace.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <execinfo.h>
#include <initializer_list>
#include <pthread.h>
#include <ucontext.h>
#include <unistd.h>
#endif

#include <cstdio>
#include <cstdlib>

#include "gowc/arena.h"
#include "platform/crash_report.h"

namespace gowc::platform::exit_trace {
namespace {

void line(const char* text) {
    gowc::log("%s", text);
    std::fputs(text, stderr);
    std::fflush(stderr);
}

#ifdef _WIN32
// "  #n module+0xoffset" for each frame (skip = frames of this file to leave out)
void print_stack(ULONG skip) {
    void* frames[32];
    const USHORT n = RtlCaptureStackBackTrace(skip, 32, frames, nullptr);
    char buf[160];
    for (USHORT i = 0; i < n; ++i) {
        HMODULE mod = nullptr;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(frames[i]), &mod) &&
            GetModuleFileNameA(mod, name, sizeof name)) {
            const char* base = name;
            for (const char* p = name; *p; ++p)
                if (*p == '\\' || *p == '/') base = p + 1;
            std::snprintf(buf, sizeof buf, "  #%u %s+0x%llx\n", unsigned(i), base,
                          static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(frames[i]) -
                                                          reinterpret_cast<uintptr_t>(mod)));
        } else {
            std::snprintf(buf, sizeof buf, "  #%u %p\n", unsigned(i), frames[i]);
        }
        line(buf);
    }
}

// one "  @n module+0xoffset" line for an address
void print_addr(unsigned i, DWORD64 a) {
    char buf[160];
    HMODULE mod = nullptr;
    char name[MAX_PATH] = "?";
    if (a && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCSTR>(a), &mod) &&
        GetModuleFileNameA(mod, name, sizeof name)) {
        const char* base = name;
        for (const char* p = name; *p; ++p)
            if (*p == '\\' || *p == '/') base = p + 1;
        std::snprintf(buf, sizeof buf, "  @%u %s+0x%llx\n", i, base,
                      static_cast<unsigned long long>(a - reinterpret_cast<DWORD64>(mod)));
    } else {
        std::snprintf(buf, sizeof buf, "  @%u %016llx\n", i, static_cast<unsigned long long>(a));
    }
    line(buf);
}

// the faulting thread's own stack, unwound from the exception context (RtlVirtualUnwind). A call to address 0 (or
// to any address with no unwind data) is stepped over by taking the return address from [rsp].
void print_context_stack(CONTEXT c) {
    line("[exit] crash stack (from the context):\n");
    if (!c.Rip && !IsBadReadPtr(reinterpret_cast<void*>(c.Rsp), 8)) {   // a call to address 0: its return address
        c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
        c.Rsp += 8;
    }
    for (unsigned i = 0; i < 32 && c.Rip; ++i) {
        print_addr(i, c.Rip);
        DWORD64 base = 0;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
        if (!f) {   // a leaf, or a jump into nothing: the return address is on top of the stack
            if (IsBadReadPtr(reinterpret_cast<void*>(c.Rsp), 8)) break;
            c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
            c.Rsp += 8;
            continue;
        }
        void* handler_data = nullptr;
        DWORD64 frame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &handler_data, &frame, nullptr);
    }
}

void on_exit() {
    char buf[128];
    std::snprintf(buf, sizeof buf, "[exit] exit() on thread %lu\n", GetCurrentThreadId());
    line(buf);
    print_stack(1);
}

LONG WINAPI on_unhandled(EXCEPTION_POINTERS* ep) {
    const bool reported = crash_report::write(ep);   // PC harness: only with GOWC_HARNESS / GOWC_CRASHDUMP
    const EXCEPTION_RECORD* r = ep->ExceptionRecord;
    char buf[200];
    HMODULE mod = nullptr;
    uintptr_t off = 0;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCSTR>(r->ExceptionAddress), &mod))
        off = reinterpret_cast<uintptr_t>(r->ExceptionAddress) - reinterpret_cast<uintptr_t>(mod);
    std::snprintf(buf, sizeof buf, "[exit] crash: exception 0x%08lx at %p (module offset 0x%llx) thread %lu, info %llx %llx\n",
                  r->ExceptionCode, r->ExceptionAddress, static_cast<unsigned long long>(off), GetCurrentThreadId(),
                  r->NumberParameters > 0 ? static_cast<unsigned long long>(r->ExceptionInformation[0]) : 0ull,
                  r->NumberParameters > 1 ? static_cast<unsigned long long>(r->ExceptionInformation[1]) : 0ull);
    line(buf);
    print_stack(0);
    print_context_stack(*ep->ContextRecord);
    if (reported) crash_report::finish(ep);   // PC harness: "[crash] report written to ..."
    return EXCEPTION_CONTINUE_SEARCH;
}
#else
void print_stack(int skip) {
    void* frames[32];
    const int n = ::backtrace(frames, 32);
    char** syms = ::backtrace_symbols(frames, n);
    char buf[512];
    for (int i = skip; i < n; ++i) {
        int written;
        if (syms && syms[i]) written = std::snprintf(buf, sizeof buf, "  #%d %s\n", i - skip, syms[i]);
        else written = std::snprintf(buf, sizeof buf, "  #%d %p\n", i - skip, frames[i]);
        if (written >= int(sizeof buf)) {
            buf[sizeof buf - 2] = '\n';
            buf[sizeof buf - 1] = '\0';
        }
        line(buf);
    }
    std::free(syms);
}

void on_exit() {
    char buf[128];
    std::snprintf(buf, sizeof buf, "[exit] exit() on thread %llu\n", (unsigned long long)::pthread_self());
    line(buf);
    print_stack(1);
}

void on_signal(int sig, siginfo_t* si, void* uctx) {
    const bool reported = crash_report::write_signal(sig, si, uctx);   // PC harness: only with GOWC_HARNESS / GOWC_CRASHDUMP
    void* rip = nullptr;
#if defined(__x86_64__)
    if (uctx) rip = reinterpret_cast<void*>(static_cast<ucontext_t*>(uctx)->uc_mcontext.gregs[REG_RIP]);
#endif
    char buf[200];
    std::snprintf(buf, sizeof buf, "[exit] crash: signal %d at %p (addr %p) thread %llu\n", sig,
                  rip, si ? si->si_addr : nullptr, (unsigned long long)::pthread_self());
    line(buf);
    print_stack(1);
    if (reported) crash_report::finish_signal(sig);   // PC harness: "[crash] report written to ..."
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}
#endif

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    crash_report::install();   // PC harness: notes GOWC_CRASHDUMP / GOWC_HARNESS (nothing else when both are off)
    char buf[64];
#ifdef _WIN32
    std::snprintf(buf, sizeof buf, "[proc] pid %lu\n", GetCurrentProcessId());
    gowc::log("%s", buf);
    std::atexit(on_exit);
    SetUnhandledExceptionFilter(on_unhandled);
#else
    std::snprintf(buf, sizeof buf, "[proc] pid %d\n", int(::getpid()));
    gowc::log("%s", buf);
    std::atexit(on_exit);
    struct sigaction sa {};
    sa.sa_sigaction = on_signal;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    for (int s : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) ::sigaction(s, &sa, nullptr);
#endif
}

void note(const char* what) {
    char buf[200];
#ifdef _WIN32
    std::snprintf(buf, sizeof buf, "[exit] %s (thread %lu)\n", what, GetCurrentThreadId());
#else
    std::snprintf(buf, sizeof buf, "[exit] %s (thread %llu)\n", what, (unsigned long long)::pthread_self());
#endif
    line(buf);
    print_stack(1);
}

}  // namespace gowc::platform::exit_trace
