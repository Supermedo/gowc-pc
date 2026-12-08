// SuperMedo God of War Collection PC - decompiled GOW1: the base of the asset manager's load requests
// (vtable 0x4da118; the linker put its code into the TinyXPath range) and TinyXPath's lexico→name lookup.
//
// Layout (0x88-byte heap instances; the derived request is assets::AsyncLoad, vtable 0x4d99b8):
//   +0x00 vt
//   +0x04 std::string name
//   +0x20..+0x2c a 16-byte block copied from the caller: two words, then a boost::shared_ptr {px, pn}
//   +0x30 / +0x34 two words from the caller
//   +0x38 flags (the top four bits are cleared on construct; bit 28 = done, set by vt slot 2)
#include <cstring>

#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"
#include "gow1/render/shared_count.h"
#include "gow1/xpath/xpath.h"
#include "sdk/cxxrt.h"

namespace gowc::ps3std {
void token_flag_or(void* self);   // 0x444fb8: flags |= 0x10000000
u64 token_ret0();                 // 0x444fc8
}  // namespace gowc::ps3std

namespace gowc::xpath {

using gowc::xml::StdString;
using gowc::xml::str_assign;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;

struct SharedBlockWords {
    be<u32> w0;                        // 0x00
    be<u32> w1;                        // 0x04
    bep<void> px;                      // 0x08 shared_ptr: object
    bep<render::SharedCount> pn;       // 0x0c shared_ptr: count block
};
GOWC_SIZE(SharedBlockWords, 0x10);

struct NamedStringObj;
struct NamedStringVt {
    void (*destruct)(NamedStringObj* self);   // 0x00 0x3142c0
    void (*destroy)(NamedStringObj* self);    // 0x04 0x3141b8
    void (*finish)(void* self);               // 0x08 0x444fb8 (flags |= 0x10000000)
    u64 (*size_hint)();                       // 0x0c 0x444fc8 (0)
    void (*complete)();                       // 0x10 pure virtual
};

struct NamedStringObj {
    bep<const NamedStringVt> vt;   // 0x00
    StdString str;                 // 0x04
    SharedBlockWords block;        // 0x20
    be<u32> field_30;              // 0x30
    be<u32> field_34;              // 0x34
    be<u32> flags;                 // 0x38
    u8 _3c[0x4c];                  // 0x3c (the derived request's fields)
};
GOWC_OFFSET(NamedStringObj, block, 0x20);
GOWC_OFFSET(NamedStringObj, flags, 0x38);
GOWC_SIZE(NamedStringObj, 0x88);

void named_string_destruct(NamedStringObj* self);
void named_string_destroy(NamedStringObj* self);

// @gow1 004da118 @gow2 005147b0
const NamedStringVt g_named_string_vt = {
    named_string_destruct, named_string_destroy, ps3std::token_flag_or, ps3std::token_ret0,
    sdk::pure_virtual_called,
};

// The string is constructed empty and assigned from `src` (skipped when it is the same object), the block
// is copied word by word and the shared_ptr's use count goes up (lwarx loop), no null checks.
// @gow1 003143bc @gow2 0020c524 @gow1 003146c8 @gow2 0020c830
void named_string_construct(NamedStringObj* self, const StdString* src, u32 field_34,
                            const SharedBlockWords* block, u32 field_30) {
    self->vt = &g_named_string_vt;
    str_construct(&self->str);
    if (&self->str != src) str_assign(&self->str, src);
    self->block.px = block->px;
    self->block.pn = block->pn;
    self->block.w0 = block->w0;
    self->block.w1 = block->w1;
    if (render::SharedCount* pn = self->block.pn.get()) render::shared_add_ref(pn);
    self->field_30 = field_30;
    self->field_34 = field_34;
    self->flags = u32(self->flags) & 0x0fffffffu;
}

// Complete-object destructor (vtable slot 0); 0x3140bc is an identical copy.
// @gow1 003142c0 @gow2 0020c428 @gow1 003140bc @gow2 0020c224
void named_string_destruct(NamedStringObj* self) {
    self->vt = &g_named_string_vt;
    if (render::SharedCount* pn = self->block.pn.get()) render::shared_release(pn);
    str_destruct(&self->str);
}

// Deleting destructor (vtable slot 1).
// @gow1 003141b8 @gow2 0020c320
void named_string_destroy(NamedStringObj* self) {
    named_string_destruct(self);
    mem::free_checked(self);
}

}  // namespace gowc::xpath

namespace gowc::assets {
struct AsyncLoad;
struct AsyncLoadSharedWords;
void async_load_construct(AsyncLoad* self, const game::StdString* name, u32 field_34,
                          const AsyncLoadSharedWords* block, u32 field_30);   // 0x2c82a8
}  // namespace gowc::assets

namespace gowc::xpath {

// Factory: operator new(0x88) + the derived request's constructor (assets::async_load_construct).
// @gow1 00314038 @gow2 0020c1a0
NamedStringObj* named_string_create(const StdString* src, u32 field_34, const SharedBlockWords* block,
                                    u32 field_30) {
    void* obj = mem::alloc(0x88);
    assets::async_load_construct(static_cast<assets::AsyncLoad*>(obj),
                                 reinterpret_cast<const game::StdString*>(src), field_34,
                                 reinterpret_cast<const assets::AsyncLoadSharedWords*>(block), field_30);
    return static_cast<NamedStringObj*>(obj);
}

// Lexico value → display name (TinyXPath cp_disp_class / lex_util strings).
// @gow1 003149d8 @gow2 00364eb0
const char* lex_string_from_id(u32 lex) {
    static const char* const kNames[] = {
        "null",
        "<small>none</small>",
        "space",
        "digit",
        "base char",
        "extender",
        "slash",
        "at",
        "dot",
        "minus",
        "under",
        "colon",
        "semi colon",
        "double quote",
        "simple quote",
        "dollar",
        "opening parenthesis",
        "closing parenthesis",
        "star",
        "plus",
        "comma",
        "less than",
        "greater than",
        "equal",
        "opening bracket",
        "closing bracket",
        "or character (|)",
        "exclamation (!)",
        "NCName",
        "Number",
        "literal",
        "::",
        "//",
        "..",
        "!=",
        "<=",
        ">=",
        "or",
        "and",
        "mod",
        "div",
        "ancestor",
        "ancestor-or-self",
        "attribute",
        "child",
        "descendant",
        "descendant-or-self",
        "following",
        "following-sibling",
        "namespace",
        "parent",
        "preceding",
        "preceding-sibling",
        "self",
        "processing-instruction",
        "comment",
        "node",
        "text",
    };
    if (lex > 0x39u) return "???";
    return kNames[lex];
}

}  // namespace gowc::xpath
