// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): per-frame timing ring,
// recent_fps(), and the frame_stats command.
//
// Off when GOWC_HARNESS is unset (every hook checks harness::enabled() before reaching here).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

#include "platform/harness/harness.h"
#include "platform/harness/internal.h"
#include "platform/harness/json.h"

namespace gowc::harness {
namespace {

using Clock = std::chrono::steady_clock;

constexpr size_t kFrameRingCap = 4096;
constexpr size_t kFpsHistCap = 64;
constexpr double kDefaultHitchMs = 33.333;  // > 2x a 60 Hz frame

// PC harness: optional self-test busy-wait (microseconds per flip on the RSX thread, 0 = off)
// for verifying benchmark regression detection without modifying game code.
Var g_bench_spin_us("bench_spin_us", nullptr,
                    "busy-wait microseconds per shown frame (0: off; benchmark regression self-test)", 0);

// Active game-thread wall time (excluding harness pause/commands, flip semaphore wait, FIFO wait, usleep)
// accumulated since the previous flip (nanoseconds), reset on each flip.
// Note: we use steady_clock minus blocking waits rather than GetThreadTimes because Wine/Proton quantizes
// GetThreadTimes to 10 ms OS jiffies, which destroys per-frame median/p95 resolution.
std::atomic<uint64_t> g_game_work_acc_ns{0};
// RSX-thread non-work wait time (idle FIFO, sem_wait, jump-to-self, pacing, GPU fence) accumulated
// since the previous flip (nanoseconds), reset on each flip.
std::atomic<uint64_t> g_rsx_wait_acc_ns{0};

thread_local bool t_is_game_thread = false;
thread_local bool t_has_game_exit_t = false;
thread_local Clock::time_point t_game_exit_t{};
thread_local uint64_t t_game_wait_ns = 0;

struct FrameSample {
    double frame_ms = 0.0;
    double game_ms = 0.0;
    double rsx_ms = 0.0;
};

struct FpsPoint {
    Clock::time_point t{};
    uint64_t flip = 0;
};

struct FrameStatsState {
    std::mutex mx;

    // Frame timing ring (frame_ms, game_ms, rsx_ms)
    FrameSample ring[kFrameRingCap]{};
    size_t head = 0;
    size_t count = 0;
    bool has_prev_flip = false;
    Clock::time_point prev_flip_t{};

    // GPU timestamp ring (populated asynchronously from D3D12 readback; empty on null backend)
    double gpu_ring[kFrameRingCap]{};
    size_t gpu_head = 0;
    size_t gpu_count = 0;
    int gpu_skip = 0;  // discard in-flight GPU frames from before a reset

