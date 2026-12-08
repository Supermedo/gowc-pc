// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: the level script objects' base and their parameter
// reads (moved from src/gow1/game/script_handlers.cpp). The code is the same in both games but for the
// LevelScriptObj layout (per game in script_entities.h: GOW2's base is 0xa0 bytes) and where the script variables
// keep the parameter index and the object being run (script_param_index / script_eval_obj, one per game).
#include <cfloat>
#include <cstring>

#include "gowc/game.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/script_handlers.h"
#include "gow1/mem/heap.h"

namespace gowc::game {

namespace {

using engine::kScriptBool;
using engine::kScriptFloat;
using engine::kScriptInt;
using engine::kScriptNone;
using engine::kScriptString;

u32 fbits(f32 f) {
    u32 v;
    std::memcpy(&v, &f, 4);
    return v;
}
f32 as_f(u32 v) {
    f32 f;
    std::memcpy(&f, &v, 4);
    return f;
}

// the parameters a type adds after the base ones (+0xa8 GOW1, +0xa0 GOW2)
ScriptParam* params(LevelScriptObj* o) { return reinterpret_cast<ScriptParam*>(o + 1); }

}  // namespace

// @gow1 00015b00 @gow2 00014f34  a parameter from its expression at `at` in the code block: a literal (float, int, string,
// true, false) followed only by the end makes it a constant, converted to `kind`
void param_parse(ScriptParam* out, const be<u32>* code, u32 at, u32 def, u32 kind) {
    const u8* p = ptr<const u8>(u32(*code) + at);
    out->value = def;
    out->code = s32(at);
    u32 type = kind;
    auto ends_at = [p](u32 i) { return p[i] == '8' && p[i + 1] == ':'; };
    switch (p[0]) {
    case 0x00:   // float
        if (!ends_at(5)) return;
        out->value = u32(p[1]) | (u32(p[2]) << 8) | (u32(p[3]) << 16) | (u32(p[4]) << 24);
        out->code = -1;
        type = kScriptFloat;
        break;
    case 0x01:   // int
        if (!ends_at(5)) return;
        out->value = u32(p[1]) | (u32(p[2]) << 8) | (u32(p[3]) << 16) | (u32(p[4]) << 24);
        out->code = -1;
        type = kScriptInt;
        break;
    case 0x0e:   // string (an unsigned offset here; the machine's push takes it signed)
        if (!ends_at(3)) return;
        out->code = -1;
        out->value = u32(*code) + (u32(p[1]) | (u32(p[2]) << 8));
        type = kScriptString;
        break;
    case 0x11:
        if (!ends_at(1)) return;
        out->value = 1;
        out->code = -1;
        type = kScriptBool;
        break;
    case 0x12:
        if (!ends_at(1)) return;
        out->value = 0;
        out->code = -1;
        type = kScriptBool;
        break;
    case 0x3a:   // no expression: the default
        out->code = -1;
        return;
    default:
        break;
    }
    if (type == kind) return;
    if (kind == kScriptInt) {
        if (type == kScriptFloat) out->value = u32(s32(as_f(u32(out->value))));
    } else if (kind == kScriptBool) {
        if (type == kScriptFloat) out->value = as_f(u32(out->value)) != 0.0f ? 1u : 0u;
        else out->value = u32(out->value) != 0 ? 1u : 0u;
    } else if (kind == kScriptFloat) {
        out->value = fbits(f32(s32(u32(out->value))));
    }
}

// @gow1 00015f2c @gow2 00015398  before a type reads its parameters: the base defaults the reads may not set, and the
// parameter index back to 0
void params_begin(LevelScriptObj* o) {
    o->base[5].value = 0;
    o->base[2].value = 1;
    o->enabled.value = 1;
    o->base[0].value = 0;
    o->base[1].value = 0;
    o->base[4].value = 0;
    script_param_index() = 0;
}

// @gow1 00015f58 @gow2 000153c4  the next parameter (index param_index): its expression from the record's (index, code
// offset) pairs (sorted by index), else the default
ScriptParam param_read(LevelScriptObj* o, u32 def, const be<u16>* pairs, u32 count, u32 kind) {
    ScriptParam out;
    out.value = def;
    out.code = -1;
    const s32 want = s32(script_param_index());
    if (s32(count) > 0) {
        for (u32 i = 0; i < count; ++i) {
            const s32 index = s32(u16(pairs[2 * i]));
            if (index == want) {
                param_parse(&out, &o->code, u16(pairs[2 * i + 1]), def, kind);
                break;
            }
            if (index > want) break;
        }
    }
    script_param_index() = want + 1;
    return out;
}

// the base parameters in the order every type that has them reads them (after its own)
void base_params_read(LevelScriptObj* o, const be<u16>* w, u32 n) {
    o->enabled = param_read(o, 1, w, n, kScriptBool);
    o->base[0] = param_read(o, 0, w, n, kScriptFloat);
    o->base[1] = param_read(o, 0, w, n, kScriptFloat);
    o->base[2] = param_read(o, 1, w, n, kScriptBool);
    o->base[3] = param_read(o, 0, w, n, kScriptNone);
    o->base[4] = param_read(o, 0, w, n, kScriptString);
}

// `n` parameters of one kind and default into params(o)[first..]
void params_read(LevelScriptObj* o, u32 first, u32 n, u32 def, u32 kind, const be<u16>* w, u32 count) {
    for (u32 i = 0; i < n; ++i) params(o)[first + i] = param_read(o, def, w, count, kind);
}


// @gow1 00015e78 @gow2 000152f0 @gow2 0001b758 @gow1 0001c380
void level_script_obj_construct(LevelScriptObj* o) {
    o->vt = &g_level_script_obj_vt;
    o->code = 0;
    o->enabled = {-1, 0};
    for (ScriptParam& p : o->base) p = {-1, 0};
    o->record = -1;
#if GOWC_GAME == 1
    o->_60 = 0;
#endif
    o->joint = 0;
    o->id = 0;
    o->rec_4a = 0xffff;
    o->rec_4c = 0;
    o->link_count = 0;
    o->links = nullptr;
    o->name = nullptr;
    o->instance = nullptr;
#if GOWC_GAME == 1
    o->_68 = 0;
    o->_64 = 0;
#endif
    o->fired_at = -FLT_MAX;
}

// @gow1 00026f38 @gow2 00022cd0  its first parameter, evaluated when it is an expression
u32 level_script_obj_enabled(LevelScriptObj* o) {
    if (s32(o->enabled.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        o->enabled.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(o->enabled.code)), kScriptBool);
    }
    return u32(o->enabled.value);
}

