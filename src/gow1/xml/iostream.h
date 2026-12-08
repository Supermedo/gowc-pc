// SuperMedo God of War Collection PC - decompiled GOW1: the Dinkumware iostream / locale instantiations the
// compiler emitted with TinyXML (0x43bfc0..0x43fd30, plus the members of the same classes at 0x4401xx and
// 0x4424a8..0x4430ac): std::basic_streambuf / basic_stringbuf / basic_ostream / basic_ostringstream<char>,
// ctype<char>, numpunct<char>, num_put<char>::_Iput and its do_put callers, operator<< for strings and
// std::string::append(const char*, n).
//
// Every object keeps its PS3 layout (they live in game memory and TinyXML code reads their fields inline).
// The SN Dinkumware streambuf keeps the get/put area as {first, next, end} pointers reached through
// pointer-to-pointer members (_IGfirst ...), and two 64-bit get counters advanced by every gbump.
// Classes with a virtual basic_ios base find it through the offset stored 12 bytes before the slot their
// vptr points at; the native vtables below keep that header (VbaseVt).
#pragma once
#include "gow1/xml/std_string.h"
#include "gowc/types.h"

namespace gowc::xml {

struct Facet;
struct Streambuf;
struct Ios;
using OStream = StdOStream;   // std::basic_ostream<char> (declared in std_string.h)
struct OStringStream;

// ---------------------------------------------------------------------------------------------- locale

struct FacetVt {
    void (*dtor)(Facet* self);      // 0x00
    void (*destroy)(Facet* self);   // 0x04 deleting destructor
};

// std::locale::facet (and locale::_Locimp, which derives from it)
struct Facet {
    bep<const void> vt;   // 0x00 FacetVt or a derived vtable
    be<s32> refs;         // 0x04 _Refs; -1 = never deleted
};
GOWC_SIZE(Facet, 8);
extern const FacetVt g_facet_vt;   // 0x4d9fc0

// std::locale
struct Locale {
    bep<Facet> ptr;   // 0x00 _Ptr (a _Locimp)
};
GOWC_SIZE(Locale, 4);

// std::ctype<char>
struct Ctype;
struct CtypeVt : FacetVt {
    char (*tolower_c)(const Ctype* self, char c);                                   // 0x08
    const char* (*tolower_r)(const Ctype* self, char* first, const char* last);     // 0x0c
    char (*toupper_c)(const Ctype* self, char c);                                   // 0x10
    const char* (*toupper_r)(const Ctype* self, char* first, const char* last);     // 0x14
    char (*widen_c)(const Ctype* self, char c);                                     // 0x18
    const char* (*widen_r)(const Ctype* self, const char* first, const char* last, char* dest);   // 0x1c
    char (*narrow_c)(const Ctype* self, char c, char dflt);                         // 0x20
    const char* (*narrow_r)(const Ctype* self, const char* first, const char* last, char dflt,
                            char* dest);                                            // 0x24
};
struct Ctype : Facet {
    bep<const be<s16>> table;     // 0x08 _Ctype._Table
    bep<const be<s16>> tolotab;   // 0x0c _Ctype._Tolotab (index by unsigned char)
    bep<const be<s16>> touptab;   // 0x10 _Ctype._Touptab
    be<s32> delfl;                // 0x14 _Delfl: >0 free(table), <0 delete[] table
};
GOWC_SIZE(Ctype, 0x18);

// std::numpunct<char>
struct Numpunct;
struct NumpunctVt : FacetVt {
    char (*decimal_point)(const Numpunct* self);                       // 0x08
    char (*thousands_sep)(const Numpunct* self);                       // 0x0c
    StdString* (*grouping)(StdString* ret, const Numpunct* self);      // 0x10
    StdString* (*falsename)(StdString* ret, const Numpunct* self);     // 0x14
    StdString* (*truename)(StdString* ret, const Numpunct* self);      // 0x18
};
struct Numpunct : Facet {
    bep<char> grouping;    // 0x08 new[]'d copies of the locale's strings
    char dp;               // 0x0c decimal point
    char kseparator;       // 0x0d thousands separator
    u8 _pad0e[2];
    bep<char> falsename;   // 0x10
    bep<char> truename;    // 0x14
};
GOWC_SIZE(Numpunct, 0x18);

// ---------------------------------------------------------------------------------------------- streambuf

// std::fpos<_Mbstatet> (streampos)
struct StreamPos {
    be<s32> off;       // 0x00 _Myoff
    u8 fpos[12];       // 0x04 _Fpos (copied from the C library's _Fpz)
    u8 mystate[8];     // 0x10 _Mystate (copied from _Stinit)
};
GOWC_SIZE(StreamPos, 0x18);

struct StreambufVt {
    void (*dtor)(Streambuf* self);                                                // 0x00
    void (*destroy)(Streambuf* self);                                             // 0x04
    void (*lock)(Streambuf* self);                                                // 0x08 _Lock
    void (*unlock)(Streambuf* self);                                              // 0x0c _Unlock
    s32 (*overflow)(Streambuf* self, s32 c);                                      // 0x10
    s32 (*pbackfail)(Streambuf* self, s32 c);                                     // 0x14
    s32 (*showmanyc)(Streambuf* self);                                            // 0x18
    s32 (*underflow)(Streambuf* self);                                            // 0x1c
    s32 (*uflow)(Streambuf* self);                                                // 0x20
    s32 (*xsgetn)(Streambuf* self, char* p, s32 count);                           // 0x24
    s32 (*xsputn)(Streambuf* self, const char* p, s32 count);                     // 0x28
    StreamPos* (*seekoff)(StreamPos* ret, Streambuf* self, s32 off, s32 way, u32 which);   // 0x2c
    StreamPos* (*seekpos)(StreamPos* ret, Streambuf* self, StreamPos pos, u32 which);      // 0x30
    Streambuf* (*setbuf)(Streambuf* self, char* p, s32 count);                    // 0x34
    s32 (*sync)(Streambuf* self);                                                 // 0x38
    void (*imbue)(Streambuf* self, const Locale* loc);                            // 0x3c
};

// std::basic_streambuf<char>
struct Streambuf {
    bep<const StreambufVt> vt;     // 0x00
    be<u32> mylock;                // 0x04 _Mylock (a _Mutex)
    bep<char> gfirst;              // 0x08
    bep<char> pfirst;              // 0x0c
    bep<bep<char>> igfirst;        // 0x10 -> gfirst (eback)
    bep<bep<char>> ipfirst;        // 0x14 -> pfirst (pbase)
    bep<char> gnext;               // 0x18
    bep<char> pnext;               // 0x1c
    bep<bep<char>> ignext;         // 0x20 -> gnext (gptr)
    bep<bep<char>> ipnext;         // 0x24 -> pnext (pptr)
    bep<char> gend;                // 0x28
    bep<char> pend;                // 0x2c
    bep<bep<char>> igend;          // 0x30 -> gend (egptr)
    bep<bep<char>> ipend;          // 0x34 -> pend (epptr)
    bep<Locale> plocale;           // 0x38 _Plocale (new'd)
    u8 _pad3c[4];
    be<s64> gcount;                // 0x40 get counters (never initialised by the constructor)
    be<s64> gcount2;               // 0x48
    bep<be<s64>> igcount;          // 0x50 -> gcount
    bep<be<s64>> igcount2;         // 0x54 -> gcount2
};
GOWC_OFFSET(Streambuf, plocale, 0x38);
GOWC_OFFSET(Streambuf, gcount, 0x40);
GOWC_OFFSET(Streambuf, igcount, 0x50);
GOWC_SIZE(Streambuf, 0x58);

enum : u32 {   // basic_stringbuf::_Mystate
    kSbAllocated = 1,   // the buffer belongs to the stringbuf
    kSbConstant = 2,    // no writing
    kSbNoread = 4,      // no reading
    kSbAppend = 8,      // writes go to the end
};

// std::basic_stringbuf<char>
struct StringBuf : Streambuf {
    bep<char> seekhigh;   // 0x58 _Seekhigh: the high-water mark of the put area
    be<u32> mystate;      // 0x5c
    u8 _pad60[8];         // 0x60 the allocator, padding
};
GOWC_SIZE(StringBuf, 0x68);

// ---------------------------------------------------------------------------------------------- streams

struct IosVt {
    void (*dtor)(Ios* self);      // 0x00
    void (*destroy)(Ios* self);   // 0x04
};

// ios_base + std::basic_ios<char>
struct Ios {
    bep<const IosVt> vt;     // 0x00
    be<s32> stdstr;          // 0x04 _Stdstr
    be<u32> state;           // 0x08 _Mystate: badbit 4, failbit 2, eofbit 1
    be<u32> except;          // 0x0c _Except
    be<u32> fmtfl;           // 0x10 _Fmtfl
    be<s32> prec;            // 0x14 _Prec
    be<s32> wide;            // 0x18 _Wide (width)
    bep<void> arr;           // 0x1c _Arr
    bep<void> calls;         // 0x20 _Calls
    bep<Locale> ploc;        // 0x24 _Ploc
    bep<Streambuf> strbuf;   // 0x28 _Mystrbuf
    bep<OStream> tiestr;     // 0x2c _Tiestr
    char fillch;             // 0x30 _Fillch
    u8 _pad31[3];
};
GOWC_OFFSET(Ios, ploc, 0x24);
GOWC_OFFSET(Ios, fillch, 0x30);
GOWC_SIZE(Ios, 0x34);

enum : u32 {   // ios_base::fmtflags / iostate
    kIosUnitbuf = 0x2,
    kIosUppercase = 0x4,
    kIosShowbase = 0x8,
    kIosShowpoint = 0x10,
    kIosShowpos = 0x20,
    kIosLeft = 0x40,
    kIosInternal = 0x100,
    kIosAdjustfield = 0x1c0,
    kIosOct = 0x400,
    kIosHex = 0x800,
    kIosBasefield = 0xe00,
    kIosScientific = 0x1000,
    kIosFixed = 0x2000,
    kIosFloatfield = 0x3000,
    kIosBoolalpha = 0x4000,
    kIosBadbit = 4,
    kIosFailbit = 2,
};

struct OStreamVt {
    void (*dtor)(OStream* self);      // 0x00
    void (*destroy)(OStream* self);   // 0x04
};

// A vtable whose virtual-base offset (or, for a basic_ios part, the this-adjustment of its thunks) sits
// 12 bytes before slot 0, as the GCC ABI lays it out
template <class Slots>
struct alignas(8) VbaseVt {
    u32 _pad;
    be<s32> vbase;   // slot 0 - 12
    be<s32> top;     // slot 0 - 8: offset to top
    be<u32> rtti;    // slot 0 - 4: no RTTI in these binaries
    Slots slots;
};

// std::basic_ostream<char>: the vptr; the basic_ios base sits where the vtable says
struct StdOStream {
    bep<const OStreamVt> vt;   // 0x00
};

// std::basic_ostringstream<char>
struct OStringStream : OStream {
    u8 _pad04[4];
    StringBuf sb;   // 0x08 _Stringbuffer
    Ios ios;        // 0x70 the virtual basic_ios base
};
GOWC_SIZE(OStringStream, 0xa8);   // 0xa4 + alignment (sb at 0x08, ios at 0x70)

// std::ostreambuf_iterator<char>
struct OStreambufIter {
    u8 failed;   // 0x00 _Failed
    u8 _pad[3];
    bep<Streambuf> sb;   // 0x04 _Strbuf
};
GOWC_SIZE(OStreambufIter, 8);

// std::num_put<char>
struct NumPut;
struct NumPutVt : FacetVt {
    OStreambufIter* (*put_b)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                             bool v);    // 0x08
    OStreambufIter* (*put_l)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                             s32 v);     // 0x0c
    OStreambufIter* (*put_ul)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                              u32 v);    // 0x10
    OStreambufIter* (*put_ll)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                              s64 v);    // 0x14
    OStreambufIter* (*put_ull)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                               char fill, u64 v);   // 0x18
    OStreambufIter* (*put_d)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                             double v);  // 0x1c
    OStreambufIter* (*put_ld)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                              double v); // 0x20 (long double = double on the PS3)
    OStreambufIter* (*put_p)(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase, char fill,
                             u64 v);     // 0x24 const void* (the ull code)
};
struct NumPut : Facet {
    be<u32> cvt_page;       // 0x08 _Cvt (_Getcvt's two words, unused for char)
    be<u32> cvt_mbcurmax;   // 0x0c
};
GOWC_SIZE(NumPut, 0x10);

