// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): the agent harness.
//
// A control channel into the running game for tools and coding agents: a TCP server on 127.0.0.1 that takes
// one JSON object per line and answers with one (docs/AGENT_HARNESS_PROTOCOL.md). With it a tool can pause the
// game, step it tick by tick, press pad buttons, take a picture of the shown frame, read and write memory and
// settings, flip debug variables, and ask each game about its state. tools/harness holds the host side (a
// command line tool and an MCP server).
//
// Off unless the environment variable GOWC_HARNESS is set (a port number, or 1 for the default port 28771):
// without it start() does nothing, enabled() is false and every hook below returns at once, so a normal run
// is exactly what it was.
//
// This header is the contract between the harness core (platform/harness/*.cpp), the hooks in the platform
// (sdk/pad.cpp, platform/rsx/fifo.cpp and d3d12.cpp, platform/arena.cpp, the exes' main_pc.cpp) and each
// game's own commands (src/gow1/harness, src/gow2/harness). It is built into gowc_platform (once, for both
// games): nothing in it depends on GOWC_GAME.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace gowc::harness {

constexpr int kProtocol = 1;
constexpr int kDefaultPort = 28771;

// ---------------------------------------------------------------- start
// First thing after arena::init() in each exe's main(): `game` is 1 (gow1.exe), 2 (gow2.exe) or 0 (gamesel.exe).
// With GOWC_HARNESS set it starts the server thread and writes gowc_harness.json beside the exe
// ({"port":..,"pid":..,"game":"gow1","protocol":1}); the file is removed at a clean exit. With
// GOWC_HARNESS_PAUSED=1 the game thread parks at its first tick (see game_tick), so a tool can attach before
// anything happens.
void start(int game);
// true once start() found GOWC_HARNESS and the server is up (one relaxed atomic load: cheap enough for any hook)
bool enabled();

// ---------------------------------------------------------------- commands
// A command's arguments: the request object's other members, by name.
class Args {
public:
    bool has(const char* key) const;
    // a JSON number, or a string holding one ("0x10a4f000", "42"): addresses are usually sent as hex strings.
    // `def` when the member is missing or not a number
    int64_t i64(const char* key, int64_t def = 0) const;
    double f64(const char* key, double def = 0.0) const;
    bool boolean(const char* key, bool def = false) const;   // true / false, or a number (non-zero: true)
    std::string str(const char* key, const char* def = "") const;
    std::vector<std::string> str_list(const char* key) const;   // an array of strings (a lone string: one element)
    std::vector<double> num_list(const char* key) const;        // an array of numbers (a lone number: one element)

    struct Impl;
    explicit Args(const Impl* impl) : impl_(impl) {}

private:
    const Impl* impl_;
};

// A command's answer: members added to the reply object ({"id":..,"ok":true, ...}). fail() makes the reply
// {"id":..,"ok":false,"error":message} whatever was set before.
class Reply {
public:
    Reply& set_int(const char* key, int64_t v);
    Reply& set_num(const char* key, double v);           // (NaN / infinity are written as null)
    Reply& set_bool(const char* key, bool v);
    Reply& set_str(const char* key, const std::string& v);
    Reply& set_hex(const char* key, uint64_t v);         // a string "0x%08llx": addresses
    Reply& set_raw(const char* key, const std::string& json);   // a member whose value is ready-made JSON (an array, an object)
    void fail(const std::string& message);
    bool failed() const;

    struct Impl;
    explicit Reply(Impl* impl) : impl_(impl) {}

private:
    Impl* impl_;
};

// helpers for set_raw
std::string json_quote(const std::string& s);                 // "text" with the escapes JSON needs
std::string json_array(const double* v, size_t n);            // [1.5,2,3]
std::string json_array(const std::vector<std::string>& v);    // ["a","b"]

// Where a command runs. kAnyThread: on the connection's own thread, at once (it must only touch state that is
// safe from any thread: atomics, the settings, its own data). kGameThread: on the game's main thread, inside
// game_tick(), between two game frames, or at once while the game is parked there; this is where game memory may
// be read and written and game functions called. A kGameThread command waits for the next tick: it fails with
// "the game thread is not ticking" when none comes within its timeout (default 10 s; a level load reads no pad).
enum Where { kAnyThread, kGameThread };
using Command = void (*)(const Args& in, Reply& out);
// `name`: lower_snake ("game_state"); `help`: one line, shown by the "help" command; both must be string
// literals (kept by pointer). May be called before start() and from static initializers (the list is an
// intrusive one headed by a constant-initialized pointer); a second command of the same name replaces the first.
void add_command(const char* name, Where where, Command fn, const char* help);

// Each game's own commands and variables (src/gow1/harness, src/gow2/harness: one definition per game exe).
// gow1.exe's and gow2.exe's main() call it right before start(); it adds them with add_command so they are
// registered before the server accepts connections or writes gowc_harness.json.
void register_game_commands();

// ---------------------------------------------------------------- hooks (the platform calls these)
// (the game thread; sdk/pad.cpp, at the start of every cellPadGetData of port 0, which each game does once a
// game frame, and many times while a level loads): one "tick". Runs the kGameThread commands that wait. While
// the game is paused it does not return: the game thread parks here, still running commands as they come, until
// "resume" or until a "step" lets this tick through. Returns at once when the harness is off.
void game_tick();
uint64_t tick_count();   // ticks so far (the number game_tick was entered)
bool paused();           // a pause is asked for or in effect
// (the audio thread; sdk/audio.cpp) true while the game thread is parked by a pause and the variable
// "mute_paused" is set (it is by default): the mixed block is replaced by silence
bool mute_now();

