// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): a crash report an agent can act on without a
// debugger (see crash_report.cpp). Active only with the agent harness on (GOWC_HARNESS) or GOWC_CRASHDUMP=1; with
// both off every function here returns at once and nothing is written.
#pragma once

struct _EXCEPTION_POINTERS;

namespace gowc::platform::crash_report {

// exit_trace::install calls it first thing (on the main thread): notes the environment, the main thread and the
// exe's image, and loads dbghelp.dll ahead of time when a report may be wanted
void install();

// true when log lines should be kept for a report (GOWC_CRASHDUMP or GOWC_HARNESS set, or the harness running)
bool wanted();

// (any thread; gowc::log, for every line logged while wanted()) kept in a small fixed ring for the report's log tail
void on_log(const char* text);

// (the unhandled-exception filter) writes gowc_crash.json and gowc_crash.dmp beside the exe when active; returns
// false when not active (nothing was done). A second crash while one is being written waits for it.
bool write(_EXCEPTION_POINTERS* ep);

// (the filter, after its "[exit]" trace, when write() returned true) logs "[crash] report written to <path>"; with
// the harness on it then ends the process with the exception code, so no system crash dialog or debugger leaves the
// instance hanging
void finish(_EXCEPTION_POINTERS* ep);
#ifndef _WIN32
// Linux signal-handler counterparts (exit_trace.cpp on_signal): write gowc_crash.json from siginfo_t + ucontext_t
// using only static buffers and POSIX syscalls (no heap allocation).
bool write_signal(int sig, void* siginfo, void* ucontext);
void finish_signal(int sig);
#endif
bool terminate_after();

// the harness command "crash_test" (harness/commands.cpp registers it with the core commands)
void register_harness_commands();

}  // namespace gowc::platform::crash_report