// The basic_ios part of a stream (vptr - 12 holds its offset)
inline Ios* stream_ios_of(const OStream* os) {
    auto* vt = reinterpret_cast<const u8*>(os->vt.get());
    s32 off = *reinterpret_cast<const be<s32>*>(vt - 12);
    return reinterpret_cast<Ios*>(const_cast<u8*>(reinterpret_cast<const u8*>(os)) + off);
}

// ---------------------------------------------------------------------------------------------- functions

void locale_destruct(Locale* self);                                              // 0x43c324 ~locale
const Numpunct* use_numpunct(const Locale* loc);                                 // 0x43e1a8 use_facet<numpunct<char>>
OStream* ostream_put_string(OStream* os, const StdString* s);                    // 0x43d3a0 operator<<(ostream&, const string&)
OStream* ostream_put_cstr(OStream* os, const char* s);                           // 0x43dc60 operator<<(ostream&, const char*)
void ostringstream_construct(OStringStream* self, u32 mode);                     // 0x43e4e0
void ostringstream_destruct(OStringStream* self);                                // 0x442fb8
void ostringstream_destroy(OStringStream* self);                                 // 0x442dc4
void stringbuf_destruct(Streambuf* self);                                        // 0x4424a8
OStreambufIter* num_put_iput(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                             char fill, char* buf, u32 count);                   // 0x43ece8
StdString* string_append(StdString* s, const char* p, u32 n);                    // 0x43fd30
const NumPut* use_num_put(const Locale* loc);                                    // use_facet<num_put<char>> (inlined)
OStream* ostream_put_int(OStream* os, s32 value);                                 // operator<<(int) (inlined)
void ostringstream_str(const OStringStream* os, StdString* result);              // str() (inlined)

extern const VbaseVt<OStreamVt> g_ostringstream_vt;   // 0x4d9e64
extern const StreambufVt g_stringbuf_vt;             // 0x4d9ef0

}  // namespace gowc::xml
