// SuperMedo God of War Collection PC - decompiled GOW1: boost::regex support code in the assets range: the
// memory block cache, regex_error, raw_storage::insert, the default error / syntax strings and the
// combining-character test.
#include <cstring>

#include "gow1/assets/raw_storage.h"
#include "gow1/assets/regex_support.h"
#include "gow1/mem/heap.h"
#include "gow1/render/shared_count.h"

extern "C" {
extern gowc::be<gowc::u16> g_00479cc8[];   // is_combining's ranges: {first, last} pairs, ending in 0xffff
}

namespace gowc::assets {

MemBlockCache g_mem_block_cache;   // @gow1 00810630 @gow2 006b8a50

// @gow1 002d0108 @gow2 001ef1c8  an empty function (a do-nothing callback of the regex code)
void regex_nop() {}

// @gow1 002d010c @gow2 001ef1cc  mem_block_cache::put: keep the block for reuse while fewer than 16 are cached, else free it
void put_mem_block(void* p) {
    MemBlockCache& c = g_mem_block_cache;
    if (u32(c.cached_blocks) < 16) {
        c.cached_blocks = u32(c.cached_blocks) + 1;
        auto* node = static_cast<MemBlockNode*>(p);
        node->next = c.next;
        c.next = node;
    } else {
        mem::free_checked(p);
    }
}

// @gow1 002d0210 @gow2 001ef2d0  mem_block_cache::get: a cached block, else a new BOOST_REGEX_BLOCKSIZE (4 KB) one
void* get_mem_block() {
    MemBlockCache& c = g_mem_block_cache;
    if (MemBlockNode* r = c.next.get()) {
        c.next = r->next;
        c.cached_blocks = u32(c.cached_blocks) - 1;
        return r;
    }
    return mem::alloc(0x1000);
}

// @gow1 002d0270 @gow2 001ef330  raise_runtime_error(ex): boost::throw_exception, which does nothing in this build
void raise_runtime_error(const StdError* ex) {
    render::boost_throw_exception(ex);
}

// @gow1 002d0294 @gow2 001ef354 @gow1 002d174c @gow2 001f080c  ~regex_error (complete): its own vtable, then ~runtime_error
void regex_error_destruct(RegexError* self) {
    self->base.vt = &g_regex_error_vt;
    runtime_error_destruct(self);
}

// @gow1 002d0348 @gow2 001ef408  ~regex_error (deleting)
void regex_error_delete(RegexError* self) {
    regex_error_destruct(self);
    mem::free_checked(self);
}

const ps3std::ExceptionVt g_regex_error_vt = {   // @gow1 004d9ae8 @gow2 00514748
    reinterpret_cast<void (*)(ps3std::exception*)>(regex_error_destruct),
    reinterpret_cast<void (*)(ps3std::exception*)>(regex_error_delete),
    reinterpret_cast<const char* (*)(const ps3std::exception*)>(std_error_what),
    reinterpret_cast<void (*)(const ps3std::exception*)>(std_error_doraise),
};

// @gow1 002d03d4 @gow2 001ef494 @gow1 002d0b6c @gow2 001efc2c  regex_error(message, code, position)
void regex_error_construct(RegexError* self, const ps3std::string* s, s32 code, s32 position) {
    std_error_construct(self, &g_runtime_error_vt, *s);
    self->base.vt = &g_regex_error_vt;
    self->code = code;
    self->position = position;
}

// @gow1 002d06ec @gow2 001ef7ac @gow1 002d12cc @gow2 001f038c  regex_error(code): the code's default message, position 0
void regex_error_construct(RegexError* self, s32 code) {
    {
        ps3std::string message(get_default_error_string(code));
        std_error_construct(self, &g_runtime_error_vt, message);
    }
    self->code = code;
    self->base.vt = &g_regex_error_vt;
    self->position = 0;
}

// @gow1 002d21c8 @gow2 001f1288  raw_storage::insert(pos, n): open n bytes at pos (growing first when they don't fit) and
// return their address
void* raw_storage_insert(RawStorage* self, u32 pos, u32 n) {
    if (self->last.addr - self->end.addr < n)
        raw_storage_resize(self, n + (self->end.addr - self->start.addr));
    u8* result = self->start.get() + pos;
    std::memmove(result + n, result, (self->end.addr - self->start.addr) - pos);   // @lib gow1 0031c5ec memmove
    self->end = self->end.get() + n;
    return result;
}

// The PS3 arrays hold string addresses; the port keeps native pointers (only these functions read them).
static const char* const k_default_syntax[57] = {   // @gow1 004d0c34 @gow2 00510658
    "", "(", ")", "$", "^", ".", "*", "+", "?", "[", "]", "|", "\\", "#", "-", "{", "}", "0123456789", "b",
    "B", "<", ">", "", "", "A`", "z'", "\n", ",", "a", "f", "n", "r", "t", "v", "x", "c", ":", "=", "e", "",
    "", "", "", "", "", "", "", "E", "Q", "X", "C", "Z", "G", "!", "p", "P", "N",
};
static const char* const k_default_error_strings[21] = {   // @gow1 004d0bd4 @gow2 005105f8
    "Success", "No match", "Invalid regular expression", "Invalid collation character",
    "Invalid character class name", "Invalid or trailing backslash", "Invalid back reference",
    "Unmatched [ or [^", "Unmatched ( or \\(", "Unmatched { or \\{", "Invalid content of repeat range",
    "Invalid range end", "Memory exhausted", "Invalid preceding regular expression",
    "Premature end of regular expression", "Regular expression too big", "Unmatched ) or \\)",
    "Empty expression", "Complexity requirements exceeded", "Out of stack space", "Unknown error",
};

// @gow1 002d2270 @gow2 001f1330  get_default_syntax(n): the default syntax characters of syntax type n ("" past the table;
// the PS3 code copies the whole table to the stack first)
const char* get_default_syntax(u8 n) {
    return n <= 0x38 ? k_default_syntax[n] : "";
}

// @gow1 002d22e4 @gow2 001f13a4  get_default_error_string(n): the message of error code n ("Unknown error" past 20)
const char* get_default_error_string(s32 n) {
    return n <= 0x14 ? k_default_error_strings[n] : "Unknown error";
}

// @gow1 002d2310 @gow2 001f13d0  is_combining_implementation(c): c is in one of the combining-character ranges
bool is_combining_implementation(u16 c) {
    const be<u16>* p = g_00479cc8 + 1;
    while (u16(*p) < c) p += 2;
    --p;
    return c >= u16(p[0]) && c <= u16(p[1]);
}

}  // namespace gowc::assets
