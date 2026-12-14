// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): agent harness core runtime,
// command/variable registries, pause/step/wait/screenshot coordination, pad queue, and log ring.
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <filesystem>
#include <limits.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <vector>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/harness/internal.h"

namespace gowc::harness {
namespace {

using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------- static-init-safe spinlock
// Used for the command and Var registries because both can be touched during static initialization before
// any std::mutex has been constructed. std::atomic_flag default-initializes statically in C++20.
struct SpinLock {
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    void lock() {
        while (flag.test_and_set(std::memory_order_acquire)) {
            // brief spin; registry operations are tiny linked-list walks
        }
    }
    void unlock() { flag.clear(std::memory_order_release); }
};

struct SpinGuard {
    SpinLock& l;
    explicit SpinGuard(SpinLock& lk) : l(lk) { l.lock(); }
    ~SpinGuard() { l.unlock(); }
};

// ---------------------------------------------------------------- command registry (constant-initialized)
struct CommandNode {
    const char* name;
    Where where;
    Command fn;
    const char* help;
    CommandNode* next;
};

constinit SpinLock g_cmd_lock{};
constinit CommandNode* g_cmd_head = nullptr;

// ---------------------------------------------------------------- variable registry (constant-initialized)
constinit SpinLock g_var_lock{};
constinit Var* g_var_head = nullptr;

// Parse an env var for Var's initial value: its integer when it parses as one, 1 when non-empty non-numeric,
// else def.
int parse_var_env(const char* env, int def) {
    if (!env || !*env) return def;
    const char* val = std::getenv(env);
    if (!val || !*val) return def;
    while (*val == ' ' || *val == '\t') ++val;
    if (!*val) return def;
    char* end = nullptr;
    const long parsed = std::strtol(val, &end, 10);
    if (end && end != val) {
        while (*end == ' ' || *end == '\t') ++end;
        if (*end == '\0') return int(parsed);
    }
    return 1;
}

bool env_flag(const char* name) {
    const char* v = std::getenv(name);
    return v && *v && std::strcmp(v, "0") != 0;
}

bool env_script_only_flag() {
    const char* e = std::getenv("GOWC_SCRIPT_ONLY");
    return e && *e && *e != '0';
}

constexpr int64_t kMaxTimeoutMs = 24LL * 60 * 60 * 1000;  // 24 hours

Clock::time_point make_deadline(int64_t timeout_ms) {
    if (timeout_ms < 0) timeout_ms = 0;
    if (timeout_ms > kMaxTimeoutMs) timeout_ms = kMaxTimeoutMs;
    return Clock::now() + std::chrono::milliseconds(timeout_ms);
}

#ifdef _WIN32
// ---------------------------------------------------------------- UTF-8 / UTF-16 helpers
std::string wide_to_utf8(const wchar_t* ws, int len = -1) {
    if (!ws || len == 0) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, ws, len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(size_t(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, len, out.data(), needed, nullptr, nullptr);
    if (len < 0 && !out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(size_t(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), needed);
    return out;
}

std::wstring get_exe_path_wide() {
    std::wstring buf(512, L'\0');
    while (true) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
        if (n == 0) return {};
        if (n < buf.size() - 1) {
            buf.resize(n);
            return buf;
        }
        if (buf.size() >= 32768) {
            buf.resize(n);
            return buf;
        }
        buf.resize(buf.size() * 2);
    }
}

std::wstring get_exe_dir_wide() {
    const std::wstring exe = get_exe_path_wide();
    const size_t slash = exe.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : exe.substr(0, slash + 1);
}
#else
std::string get_exe_path_posix() {
    char buf[PATH_MAX];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        return std::string(buf);
    }
    return {};
}

std::string get_exe_dir_posix() {
    const std::string exe = get_exe_path_posix();
    const size_t slash = exe.find_last_of('/');
    return slash == std::string::npos ? std::string() : exe.substr(0, slash + 1);
}
#endif

// ---------------------------------------------------------------- core variables
// Defined here so fixed_step() and mute_now() use pure atomics and both appear in var_list.
// fixed_step must preserve the port's exact historical GOWC_FIXED_STEP predicate (first char == '1')
// while keeping env "GOWC_FIXED_STEP" visible in var_list.
Var g_fixed_step("fixed_step", "GOWC_FIXED_STEP",
                 "every game frame steps 1/60 s whatever its real length", 0);
struct FixedStepInit {
    FixedStepInit() {
        const char* e = std::getenv("GOWC_FIXED_STEP");
        g_fixed_step.set((e && e[0] == '1') ? 1 : 0);
    }
} g_fixed_step_init;
Var g_fps_limit("fps_limit", "GOWC_FPS_LIMIT",
                "frames shown a second at most (0: the port's own pacing; the runner sets 30)", 0);
Var g_mute_paused("mute_paused", nullptr,
                  "mute audio while the game is paused by the harness", 1);

static_assert(std::is_trivially_destructible_v<SpinLock>);
static_assert(std::is_trivially_destructible_v<Var>);
static_assert(std::is_trivially_destructible_v<FixedStepInit>);

// ---------------------------------------------------------------- trivially-destructible fast-path atomics
// Hooks check these without touching heap state when the harness is off; none have atexit destructors.
std::atomic<bool> g_start_called{false};
std::atomic<bool> g_enabled{false};
std::atomic<bool> g_can_shoot{false};
std::atomic<bool> g_script_only{env_script_only_flag()};
std::atomic<uint64_t> g_tick_atomic{0};
std::atomic<uint64_t> g_frame_atomic{0};
std::atomic<bool> g_paused_atomic{false};
std::atomic<bool> g_parked_atomic{false};
std::atomic<bool> g_shot_pending_atomic{false};
std::atomic<bool> g_pad_pending_atomic{false};

// ---------------------------------------------------------------- cross-thread runtime state (immortal heap object)
// Kept in a single heap-allocated struct that is never destroyed at exit so detached server threads and
// engine threads (e.g. gowc::log -> on_log from RSX/audio threads) cannot use-after-destroy during atexit.
struct GameTask {
    Command fn = nullptr;
    JsonValue request;
    Reply::Impl reply;
    std::mutex mx;
    std::condition_variable cv;
    bool done = false;
};

enum class ShotState { Idle, Armed, InProgress, Done };

constexpr size_t kFlipRingCap = 2048;
constexpr size_t kLogRingCap = 2000;

struct RuntimeState {
    // Process / discovery state
    int game_id = -1;
    int listen_port = 0;
    Clock::time_point start_time{};
    std::mutex discovery_mx;
#ifdef _WIN32
    std::wstring discovery_path;
#else
    std::string discovery_path;
#endif

