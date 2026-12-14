// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): the last commands the harness received,
// for the crash report (platform/crash_report.cpp).
//
// A fixed ring of plain records (no heap, no destructor) behind a spin lock: the server records each request as it
// arrives and marks it done when the reply is ready, and the crash handler copies the ring out without ever
// blocking on that lock (it takes it when it can, else reads it as it is: a torn record is better than a hang).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace gowc::harness {

struct CommandRecord {
    enum State : uint8_t { kRunning, kDone, kFailed };
    uint64_t seq;        // 1, 2, ... in arrival order
    uint64_t tick;       // tick_count() when it arrived
    uint64_t frame;      // the frame shown when it arrived
    uint32_t count;      // >1: this many identical requests in a row (a polling loop), folded into one record
    State state;         // kRunning: no reply yet (a command that crashed the game is still running)
    char cmd[32];        // "crash_test"
    char request[200];   // the request line as sent (cut at 199 bytes)
};

constexpr size_t kCommandHistoryCap = 32;

// (the server; any thread) a request arrived; returns its seq for command_finished
uint64_t command_received(std::string_view cmd, std::string_view request_line);
void command_finished(uint64_t seq, bool ok);

// (any thread, crash handler included) the last `max` records, oldest first; returns how many were written.
// Never blocks for long and never allocates.
size_t command_history(CommandRecord* out, size_t max);

}  // namespace gowc::harness
