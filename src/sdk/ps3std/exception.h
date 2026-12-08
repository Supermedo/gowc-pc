// SuperMedo God of War Collection PC - the PS3 C++ library: std::exception and how "throw" works.
//
// GOW1 is built without C++ exceptions. Dinkumware then turns every throw into
//   ex._Raise()   (0x333dac): call the raise handler if one is set (the game never sets one), then the
//                 virtual _Doraise(), then _Throw(ex)
//   _Throw(ex)    (0x33a554): fflush(NULL); fputs("exception: "), fputs(ex.what() or "unknown"),
//                 fputs("\n") to stderr; abort()
// so a library error (string too long, vector index out of range, ...) prints one line and ends the
// process. The port does the same through gowc::fatal("exception: <what>"). Nothing here returns.
//
// Use the throw_* helpers for the inlined throw sequences in game code ("construct a string with the
// message, construct a length_error, _Raise it, destroy it"): they are the whole sequence.
#pragma once
#include "gowc/types.h"

namespace gowc::ps3std {

struct exception;

// std::exception's vtable (0x4da138 for the base class; derived classes extend it)
struct ExceptionVt {
    void (*dtor)(exception* self);                // 0x00 ~exception
    void (*deleting_dtor)(exception* self);       // 0x04 ~exception + operator delete
    const char* (*what)(const exception* self);   // 0x08 what()
    void (*doraise)(const exception* self);       // 0x0c _Doraise() (derived classes re-raise themselves)
};

// std::exception (4 bytes: the vtable pointer; the PS3 build keeps no message in the base class)
struct exception {
    bep<const ExceptionVt> vt;   // 0x00
};
GOWC_SIZE(exception, 4);

extern const ExceptionVt g_exception_vt;   // 0x4da138

void exception_construct(exception* self);           // sets the base vtable
void exception_destruct(exception* self);            // 0x333e70 / 0x333e7c
void exception_delete(exception* self);              // 0x333e40
const char* exception_what(const exception* self);   // 0x333da0: ""
void exception_doraise(const exception* self);       // 0x333da8: nothing

// the raise handler (PS3 global 0x811a44); returns the previous one (0x333d8c _Set_raise_handler)
using raise_handler = void (*)(const exception* e);
raise_handler set_raise_handler(raise_handler h);

[[noreturn]] void raise(const exception* e);   // 0x333dac exception::_Raise
[[noreturn]] void throw_(const exception* e);  // 0x33a554 _Throw (prints and aborts)
[[noreturn]] void throw_fatal(const char* what);   // 0x33a4dc: "exception: <what>" and abort

// the common inlined throws: construct + _Raise of the named class with this message
[[noreturn]] void throw_length_error(const char* what);   // "string too long", "vector<T> too long", ...
[[noreturn]] void throw_out_of_range(const char* what);   // "invalid string position", "invalid vector<T> subscript"
[[noreturn]] void throw_bad_alloc();                      // what(): "bad allocation"
[[noreturn]] void xlen();   // 0x33972c basic_string::_Xlen: length_error("string too long")
[[noreturn]] void xran();   // 0x339e04 basic_string::_Xran: out_of_range("invalid string position")

}  // namespace gowc::ps3std