    // Game tick / pause / step / wait / shot coordination
    std::mutex sync_mx;
    std::condition_variable game_cv;
    std::condition_variable waiter_cv;
    std::mutex step_cmd_mx;
    std::mutex shot_cmd_mx;

    uint64_t tick = 0;
    uint64_t frame = 0;
    uint64_t park_gen = 0;
    uint64_t step_cancel_gen = 0;
    bool pause_requested = false;
    bool parked = false;
    uint64_t step_budget = 0;
    int tick_waiters = 0;
    int frame_waiters = 0;
    std::deque<std::shared_ptr<GameTask>> game_queue;

    // Flip timestamps ring for recent_fps() (protected by sync_mx)
    Clock::time_point flip_times[kFlipRingCap]{};
    size_t flip_head = 0;
    size_t flip_count = 0;

    // Screenshot coordination (protected by sync_mx)
    ShotState shot_state = ShotState::Idle;
    uint64_t shot_gen = 0;
    uint64_t shot_active_gen = 0;
    bool shot_unpark = false;
    bool shot_use_default_name = false;
    std::string shot_path;
    bool shot_ok = false;
    uint32_t shot_w = 0;
    uint32_t shot_h = 0;
    uint64_t shot_frame = 0;

    // Pad queue
    std::mutex pad_mx;
    bool pad_has_pending = false;
    std::string pad_text;
    bool pad_append = false;

