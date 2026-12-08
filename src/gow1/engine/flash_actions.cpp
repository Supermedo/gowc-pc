// SuperMedo God of War Collection PC - decompiled GOW1: the Flash action interpreter. A frame's (or a
// button's) action code is SWF 4 actions: a byte code, from 0x80 a little-endian u16 length and that many
// bytes of data, ending at a 0 code. Values go through the player's value stack (FlashStack); text values
// popped are copies in the flash pools, freed after use. Variables are a sprite's own (a 0x165-bucket
// table of text values) unless a variable source's prefix claims the name ("PS2_" goes to the game);
// "FSCommand:" URLs go to the source named after it. A target path ("/a/b", "..", "_level0/...") names a
// sprite from the root or from the sprite the actions run in.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/engine/flash_values.h"
#include "gow1/core/ps2clock.h"
#include "gow1/engine/flash_movie.h"
#include "gow1/engine/flash_player.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_0069e7e8[0x40];   // +0x30 the variable tables' pool
}

namespace gowc::engine {

namespace {

enum : u32 { kText = 0, kFloat = 1, kBool = 5, kInt = 7 };

// fctiwz: toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}

u32 is_sprite(FlashObj* o) { return reinterpret_cast<u32 (*const*)(FlashObj*)>(o->vt.get())[2](o); }

FlashStackEntry& pop(FlashStack& st) {
    st.count = s32(st.count) - 1;
    FlashStackEntry& e = st.e[s32(st.count)];
    st.top = u32(e.off);
    return e;
}

// push_entry / push_data: moved to src/engine/engine/flash_values.cpp

// float_to_text 0x173a74: moved to src/engine/engine/flash_values.cpp (GOW2 0x268c9c)

// @gow1 00173bb4  text to a float: an optional '-', digits, then '.' and decimals (nothing else checked)
f32 text_to_float(const char* s) {
    bool neg = false;
    if (*s == '-') {
        neg = true;
        ++s;
    }
    f32 f = 0.0f;
    s8 c = s8(*s);
    if (c == 0) return neg ? -f : f;
    if (c != '.') {
        for (;;) {
            const s32 dgt = c - 0x30;
            c = s8(*++s);
            f = std::fmaf(f, 10.0f, f32(dgt));
            if (c == 0) return neg ? -f : f;
            if (c == '.') break;
        }
    }
    f32 frac = 0.0f;
    const char* q = s;
    s8 ch = s8(*++q);
    if (ch != 0) {
        u32 n = 0;
        f32 div = 1.0f;
        do {
            div = div * 10.0f;
            n = n * 10 + u32(s32(ch)) - 0x30;
            ch = s8(*++q);
        } while (ch != 0);
        frac = f32(s32(n)) / div;
    }
    f = f + frac;
    return neg ? -f : f;
}

// @gow1 00173cac  the text at *pos; *pos moves past its terminator, *len (if given) counts it
const char* read_text(u8** pos, u32* len) {
    u8* const start = *pos;
    u8* p = start;
    while (*p++ != 0) {}
    *pos = p;
    if (len) *len = u32(p - start);
    return reinterpret_cast<const char*>(start);
}

}  // namespace

// @gow1 00173cec  a value as a float (text parsed, a bool 0 / 1, anything else 0)
f32 value_float(u32 type, const void* v) {
    switch (s32(type)) {
    case kFloat: return *static_cast<const be<f32>*>(v);
    case kBool: return u32(*static_cast<const be<u32>*>(v)) ? 1.0f : 0.0f;
    case kText: return text_to_float(static_cast<const char*>(v));
    case kInt: return f32(s32(*static_cast<const be<s32>*>(v)));
    default: return 0.0f;
    }
}

namespace {

// @gow1 00173d74  a variable name's bucket
u32 var_hash(const char* s) {
    u32 h = 0;
    for (; *s; ++s) h = h * 31 + u8(*s);
    return h % 0x165;
}

// push_bool 0x173dc0, push_float 0x173e1c, push_text 0x173ed4: moved to src/engine/engine/flash_values.cpp
//

// @gow1 00173fdc
f32 pop_float(FlashPlayer* p) {
    const FlashStackEntry& e = pop(p->stack);
    return value_float(u32(e.type), p->stack.data + u32(e.off));
}

}  // namespace

// value_alloc 0x17419c: moved to src/engine/engine/flash_values.cpp

namespace {

}  // namespace

// @gow1 001741c8  the frame with this label (-1: none)
s32 label_frame(const char* label, FlashSprite* s) {
    const FlashSpriteDef* def = s->def.get();
    const u32 n = def->labels;
    const FlashFrameActions* a = def->actions.get();
    for (u32 i = 0; i < n; ++i, ++a) {
        const u32 name = a->label;
        if (name == 0xffff) continue;
        const u32 at = name + addr_of(s->player->movie->p10.get());
        if (at == 0) continue;
        if (std::strcmp(label, ptr<const char>(at)) == 0) return s32(u32(a->frame));
    }
    return -1;
}

namespace {

// @gow1 001742d0  a label's frame, else the text as a 1-based frame number (0 at least)
s32 label_or_number(const char* label, FlashSprite* s) {
    const s32 f = label_frame(label, s);
    if (f >= 0) return f;
    const s32 n = fctiwz(text_to_float(label)) - 1;
    return n < 0 ? 0 : n;
}

// @gow1 0017434c  the sprite placed in s with this instance name
FlashSprite* child_named(const char* name, FlashSprite* s) {
    for (s32 i = 0; s32(u32(s->def->depths)) > i; ++i) {
        FlashObj* o = s->slots.get()[i].obj.get();
        if (!o || !is_sprite(o)) continue;
        auto* c = static_cast<FlashSprite*>(o);
        if (c->name && std::strcmp(c->name.get(), name) == 0) return c;
    }
    return nullptr;
}

// @gow1 00174444  a sprite variable: 0 and its (text) value, or 1 (none)
s32 vars_get(bep<void>* vars, const char* name, u32* type, const void** val) {
    auto* table = static_cast<bep<FlashVar>*>(vars->get());
    if (!table) return 1;
    for (FlashVar* e = table[var_hash(name)].get(); e; e = e->next.get()) {
        if (std::strcmp(name, e->name.get()) == 0) {
            *type = kText;
            *val = e->value.get();
            return 0;
        }
    }
    return 1;
}

// push_value 0x17462c: moved to src/engine/engine/flash_values.cpp

}  // namespace

// value_text 0x17480c: moved to src/engine/engine/flash_values.cpp

namespace {

// @gow1 00174908
char* pop_text(FlashPlayer* p) {
    const FlashStackEntry& e = pop(p->stack);
    return value_text(u32(e.type), p->stack.data + u32(e.off));
}

// @gow1 00174944  a sprite property (_x, _y, _xscale, _yscale, _currentframe, _totalframes, _alpha,
// _visible, _width, _height, _rotation, _target, _framesloaded, _name, _droptarget, _url, _highquality,
// _focusrect, _soundbuftime) in the static values
void get_property(FlashSprite* s, u32 prop, u32* type, const void** val) {
    TextScratch& t = g_text_scratch;
    auto as_float = [&](f32 v) {
        *type = kFloat;
        t.f = v;
        *val = &t.f;
    };
    auto as_bool = [&](u8 v) {
        *type = kBool;
        t.b[0] = v;
        *val = t.b;
    };
    switch (prop) {
    case 0: as_float(s->x); break;
    case 1: as_float(s->y); break;
    case 2: as_float(s->xscale); break;
    case 3: as_float(s->yscale); break;
    case 4:
        *type = kInt;
        t.i = s32(s->frame) + 1;
        *val = &t.i;
        break;
    case 5:   // the definition itself: its first word read as the int
        *type = kInt;
        *val = s->def.get();
        break;
    case 6: as_float(s->alpha); break;
    case 7: as_bool(u8(u32(s->visible))); break;
    case 8: as_float(s->_48); break;
    case 9: as_float(s->_4c); break;
    case 10: as_float(s->rotation); break;
    case 11: {   // "/parent/.../name": each sprite up the parents put in front (strcpy ends the text there)
        *type = kText;
        t.path[0] = 0;
        for (FlashObj* o = s->parent.get(); o; o = o->parent.get()) {
            if (!is_sprite(o)) continue;
            const char* name = static_cast<FlashSprite*>(o)->name.get();
            const size_t n = std::strlen(name);
            if (t.path[0]) std::memmove(t.path + 1 + n, t.path, std::strlen(t.path));
            t.path[0] = '/';
            std::strcpy(t.path + 1, name);
        }
        const size_t n = std::strlen(t.path);
        t.path[n + 1] = 0;
        t.path[n] = '/';
        std::strcat(t.path, s->name.get());
        *val = t.path;
        break;
    }
    case 12: as_bool(1); break;
    case 13:
        *type = kText;
        *val = s->name.get();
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
        *val = &s->player->_d34;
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

// @gow1 00174db8  the variable source whose prefix starts the name
FlashVarSource* find_source(FlashPlayer* p, const char* name) {
    for (FlashVarSource* s = p->sources.get(); s; s = s->next.get()) {
        if (std::strncmp(s->prefix.get(), name, u32(s->prefix_len)) == 0) return s;
    }
    return nullptr;
}

// @gow1 00174e4c  "FSCommand:<prefix>command" handed to that source (vtable slot 2) with the arguments and
// a new call number; FS_Result__<prefix>_<n> names its result
void get_url(FlashSprite* s, const char* url, const char* args) {
    const s32 r = std::strncmp(url, "FSCommand:", 10);
    if (r != 0) return;
    const char* cmd = url + 10;
    FlashVarSource* src = find_source(s->player.get(), cmd);
    if (!src) return;
    src->_0c = u32(src->_0c) + 1;
    s->player->_d30 = addr_of(s);
    vcall<void>(src, 2, cmd + u32(src->prefix_len), args, s32(u32(src->_0c)));
    s->player->_d30 = u32(r);
    std::sprintf(g_text_scratch.fs_result, "FS_Result__%s_%d", src->prefix.get(), s32(u32(src->_0c)));
}

}  // namespace

// value_int 0x174f74: moved to src/engine/engine/flash_values.cpp

namespace {

// @gow1 0017503c
s32 pop_int(FlashPlayer* p) {
    const FlashStackEntry& e = pop(p->stack);
    return value_int(u32(e.type), p->stack.data + u32(e.off));
}

// @gow1 00175078  a target path from sprite o: empty is o; "/..." and "_level<n>..." start at the root;
// then each '/' part: ".." the parent, "." stays, else the child of that name (null when one is missing)
FlashSprite* resolve(const char* path, FlashSprite* o) {
    FlashPlayer* const p = o->player.get();
    FlashSprite* s = o;
    if (!path || *path == 0) return s;
    const char* rest = path;
    if (*path == '/') {
        s = p->root.get();
        if (!s) return nullptr;
    } else if (sdk::strnicmp(path, "_level", 6) == 0) {
        const char* q = path + 6;
        while (*q != 0 && *q != '/') ++q;
        s = p->root.get();
        if (!s) return nullptr;
        rest = q;
    }
    char buf[0x100];
    std::strncpy(buf, rest, 0xff);
    buf[0xff] = 0;
    for (char* tok = std::strtok(buf, "/"); tok; tok = std::strtok(nullptr, "/")) {
        if (std::strcmp(tok, "..") == 0) {
            s = sprite_of(s->parent.get());
        } else if (std::strcmp(tok, ".") != 0) {
            s = child_named(tok, s);
        }
        if (!s) return nullptr;
    }
    return s;
}

// @gow1 0017521c @gow2-open 0026a790  the first n characters as a target path
FlashSprite* resolve_n(const char* src, s32 n, FlashSprite* o) {
    char buf[0x70];
    std::strncpy(buf, src, u32(n));
    buf[n] = 0;
    return resolve(buf, o);
}

}  // namespace

// @gow1 00175294  a variable ("target:name" from that sprite): FS_Result (the last command's result name),
// FS_Result__<prefix>_<n> (the source's result n, vtable slot 3), a source's (slot 0), else the sprite's
// own; 0 and the value, or 1 (none)
s32 get_variable(FlashSprite* s, const char* name, u32* type, const void** val) {
    if (name[0] == 'F') {
        const s32 r = std::strncmp(name, "FS_Result", 9);
        if (r == 0) {
            const s32 n = s32(std::strlen(name));
            if (n == 9) {
                *type = u32(r);
                *val = g_text_scratch.fs_result;
                return 0;
            }
            if (n > 0xb) {
                const char* pre = name + 0xb;
                FlashVarSource* src = find_source(s->player.get(), pre);
                if (src) {
                    const s32 id = s32(std::strtol(pre + u32(src->prefix_len) + 1, nullptr, 10));
                    const void* res = vcall<const void*>(src, 3, id);
                    *type = u32(r);
                    *val = res;
                    return 0;
                }
            }
        }
    }
    if (const char* colon = std::strchr(name, ':')) {
        s = resolve_n(name, s32(colon - name), s);
        if (!s) return 1;
        name = colon + 1;
    }
    FlashVarSource* src = find_source(s->player.get(), name);
    if (!src) return vars_get(&s->vars, name, type, val);
    s->player->_d30 = addr_of(s);
    const s32 r = vcall<s32>(src, 0, name + u32(src->prefix_len), type, val);
    s->player->_d30 = 0;
    return r;
}

namespace {

// @gow1 00175500  a sprite variable set (its value kept as text; the table made on the first one)
s32 vars_set(bep<void>* vars, const char* name, u32 type, const void* v) {
    if (!vars->get()) {
        auto* t = static_cast<bep<FlashVar>*>(
            mem::pool_alloc(reinterpret_cast<bep<mem::Pool>*>(g_0069e7e8 + 0x30)->get()));
        *vars = t;
        for (u32 i = 0; i < 0x165; ++i) static_cast<bep<FlashVar>*>(vars->get())[i] = nullptr;
    }
    const u32 h = var_hash(name);
    auto* table = static_cast<bep<FlashVar>*>(vars->get());
    for (FlashVar* e = table[h].get(); e; e = e->next.get()) {
        if (std::strcmp(name, e->name.get()) == 0) {
            flash_value_free(e->value.get());
            e->value = value_text(type, v);
            return 0;
        }
    }
    auto* e = static_cast<FlashVar*>(flash_alloc(0xc));
    e->name = value_text(kText, name);
    e->value = value_text(type, v);
    e->next = static_cast<bep<FlashVar>*>(vars->get())[h];
    static_cast<bep<FlashVar>*>(vars->get())[h] = e;
    return 0;
}

}  // namespace

// @gow1 001756b0  a variable set ("target:name"; a source's through slot 1; FS_Result... can't be set);
// 1: not set
s32 set_variable(FlashSprite* s, const char* name, u32 type, const void* v) {
    if (name[0] == 'F' && std::strncmp(name, "FS_Result", 9) == 0) return 1;
    if (const char* colon = std::strchr(name, ':')) {
        s = resolve_n(name, s32(colon - name), s);
        name = colon + 1;
        if (!s) return 1;
    }
    FlashVarSource* src = find_source(s->player.get(), name);
    if (!src) return vars_set(&s->vars, name, type, v);
    s->player->_d30 = addr_of(s);
    const s32 r = vcall<s32>(src, 1, name + u32(src->prefix_len), s32(type), v);
    s->player->_d30 = 0;
    return r;
}

namespace {

// @gow1 0017590c  a value as a bool ("true" / "false" any case, else the number; a bool's low byte)
u8 value_bool(u32 type, const void* v) {
    switch (s32(type)) {
    case kFloat: return *static_cast<const be<f32>*>(v) == 0.0f ? 0 : 1;
    case kBool: return static_cast<const u8*>(v)[3];
    case kText: {
        const char* s = static_cast<const char*>(v);
        if (sdk::stricmp(s, "true") == 0) return 1;
        if (sdk::stricmp(s, "false") == 0) return 0;
        return text_to_float(s) == 0.0f ? 0 : 1;
    }
    case kInt: return s32(*static_cast<const be<s32>*>(v)) != 0;
    default: return 0;
    }
}

// @gow1 00175a30  a sprite property set (the read-only ones ignored; _highquality clamped to 0..2)
void set_property(FlashSprite* s, u32 prop, u32 type, const void* v) {
    switch (prop) {
    case 0: s->x = value_float(type, v); break;
    case 1: s->y = value_float(type, v); break;
    case 2: s->xscale = value_float(type, v); break;
    case 3: s->yscale = value_float(type, v); break;
    case 6: s->alpha = value_float(type, v); break;
    case 7: s->visible = value_bool(type, v); break;
    case 8: s->_48 = value_float(type, v); break;
    case 9: s->_4c = value_float(type, v); break;
    case 10: s->rotation = value_float(type, v); break;
    case 16: {
        s32 q = value_int(type, v);
        if (q > 2) q = 2;
        s->player->_d34 = u32(q < 0 ? 0 : q);
        break;
    }
    default: break;
    }
}

// @gow1 00175ba8
u8 pop_bool(FlashPlayer* p) {
    const FlashStackEntry& e = pop(p->stack);
    return value_bool(u32(e.type), p->stack.data + u32(e.off));
}

s16 le16(const u8* b) { return s16(u16(b[0] | b[1] << 8)); }

}  // namespace

// flash_value_free 0x174080: moved to src/engine/engine/flash_values.cpp

// @gow1 00175c04  one action list run in o's sprite
void flash_run_action(u8* code, FlashObj* o) {
    FlashSprite* const sprite = sprite_of(o);
    FlashPlayer* const p = sprite->player.get();
    FlashStack& st = p->stack;
    FlashSprite* target = sprite;
    u8* at = code;
    while (*at != 0) {
        const u8 op = *at;
        u8* pos = at + 1;
        u32 len = 0;
        if (s8(op) < 0) {
            len = u16(pos[0] | pos[1] << 8);
            pos += 2;
        }
        at = pos + len;
        switch (op) {
        case 0x04:   // NextFrame
            if (target) {
                const s32 f = s32(target->frame) + 1;
                if (u32(u32(target->def->frames)) > u32(f)) {
                    target->next = f;
                    if (!u32(target->playing)) target->cmd = 0x82;
                }
            }
            break;
        case 0x05:   // PrevFrame
            if (target && s32(target->frame) != 0) {
                target->next = s32(target->frame) - 1;
                if (!u32(target->playing)) target->cmd = 0x82;
            }
            break;
        case 0x06:   // Play
            if (target) target->cmd = (u32(target->cmd) & 0x80) | 1;
            break;
        case 0x07:   // Stop
            if (target) target->cmd = (u32(target->cmd) & 0x80) | 2;
            break;
        case 0x08:   // ToggleQuality
            p->_d34 = u32(p->_d34) ? 0 : 2;
            break;
        case 0x0a: {   // Add
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            push_float(st, b + a);
            break;
        }
        case 0x0b: {   // Subtract
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            push_float(st, a - b);
            break;
        }
        case 0x0c: {   // Multiply
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            push_float(st, b * a);
            break;
        }
        case 0x0d: {   // Divide
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            if (b == 0.0f) push_text(st, "#ERROR#", 8);
            else push_float(st, a / b);
            break;
        }
        case 0x0e: {   // Equals: within 1e-6
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            const f32 d = a - b;
            u32 r = 0;
            if (!(d <= std::bit_cast<f32>(0xb58637bdu))) r = d >= std::bit_cast<f32>(0x358637bdu) ? 0 : 1;
            push_bool(st, r);
            break;
        }
        case 0x0f: {   // Less
            const f32 b = pop_float(p);
            const f32 a = pop_float(p);
            push_bool(st, b > a ? 1 : 0);
            break;
        }
        case 0x10: {   // And
            const u8 b = pop_bool(p);
            const u8 a = pop_bool(p);
            push_bool(st, a ? u32(b != 0) : 0);
            break;
        }
        case 0x11: {   // Or
            const u8 b = pop_bool(p);
            const u8 a = pop_bool(p);
            push_bool(st, u8(a | b) != 0);
            break;
        }
        case 0x12:   // Not
            push_bool(st, pop_bool(p) == 0);
            break;
        case 0x13: {   // StringEquals
            char* a = pop_text(p);
            char* b = pop_text(p);
            push_bool(st, std::strcmp(b, a) == 0);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x14: {   // StringLength
            char* s = pop_text(p);
            push_float(st, f32(s64(std::strlen(s))));
            flash_value_free(s);
            break;
        }
        case 0x15: {   // StringExtract (1-based)
            const f32 cntf = pop_float(p);
            const f32 idxf = pop_float(p);
            char* s = pop_text(p);
            const s32 n = s32(std::strlen(s));
            s32 cnt = fctiwz(cntf);
            s32 idx;
            if (cnt != 0 && n >= (idx = fctiwz(idxf))) {
                if (idx <= 0) idx = 1;
                if (cnt < 0) {
                    cnt = n - idx + 1;
                } else {
                    const s32 left = n - idx + 1;
                    if (cnt > left) cnt = left;
                }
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
            push_float(st, f32(fctiwz(pop_float(p))));
            break;
        case 0x1c: {   // GetVariable ("" when there is no target)
            u32 type = kText;
            const void* val = "";
            const FlashStackEntry& e = pop(st);
            if (target) get_variable(target, reinterpret_cast<const char*>(st.data + u32(e.off)), &type, &val);
            push_value(st, type, val);
            break;
        }
        case 0x1d: {   // SetVariable
            const FlashStackEntry& ve = pop(st);
            const u32 vtype = ve.type;
            const u32 voff = ve.off;
            const u32 noff = pop(st).off;
            if (target) set_variable(target, reinterpret_cast<const char*>(st.data + noff), vtype, st.data + voff);
            break;
        }
        case 0x20: {   // SetTarget2 (the value's data taken as the path, whatever its type)
            const FlashStackEntry& e = pop(st);
            target = resolve(reinterpret_cast<const char*>(st.data + u32(e.off)), sprite);
            break;
        }
        case 0x21: {   // StringAdd
            char* a = pop_text(p);
            char* b = pop_text(p);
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
            const s32 prop = pop_int(p);
            char* name = pop_text(p);
            if (FlashSprite* t = resolve(name, sprite)) {
                u32 type = kText;   // (the PS3 leaves the frame's old values for an unknown property)
                const void* val = "";
                get_property(t, u32(prop), &type, &val);
                push_value(st, type, val);
            }
            flash_value_free(name);
            break;
        }
        case 0x23: {   // SetProperty
            char* v = pop_text(p);
            const s32 prop = pop_int(p);
            char* name = pop_text(p);
            if (FlashSprite* t = resolve(name, sprite)) set_property(t, u32(prop), kText, v);
            flash_value_free(name);
            flash_value_free(v);
            break;
        }
        case 0x26:   // Trace
            flash_value_free(pop_text(p));
            break;
        case 0x29: {   // StringLess
            char* a = pop_text(p);
            char* b = pop_text(p);
            push_bool(st, std::strcmp(b, a) < 0);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x30: {   // RandomNumber
            const s32 n = fctiwz(pop_float(p));
            push_float(st, f32(u32(rng_below(&g_rng, u32(n)))));
            break;
        }
        case 0x32: {   // CharToAscii
            char* s = pop_text(p);
            push_float(st, f32(s8(s[0])));
            flash_value_free(s);
            break;
        }
        case 0x33: {   // AsciiToChar
            alignas(4) char b[2] = {char(fctiwz(pop_float(p))), 0};
            push_text(st, b, 2);
            break;
        }
        case 0x34: {   // GetTime: ms since the player started
            const u32 t = flash_clock();
            const u32 ms = u32((u64(t) + u64(ps2clock::g_clock.total_a)) / 0x24a);
            push_float(st, f32(u32(ms - u32(p->start_ms))));
            break;
        }
        case 0x81:   // GotoFrame
            if (target) {
                target->cmd = 0x82;
                target->next = s32(u32(u16(pos[0] | pos[1] << 8)));
            }
            break;
        case 0x83: {   // GetURL
            const char* url = read_text(&pos, nullptr);
            const char* args = read_text(&pos, nullptr);
            if (target) get_url(target, url, args);
            break;
        }
        case 0x8b:   // SetTarget
            target = resolve(read_text(&pos, nullptr), sprite);
            break;
        case 0x8c: {   // GoToLabel
            const char* label = read_text(&pos, nullptr);
            if (target) {
                const s32 f = label_frame(label, target);
                if (f >= 0) {
                    target->next = f;
                    target->cmd = 0x82;
                }
            }
            break;
        }
        case 0x8d: {   // WaitForFrame2 (the target looked up, nothing skipped)
            char* s = pop_text(p);
            if (const char* colon = std::strchr(s, ':')) resolve_n(s, s32(colon - s), sprite);
            flash_value_free(s);
            break;
        }
        case 0x96:   // Push: text or (any other type) a little-endian float
            while (at > pos) {
                const u8 type = *pos++;
                if (type == 0) {
                    u32 n;
                    const char* s = read_text(&pos, &n);
                    push_text(st, s, s32(n));
                } else {
                    const u32 bits = u32(pos[0]) | u32(pos[1]) << 8 | u32(pos[2]) << 16 | u32(pos[3]) << 24;
                    pos += 4;
                    push_float(st, std::bit_cast<f32>(bits));
                }
            }
            break;
        case 0x99:   // Jump
            at += le16(pos);
            break;
        case 0x9a: {   // GetURL2
            char* a = pop_text(p);
            char* b = pop_text(p);
            if (target) get_url(target, a, b);
            flash_value_free(b);
            flash_value_free(a);
            break;
        }
        case 0x9d: {   // If
            const s16 off = le16(pos);
            if (pop_bool(p)) at += off;
            break;
        }
        case 0x9e: {   // Call: a frame's actions run now in that sprite
            char* s = pop_text(p);
            FlashSprite* t = target;
            const char* label = s;
            if (const char* colon = std::strchr(s, ':')) {
                t = resolve_n(s, s32(colon - s), sprite);
                label = colon + 1;
            }
            if (t) {
                const s32 f = label_or_number(label, t);
                const FlashSpriteDef* def = t->def.get();
                if (f >= 0 && s32(u32(def->frames)) > f) {
                    const FlashFrameActions* a = def->actions.get();
                    for (u32 i = 0, n = def->labels; i < n; ++i, ++a) {
                        const s32 fr = s32(u32(a->frame));
                        if (f < fr) break;
                        if (f != fr) continue;
                        for (u32 j = 0; u32(a->count) > j; ++j) {
                            flash_run_action(ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(a->list.get() + j * 8 + 4))), t);
                        }
                        break;
                    }
                }
            }
            flash_value_free(s);
            break;
        }
        case 0x9f: {   // GotoFrame2 (bit 0 of the flag: play)
            const u8 play = pos[0];
            char* s = pop_text(p);
            FlashSprite* t = target;
            const char* label = s;
            if (const char* colon = std::strchr(s, ':')) {
                t = resolve_n(s, s32(colon - s), sprite);
                label = colon + 1;
            }
            if (t) {
                const s32 f = label_or_number(label, t);
                if (f >= 0) {
                    t->next = f;
                    t->cmd = 0x81 + (u32(play - 1) >> 31);
                }
            }
            flash_value_free(s);
            break;
        }
        default:   // WaitForFrame 0x8a and the rest: nothing
            break;
        }
    }
}

}  // namespace gowc::engine