// @gow1 000189f8 @gow1 00018a04 @gow2 00017ca8 @gow2 00017cb4
// @gow1 0034ddb8 @gow2 0039b630 @gow2 0039b680 @gow2 0039b6d0 @gow2 0039b720 @gow2 0039b770 @gow2 0039b7c0 @gow2 0039b810 @gow2 0039b860 @gow2 0039b8b0 @gow2 0039b900 @gow2 0039b950 @gow2 0039b9a0 @gow2 0039b9f0 @gow2 0039ba40 @gow2 0039b5e0 @gow1 0034dd68 @gow1 0034dd18 @gow1 0034dcc8 @gow1 0034dc78 @gow1 0034dc28 @gow1 0034dbd8
// @gow1 0034db88 @gow1 0034db38 @gow1 0034dae8 @gow1 0034da98 @gow1 0034da48 @gow1 0034d9f8 @gow1 0034d9a8
// @gow1 0034d958 @gow1 0034d908
// the base dtor; every type's dtor is the same (it stores its own vtable, then the base's)
void level_script_obj_destruct(LevelScriptObj* o) { o->vt = &g_level_script_obj_vt; }

// @gow1 000189c8 @gow2 00017c78
// @gow1 0034dd78 @gow2 0039b5f0 @gow2 0039b640 @gow2 0039b690 @gow2 0039b6e0 @gow2 0039b730 @gow2 0039b780 @gow2 0039b7d0 @gow2 0039b820 @gow2 0039b870 @gow2 0039b8c0 @gow2 0039b910 @gow2 0039b960 @gow2 0039b9b0 @gow2 0039ba00 @gow2 0039b5a0 @gow1 0034dd28 @gow1 0034dcd8 @gow1 0034dc88 @gow1 0034dc38 @gow1 0034dbe8 @gow1 0034db98
// @gow1 0034db48 @gow1 0034daf8 @gow1 0034daa8 @gow1 0034da58 @gow1 0034da08 @gow1 0034d9b8 @gow1 0034d968
// @gow1 0034d918 @gow1 0034d8c8
void level_script_obj_destroy(LevelScriptObj* o) {
    level_script_obj_destruct(o);
    mem::free_checked(o);
}