// (the RSX thread; platform/rsx/fifo.cpp do_flip, after the flip count was raised): a frame was shown
// (also with the null backend of GOWC_HEADLESS, which shows nothing).
void on_flip(uint64_t flip_count);
// PC harness (no PS3 counterpart): per-frame timing hooks (no-op when the harness is off).
// on_game_wait_ns: blocking wait time on the game thread (flip semaphore, FIFO wait, usleep).
// on_rsx_wait_ns: non-work wait time on the RSX thread (FIFO idle, semaphore/hole wait, pacing, GPU fence).
// on_gpu_frame_ms: completed D3D12 frame GPU duration from timestamp query readback.
void on_game_wait_ns(uint64_t ns);
void on_rsx_wait_ns(uint64_t ns);
void on_gpu_frame_ms(double ms);

// (the RSX thread; the backend's flip, once the frame is complete in the back buffer, overlay included, before
// Present) true: a picture of this frame is wanted; `path` is the file to write, a 32-bit BMP (UTF-8, absolute
// or relative to the working directory). The backend writes it and calls shot_done; with ok false (it could
// not) the "screenshot" command fails.
bool shot_wanted(std::string& path);
void shot_done(bool ok, uint32_t width, uint32_t height);
// true when a backend that can take pictures is running (the D3D12 backend calls set_can_shoot(true) once
// ready; never with the null backend: "screenshot" then fails at once instead of waiting)
void set_can_shoot(bool yes);

// (the game thread; sdk/pad.cpp, at every read of port 0 after game_tick) true: a new pad script arrived
// ("pad" command). `text` is in the GOWC_PADSCRIPT syntax ("0+6:cross;10+300:ls_up"), its step numbers counted
// from this read (steps starting with f: from the frame shown now). `append` false: it replaces the harness's
// earlier steps (an empty text just clears them); true: it is added to them. The steps are PS3 buttons through
// the port's fixed map, like GOWC_PADSCRIPT (never remapped).
bool take_pad_script(std::string& text, bool& append);
// true: physical keyboard and physical XInput controller are ignored ("input_mode"; starts as
// GOWC_SCRIPT_ONLY says). Harness-injected pad, key, and xpad inputs are still delivered.
bool script_only();

// PC harness: raw device input injection (platform/harness/input_inject.cpp).
// Advanced once per port-0 pad read after game_tick(); feeds the keyboard and XInput layers before
// platform/input_bindings.cpp and platform/pc_menu.cpp, regardless of window focus or script_only.
// No-op when the harness is off.
void raw_input_step(uint32_t read, uint32_t flip, uint32_t now_ms);
bool injected_key_down(uint16_t vk);
bool sample_injected_xpad(uint16_t& buttons, uint8_t& lt, uint8_t& rt,
                          int16_t& lx, int16_t& ly, int16_t& rx, int16_t& ry);

// (any thread; platform/arena.cpp gowc::log, for every line logged) kept in a ring for "log_tail"
void on_log(const char* text);

// ---------------------------------------------------------------- variables
// A named integer a tool can change while the game runs ("var_set"), read by the game at a hook site: the
// run-time form of the port's GOWC_* debug switches. It works without the harness too: its first value comes
// from the environment variable `env` when that is given and set (its number, or 1 when it is not a number,
// e.g. GOWC_GOD=1 -> 1), else `def`.
//
//     static harness::Var god("god", "GOWC_GOD", "the hero's health is kept up");
//     if (god.get()) ...
//
// Make them static (namespace scope, or function-local: then the variable is known to "var_list" from the first
// time the code runs). `name`: lower_snake, unique; all three strings must be literals.
class Var {
public:
    Var(const char* name, const char* env, const char* help, int def = 0);
    int get() const { return value_.load(std::memory_order_relaxed); }
    void set(int v) { value_.store(v, std::memory_order_relaxed); }
    explicit operator bool() const { return get() != 0; }

    const char* name() const { return name_; }
    const char* env() const { return env_; }
    const char* help() const { return help_; }
    Var* next() const { return next_; }

    Var(const Var&) = delete;
    Var& operator=(const Var&) = delete;

private:
    const char* name_;
    const char* env_;
    const char* help_;
    std::atomic<int> value_;
    Var* next_ = nullptr;
};

// PC test aid GOWC_FIXED_STEP as a variable ("fixed_step"): non-zero: every game frame steps its nominal 1/60 s
// whatever its real length, so a stepped or scripted run replays the same way (the games' frame timing reads it)
bool fixed_step();
// How many 60 Hz frames one fixed step covers: 1, or 60 / fps_limit (2 at 30 FPS) when the variable "fps_limit"
// (GOWC_FPS_LIMIT) holds the shown frame rate below 60, so a fixed-step run at a lower frame rate keeps the
// game's speed. The games use it where their adaptive step would stretch a late frame (only there).
int fixed_step_frames();
// PC test aid GOWC_FPS_LIMIT as the variable "fps_limit": non-zero: no more than this many frames a second are
// shown (platform/rsx/fifo.cpp do_flip). 0 (the default): the port's own pacing. The harness runner sets 30 for
// rendered test runs: a test needs no more, and it halves the GPU work.
int fps_limit();
// Whether the game is loading now (booting, a level, a checkpoint): fps_limit holds no frame back then, since a
// loading game moves its load on once a frame and a test wants it done, not shown. Each game exe registers its
// probe in register_game_commands (none: never loading); it is called from the RSX thread at every flip, so it
// only reads a few words of game state.
void set_loading_probe(bool (*probe)());
bool loading_now();

}  // namespace gowc::harness