    // Log ring
    std::mutex log_mx;
    detail::LogEntry log_ring[kLogRingCap];
    size_t log_head = 0;
    size_t log_size = 0;
    uint64_t log_next_seq = 1;
};

RuntimeState& state() {
    static RuntimeState* const s = new RuntimeState();
    return *s;
}

void write_discovery_file(int port, const char* game) {
#ifdef _WIN32
    const std::wstring dir = get_exe_dir_wide();
    const std::wstring path = dir + L"gowc_harness.json";
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) {
        gowc::log("[harness] could not write gowc_harness.json\n");
        return;
    }
    std::fprintf(f, "{\"port\":%d,\"pid\":%lu,\"game\":\"%s\",\"protocol\":%d}\n",
                 port, static_cast<unsigned long>(GetCurrentProcessId()), game, kProtocol);
    std::fclose(f);
#else
    const std::string path = get_exe_dir_posix() + "gowc_harness.json";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        gowc::log("[harness] could not write gowc_harness.json\n");
        return;
    }
    std::fprintf(f, "{\"port\":%d,\"pid\":%lu,\"game\":\"%s\",\"protocol\":%d}\n",
                 port, static_cast<unsigned long>(::getpid()), game, kProtocol);
    std::fclose(f);
#endif
    RuntimeState& s = state();
    std::lock_guard lk(s.discovery_mx);
    s.discovery_path = path;
}

void execute_game_task(const std::shared_ptr<GameTask>& task) {
    Args::Impl a_impl{&task->request};
    Args args(&a_impl);
    Reply reply(&task->reply);
    try {
        task->fn(args, reply);
    } catch (const std::exception& e) {
        reply.fail(e.what());
    } catch (...) {
        reply.fail("internal error");
    }
    {
        std::lock_guard tlk(task->mx);
        task->done = true;
    }
    task->cv.notify_one();
}

// Drain queued kGameThread commands; caller holds state().sync_mx and it is returned locked.
void drain_game_queue_locked(RuntimeState& s, std::unique_lock<std::mutex>& lk) {
    while (!s.game_queue.empty()) {
        auto task = std::move(s.game_queue.front());
        s.game_queue.pop_front();
        lk.unlock();
        execute_game_task(task);
        lk.lock();
    }
}

void push_log_line_locked(RuntimeState& s, std::string line) {
    const size_t idx = (s.log_head + s.log_size) % kLogRingCap;
    if (s.log_size == kLogRingCap) {
        s.log_head = (s.log_head + 1) % kLogRingCap;
    } else {
        ++s.log_size;
    }
    s.log_ring[idx] = detail::LogEntry{s.log_next_seq++, std::move(line)};
}

// ---------------------------------------------------------------- per-thread quit flag
thread_local bool t_quit_pending = false;
thread_local int t_quit_code = 0;

}  // namespace

// ---------------------------------------------------------------- Var
Var::Var(const char* name, const char* env, const char* help, int def)
    : name_(name), env_(env), help_(help), value_(parse_var_env(env, def)), next_(nullptr) {
    SpinGuard lk(g_var_lock);
    // Append so var_list stays in registration order; avoid linking twice if constructed unexpectedly.
    Var** cur = &g_var_head;
    while (*cur) {
        if (*cur == this) return;
        cur = &((*cur)->next_);
    }
    *cur = this;
}

bool fixed_step() { return g_fixed_step.get() != 0; }
int fps_limit() {
    const int v = g_fps_limit.get();
    return v > 0 ? v : 0;
}
std::atomic<bool (*)()> g_loading_probe{nullptr};
void set_loading_probe(bool (*probe)()) { g_loading_probe.store(probe, std::memory_order_release); }
bool loading_now() {
    bool (*probe)() = g_loading_probe.load(std::memory_order_acquire);
    return probe && probe();
}
int fixed_step_frames() {
    const int limit = fps_limit();
    if (limit <= 0 || limit >= 60) return 1;
    const int frames = (60 + limit / 2) / limit;   // 30 -> 2, 20 -> 3, 15 -> 4
    return frames < 1 ? 1 : frames > 4 ? 4 : frames;   // the games' own adaptive step clamps to 1..4 frames
}

// ---------------------------------------------------------------- add_command
void add_command(const char* name, Where where, Command fn, const char* help) {
    if (!name || !*name || !fn) return;
    const char* h = help ? help : "";
    SpinGuard lk(g_cmd_lock);
    CommandNode** cur = &g_cmd_head;
    while (*cur) {
        if (std::strcmp((*cur)->name, name) == 0) {
            (*cur)->where = where;
            (*cur)->fn = fn;
            (*cur)->help = h;
            return;
        }
        cur = &((*cur)->next);
    }
    *cur = new CommandNode{name, where, fn, h, nullptr};
}