    // Recent FPS checkpoint ring (1 point per >=25 ms -> >=1.6 s history at any frame rate)
    FpsPoint fps_hist[kFpsHistCap]{};
    size_t fps_head = 0;
    size_t fps_count = 0;
    Clock::time_point last_flip_t{};
    uint64_t last_flip_n = 0;
};

// Immortal heap object (same pattern as harness.cpp RuntimeState so atexit never destroys a locked mutex).
FrameStatsState& stats_state() {
    static FrameStatsState* const s = new FrameStatsState();
    return *s;
}

double percentile_sorted(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) return 0.0;
    if (sorted.size() == 1) return sorted[0];
    const double pos = p * double(sorted.size() - 1);
    const size_t lo = size_t(pos);
    const size_t hi = std::min(lo + 1, sorted.size() - 1);
    const double frac = pos - double(lo);
    return sorted[lo] + (sorted[hi] - sorted[lo]) * frac;
}

std::string format_double(double v) {
    if (!std::isfinite(v)) return "null";
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    return std::string(buf);
}

std::string summarize_series_json(std::vector<double>& vals) {
    if (vals.empty()) {
        return "{\"count\":0,\"min\":null,\"mean\":null,\"median\":null,\"p95\":null,\"p99\":null,\"max\":null}";
    }
    double sum = 0.0;
    for (double v : vals) sum += v;
    const double mean = sum / double(vals.size());
    std::sort(vals.begin(), vals.end());
    const double mn = vals.front();
    const double med = percentile_sorted(vals, 0.50);
    const double p95 = percentile_sorted(vals, 0.95);
    const double p99 = percentile_sorted(vals, 0.99);
    const double mx = vals.back();

    std::string out = "{\"count\":";
    out += std::to_string(vals.size());
    out += ",\"min\":";
    out += format_double(mn);
    out += ",\"mean\":";
    out += format_double(mean);
    out += ",\"median\":";
    out += format_double(med);
    out += ",\"p95\":";
    out += format_double(p95);
    out += ",\"p99\":";
    out += format_double(p99);
    out += ",\"max\":";
    out += format_double(mx);
    out.push_back('}');
    return out;
}

void cmd_frame_stats(const Args& in, Reply& out) {
    bool reset = false;
    if (!opt_bool_arg(in, "reset", false, reset, out)) return;

    int64_t req_frames = 0;
    if (!opt_i64_arg(in, "frames", 0, req_frames, out)) return;
    if (req_frames < 0) {
        out.fail("frames must be non-negative");
        return;
    }

    double hitch_ms = kDefaultHitchMs;
    if (const JsonValue* root = args_root(in)) {
        if (const JsonValue* hv = root->find("hitch_ms"); hv && !hv->is_null()) {
            if (hv->is_bool() || !json_to_f64(*hv, hitch_ms)) {
                out.fail("hitch_ms must be a number");
                return;
            }
        }
    }
    if (!std::isfinite(hitch_ms) || hitch_ms <= 0.0) {
        out.fail("hitch_ms must be a positive number");
        return;
    }

    FrameStatsState& s = stats_state();
    if (reset) {
        std::lock_guard lk(s.mx);
        s.head = 0;
        s.count = 0;
        s.has_prev_flip = false;
        s.gpu_head = 0;
        s.gpu_count = 0;
        s.gpu_skip = 3;  // discard up to FRAMES in-flight D3D12 timestamp readbacks
        g_game_work_acc_ns.store(0, std::memory_order_relaxed);
        g_rsx_wait_acc_ns.store(0, std::memory_order_relaxed);
        out.set_bool("reset", true)
           .set_int("frame", int64_t(detail::frame_count()))
           .set_int("ring_capacity", int64_t(kFrameRingCap))
           .set_int("count", 0);
        return;
    }

    std::vector<double> frame_vals;
    std::vector<double> game_vals;
    std::vector<double> rsx_vals;
    std::vector<double> gpu_vals;
    uint64_t cur_frame = 0;
    {
        std::lock_guard lk(s.mx);
        cur_frame = s.last_flip_n ? s.last_flip_n : detail::frame_count();
        const size_t n = (req_frames > 0 && size_t(req_frames) < s.count) ? size_t(req_frames) : s.count;
        const size_t start = s.count - n;
        frame_vals.reserve(n);
        game_vals.reserve(n);
        rsx_vals.reserve(n);
        for (size_t i = start; i < s.count; ++i) {
            const auto& e = s.ring[(s.head + i) % kFrameRingCap];
            frame_vals.push_back(e.frame_ms);
            game_vals.push_back(e.game_ms);
            rsx_vals.push_back(e.rsx_ms);
        }

        const size_t gn = (req_frames > 0 && size_t(req_frames) < s.gpu_count) ? size_t(req_frames) : s.gpu_count;
        const size_t gstart = s.gpu_count - gn;
        gpu_vals.reserve(gn);
        for (size_t i = gstart; i < s.gpu_count; ++i) {
            gpu_vals.push_back(s.gpu_ring[(s.gpu_head + i) % kFrameRingCap]);
        }
    }

    int64_t hitches = 0;
    double frame_sum = 0.0;
    for (double v : frame_vals) {
        frame_sum += v;
        if (v > hitch_ms) ++hitches;
    }
    const double mean_fps =
        (!frame_vals.empty() && frame_sum > 1e-6) ? (1000.0 * double(frame_vals.size()) / frame_sum) : 0.0;

    out.set_int("frame", int64_t(cur_frame))
       .set_int("ring_capacity", int64_t(kFrameRingCap))
       .set_int("count", int64_t(frame_vals.size()))
       .set_num("hitch_ms", hitch_ms)
       .set_int("hitches", hitches)
       .set_num("fps", mean_fps)
       .set_raw("frame_ms", summarize_series_json(frame_vals))
       .set_raw("game_ms", summarize_series_json(game_vals))
       .set_raw("rsx_ms", summarize_series_json(rsx_vals))
       .set_raw("gpu_ms", summarize_series_json(gpu_vals));
}

}  // namespace

void on_game_wait_ns(uint64_t ns) {
    if (!enabled() || !t_is_game_thread || ns == 0) return;
    t_game_wait_ns += ns;
}

void on_rsx_wait_ns(uint64_t ns) {
    if (!enabled() || ns == 0) return;
    g_rsx_wait_acc_ns.fetch_add(ns, std::memory_order_relaxed);
}

void on_gpu_frame_ms(double ms) {
    if (!enabled() || !std::isfinite(ms) || ms < 0.0) return;
    FrameStatsState& s = stats_state();
    std::lock_guard lk(s.mx);
    if (s.gpu_skip > 0) {
        --s.gpu_skip;
        return;
    }
    const size_t idx = (s.gpu_head + s.gpu_count) % kFrameRingCap;
    if (s.gpu_count == kFrameRingCap) {
        s.gpu_head = (s.gpu_head + 1) % kFrameRingCap;
    } else {
        ++s.gpu_count;
    }
    s.gpu_ring[idx] = ms;
}

