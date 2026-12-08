// SuperMedo God of War Collection PC - decompiled GOW1: std::runtime_error as the boost code in the assets
// range uses it (boost::regex's "critical regex++ failure", the regex_error / bad_expression family).
//
// Dinkumware runtime_error (0x20 bytes): the std::exception vtable pointer, then the message string.
// GOW1 has no C++ exceptions: boost::throw_exception (0x10aa8c) does nothing, so the code that "throws"
// one constructs it, hands it to boost_throw_exception, destroys it and carries on.
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/exception.h"
#include "sdk/ps3std/string.h"

namespace gowc::assets {

struct StdError {
    ps3std::exception base;   // 0x00 vtable (0x4d8698)
    ps3std::string msg;       // 0x04 _Str
};
GOWC_OFFSET(StdError, msg, 0x04);
GOWC_SIZE(StdError, 0x20);

extern const ps3std::ExceptionVt g_logic_error_vt;     // 0x4d3a08
extern const ps3std::ExceptionVt g_runtime_error_vt;   // 0x4d8698

// construction is inlined everywhere: the exception base, the class vtable, a copy of the message
void std_error_construct(StdError* self, const ps3std::ExceptionVt* vt, const ps3std::string& message);
void logic_error_destruct(StdError* self);          // 0x371300
void logic_error_delete(StdError* self);            // 0x372d10
void runtime_error_destruct(StdError* self);        // 0x406d30
void runtime_error_delete(StdError* self);          // 0x406cac
const char* std_error_what(const StdError* self);   // 0x370770 / 0x4062a8
void std_error_doraise(const StdError* self);       // 0x370864 / 0x406378

// std::length_error : logic_error (vtable 0x4d39f0)
extern const ps3std::ExceptionVt g_length_error_vt;
void length_error_destruct(StdError* self);   // 0x370888
void length_error_delete(StdError* self);     // 0x371794
ps3std::string* string_replace(ps3std::string* s, u32 off, u32 n0, const char* ptr, u32 count);   // 0x36f9f0
void string_construct_cstr(ps3std::string* s, const char* text);   // 0x3ae910
[[noreturn]] void vector_xlen();   // the out-of-line vector<T>::_Xlen copies (std_error.cpp lists them)
// the render unit's out_of_range (0x4d7cf0) and bad_alloc (0x4d7e00, no message)
extern const ps3std::ExceptionVt g_out_of_range_vt;
extern const ps3std::ExceptionVt g_bad_alloc_vt;
void out_of_range_destruct(StdError* self);   // 0x3ae098
void out_of_range_delete(StdError* self);     // 0x3ad340
void bad_alloc_destruct(ps3std::exception* self);   // 0x3ae298
void bad_alloc_delete(ps3std::exception* self);     // 0x3ae254
const char* bad_alloc_what(const ps3std::exception* self);   // 0x3ae188 "bad allocation"

// std::string members called out of line
void string_tidy(ps3std::string* s, bool built, u32 newsize);   // 0x370790
bool string_grow(ps3std::string* s, u32 newsize, bool trim);    // 0x371054
ps3std::string* string_assign(ps3std::string* s, const ps3std::string* right, u32 roff, u32 count);   // 0x3713ac

// std::invalid_argument : logic_error (vtable 0x4d9708)
extern const ps3std::ExceptionVt g_invalid_argument_vt;
void invalid_argument_destruct(StdError* self);   // 0x40ca70
void invalid_argument_delete(StdError* self);     // 0x40cad0
// The inlined "construct an invalid_argument with this message, boost::throw_exception it, destroy it".
void throw_invalid_argument(const char* message);

// The inlined "construct a logic_error with this message, boost::throw_exception it (returns), destroy it".
void throw_logic_error(const char* message);

// The inlined BOOST_REGEX_NOEH_ASSERT(x) failure: runtime_error("Error: critical regex++ failure in: " #x)
// handed to boost::throw_exception (which returns) and destroyed again.
void regex_critical_failure(const char* expr);

}  // namespace gowc::assets