// ---------------------------------------------------------------- start / enabled
void start(int game) {
    bool expected = false;
    if (!g_start_called.compare_exchange_strong(expected, true)) return;

    const char* env = std::getenv("GOWC_HARNESS");
    if (!env || !*env || std::strcmp(env, "0") == 0) return;

    int port = 0;
    if (std::strcmp(env, "1") == 0) {
        port = kDefaultPort;
    } else {
        char* end = nullptr;
        const long parsed = std::strtol(env, &end, 10);
        if (!end || end == env || *end != '\0' || parsed <= 0 || parsed > 65535) {
            gowc::log("[harness] invalid GOWC_HARNESS value '%s', staying disabled\n", env);
            return;
        }
        port = int(parsed);
    }

    RuntimeState& s = state();
    s.game_id = game;

    detail::register_core_commands();

    const bool start_paused = env_flag("GOWC_HARNESS_PAUSED");
    if (start_paused) {
        std::lock_guard lk(s.sync_mx);
        s.pause_requested = true;
        g_paused_atomic.store(true, std::memory_order_release);
    }

    s.start_time = Clock::now();

    int bound_port = 0;
    if (!detail::server_bind(port, bound_port)) {
        // Bind/listen failed: clear any pending pause so the game runs normally.
        if (start_paused) {
            std::lock_guard lk(s.sync_mx);
            s.pause_requested = false;
            g_paused_atomic.store(false, std::memory_order_release);
        }
        return;
    }

    s.listen_port = bound_port;
    g_enabled.store(true, std::memory_order_release);
    std::atexit([]() {
        g_enabled.store(false, std::memory_order_release);
        detail::remove_discovery_file();
    });
    detail::server_launch();
    write_discovery_file(bound_port, detail::game_name());
    gowc::log("[harness] listening on 127.0.0.1:%d\n", bound_port);
}

bool enabled() { return g_enabled.load(std::memory_order_relaxed); }

// ---------------------------------------------------------------- hooks
void game_tick() {
    if (!g_enabled.load(std::memory_order_relaxed)) return;

    RuntimeState& s = state();
    std::unique_lock lk(s.sync_mx);
    ++s.tick;
    g_tick_atomic.store(s.tick, std::memory_order_release);
    if (s.tick_waiters > 0) s.waiter_cv.notify_all();

    drain_game_queue_locked(s, lk);

    if (s.pause_requested && s.step_budget == 0 && !s.shot_unpark) {
        s.parked = true;
        g_parked_atomic.store(true, std::memory_order_release);
        ++s.park_gen;
        s.waiter_cv.notify_all();

        while (s.pause_requested && s.step_budget == 0 && !s.shot_unpark) {
            if (!s.game_queue.empty()) {
                drain_game_queue_locked(s, lk);
                continue;
            }
            s.game_cv.wait(lk);
        }

        // Run any last commands that arrived alongside resume/step before leaving the tick.
        drain_game_queue_locked(s, lk);
        s.parked = false;
        g_parked_atomic.store(false, std::memory_order_release);
    }

    if (s.pause_requested && !s.shot_unpark && s.step_budget > 0) {
        --s.step_budget;
    }
}

uint64_t tick_count() { return g_tick_atomic.load(std::memory_order_relaxed); }

bool paused() {
    return g_enabled.load(std::memory_order_relaxed) && g_paused_atomic.load(std::memory_order_relaxed);
}

bool mute_now() {
    return g_enabled.load(std::memory_order_relaxed) &&
           g_parked_atomic.load(std::memory_order_relaxed) &&
           g_mute_paused.get() != 0;
}

void on_flip(uint64_t flip_count) {
    if (!g_enabled.load(std::memory_order_relaxed)) return;

    const auto now = Clock::now();
    RuntimeState& s = state();
    std::lock_guard lk(s.sync_mx);
    s.frame = flip_count;
    g_frame_atomic.store(flip_count, std::memory_order_release);

    const size_t idx = (s.flip_head + s.flip_count) % kFlipRingCap;
    if (s.flip_count == kFlipRingCap) {
        s.flip_head = (s.flip_head + 1) % kFlipRingCap;
    } else {
        ++s.flip_count;
    }
    s.flip_times[idx] = now;

    if (s.frame_waiters > 0) s.waiter_cv.notify_all();
}

