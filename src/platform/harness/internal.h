// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): internal interfaces shared
// between the agent harness core (harness.cpp), TCP server (server.cpp), and core commands (commands.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "platform/harness/harness.h"
#include "platform/harness/json.h"

namespace gowc::harness::detail {

// ---------------------------------------------------------------- command registry
struct CommandEntry {
    const char* name;
    Where where;
    Command fn;
    const char* help;
};

bool find_command(std::string_view name, CommandEntry& out);
std::vector<CommandEntry> list_commands();
void register_core_commands();
void register_input_inject_commands();
void register_frame_stats_commands();

// PC harness: frame_stats.cpp hooks called from harness.cpp when enabled()
void frame_stats_on_game_tick_enter();
void frame_stats_on_game_tick_exit();
void frame_stats_on_flip(uint64_t flip_count);

// ---------------------------------------------------------------- variable registry
struct VarInfo {
    const char* name;
    int value;
    const char* env;
    const char* help;
};

Var* find_var(std::string_view name);
std::vector<VarInfo> list_vars();

// ---------------------------------------------------------------- runtime info & paths
const char* game_name();
int listen_port();
std::string exe_path_utf8();
std::string exe_dir_utf8();
std::string cwd_utf8();
std::string full_path_utf8(const std::string& path);
std::FILE* open_file_utf8(const std::string& path, const char* mode);
int64_t uptime_ms();
void remove_discovery_file();

// ---------------------------------------------------------------- counters & state
uint64_t frame_count();
bool parked();
bool can_shoot();
int64_t recent_fps();

// ---------------------------------------------------------------- pause / step / wait / shot / game queue
struct PauseResult {
    bool paused;
    bool parked;
    uint64_t tick;
    uint64_t frame;
};
PauseResult request_pause(int64_t timeout_ms);
PauseResult request_resume();

struct StepResult {
    uint64_t tick;
    uint64_t frame;
    bool parked;
};
StepResult request_step(int64_t ticks, int64_t timeout_ms);

enum class WaitKind { Ticks, Frames, UntilTick, UntilFrame };
struct WaitResult {
    uint64_t tick;
    uint64_t frame;
    bool timed_out;
    std::string error;
};
WaitResult request_wait(WaitKind kind, int64_t amount, int64_t timeout_ms);

struct ShotResult {
    bool ok;
    std::string path;
    uint32_t width;
    uint32_t height;
    uint64_t frame;
    std::string error;
};
ShotResult request_screenshot(const std::string& requested_path, int64_t timeout_ms);

void run_on_game_thread(Command fn, const JsonValue& request, Reply::Impl& reply_out, int64_t timeout_ms);

// ---------------------------------------------------------------- pad & input mode
void queue_pad_script(const std::string& script, bool append);
void set_script_only(bool on);

// ---------------------------------------------------------------- log ring
struct LogEntry {
    uint64_t seq;
    std::string text;
};
struct LogSlice {
    std::vector<LogEntry> lines;
    uint64_t next;
};
LogSlice read_log_tail(bool has_since, uint64_t since, size_t max_lines);

// ---------------------------------------------------------------- quit handoff (commands -> server)
void schedule_quit(int code);
bool consume_pending_quit(int& code);

// ---------------------------------------------------------------- TCP server
bool server_bind(int port, int& bound_port);
void server_launch();

}  // namespace gowc::harness::detail