// @gow1 00018464 @gow2 00017658 @gow1 00018468 @gow2 0001765c @gow1 0001846c @gow2 00017660 @gow1 00018470 @gow2 00017664 @gow1 00018474 @gow2 00017668 @gow1 00018480 @gow1 00018488
// @gow1 00018524 @gow2 00017718 @gow1 0001852c @gow1 00018534 @gow1 0034d89c
void act_none(LevelScriptObj*, engine::Instance*, ScriptEntity*) {}
// @gow1 0001847c @gow2 00017670 @gow1 00018484 @gow1 00018520 @gow2 00017714 @gow1 00018528 @gow2 0001771c @gow1 00018530 @gow1 0034d898
void run_none(LevelScriptObj*, ScriptEntity*) {}
// @gow1 00018478 @gow2 0001766c @gow1 0001851c @gow2 00017704 @gow2 00017708 @gow2 0001770c @gow2 00017710 @gow1 0034d894
void message_none(LevelScriptObj*, void*, s32) {}

// @gow1 0001848c @gow2 00017674 @gow1 000184d4 @gow2 000176bc  its action with no instance or entity
void run_act(LevelScriptObj* o, ScriptEntity*) { o->vt->act(o, nullptr, nullptr); }

// the types' parameter reads (slot 0x0c) both games share; `w` holds `n` (index, code offset) pairs

// @gow1 00016044 @gow2 000154b0
void init_d1038(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 1, w, n, kScriptInt);
    params(o)[1] = param_read(o, fbits(-1.0f), w, n, kScriptFloat);
    params(o)[2] = param_read(o, fbits(-999.0f), w, n, kScriptFloat);
    params(o)[3] = param_read(o, fbits(-1.0f), w, n, kScriptFloat);
    params(o)[4] = param_read(o, fbits(-1.0f), w, n, kScriptFloat);
    params(o)[5] = param_read(o, 0xfffe7961, w, n, kScriptInt);   // -99999
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// @gow1 000162f0 @gow2 0001575c
void init_d1060(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// @gow1 00016360 @gow2 000157cc @gow1 000166a4 @gow2 00015b10  an int, then 16 values of any kind
void init_d1088(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptInt);
    params_read(o, 1, 16, 0, kScriptNone, w, n);
}

// @gow1 000170cc @gow2 00016528
void init_d1128(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptString);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    params(o)[1] = param_read(o, 0, w, n, kScriptString);
}

// @gow1 000171a8 @gow2 00016604 @gow1 00017c24 @gow2 00016e18  three ints
void init_d1150(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params_read(o, 0, 3, 0, kScriptInt, w, n);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// @gow1 000179e8 @gow2 00016bdc
void init_d11c8(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptString);
    params(o)[1] = param_read(o, 0, w, n, kScriptInt);
    params(o)[2] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0
    params(o)[3] = param_read(o, 0, w, n, kScriptFloat);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// @gow1 00017e34 @gow2 00017028 @gow1 00017fc0 @gow2 000171b4 @gow1 0001814c @gow2 00017340 @gow1 000182d8 @gow2 000174cc  only the base parameters
void init_base(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

namespace {
// a type with a counter after its ten parameters (GOW1 0x4d1100, GOW2 0x511128)
struct Counted10 : LevelScriptObj {
    ScriptParam p[10];   // 0xa8 / 0xa0
    be<u32> count;       // 0xf8 / 0xf0
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Counted10, count, GOWC_PICK(0xf8, 0xf0));
#pragma clang diagnostic pop
}  // namespace

// @gow1 00026fa4 @gow2 00022d3c  enabled and still under its count (+0xa8, 0: no limit): each yes counts
u32 enabled_counted(LevelScriptObj* o) {
    auto* c = reinterpret_cast<Counted10*>(o);
    if (!level_script_obj_enabled(o)) return 0;
    if (s32(c->p[0].code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        c->p[0].value = engine::script_eval(&o->code, u32(o->code) + u32(s32(c->p[0].code)), kScriptInt);
    }
    const s32 limit = s32(u32(c->p[0].value));
    if (limit != 0 && limit <= s32(u32(c->count))) return 0;
    c->count = u32(c->count) + 1;
    return 1;
}

// the record's saved object of list k whose +0x10 names this handler (null: none)
SavedObj* saved_for(ListHead& list, const LevelScriptObj* h) {
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* s = reinterpret_cast<SavedObj*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (*reinterpret_cast<const be<u16>*>(reinterpret_cast<u8*>(s) + 0x10) == u16(h->id)) return s;
    }
    return nullptr;
}

void saved_drop(SavedObj* s) {
    unlink(&s->link);
    s->vt->destroy(s);
}

// @gow1 00018868 @gow2 00017af4  the state the record kept for a handler (list 2) handed back to it (message 8), then freed
void handler_state_restore(VisitedRecord* r, LevelScriptObj* h) {
    SavedObj* s = saved_for(r->lists[2], h);
    if (!s) return;
    h->vt->message(h, s, 8);
    saved_drop(s);
}

}  // namespace gowc::game
