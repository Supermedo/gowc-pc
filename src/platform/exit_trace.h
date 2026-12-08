// SuperMedo God of War Collection PC: logs how the process ended (exit, crash, window close); see exit_trace.cpp.
#pragma once

namespace gowc::platform::exit_trace {

// atexit hook + unhandled-exception filter; arena::init calls it first thing
void install();

// one "[exit] <what>" line (gowc.log and stderr) with the caller's stack, before a direct process exit
void note(const char* what);

}  // namespace gowc::platform::exit_trace
