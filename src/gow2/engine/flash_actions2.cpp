// SuperMedo God of War Collection PC - decompiled GOW2: the Flash action interpreter (GOW1
// src/gow1/engine/flash_actions.cpp). GOW2 runs the same SWF 4 actions on the same value stack (the player's +0x48,
// FlashStack), but its action code is packed when the movie is made: no length after an op code, each op reads only
// its own operands (a jump / branch offset or a frame: a little-endian 16-bit number; a text: a little-endian 16-bit
// offset into the movie's strings (+0x2c), 0xffff none; Push: one type byte and one value), and an unknown op is just
// skipped. Other differences: WaitForFrame2 (0x8d) is gone; SetProperty / GetProperty take the property as a float
// (truncated); a bool value is a whole word; a sprite's variables are one list (name, value, next), not a table; a
// sprite made invisible tells its matrix hook (+0x5c) and its child sprites'. The closed pushes and conversions are
// shared: src/engine/engine/flash_values.cpp.
// GOW2 sprite (0x64 bytes, flash_display2.cpp): +4 parent, +8 name, +0xc playing, +0x10 frame, +0x14 next,
// +0x18 command (16 bits), +0x1c def, +0x20 player, +0x24 variables, +0x28 depth slots, +0x38 visible, +0x3c x,
// +0x40 y, +0x44 / +0x48 x / y scale, +0x4c, +0x50, +0x54 alpha, +0x58 rotation, +0x5c matrix hook.
// A sprite def: +4 its frame actions (0xc bytes: +0 the lists (8 bytes, +0 the code), +4 the frame, +6 the count,
// +8 the label (a string offset, 0xffff none)), +8 the frame count, +0xa the depths, +0xc the action entries.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/engine/flash_values.h"
#include "gow1/core/ps2clock.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow2/engine/flash_player2.h"
#include "sdk/libc.h"

