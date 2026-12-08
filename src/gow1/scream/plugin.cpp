// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the synthesizer callbacks, the plugin
// registry and error reporting (see plugin.h).
#include "gow1/scream/plugin.h"
#include "gow1/scream/tick.h"
#include "gow1/scream/voice.h"

// other parts of the SCREAM core (relinked by the coordinator)

namespace gowc::snd {

// @gow1 003d4e50 @gow2 0043f120
s32 synth_update_callback() {
    tick_lock();
    flush_key_offs();
    flush_kills();
    flush_key_ons();
    tick_unlock();
    return 0;
}

// Runs one SCREAM tick; the result is how often the synthesizer should call again (200 per second, or
// 48000 / (240 * time scale) when the time scale is on).
// @gow1 003d4e90 @gow2 0043f160
s32 synth_tick_callback() {
    sound_tick();
    if ((g_531a24 & 1) == 0) {
        return 200;
    }
    return s32(48000.0f / (g_531a20 * 240.0f));
}

// @gow1 003d4ef8 @gow2 0043f1c8
Plugin* find_plugin(u32 id) {
    for (Plugin* p = g_plugins; p != nullptr; p = p->next) {
        if (p->id == id) {
            return p;
        }
    }
    return nullptr;
}

// @gow1 003d4f48 @gow2 0043f218
s32 scale_1524_741(s32 v) {
    return v * 0x5f4 / 741;
}

// @gow1 003d4f70 @gow2 0043f240
u32 get_scream_version() {
    return 0x50502;
}

// @gow1 003d4f80 @gow2 0043f250
void set_error_callback(void (*cb)(s32, u32, u32, u32, u32)) {
    g_error_callback = cb;
}

// @gow1 003d4f90 @gow2 0043f260
void set_sound_callbacks(SoundCallbacks* cb) {
    g_sound_callbacks = cb;
}

// @gow1 003d4fa0 @gow2 0043f270
void report_error(s32 cause, u32 a, u32 b, u32 c, u32 d) {
    if (g_error_callback) {
        g_error_callback(cause, a, b, c, d);
    } else if (g_quiet == 0) {
        print("SCREAM Error: cause %d -> %u, %u, %u, %u\n", cause, a, b, c, d);
    }
}

// @gow1 003d5050 @gow2 0043f320
s32 plugin_call(u32 id, s32 func, u32 a, u32 b) {
    Plugin* p = find_plugin(id);
    if (p == nullptr) {
        report_error(3, id, id, 0, 0);
        return 0;
    }
    if (p->num_funcs <= func) {
        report_error(4, id, 0, 0, 0);
        return 0;
    }
    return p->funcs[func](a, b, 0, 0, 0);
}

// @gow1 003d5150 @gow2 0043f420
s32 plugin_call5(u32 id, s32 func, u32 a, u32 b, u32 c, u32 d, u32 e) {
    Plugin* p = find_plugin(id);
    if (p == nullptr) {
        report_error(3, id, id, 0, 0);
        return 0;
    }
    if (p->num_funcs <= func) {
        report_error(4, id, 0, 0, 0);
        return 0;
    }
    return p->funcs[func](a, b, c, d, e);
}

// @gow1 003d5280 @gow2 0043f550
s32 unregister_plugin(Plugin* p) {
    if (find_plugin(p->id) == nullptr) {
        report_error(2, p->id, p->id, 0, 0);
        return 0;
    }
    if (p == g_plugins) {
        g_plugins = p->next;
        return 1;
    }
    Plugin* prev = g_plugins;
    while (prev != nullptr && prev->next != p) {
        prev = prev->next;
    }
    // prev cannot be null here (find_plugin found p in the list); the PS3 code would read address 8
    prev->next = prev->next->next;
    return 1;
}

// @gow1 003d5370 @gow2 0043f640
s32 register_plugin(Plugin* p) {
    if (find_plugin(p->id) != nullptr) {
        report_error(1, p->id, p->id, 0, 0);
        return 0;
    }
    p->_0c = 0;
    p->next = nullptr;
    if (g_plugins == nullptr) {
        g_plugins = p;
    } else {
        Plugin* last = g_plugins;
        while (last->next != nullptr) {
            last = last->next;
        }
        last->next = p;
    }
    return 1;
}

}  // namespace gowc::snd