bool shot_wanted(std::string& path) {
    if (!g_enabled.load(std::memory_order_relaxed)) return false;
    if (!g_shot_pending_atomic.load(std::memory_order_acquire)) return false;

    RuntimeState& s = state();
    std::lock_guard lk(s.sync_mx);
    if (s.shot_state != ShotState::Armed) return false;
    const uint64_t capture_frame = s.frame + 1;
    if (s.shot_use_default_name) {
        s.shot_path += "harness_shot_" + std::to_string(capture_frame) + ".bmp";
        s.shot_use_default_name = false;
    }
    path = s.shot_path;
    s.shot_frame = capture_frame;
    s.shot_state = ShotState::InProgress;
    s.shot_active_gen = s.shot_gen;
    g_shot_pending_atomic.store(false, std::memory_order_release);
    return true;
}

void shot_done(bool ok, uint32_t width, uint32_t height) {
    if (!g_enabled.load(std::memory_order_relaxed)) return;

    RuntimeState& s = state();
    std::lock_guard lk(s.sync_mx);
    if (s.shot_state != ShotState::InProgress || s.shot_active_gen != s.shot_gen) return;
    s.shot_ok = ok;
    s.shot_w = width;
    s.shot_h = height;
    s.shot_frame = s.frame + 1;
    s.shot_state = ShotState::Done;
    s.shot_unpark = false;
    s.waiter_cv.notify_all();
}

void set_can_shoot(bool yes) { g_can_shoot.store(yes, std::memory_order_release); }

bool take_pad_script(std::string& text, bool& append) {
    if (!g_enabled.load(std::memory_order_relaxed)) return false;
    if (!g_pad_pending_atomic.load(std::memory_order_acquire)) return false;

    RuntimeState& s = state();
    std::lock_guard lk(s.pad_mx);
    if (!s.pad_has_pending) return false;
    text = std::move(s.pad_text);
    append = s.pad_append;
    s.pad_text.clear();
    s.pad_append = false;
    s.pad_has_pending = false;
    g_pad_pending_atomic.store(false, std::memory_order_release);
    return true;
}

bool script_only() { return g_script_only.load(std::memory_order_relaxed); }

void on_log(const char* text) {
    if (!text || !g_enabled.load(std::memory_order_relaxed)) return;

    RuntimeState& s = state();
    std::lock_guard lk(s.log_mx);
    const char* p = text;
    while (*p) {
        const char* nl = std::strchr(p, '\n');
        const size_t len = nl ? size_t(nl - p) : std::strlen(p);
        size_t clean_len = len;
        if (clean_len > 0 && p[clean_len - 1] == '\r') --clean_len;
        push_log_line_locked(s, std::string(p, clean_len));
        if (!nl) break;
        p = nl + 1;
    }
}