namespace gowc::engine {

u32 sprite_of2(u32 o);   // flash_display2.cpp

namespace {

enum : u32 { kText = 0, kFloat = 1, kBool = 5, kInt = 7 };

u32 w32(u32 a) { return *ptr<be<u32>>(a); }
be<u32>& wr(u32 a) { return *ptr<be<u32>>(a); }
be<f32>& fr(u32 a) { return *ptr<be<f32>>(a); }
be<u16>& hr(u32 a) { return *ptr<be<u16>>(a); }
const char* cstr(u32 a) { return ptr<const char>(a); }

// fctiwz: toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}

FlashStack& stack_of(u32 p) { return *ptr<FlashStack>(p + 0x48); }

FlashStackEntry& pop(FlashStack& st) {
    st.count = s32(st.count) - 1;
    FlashStackEntry& e = st.e[s32(st.count)];
    st.top = u32(e.off);
    return e;
}

u32 le16(u32 at) { return u32(*ptr<u8>(at)) | u32(*ptr<u8>(at + 1)) << 8; }

// @gow2 00268f5c  a text operand: a little-endian string offset at *pos (0xffff: none, 0), *pos moved past it
u32 read_text2(u32* pos, u32 movie) {
    const u32 at = *pos;
    const u32 n = le16(at);
    *pos = at + 2;
    return n == 0xffff ? 0 : n + w32(movie + 0x2c);
}

// @gow2 00268de0  text to a float: an optional '-', digits, then '.' and decimals; any other character gives 0.
// *end: where the reading stopped (the terminator when all of it was a number)
f32 text_to_float2(const char* s, const char** end) {
    *end = s;
    bool neg = false;
    if (*s == '-') {
        *end = s + 1;
        neg = true;
    }
    const char* q = *end;
    f32 f = 0.0f;
    s8 c = s8(*q);
    if (c == 0) return neg ? -f : f;
    if (c != '.') {
        if (u8(c - 0x30) > 9) return 0.0f;
        for (;;) {
            const s32 dgt = c - 0x30;
            *end = ++q;
            c = s8(*q);
            f = std::fmaf(f, 10.0f, f32(dgt));
            if (c == 0) return neg ? -f : f;
            if (c == '.') break;
            if (u8(c - 0x30) > 9) return 0.0f;
        }
    }
    // q at the '.'
    f32 frac = 0.0f;
    *end = q + 1;
    s8 ch = s8(q[1]);
    if (ch != 0) {
        if (u8(ch - 0x30) > 9) return 0.0f;
        const char* r = q + 2;
        s32 n = 0;
        f32 div = 1.0f;
        for (;;) {
            div = div * 10.0f;
            *end = r;
            const s8 next = s8(*r++);
            n = n * 10 + ch - 0x30;
            if (next == 0) break;
            if (u8(next - 0x30) > 9) return 0.0f;
            ch = next;
        }
        frac = f32(n) / div;
    }
    f = f + frac;
    return neg ? -f : f;
}

}  // namespace

// @gow2 00268fa4  a value as a float (text parsed, a bool 0 / 1, anything else 0)
f32 value_float2(u32 type, const void* v) {
    switch (s32(type)) {
    case kFloat: return *static_cast<const be<f32>*>(v);
    case kBool: return u32(*static_cast<const be<u32>*>(v)) ? 1.0f : 0.0f;
    case kText: {
        const char* end;
        return text_to_float2(static_cast<const char*>(v), &end);
    }
    case kInt: return f32(s32(*static_cast<const be<s32>*>(v)));
    default: return 0.0f;
    }
}

// @gow2 0026ac14  a value as a bool ("true" / "false" any case, else the number; a bool's whole word)
s32 value_bool2(u32 type, const void* v) {
    switch (s32(type)) {
    case kFloat: return *static_cast<const be<f32>*>(v) == 0.0f ? 0 : 1;
    case kBool: return s32(*static_cast<const be<s32>*>(v));
    case kText: {
        const char* s = static_cast<const char*>(v);
        if (sdk::stricmp(s, "true") == 0) return 1;
        if (sdk::stricmp(s, "false") == 0) return 0;
        const char* end;
        return text_to_float2(s, &end) == 0.0f ? 0 : 1;
    }
    case kInt: return s32(*static_cast<const be<s32>*>(v)) != 0;
    default: return 0;
    }
}

namespace {

// @gow2 002692e8
f32 pop_float2(u32 p) {
    FlashStack& st = stack_of(p);
    const FlashStackEntry& e = pop(st);
    return value_float2(u32(e.type), st.data + u32(e.off));
}

// @gow2 00269d5c
char* pop_text2(u32 p) {
    FlashStack& st = stack_of(p);
    const FlashStackEntry& e = pop(st);
    return value_text(u32(e.type), st.data + u32(e.off));
}

// @gow2 0026a5b0
s32 pop_int2(u32 p) {
    FlashStack& st = stack_of(p);
    const FlashStackEntry& e = pop(st);
    return value_int(u32(e.type), st.data + u32(e.off));
}

// @gow2 0026aedc
s32 pop_bool2(u32 p) {
    FlashStack& st = stack_of(p);
    const FlashStackEntry& e = pop(st);
    return value_bool2(u32(e.type), st.data + u32(e.off));
}

}  // namespace

// @gow2 00269388  a sprite hidden: its matrix hook told (1, no matrix), then each child sprite (a depth whose shown
// placement's character is of kind 7)
void sprite_hidden2(u32 s) {
    if (auto hook = *ptr<bfn<void(u32, u32, Mat4*)>>(s + 0x5c)) hook(s, 1, nullptr);
    const u32 def = w32(s + 0x1c);
    const u32 slots = w32(s + 0x28);
    const u32 movie = w32(w32(s + 0x20) + 0xc50);
    for (u32 i = 0; u32(hr(def + 0xa)) > i; ++i) {
        const u32 o = w32(slots + i * 8);
        if (!o) continue;
        const u32 place = w32(slots + i * 8 + 4);
        if (!place) continue;
        const u32 ch = hr(place + 2);
        if (ch == 0) continue;
        if (hr(w32(movie + 4) + ch * 4) == 7) sprite_hidden2(o);
    }
}

namespace {

// @gow2 0026964c  the frame with this label (-1: none)
s32 label_frame2(const char* label, u32 s) {
    const u32 def = w32(s + 0x1c);
    const u32 n = hr(def + 0xc);
    u32 a = w32(def + 4);
    for (u32 i = 0; i < n; ++i, a += 0xc) {
        const u32 name = hr(a + 8);
        if (name == 0xffff) continue;
        const u32 at = name + w32(w32(w32(s + 0x20) + 0xc50) + 0x2c);
        if (at == 0) continue;
        if (std::strcmp(label, cstr(at)) == 0) return s32(u32(hr(a + 4)));
    }
    return -1;
}

// @gow2 00269754  a label's frame, else the text as a 1-based frame number (-1: neither)
s32 label_or_number2(const char* label, u32 s) {
    const s32 f = label_frame2(label, s);
    if (f >= 0) return f;
    const char* end;
    const f32 v = text_to_float2(label, &end);
    if (*end != 0) return -1;
    return fctiwz(v) - 1;
}

// @gow2 002697c8  the sprite placed in s with this instance name
u32 child_named2(const char* name, u32 s) {
    for (s32 i = 0; s32(u32(hr(w32(s + 0x1c) + 0xa))) > i; ++i) {
        const u32 o = w32(w32(s + 0x28) + u32(i) * 8);
        if (!o) continue;
        if (vcall<u32>(ptr<void>(o), 2) && w32(o + 8) && std::strcmp(cstr(w32(o + 8)), name) == 0) return o;
    }
    return 0;
}

// @gow2 002698c0  a sprite variable: 0 and its (text) value, or 1 (none)
s32 vars_get2(u32 vars, const char* name, u32* type, const void** val) {
    for (u32 e = w32(vars); e; e = w32(e + 8)) {
        if (std::strcmp(name, cstr(w32(e))) == 0) {
            *type = kText;
            *val = ptr<const void>(w32(e + 4));
            return 0;
        }
    }
    return 1;
}

// @gow2 00269d98  a sprite variable set (its value kept as text; a new one goes in front)
s32 vars_set2(u32 vars, const char* name, u32 type, const void* v) {
    for (u32 e = w32(vars); e; e = w32(e + 8)) {
        if (std::strcmp(name, cstr(w32(e))) == 0) {
            flash_value_free(ptr<void>(w32(e + 4)));
            wr(e + 4) = addr_of(value_text(type, v));
            return 0;
        }
    }
    const u32 e = addr_of(flash_alloc2(0xc));
    wr(e) = addr_of(value_text(kText, name));
    wr(e + 4) = addr_of(value_text(type, v));
    wr(e + 8) = w32(vars);
    wr(vars) = e;
    return 0;
}

// @gow2 00269eb4  (GOW1 get_property 0x174944) a sprite property in the static values; _totalframes reads the def's
// frame count and depths as one word, _visible is a whole-word bool
void get_property2(u32 s, u32 prop, u32* type, const void** val) {
    TextScratch& t = g_text_scratch;
    auto as_float = [&](u32 off) {
        *type = kFloat;
        t.f = f32(fr(s + off));
        *val = &t.f;
    };
    auto as_bool = [&](u32 v) {
        *type = kBool;
        *reinterpret_cast<be<u32>*>(t.b) = v;
        *val = t.b;
    };
    switch (prop) {
    case 0: as_float(0x3c); break;
    case 1: as_float(0x40); break;
    case 2: as_float(0x44); break;
    case 3: as_float(0x48); break;
    case 4:
        *type = kInt;
        t.i = s32(w32(s + 0x10)) + 1;
        *val = &t.i;
        break;
    case 5:
        *type = kInt;
        *val = ptr<const void>(w32(s + 0x1c) + 8);
        break;
    case 6: as_float(0x54); break;
    case 7: as_bool(w32(s + 0x38)); break;
    case 8: as_float(0x4c); break;
    case 9: as_float(0x50); break;
    case 10: as_float(0x58); break;
    case 11: {   // "/parent/.../name": each sprite up the parents put in front
        *type = kText;
        t.path[0] = 0;
        for (u32 o = w32(s + 4); o; o = w32(o + 4)) {
            if (!vcall<u32>(ptr<void>(o), 2)) continue;
            const char* name = cstr(w32(o + 8));
            const size_t n = std::strlen(name);
            if (t.path[0]) std::memmove(t.path + 1 + n, t.path, std::strlen(t.path));
            t.path[0] = '/';
            std::strcpy(t.path + 1, name);
        }
        const size_t n = std::strlen(t.path);
        t.path[n + 1] = 0;
        t.path[n] = '/';
        std::strcat(t.path, cstr(w32(s + 8)));
        *val = t.path;
        break;
    }
    case 12: as_bool(1); break;
    case 13:
        *type = kText;
        *val = cstr(w32(s + 8));
        break;
    case 14:
        *type = kText;
        t.path[0] = 0;
        *val = t.path;
        break;
    case 15:
        *type = kText;
        std::memcpy(t.path, "Flash Movie", 12);
        *val = t.path;
        break;
    case 16:
        *type = kInt;
        *val = ptr<const void>(w32(s + 0x20) + 0xcb8);
        break;
    case 17: as_bool(0); break;
    case 18:
        *type = kInt;
        t.i = 0;
        *val = &t.i;
        break;
    default: break;
    }
}

// @gow2 0026ad3c  (GOW1 set_property 0x175a30) a sprite property set (the read-only ones ignored; _highquality
// clamped to 0..2); hiding a sprite tells it and its child sprites
void set_property2(u32 s, u32 prop, u32 type, const void* v) {
    switch (prop) {
    case 0: fr(s + 0x3c) = value_float2(type, v); break;
    case 1: fr(s + 0x40) = value_float2(type, v); break;
    case 2: fr(s + 0x44) = value_float2(type, v); break;
    case 3: fr(s + 0x48) = value_float2(type, v); break;
    case 6: fr(s + 0x54) = value_float2(type, v); break;
    case 7: {
        const s32 b = value_bool2(type, v);
        wr(s + 0x38) = u32(b);
        if (b == 0) sprite_hidden2(s);
        break;
    }
    case 8: fr(s + 0x4c) = value_float2(type, v); break;
    case 9: fr(s + 0x50) = value_float2(type, v); break;
    case 10: fr(s + 0x58) = value_float2(type, v); break;
    case 16: {
        s32 q = value_int(type, v);
        if (q > 2) q = 2;
        wr(w32(s + 0x20) + 0xcb8) = u32(q < 0 ? 0 : q);
        break;
    }
    default: break;
    }
}

// @gow2 0026a32c  the variable source whose prefix starts the name
u32 find_source2(u32 p, const char* name) {
    for (u32 s = w32(p + 0xc60); s; s = w32(s + 0x10)) {
        if (std::strncmp(cstr(w32(s + 4)), name, w32(s + 8)) == 0) return s;
    }
    return 0;
}

// @gow2 0026a3c0  (GOW1 get_url 0x174e4c, its arguments the other way round) "FSCommand:<prefix>command" handed
// to that source (vtable slot 2) with the arguments and a new call number; FS_Result__<prefix>_<n> names its result
void get_url2(u32 s, const char* args, const char* url) {
    if (std::strncmp(url, "FSCommand:", 10) != 0) return;
    const char* cmd = url + 10;
    const u32 p = w32(s + 0x20);
    const u32 src = find_source2(p, cmd);
    if (!src) return;
    wr(src + 0xc) = w32(src + 0xc) + 1;
    wr(p + 0xcb4) = s;
    vcall<void>(ptr<void>(src), 2, cmd + w32(src + 8), args, s32(w32(src + 0xc)));
    wr(w32(s + 0x20) + 0xcb4) = 0;
    std::sprintf(g_text_scratch.fs_result, "FS_Result__%s_%d", cstr(w32(src + 4)), s32(w32(src + 0xc)));
}

// @gow2 0026a5ec  a target path from sprite o: empty is o; "/..." and "_level<n>..." start at the root;
// then each '/' part: ".." the parent, "." stays, else the child of that name (0 when one is missing)
u32 resolve2(const char* path, u32 o) {
    const u32 p = w32(o + 0x20);
    u32 s = o;
    if (!path || *path == 0) return s;
    const char* rest = path;
    bool from_root = *path == '/';
    if (!from_root && sdk::strnicmp(path, "_level", 6) == 0) {
        rest = path + 6;
        while (*rest != 0 && *rest != '/') ++rest;
        from_root = true;
    }
    if (from_root) {
        s = w32(p + 0xc54);
        if (!s) return 0;
    }
    char buf[0x100];
    std::strncpy(buf, rest, 0xff);
    buf[0xff] = 0;
    for (char* tok = std::strtok(buf, "/"); tok; tok = std::strtok(nullptr, "/")) {
        if (std::strcmp(tok, "..") == 0) {
            s = sprite_of2(w32(s + 4));
        } else if (std::strcmp(tok, ".") != 0) {
            s = child_named2(tok, s);
        }
        if (!s) return 0;
    }
    return s;
}

// @gow2 0026a790  the first n characters as a target path
u32 resolve_n2(const char* src, s32 n, u32 o) {
    char buf[0x48];
    std::strncpy(buf, src, u32(n));
    buf[n] = 0;
    return resolve2(buf, o);
}

}  // namespace

// label_frame2 for the other flash files (flash_inst2.cpp)
s32 flash_label_frame2(const char* label, u32 clip) { return label_frame2(label, clip); }

// @gow2 0026a9a8  (GOW1 get_variable 0x175294) a variable ("target:name" from that sprite): FS_Result (the last
// command's result name), FS_Result__<prefix>_<n> (the source's result n, vtable slot 3), a source's (slot 0), else the
// sprite's own; 0 and the value, or 1 (none)
s32 get_variable2(u32 s, const char* name, u32* type, const void** val) {
    if (name[0] == 'F' && std::strncmp(name, "FS_Result", 9) == 0) {
        const s32 n = s32(std::strlen(name));
        if (n == 9) {
            *type = kText;
            *val = g_text_scratch.fs_result;
            return 0;
        }
        if (n > 0xb) {
            const char* pre = name + 0xb;
            if (const u32 src = find_source2(w32(s + 0x20), pre)) {
                const s32 id = s32(std::strtol(pre + w32(src + 8) + 1, nullptr, 10));
                const void* res = vcall<const void*>(ptr<void>(src), 3, id);
                *type = kText;
                *val = res;
                return 0;
            }
        }
    }
    if (const char* colon = std::strchr(name, ':')) {
        s = resolve_n2(name, s32(colon - name), s);
        if (!s) return 1;
        name = colon + 1;
    }
    const u32 src = find_source2(w32(s + 0x20), name);
    if (!src) return vars_get2(s + 0x24, name, type, val);
    wr(w32(s + 0x20) + 0xcb4) = s;
    const s32 r = vcall<s32>(ptr<void>(src), 0, name + w32(src + 8), type, val);
    wr(w32(s + 0x20) + 0xcb4) = 0;
    return r;
}

// @gow2 0026a808  (GOW1 set_variable 0x1756b0) a variable set ("target:name"; a source's through slot 1;
// FS_Result... can't be set); 1: not set
s32 set_variable2(u32 s, const char* name, u32 type, const void* v) {
    if (name[0] == 'F' && std::strncmp(name, "FS_Result", 9) == 0) return 1;
    if (const char* colon = std::strchr(name, ':')) {
        s = resolve_n2(name, s32(colon - name), s);
        name = colon + 1;
        if (!s) return 1;
    }
    const u32 src = find_source2(w32(s + 0x20), name);
    if (!src) return vars_set2(s + 0x24, name, type, v);
    wr(w32(s + 0x20) + 0xcb4) = s;
    const s32 r = vcall<s32>(ptr<void>(src), 1, name + w32(src + 8), s32(type), v);
    wr(w32(s + 0x20) + 0xcb4) = 0;
    return r;
}

namespace {

// a sprite's frame command (16 bits at +0x18): keep bit 7, set the rest
void set_cmd(u32 t, u32 v) { hr(t + 0x18) = u16((u32(hr(t + 0x18)) & 0x80) | v); }

// "target:label" split: the target (from the sprite the actions run in) and where the label starts
u32 split_target(char* s, u32 target, u32 sprite, const char** label) {
    *label = s;
    if (const char* colon = std::strchr(s, ':')) {
        *label = colon + 1;
        return resolve_n2(s, s32(colon - s), sprite);
    }
    return target;
}

}  // namespace

// @gow2 0026af18  (GOW1 flash_run_action 0x175c04) one action list run in the object's sprite
void flash_run_action2(u32 code, u32 obj) {
    const u32 sprite = sprite_of2(obj);
    const u32 p = w32(sprite + 0x20);
    const u32 movie = w32(p + 0xc50);
    FlashStack& st = stack_of(p);
    u32 target = sprite;
    u32 at = code;
    for (;;) {
        const u8 op = *ptr<u8>(at);
        if (op == 0) return;
        ++at;
        switch (op) {
        case 0x04:   // NextFrame
            if (target) {
                const s32 f = s32(w32(target + 0x10)) + 1;
                if (u32(hr(w32(target + 0x1c) + 8)) > u32(f)) {
                    wr(target + 0x14) = u32(f);
                    if (!w32(target + 0xc)) hr(target + 0x18) = 0x82;
                }
            }
            break;
        case 0x05:   // PrevFrame
            if (target && w32(target + 0x10) != 0) {
                wr(target + 0x14) = w32(target + 0x10) - 1;
                if (!w32(target + 0xc)) hr(target + 0x18) = 0x82;
            }
            break;
        case 0x06:   // Play
            if (target) set_cmd(target, 1);
            break;
        case 0x07:   // Stop
            if (target) set_cmd(target, 2);
            break;
        case 0x08:   // ToggleQuality
            wr(p + 0xcb8) = w32(p + 0xcb8) ? 0 : 2;
            break;
        case 0x0a: {   // Add
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            push_float(st, b + a);
            break;
        }
        case 0x0b: {   // Subtract
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            push_float(st, a - b);
            break;
        }
        case 0x0c: {   // Multiply
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            push_float(st, b * a);
            break;
        }
        case 0x0d: {   // Divide
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            if (b == 0.0f) push_text(st, "#ERROR#", 8);
            else push_float(st, a / b);
            break;
        }
        case 0x0e: {   // Equals: within 1e-6
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            const f32 d = a - b;
            u32 r = 0;
            if (!(d <= -1e-6f)) r = d >= 1e-6f ? 0 : 1;
            push_bool(st, r);
            break;
        }
        case 0x0f: {   // Less
            const f32 b = pop_float2(p);
            const f32 a = pop_float2(p);
            push_bool(st, b > a ? 1 : 0);
            break;
        }
        case 0x10: {   // And
            const s32 b = pop_bool2(p);
            const s32 a = pop_bool2(p);
            push_bool(st, a ? u32(b != 0) : 0);
            break;
        }
        case 0x11: {   // Or
            const s32 b = pop_bool2(p);
            const s32 a = pop_bool2(p);
            push_bool(st, (a | b) != 0);
            break;
        }
        case 0x12:   // Not
            push_bool(st, pop_bool2(p) == 0);
            break;
        case 0x13: {   // StringEquals
            char* a = pop_text2(p);
            char* b = pop_text2(p);
            push_bool(st, std::strcmp(b, a) == 0);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x14: {   // StringLength
            char* s = pop_text2(p);
            push_float(st, f32(u32(std::strlen(s))));
            flash_value_free(s);
            break;
        }
        case 0x15: {   // StringExtract (1-based)
            const f32 cntf = pop_float2(p);
            const f32 idxf = pop_float2(p);
            char* s = pop_text2(p);
            const s32 n = s32(std::strlen(s));
            s32 cnt = fctiwz(cntf);
            s32 idx;
            if (cnt != 0 && n >= (idx = fctiwz(idxf))) {
                if (idx <= 0) idx = 1;
                const s32 left = n - idx + 1;
                if (cnt < 0 || cnt > left) cnt = left;
                const s32 m = cnt + 1;
                auto* c = static_cast<char*>(value_alloc(m));
                std::strncpy(c, s + idx - 1, u32(cnt));
                c[cnt] = 0;
                push_text(st, c, m);
                flash_value_free(c);
            } else {
                push_text(st, "", 1);
            }
            flash_value_free(s);
            break;
        }
        case 0x17:   // Pop
            pop(st);
            break;
        case 0x18:   // ToInteger
            push_float(st, f32(fctiwz(pop_float2(p))));
            break;
        case 0x1c: {   // GetVariable ("" when there is no target)
            u32 type = kText;
            const void* val = "";
            const FlashStackEntry& e = pop(st);
            if (target) get_variable2(target, reinterpret_cast<const char*>(st.data + u32(e.off)), &type, &val);
            push_value(st, type, val);
            break;
        }
        case 0x1d: {   // SetVariable
            const FlashStackEntry& ve = pop(st);
            const u32 vtype = ve.type;
            const u32 voff = ve.off;
            const u32 noff = pop(st).off;
            if (target) set_variable2(target, reinterpret_cast<const char*>(st.data + noff), vtype, st.data + voff);
            break;
        }
        case 0x20: {   // SetTarget2 (the value's data taken as the path, whatever its type)
            const FlashStackEntry& e = pop(st);
            target = resolve2(reinterpret_cast<const char*>(st.data + u32(e.off)), sprite);
            break;
        }
        case 0x21: {   // StringAdd
            char* a = pop_text2(p);
            char* b = pop_text2(p);
            const s32 nb = s32(std::strlen(b));
            const s32 n = nb + (s32(std::strlen(a)) + 1);
            auto* c = static_cast<char*>(value_alloc(n));
            std::strcpy(c, b);
            std::strcpy(c + nb, a);
            push_text(st, c, n);
            flash_value_free(c);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x22: {   // GetProperty (nothing pushed when the target is missing)
            const f32 prop = pop_float2(p);
            char* name = pop_text2(p);
            if (const u32 t = resolve2(name, sprite)) {
                u32 type = kText;   // (the PS3 leaves the frame's old values for an unknown property)
                const void* val = "";
                get_property2(t, u32(fctiwz(prop)), &type, &val);
                push_value(st, type, val);
            }
            flash_value_free(name);
            break;
        }
        case 0x23: {   // SetProperty
            char* v = pop_text2(p);
            const f32 prop = pop_float2(p);
            char* name = pop_text2(p);
            if (const u32 t = resolve2(name, sprite)) set_property2(t, u32(fctiwz(prop)), kText, v);
            flash_value_free(name);
            flash_value_free(v);
            break;
        }
        case 0x26:   // Trace
            flash_value_free(pop_text2(p));
            break;
        case 0x29: {   // StringLess
            char* a = pop_text2(p);
            char* b = pop_text2(p);
            push_bool(st, std::strcmp(b, a) < 0);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x30: {   // RandomNumber
            const s32 n = fctiwz(pop_float2(p));
            push_float(st, f32(u32(rng_below(&g_rng, u32(n)))));
            break;
        }
        case 0x32: {   // CharToAscii
            char* s = pop_text2(p);
            push_float(st, f32(s8(s[0])));
            flash_value_free(s);
            break;
        }
        case 0x33: {   // AsciiToChar
            alignas(4) char b[2] = {char(fctiwz(pop_float2(p))), 0};
            push_text(st, b, 2);
            break;
        }
        case 0x34: {   // GetTime: ms since the player started (GOW1 flash_clock inlined)
            const u32 t = u32(ps2clock::cycles() >> 9);
            auto& c = ps2clock::g_clock;
            if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
            c.counters.a = t;
            const u32 ms = u32((u64(t) + u64(c.total_a)) / 0x24a);
            push_float(st, f32(u32(ms - w32(p + 0xc6c))));
            break;
        }
        case 0x81: {   // GotoFrame
            const u32 f = le16(at);
            at += 2;
            if (target) {
                hr(target + 0x18) = 0x82;
                wr(target + 0x14) = f;
            }
            break;
        }
        case 0x83: {   // GetURL
            const u32 url = read_text2(&at, movie);
            const u32 args = read_text2(&at, movie);
            if (target) get_url2(target, cstr(args), cstr(url));
            break;
        }
        case 0x8b:   // SetTarget
            target = resolve2(cstr(read_text2(&at, movie)), sprite);
            break;
        case 0x8c: {   // GoToLabel
            const char* label = cstr(read_text2(&at, movie));
            if (target) {
                const s32 f = label_frame2(label, target);
                if (f >= 0) {
                    wr(target + 0x14) = u32(f);
                    hr(target + 0x18) = 0x82;
                }
            }
            break;
        }
        case 0x96: {   // Push: one value, text (a string offset) or (any other type) a little-endian float
            const u8 type = *ptr<u8>(at);
            ++at;
            if (type == 0) {
                const char* s = cstr(read_text2(&at, movie));
                // (no string, 0xffff, would make the PS3 take the length of address 0)
                push_text(st, s, s ? s32(std::strlen(s) + 1) : 1);
            } else {
                const u32 bits = le16(at) | le16(at + 2) << 16;
                at += 4;
                push_float(st, std::bit_cast<f32>(bits));
            }
            break;
        }
        case 0x99:   // Jump
            at += 2 + u32(s32(s16(u16(le16(at)))));
            break;
        case 0x9a: {   // GetURL2
            char* a = pop_text2(p);
            char* b = pop_text2(p);
            if (target) get_url2(target, b, a);   // (the first popped is the URL, as in GOW1)
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x9d: {   // If
            const s32 off = s16(u16(le16(at)));
            at += 2;
            if (pop_bool2(p)) at += u32(off);
            break;
        }
        case 0x9e: {   // Call: a frame's actions run now in that sprite
            char* s = pop_text2(p);
            const char* label;
            const u32 t = split_target(s, target, sprite, &label);
            if (t) {
                const s32 f = label_or_number2(label, t);
                const u32 def = w32(t + 0x1c);
                if (f >= 0 && s32(u32(hr(def + 8))) > f) {
                    u32 a = w32(def + 4);
                    for (u32 i = 0, n = hr(def + 0xc); i < n; ++i, a += 0xc) {
                        const s32 fr_ = s32(u32(hr(a + 4)));
                        if (f < fr_) break;
                        if (f != fr_) continue;
                        for (u32 j = 0; u32(hr(a + 6)) > j; ++j) flash_run_action2(w32(w32(a) + j * 8), t);
                        break;
                    }
                }
            }
            flash_value_free(s);
            break;
        }
        case 0x9f: {   // GotoFrame2 (bit 0 of the flag: play)
            const u8 play = *ptr<u8>(at);
            ++at;
            char* s = pop_text2(p);
            const char* label;
            const u32 t = split_target(s, target, sprite, &label);
            if (t) {
                const s32 f = label_or_number2(label, t);
                if (f >= 0) {
                    wr(t + 0x14) = u32(f);
                    hr(t + 0x18) = u16(0x81 + (u32(play - 1) >> 31));
                }
            }
            flash_value_free(s);
            break;
        }
        default:   // the rest: nothing (the op code alone skipped)
            break;
        }
    }
}

}  // namespace gowc::engine