namespace detail {

void frame_stats_on_game_tick_enter() {
    t_is_game_thread = true;
    const auto now = Clock::now();
    if (t_has_game_exit_t) {
        const auto wall_ns =
            uint64_t(std::max<int64_t>(0, std::chrono::duration_cast<std::chrono::nanoseconds>(now - t_game_exit_t).count()));
        const uint64_t work_ns = wall_ns > t_game_wait_ns ? (wall_ns - t_game_wait_ns) : 0ull;
        g_game_work_acc_ns.fetch_add(work_ns, std::memory_order_relaxed);
    }
    t_game_wait_ns = 0;
}

void frame_stats_on_game_tick_exit() {
    // Snapshot wall time after harness command draining / pause parking so harness overhead is excluded.
    t_game_wait_ns = 0;
    t_game_exit_t = Clock::now();
    t_has_game_exit_t = true;
}

void frame_stats_on_flip(uint64_t flip_count) {
    // Optional regression self-test busy-wait: runs on the RSX thread before timestamping the flip so it
    // registers directly in rsx_ms and frame_ms regardless of whether the scene is game- or RSX-bound.
    const int spin_us = g_bench_spin_us.get();
    if (spin_us > 0) {
        const int clamped = spin_us > 100000 ? 100000 : spin_us;
        const auto target = Clock::now() + std::chrono::microseconds(clamped);
        while (Clock::now() < target) {
        }
    }

    const auto now = Clock::now();
    const uint64_t game_ns = g_game_work_acc_ns.exchange(0, std::memory_order_relaxed);
    const uint64_t rsx_wait_ns = g_rsx_wait_acc_ns.exchange(0, std::memory_order_relaxed);

    FrameStatsState& s = stats_state();
    std::lock_guard lk(s.mx);

    // Update FPS checkpoint ring (1 point per >=25 ms -> >=1.6 s history with no high-FPS saturation cap).
    if (s.fps_count == 0) {
        s.fps_hist[0] = FpsPoint{now, flip_count};
        s.fps_head = 0;
        s.fps_count = 1;
    } else {
        const size_t newest_idx = (s.fps_head + s.fps_count - 1) % kFpsHistCap;
        if (now - s.fps_hist[newest_idx].t >= std::chrono::milliseconds(25)) {
            const size_t idx = (s.fps_head + s.fps_count) % kFpsHistCap;
            if (s.fps_count == kFpsHistCap) {
                s.fps_head = (s.fps_head + 1) % kFpsHistCap;
            } else {
                ++s.fps_count;
            }
            s.fps_hist[idx] = FpsPoint{now, flip_count};
        }
    }
    s.last_flip_t = now;
    s.last_flip_n = flip_count;

    // Record per-frame timing interval once we have a previous flip reference.
    if (!s.has_prev_flip) {
        s.has_prev_flip = true;
        s.prev_flip_t = now;
        return;
    }
    const double frame_ms = std::chrono::duration<double, std::milli>(now - s.prev_flip_t).count();
    s.prev_flip_t = now;
    const double game_ms = double(game_ns) / 1e6;
    const double rsx_wait_ms = double(rsx_wait_ns) / 1e6;
    const double rsx_ms = frame_ms > rsx_wait_ms ? (frame_ms - rsx_wait_ms) : 0.0;

    const size_t idx = (s.head + s.count) % kFrameRingCap;
    if (s.count == kFrameRingCap) {
        s.head = (s.head + 1) % kFrameRingCap;
    } else {
        ++s.count;
    }
    s.ring[idx] = FrameSample{frame_ms, game_ms, rsx_ms};
}

int64_t recent_fps() {
    const auto now = Clock::now();
    FrameStatsState& s = stats_state();
    std::lock_guard lk(s.mx);
    if (s.last_flip_n == 0 || s.fps_count == 0) return 0;

    const double since_last = std::chrono::duration<double>(now - s.last_flip_t).count();
    if (since_last >= 1.0) return 0;

    const auto target_500 = now - std::chrono::milliseconds(500);
    const auto cutoff_1000 = now - std::chrono::milliseconds(1000);
    const FpsPoint* ref = nullptr;
    for (size_t i = 0; i < s.fps_count; ++i) {
        const auto& pt = s.fps_hist[(s.fps_head + s.fps_count - 1 - i) % kFpsHistCap];
        if (pt.t < cutoff_1000) break;
        ref = &pt;
        if (pt.t <= target_500 && s.last_flip_n > pt.flip) break;
    }
    if (!ref || s.last_flip_n <= ref->flip) return 1;

    const uint64_t df = s.last_flip_n - ref->flip;
    const double span = std::chrono::duration<double>(s.last_flip_t - ref->t).count();
    if (span <= 1e-6) return 0;
    const double avg_interval = span / double(df);
    const double denom = (since_last > std::max(0.1, 2.0 * avg_interval))
                             ? std::chrono::duration<double>(now - ref->t).count()
                             : span;
    if (denom <= 1e-6) return 0;
    return int64_t(std::llround(double(df) / denom));
}

void register_frame_stats_commands() {
    add_command("frame_stats", kAnyThread, cmd_frame_stats,
                "per-frame timing stats (frame_ms, game_ms, rsx_ms, gpu_ms) and hitches; {frames?, reset?, hitch_ms?}");
}

}  // namespace detail
}  // namespace gowc::harness