// ---------------------------------------------------------------- detail helpers
namespace detail {

bool find_command(std::string_view name, CommandEntry& out) {
    SpinGuard lk(g_cmd_lock);
    for (CommandNode* n = g_cmd_head; n; n = n->next) {
        if (name == n->name) {
            out = CommandEntry{n->name, n->where, n->fn, n->help};
            return true;
        }
    }
    return false;
}

std::vector<CommandEntry> list_commands() {
    std::vector<CommandEntry> out;
    SpinGuard lk(g_cmd_lock);
    for (CommandNode* n = g_cmd_head; n; n = n->next) {
        out.push_back(CommandEntry{n->name, n->where, n->fn, n->help});
    }
    return out;
}

Var* find_var(std::string_view name) {
    SpinGuard lk(g_var_lock);
    for (Var* v = g_var_head; v; v = v->next()) {
        if (v->name() && name == v->name()) return v;
    }
    return nullptr;
}

std::vector<VarInfo> list_vars() {
    std::vector<VarInfo> out;
    SpinGuard lk(g_var_lock);
    for (Var* v = g_var_head; v; v = v->next()) {
        out.push_back(VarInfo{v->name(), v->get(), v->env(), v->help()});
    }
    return out;
}

const char* game_name() {
    switch (state().game_id) {
    case 0: return "gamesel";
    case 1: return "gow1";
    case 2: return "gow2";
    default: return "unknown";
    }
}

int listen_port() { return state().listen_port; }

#ifdef _WIN32
std::string exe_path_utf8() { return wide_to_utf8(get_exe_path_wide().c_str()); }

std::string exe_dir_utf8() { return wide_to_utf8(get_exe_dir_wide().c_str()); }

std::string cwd_utf8() {
    const DWORD needed = GetCurrentDirectoryW(0, nullptr);
    if (needed == 0) return {};
    std::wstring buf(needed, L'\0');
    const DWORD got = GetCurrentDirectoryW(needed, buf.data());
    if (got == 0) return {};
    buf.resize(got);
    return wide_to_utf8(buf.c_str(), int(buf.size()));
}

std::string full_path_utf8(const std::string& path) {
    if (path.empty()) return {};
    const std::wstring wp = utf8_to_wide(path);
    if (wp.empty()) return path;
    const DWORD needed = GetFullPathNameW(wp.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::wstring buf(needed, L'\0');
    const DWORD got = GetFullPathNameW(wp.c_str(), needed, buf.data(), nullptr);
    if (got == 0) return path;
    buf.resize(got);
    return wide_to_utf8(buf.c_str(), int(buf.size()));
}
#else
std::string exe_path_utf8() { return get_exe_path_posix(); }
std::string exe_dir_utf8() { return get_exe_dir_posix(); }
std::string cwd_utf8() {
    std::error_code ec;
    return std::filesystem::current_path(ec).string();
}
std::string full_path_utf8(const std::string& path) {
    if (path.empty()) return {};
    std::string p = path;
    // Normalize Wine Z:\... paths sent by host tools (e.g. gowc-harness shot) onto native Linux paths
    if (p.size() >= 3 && (p[0] == 'Z' || p[0] == 'z') && p[1] == ':' && (p[2] == '\\' || p[2] == '/')) {
        p = p.substr(2);
        for (char& ch : p) if (ch == '\\') ch = '/';
    }
    std::error_code ec;
    auto abs = std::filesystem::absolute(std::filesystem::path(p), ec).lexically_normal();
    return ec ? p : abs.string();
}
#endif

int64_t uptime_ms() {
    const auto dt = Clock::now() - state().start_time;
    return std::chrono::duration_cast<std::chrono::milliseconds>(dt).count();
}

void remove_discovery_file() {
    RuntimeState& s = state();
#ifdef _WIN32
    std::wstring path;
    {
        std::lock_guard lk(s.discovery_mx);
        path = std::move(s.discovery_path);
        s.discovery_path.clear();
    }
    if (!path.empty()) DeleteFileW(path.c_str());
#else
    std::string path;
    {
        std::lock_guard lk(s.discovery_mx);
        path = std::move(s.discovery_path);
        s.discovery_path.clear();
    }
    if (!path.empty()) ::unlink(path.c_str());
#endif
}

uint64_t frame_count() { return g_frame_atomic.load(std::memory_order_relaxed); }

bool parked() { return g_parked_atomic.load(std::memory_order_relaxed); }

bool can_shoot() { return g_can_shoot.load(std::memory_order_acquire); }

int64_t recent_fps() {
    const auto cutoff = Clock::now() - std::chrono::seconds(1);
    RuntimeState& s = state();
    std::lock_guard lk(s.sync_mx);
    int64_t count = 0;
    for (size_t i = 0; i < s.flip_count; ++i) {
        const size_t idx = (s.flip_head + s.flip_count - 1 - i) % kFlipRingCap;
        if (s.flip_times[idx] < cutoff) break;
        ++count;
    }
    return count;
}

PauseResult request_pause(int64_t timeout_ms) {
    const auto deadline = make_deadline(timeout_ms);

    RuntimeState& s = state();
    std::unique_lock lk(s.sync_mx);
    s.pause_requested = true;
    g_paused_atomic.store(true, std::memory_order_release);
    if (s.step_budget != 0) {
        s.step_budget = 0;
        ++s.step_cancel_gen;
        s.waiter_cv.notify_all();
    }

    s.waiter_cv.wait_until(lk, deadline, [&s]() { return s.parked || !s.pause_requested; });
    return PauseResult{s.pause_requested, s.parked, s.tick, s.frame};
}

PauseResult request_resume() {
    RuntimeState& s = state();
    std::lock_guard lk(s.sync_mx);
    s.pause_requested = false;
    g_paused_atomic.store(false, std::memory_order_release);
    if (s.step_budget != 0) {
        s.step_budget = 0;
        ++s.step_cancel_gen;
    }
    s.game_cv.notify_all();
    s.waiter_cv.notify_all();
    return PauseResult{false, s.parked, s.tick, s.frame};
}

StepResult request_step(int64_t ticks, int64_t timeout_ms) {
    const auto deadline = make_deadline(timeout_ms);

    RuntimeState& s = state();
    // Serialize concurrent step requests so budgets and park generations stay distinct.
    std::lock_guard step_lk(s.step_cmd_mx);
    std::unique_lock lk(s.sync_mx);
    s.pause_requested = true;
    g_paused_atomic.store(true, std::memory_order_release);

    if (ticks <= 0) {
        s.waiter_cv.wait_until(lk, deadline, [&s]() { return s.parked || !s.pause_requested; });
        return StepResult{s.tick, s.frame, s.parked};
    }

    const uint64_t start_gen = s.park_gen;
    const uint64_t cancel_gen = s.step_cancel_gen;
    s.step_budget += uint64_t(ticks);
    s.game_cv.notify_all();

    const bool ok = s.waiter_cv.wait_until(lk, deadline, [&s, start_gen, cancel_gen]() {
        return (s.parked && s.park_gen > start_gen && s.step_budget == 0) ||
               !s.pause_requested ||
               s.step_cancel_gen != cancel_gen;
    });
    if (!ok) {
        // Timed out before finishing all steps: clear leftover budget so the next tick parks.
        s.step_budget = 0;
    }
    return StepResult{s.tick, s.frame, s.parked};
}

WaitResult request_wait(WaitKind kind, int64_t amount, int64_t timeout_ms) {
    const auto deadline = make_deadline(timeout_ms);

    RuntimeState& s = state();
    std::unique_lock lk(s.sync_mx);
    uint64_t target = 0;
    const bool by_tick = (kind == WaitKind::Ticks || kind == WaitKind::UntilTick);
    switch (kind) {
    case WaitKind::Ticks:
        target = amount > 0 ? s.tick + uint64_t(amount) : s.tick;
        break;
    case WaitKind::UntilTick:
        target = amount > 0 ? uint64_t(amount) : 0;
        break;
    case WaitKind::Frames:
        target = amount > 0 ? s.frame + uint64_t(amount) : s.frame;
        break;
    case WaitKind::UntilFrame:
        target = amount > 0 ? uint64_t(amount) : 0;
        break;
    }

    auto reached = [&]() { return by_tick ? (s.tick >= target) : (s.frame >= target); };
    if (reached()) {
        return WaitResult{s.tick, s.frame, false, {}};
    }
    if (s.pause_requested) {
        return WaitResult{s.tick, s.frame, false, "cannot wait while the game is paused"};
    }

    int& counter = by_tick ? s.tick_waiters : s.frame_waiters;
    ++counter;
    const bool met = s.waiter_cv.wait_until(lk, deadline, reached);
    --counter;
    return WaitResult{s.tick, s.frame, !met, {}};
}

ShotResult request_screenshot(const std::string& requested_path, int64_t timeout_ms) {
    if (!g_can_shoot.load(std::memory_order_acquire)) {
        return ShotResult{false, {}, 0, 0, 0, "screenshots are not available (headless / null backend)"};
    }
    const auto deadline = make_deadline(timeout_ms);

    RuntimeState& s = state();
    std::lock_guard shot_lk(s.shot_cmd_mx);

    const bool use_default = requested_path.empty();
    const std::string resolved_path = use_default ? exe_dir_utf8() : full_path_utf8(requested_path);

    std::unique_lock lk(s.sync_mx);
    const uint64_t gen = ++s.shot_gen;
    s.shot_use_default_name = use_default;
    s.shot_path = resolved_path;
    s.shot_state = ShotState::Armed;
    s.shot_ok = false;
    s.shot_w = 0;
    s.shot_h = 0;
    s.shot_frame = 0;
    // Always keep game_tick from parking while a shot is armed/in-flight (even if `pause` arrives
    // before the next flip); shot_done and the timeout path clear it.
    s.shot_unpark = true;
    g_shot_pending_atomic.store(true, std::memory_order_release);
    s.game_cv.notify_all();

    const bool finished = s.waiter_cv.wait_until(lk, deadline, [&s, gen]() {
        return s.shot_gen == gen && s.shot_state == ShotState::Done;
    });

    if (!finished) {
        s.shot_state = ShotState::Idle;
        g_shot_pending_atomic.store(false, std::memory_order_release);
        s.shot_unpark = false;
        ++s.shot_gen;  // invalidate any late shot_done from an in-flight capture
        return ShotResult{false, {}, 0, 0, s.frame, "screenshot timed out"};
    }

    const ShotResult res{
        s.shot_ok, s.shot_path, s.shot_w, s.shot_h, s.shot_frame,
        s.shot_ok ? std::string() : std::string("backend failed to write screenshot")};
    s.shot_state = ShotState::Idle;
    s.shot_unpark = false;

    // If the game was paused, give the game thread a moment to re-park before replying so subsequent
    // status/step calls observe the game parked again.
    if (s.pause_requested && !s.parked) {
        const auto park_limit = std::min(deadline, Clock::now() + std::chrono::milliseconds(500));
        s.waiter_cv.wait_until(lk, park_limit, [&s]() { return s.parked || !s.pause_requested; });
    }
    return res;
}

void run_on_game_thread(Command fn, const JsonValue& request, Reply::Impl& reply_out, int64_t timeout_ms) {
    const auto deadline = make_deadline(timeout_ms);
    auto task = std::make_shared<GameTask>();
    task->fn = fn;
    task->request = request;

    RuntimeState& s = state();
    {
        std::lock_guard lk(s.sync_mx);
        s.game_queue.push_back(task);
        s.game_cv.notify_one();
    }

    {
        std::unique_lock tlk(task->mx);
        if (task->cv.wait_until(tlk, deadline, [&]() { return task->done; })) {
            reply_out = std::move(task->reply);
            return;
        }
    }

    // Timed out: remove from queue if the game thread has not popped it yet.
    {
        std::lock_guard lk(s.sync_mx);
        auto it = std::find(s.game_queue.begin(), s.game_queue.end(), task);
        if (it != s.game_queue.end()) s.game_queue.erase(it);
    }

    // Re-check in case it finished right as we raced the timeout.
    {
        std::lock_guard tlk(task->mx);
        if (task->done) {
            reply_out = std::move(task->reply);
            return;
        }
    }

    reply_out.has_error = true;
    reply_out.error = "the game thread is not ticking";
}

void queue_pad_script(const std::string& script, bool append) {
    RuntimeState& s = state();
    std::lock_guard lk(s.pad_mx);
    if (!append) {
        s.pad_text = script;
        s.pad_append = false;
        s.pad_has_pending = true;
    } else if (!s.pad_has_pending) {
        s.pad_text = script;
        s.pad_append = true;
        s.pad_has_pending = true;
    } else {
        // Combine with already-queued script without losing steps; preserve whether the first item replaces.
        if (!script.empty()) {
            if (!s.pad_text.empty()) s.pad_text.push_back(';');
            s.pad_text += script;
        }
    }
    g_pad_pending_atomic.store(true, std::memory_order_release);
}

void set_script_only(bool on) { g_script_only.store(on, std::memory_order_relaxed); }

LogSlice read_log_tail(bool has_since, uint64_t since, size_t max_lines) {
    if (max_lines > kLogRingCap) max_lines = kLogRingCap;
    LogSlice out;
    RuntimeState& s = state();
    std::lock_guard lk(s.log_mx);
    out.next = s.log_next_seq;
    if (s.log_size == 0 || max_lines == 0) return out;

    if (!has_since) {
        const size_t count = std::min(s.log_size, max_lines);
        const size_t start = s.log_size - count;
        out.lines.reserve(count);
        for (size_t i = start; i < s.log_size; ++i) {
            out.lines.push_back(s.log_ring[(s.log_head + i) % kLogRingCap]);
        }
        return out;
    }

    out.lines.reserve(std::min(s.log_size, max_lines));
    for (size_t i = 0; i < s.log_size && out.lines.size() < max_lines; ++i) {
        const auto& e = s.log_ring[(s.log_head + i) % kLogRingCap];
        if (e.seq >= since) out.lines.push_back(e);
    }
    if (!out.lines.empty()) {
        out.next = out.lines.back().seq + 1;
    }
    return out;
}

void schedule_quit(int code) {
    t_quit_pending = true;
    t_quit_code = code;
}

bool consume_pending_quit(int& code) {
    if (!t_quit_pending) return false;
    t_quit_pending = false;
    code = t_quit_code;
    return true;
}

}  // namespace detail
}  // namespace gowc::harness
