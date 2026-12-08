// SuperMedo God of War Collection PC - the PS3 C++ library: std::exception, _Raise/_Throw and the
// library's own throws (see exception.h).
#include "sdk/ps3std/exception.h"

#include "gowc/arena.h"
#include "sdk/ps3std/alloc.h"

namespace gowc::ps3std {

static raise_handler g_raise_handler;   // PS3 0x811a44, never set by the game

// @lib gow1 00333e70 exception @lib gow2 00382c28 exception::~exception (C1)
// @lib gow1 00333e7c exception @lib gow2 00382c34 exception::~exception (C2)
void exception_destruct(exception* self) {
    self->vt = &g_exception_vt;
}

// @lib gow1 00333e40 exception @lib gow2 00382bf8 exception::~exception (deleting)
void exception_delete(exception* self) {
    self->vt = &g_exception_vt;
    op_delete(self);
}

// @lib gow1 00333da0 exception @lib gow2 0003df80 exception::what
const char* exception_what(const exception*) {
    return "";
}

// @lib gow1 00333da8 exception @lib gow2 00382b60 exception::_Doraise
void exception_doraise(const exception*) {}

void exception_construct(exception* self) {
    self->vt = &g_exception_vt;
}

const ExceptionVt g_exception_vt = {
    exception_destruct, exception_delete, exception_what, exception_doraise,
};

// ---- tr1::bad_weak_ptr (vtable 0x4d7cb8): what a failed weak_ptr lock hands to the (no-op) boost::throw_exception

extern const ExceptionVt g_bad_weak_ptr_vt;
namespace {
// @lib gow1 003ac60c tr1 @lib gow2 003b706c tr1::bad_weak_ptr::~bad_weak_ptr
void bad_weak_ptr_destruct(exception* self) {
    self->vt = &g_bad_weak_ptr_vt;
    exception_destruct(self);
}
// @lib gow1 003ac5c8 tr1 @lib gow2 003b7028 tr1::bad_weak_ptr::~bad_weak_ptr (deleting)
void bad_weak_ptr_delete(exception* self) {
    bad_weak_ptr_destruct(self);
    op_delete(self);
}
// @lib gow1 003ac568 tr1::bad_weak_ptr::what
const char* bad_weak_ptr_what(const exception*) { return "tr1::bad_weak_ptr"; }
}  // namespace

const ExceptionVt g_bad_weak_ptr_vt = {   // (0x4d7cb8, library data)
    bad_weak_ptr_destruct, bad_weak_ptr_delete, bad_weak_ptr_what, exception_doraise,
};

// @lib gow1 00333d8c exception @lib gow2 00382b44 exception::_Set_raise_handler
raise_handler set_raise_handler(raise_handler h) {
    raise_handler old = g_raise_handler;
    g_raise_handler = h;
    return old;
}

// @lib gow1 0033a4dc _Throw @lib gow2 00389294 _Throw's message printer (fflush(NULL), "exception: " + what + "\n" to stderr, abort)
void throw_fatal(const char* what) {
    fatal("exception: %s", what ? what : "unknown");
}

// @lib gow1 0033a554 _Throw @lib gow2 0038930c _Throw
void throw_(const exception* e) {
    throw_fatal(e->vt->what(e));
}

// @lib gow1 00333dac exception @lib gow2 00382b64 exception::_Raise
void raise(const exception* e) {
    if (g_raise_handler) g_raise_handler(e);
    e->vt->doraise(e);   // a derived class's _Doraise ends in _Throw itself
    throw_(e);
}

void throw_length_error(const char* what) {
    throw_fatal(what);
}

void throw_out_of_range(const char* what) {
    throw_fatal(what);
}

void throw_bad_alloc() {
    throw_fatal("bad allocation");
}

// @lib gow1 0033972c basic_string @lib gow2 003884e4 basic_string::_Xlen
void xlen() {
    throw_length_error("string too long");
}

// @lib gow1 00339e04 basic_string @lib gow2 00388bbc basic_string::_Xran
void xran() {
    throw_out_of_range("invalid string position");
}

}  // namespace gowc::ps3std
