// SuperMedo God of War Collection PC - PC feature: the port's own sounds (see pc_sound.h).
#include "platform/pc_sound.h"

#include <atomic>
#include <cmath>

#include "platform/settings.h"

namespace gowc::platform::pc_sound {
namespace {

constexpr float kRate = 48000.0f;
constexpr float kTwoPi = 6.28318531f;

// the chime: two struck tones a fifth apart, the second kDelay after the first. Each is a sine with a quieter
// partial at 2.76 times its pitch (what makes a small bell ring rather than beep) that dies away faster, a 4 ms
// rise and an exponential fall; the whole is faded out over its last kFade seconds.
struct Tone { float start, freq, level; };
constexpr Tone kTones[2] = {{0.0f, 1318.51f, 0.16f}, {0.12f, 1975.53f, 0.13f}};
constexpr float kAttack = 0.004f, kDecay = 0.30f, kPartialDecay = 0.09f, kPartial = 2.76f, kPartialLevel = 0.22f;
constexpr float kLength = 1.3f, kFade = 0.25f;

std::atomic<bool> g_start{false};
long g_pos = -1;   // (the audio thread) the frame being played, -1 none

float sample(float t) {
    float v = 0.0f;
    for (const Tone& tone : kTones) {
        const float u = t - tone.start;
        if (u < 0.0f) continue;
        const float rise = u < kAttack ? u / kAttack : 1.0f;
        v += tone.level * rise *
             (std::exp(-u / kDecay) * std::sin(kTwoPi * tone.freq * u) +
              kPartialLevel * std::exp(-u / kPartialDecay) * std::sin(kTwoPi * tone.freq * kPartial * u));
    }
    if (t > kLength - kFade) v *= (kLength - t) / kFade;
    return v;
}

}  // namespace

void trophy_chime() {
    if (settings::get(settings::kTrophySound)) g_start.store(true, std::memory_order_release);
}

void mix(float* stereo, unsigned frames) {
    if (g_start.exchange(false, std::memory_order_acquire)) g_pos = 0;
    if (g_pos < 0) return;
    const long end = long(kLength * kRate);
    for (unsigned f = 0; f < frames && g_pos < end; ++f, ++g_pos) {
        const float v = sample(float(g_pos) / kRate);
        stereo[f * 2] += v;
        stereo[f * 2 + 1] += v;
    }
    if (g_pos >= end) g_pos = -1;
}

}  // namespace gowc::platform::pc_sound
